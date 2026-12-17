# ESP32 Chess Computer

![engine tests](https://github.com/Dchat26/esp32-chess-computer/actions/workflows/test.yml/badge.svg)

직접 만든 체스 엔진을 ESP32에 올려, **1.8" TFT 화면과 로터리 인코더로 사람과 대국**하는 체스 컴퓨터.
실제 체스판은 사람이 움직이고, ESP32가 수를 입력받아 다음 수를 계산해 화면에 보여 준다.

엔진은 아두이노에 의존하지 않는 **순수 C++**로 작성해서, **PC에서 테스트로 검증한 코드를 그대로 ESP32에서** 쓴다.

![체스 컴퓨터](docs/images/07-oled.jpg)

> 📝 개발 과정과 측정·트러블슈팅 정리 → [블로그 글 보기](https://dchat26.tistory.com/77)
>
> **진행 상황:** 01~08단계 실물 검증·실험 완료 · 다음: 데모 영상, ESP-IDF(C) 전환

## 주요 기능
| 기능 | 설명 |
|---|---|
| 체스 규칙 전체 | 캐슬링, 앙파상, 프로모션(언더프로모션 포함), 체크메이트·스테일메이트·50수·기물 부족 판정, 3회 반복(08단계) |
| 검증된 수 생성 | 표준 검증 국면 6개의 perft 값과 일치 (Kiwipete depth 4 = 4,085,603) |
| 탐색 | 네가맥스 + 알파-베타, 반복 심화, 수 정렬(MVV-LVA), 정지 탐색, 메이트 거리 점수 |
| 난이도 1~5 | 탐색 깊이 + 레벨별 무작위성 (같은 수순에도 다른 응수) |
| 합법 수만 입력 | 커서가 움직일 수 있는 말 → 갈 수 있는 칸 사이에서만 이동 |
| 반응하는 화면 | 엔진은 별도 FreeRTOS 태스크에서 생각하고, 화면은 생각 시간을 계속 표시 |
| 엔진 정보 화면 | OLED에 평가 막대, 점수, 최선의 수, 탐색 깊이, 속도를 깊이마다 갱신 |
| 시간 예산 | 다음 깊이가 예산을 넘길 것 같으면 그 깊이에서 멈춤 (실측: 평균은 지키지만 최대는 넘을 수 있음 → 개선 과제) |
| 대국 기록 (08단계) | 무르기, 표준 기보(SAN) 표시, PGN 출력·플래시(NVS) 저장, 프로모션 말 선택 |
| 3D 출력 고정판 | 그리드 보드 + 부품별 어댑터로 모든 모듈을 고정 (Fusion 360 설계) |

## 시스템 구조
```mermaid
flowchart LR
  subgraph PC["PC (g++)"]
    PT[perft_test<br/>수 생성 검증] --> ENG
    ST[search_test<br/>퍼즐·탐색 비교·대국] --> ENG
    GT[game_test<br/>기보·무르기·반복] --> ENG
    ENG[engine/<br/>순수 C++]
  end
  subgraph ESP["ESP32"]
    ENC[로터리 인코더<br/>인터럽트] --> UI
    UI[loop<br/>화면·입력·게임 흐름] -- 국면 복사 + 알림 --> ET[엔진 태스크<br/>48KB 스택]
    ET -- 결과 --> UI
    UI --> TFT[ST7735 TFT<br/>더블 버퍼링]
    ET -- 깊이마다 콜백 --> INFO[(공유 정보)]
    INFO --> UI
    UI --> OLED[SSD1306 OLED<br/>엔진 정보]
    UI -.-> NVS[(플래시 NVS<br/>PGN 저장, 08단계)]
    ET --> LIB[engine/<br/>라이브러리로 연결]
  end
  ENG -. 같은 소스 .- LIB
```

## 폴더 구조
```
engine/                 체스 엔진 (PC·ESP32 공용, 아두이노 라이브러리 형식)
├── board.*             판 표현, FEN, 수 두기/되돌리기, 공격 판정
├── movegen.*           수 생성, perft, 게임 상태
├── eval.*              평가 함수 (말 가치 + 위치 점수)
├── search.*            탐색 (알파-베타, 반복 심화, 정지 탐색, 난이도, 무작위성)
├── game.*              대국 기록 (무르기, SAN·PGN, 3회 반복)
├── chess_engine.h      아두이노용 통합 헤더
└── library.properties
tests/                  PC 전용 테스트
├── perft_test.cpp      수 생성 검증 (perft)
├── search_test.cpp     탐색·난이도 검증
└── game_test.cpp       SAN, 무르기, 3회 반복, PGN, 자기 대국
steps/01 ~ 08/          단계별 실습 코드와 README
docs/                   트러블슈팅, 사진
.github/workflows/      PC 테스트 자동 실행 (GitHub Actions)
```

## 하드웨어
| 부품 | 연결 (ESP32 보드 표기) |
|---|---|
| ESP32 DevKit V1 (30핀) | |
| 1.8" TFT (ST7735, 128×160, SPI) | CS D15 · RESET D4 · A0 RX2(GPIO16) · SDA D23 · SCK D18 · VDD 3V3 · BLK 미연결 |
| 로터리 인코더 (KY-040) | CLK D32 · DT D33 · SW D25 · + 3V3 |
| 취소 버튼 | D26 / GND |
| 0.96" OLED (SSD1306, I2C) | SDA D21 · SCL D22 · VCC 3V3 |

모든 모듈은 직접 설계·출력한 **그리드 보드와 부품별 어댑터**로 고정했다. 설계 파일: [3D-Model / esp32-chess-computer](https://github.com/Dchat26/3D-Model/tree/main/esp32-chess-computer)

## 단계별 진행
| 단계 | 내용 | 핵심 |
|---|---|---|
| [01](steps/01-board-display) | TFT에 체스판 표시 | FEN, 부분 다시 그리기, **더블 버퍼링** |
| [02](steps/02-encoder-input) | 인코더로 칸 선택 | 상태 변화 표, **인터럽트 vs 폴링** |
| [03](steps/03-engine-movegen) | 엔진 기초 (PC) | 판 표현, make/unmake, **perft·divide** |
| [04](steps/04-special-rules) | 특수 규칙 | 캐슬링·앙파상·프로모션, 표준 검증 국면 |
| [05](steps/05-search) | 탐색 | 평가 함수, **알파-베타**, 수 정렬, 정지 탐색 |
| [06](steps/06-esp32-game) | ESP32 대국 | 라이브러리 공유, **엔진 태스크**, 무작위성, 벤치마크 |
| [07](steps/07-oled-info) | OLED에 엔진 정보 | **반복 심화**, 콜백, 시간 예산, 태스크 간 데이터 공유 |
| [08](steps/08-game-record) | 대국 기록 | 무르기, **SAN·PGN**, NVS 저장, 프로모션 선택, 3회 반복, lichess로 PGN 검증 |

## 측정 결과

### 알파-베타 가지치기 (방문 국면 수)
| 국면 · 깊이 | 미니맥스 | 알파-베타 + 수 정렬 | 감소 |
|---|---|---|---|
| 시작 · 5 | 5,072,213 | 70,262 | **1/72** |
| Kiwipete · 4 | 4,185,553 | 6,882 | **1/608** |

세 방식(미니맥스, 알파-베타, 알파-베타 + 정렬)의 점수가 모든 깊이에서 같음을 확인했다.

### ESP32 vs PC
| 측정 | PC | ESP32 (`-O2`) |
|---|---|---|
| perft(start, 4) | 6.4 ms | 1,131 ms |
| 초당 국면 | 약 31,000 knps | 174 knps |
| 엔진 스택 최대 사용량 | | 약 26KB |

- ESP32 기본 빌드(`-Os`) 대비 엔진 파일만 `-O2`로 바꿔 **1.65배 빠르게, 크기는 +0.2%**
- 엔진 스택 26KB는 `loop()` 기본 스택(8KB)의 3배 이상 → 엔진을 48KB 스택의 별도 태스크로 분리

### 화면과 입력
| 측정 | 결과 |
|---|---|
| 판 전체 다시 그리기 | 40.3 ms → **15.6 ms** (더블 버퍼링) |
| 수 하나 다시 그리기 | 2.5 ms → **0.99 ms** |
| loop가 50ms씩 바쁠 때 인코더 20딸깍 | 인터럽트 정상 / 폴링 1–2칸만 인식 |
| OLED 한 장(1KB) 전송, I2C 400 kHz / 100 kHz | 27.5 ms / 98.6 ms (계산값과 일치) |

### 시간 예산 (레벨 5, 10수씩)
| 예산 | 깊이 5까지 간 수 | 평균 | 최대 |
|---|---|---|---|
| 8000 ms | 6/10 | 5.4초 | **10.2초 (예산 초과)** |
| 3000 ms | 2/10 | 1.4초 | 2.8초 |

최종 버전(08단계)은 **3000 ms**를 쓴다. 시간은 깊이가 끝날 때만 확인하므로, 한 깊이가 예측보다 오래 걸리면 예산을 넘는다. → 탐색 도중 시간 확인(하드 데드라인)이 다음 개선 과제.

## 트러블슈팅 하이라이트
전체 기록: [docs/troubleshooting.md](docs/troubleshooting.md)
| 문제 | 원인 | 해결 |
|---|---|---|
| 업로드 실패 (`Failed to communicate with the flash chip`) | TFT DC를 GPIO 2(스트래핑 핀)에 연결 | GPIO 16으로 이동 |
| VDD 5V에서 하얀 화면 | 화면 칩이 3.3V용 | VDD 3.3V 고정 |
| 수가 놓일 때 깜빡임 | 배경색 글자가 픽셀 단위로 전송됨 | 가설을 하나씩 제거해 원인 확정 → 상태 영역도 캔버스로 |
| 룩이 잡혀도 캐슬링 가능 (실험) | 도착 칸 기준 권리 갱신 누락 | 얕은 테스트(quick)는 통과, 깊은 perft에서만 발견 → 커밋 전 전체 테스트 |
| 누르면 밝아지는 화면 → 하얀 화면 | TFT 헤더 핀 납땜 불량 (처음 가설 "전압 부족"은 틀림) | ESP32 → 배선 → 모듈 순서로 범위를 좁혀 확정, 재납땜 |
| I2C 속도를 바꿔도 OLED 시간이 그대로 | 라이브러리가 그릴 때마다 속도를 덮어씀 | 측정값을 계산값과 비교해 발견, 생성자에 속도 전달 |

## 빌드 방법

### PC 테스트
```bash
g++ -std=c++17 -O2 -Wall -Iengine engine/*.cpp tests/perft_test.cpp  -o perft
g++ -std=c++17 -O2 -Wall -Iengine engine/*.cpp tests/search_test.cpp -o search
g++ -std=c++17 -O2 -Wall -Iengine engine/*.cpp tests/game_test.cpp   -o gametest
./perft && ./search && ./gametest
./search play 3        # 터미널에서 엔진과 대국 (레벨 1~5)
```
push할 때마다 GitHub Actions가 같은 테스트를 자동 실행한다 (위 배지).

### ESP32 펌웨어
라이브러리: `Adafruit ST7735 and ST7789 Library`, `Adafruit GFX Library` (라이브러리 매니저에서 설치)

엔진은 `engine/` 폴더를 **아두이노 라이브러리로 등록**해서 쓴다. 아래 중 하나를 고른다.

**방법 1. 링크 연결 (개발용, 엔진 수정이 바로 반영됨)**
```bat
:: Windows (cmd)
mklink /J "%USERPROFILE%\Documents\Arduino\libraries\ChessEngine" "<저장소 경로>\engine"
```
```bash
# macOS / Linux
ln -s "<저장소 경로>/engine" ~/Arduino/libraries/ChessEngine
```

**방법 2. 폴더 복사 (가장 단순)**
`engine` 폴더를 아두이노 `libraries` 폴더에 복사하고 이름을 `ChessEngine`으로 바꾼다.

**방법 3. arduino-cli (라이브러리 등록 없이)**
```bash
arduino-cli compile --fqbn esp32:esp32:esp32 --library ./engine steps/08-game-record
arduino-cli upload  --fqbn esp32:esp32:esp32 -p COM3 steps/08-game-record
```

그다음 최신 스케치(`steps/08-game-record/08-game-record.ino`)를 열어 업로드한다. 보드: **ESP32 Dev Module**.
추가 라이브러리: `Adafruit SSD1306` (07단계부터)

## 기술 스택
C++ (C++11 호환) · ESP32 Arduino · FreeRTOS · Adafruit GFX · g++ · GitHub Actions

## 앞으로
- 탐색 도중 시간 확인 (지금은 깊이 단위로만 멈춤), 트랜스포지션 테이블
- 취소 버튼 어댑터, 케이스로 마무리
- ESP-IDF + C로 전환
- Stockfish API 연동 (강한 레벨, 힌트, 내 엔진과 일치율 측정)
