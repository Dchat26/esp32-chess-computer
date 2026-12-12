// 08-game-record
// 07단계 대국에 대국 기록 기능을 더해 마무리한다.
//
// - 무르기: 취소 버튼을 짧게 누르면 사람 차례로 돌아올 때까지 되돌린다 (보통 내 수 + 엔진 수)
// - 기보: 표준 대수 기보법(SAN)으로 기록, PGN으로 시리얼 출력, ESP32 플래시(NVS)에 저장
// - 프로모션 선택: 퀸·룩·비숍·나이트 중 인코더로 선택
// - 3회 반복 무승부 판정 (국면 기록이 생겨서 가능해짐)
// - 화면·OLED·엔진 태스크 구조는 07단계와 같다.
//
// 조작
//   인코더 돌리기 : 커서 이동 / 메뉴 값 변경
//   인코더 누르기 : 선택
//   취소 버튼     : 선택 취소 / 무르기,  1초 길게 누르기 = 새 게임(메뉴)
//   시리얼 입력   : p = 지금 대국 PGN 출력,  l = 플래시에 저장된 마지막 대국 출력
//                   f = 프로모션 연습 국면 불러오기 (백 폰이 a7, 한 수면 프로모션)

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <Wire.h>
// Adafruit SSD1306은 예전 호환용으로 WHITE, BLACK을 매크로로 정의한다.
// 매크로가 엔진의 enum Color { WHITE, BLACK }을 글자 그대로 바꿔치기해서 컴파일이 깨지므로 끈다.
// (OLED 색은 SSD1306_WHITE, SSD1306_BLACK을 쓴다)
#define NO_ADAFRUIT_SSD1306_COLOR_COMPATIBILITY
#include <Adafruit_SSD1306.h>
#include <Preferences.h>     // ESP32 플래시(NVS)에 키-값 저장
#include <chess_engine.h>

using namespace chess;

// ── 핀 ──
constexpr int TFT_CS     = 15;
constexpr int TFT_DC     = 16;   // RX2 (GPIO 2는 스트래핑 핀이라 피함)
constexpr int TFT_RST    = 4;
constexpr int ENC_CLK    = 32;
constexpr int ENC_DT     = 33;
constexpr int ENC_SW     = 25;
constexpr int BTN_CANCEL = 26;
constexpr int OLED_SDA   = 21;
constexpr int OLED_SCL   = 22;
constexpr uint8_t OLED_ADDR = 0x3C;

// ── 설정 ──
constexpr int      STEPS_PER_DETENT  = 2;
constexpr int      ENC_DIR           = 1;
constexpr uint32_t DEBOUNCE_MS       = 30;
constexpr uint32_t LONG_PRESS_MS     = 1000;
constexpr uint32_t ENGINE_STACK      = 48 * 1024;   // 엔진 태스크 스택 (바이트) — 실험 C
constexpr bool     RUN_BENCH_ON_BOOT = false;       // 시작할 때 속도 측정 (06단계 실험 A)
constexpr uint32_t TIME_BUDGET_MS    = 3000;        // 엔진 한 수 생각 시간 예산 (07단계 실험 B: 8000은 평균 5.4초·최대 10초)
constexpr uint32_t GROWTH_FACTOR     = 5;           // 다음 깊이는 대략 이만큼 오래 걸린다고 가정
constexpr uint32_t OLED_I2C_HZ       = 400000;      // 실험 C: 100000과 비교
constexpr bool     LOG_OLED_TIME     = false;       // 실험 C: OLED 한 번 그리는 시간 출력

const char* START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
const char* PROMO_FEN = "8/P6k/8/8/8/8/8/K7 w - - 0 1";   // 시리얼 'f': 프로모션 확인용
const char* KIWIPETE  = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";

// ── 화면 배치 ──
constexpr int SQ        = 15;
constexpr int BOARD_X   = 8;
constexpr int BOARD_Y   = 0;
constexpr int LABEL_Y   = BOARD_Y + SQ * 8 + 2;
constexpr int STATUS_Y  = LABEL_Y + 12;
constexpr int STATUS_H  = 24;
constexpr int TEXT_SIZE = (SQ >= 24) ? 2 : 1;

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);
GFXcanvas16 sqCanvas(SQ, SQ);
GFXcanvas16 statusCanvas(128, STATUS_H);
uint16_t COL_LIGHT, COL_DARK, COL_HL_LIGHT, COL_HL_DARK, COL_LABEL, COL_CURSOR, COL_SELECT, COL_DOT;

// OLED (128×64, 위 16줄 노랑 / 아래 48줄 파랑인 2색 모델 기준)
// 4·5번째 인자: display() 중 I2C 속도 / 끝난 뒤 속도. 라이브러리가 그릴 때마다 이 값으로 바꾸므로
// Wire.setClock()만으로는 속도가 바뀌지 않는다 (07단계 실험 C에서 발견)
Adafruit_SSD1306 oled(128, 64, &Wire, -1, OLED_I2C_HZ, OLED_I2C_HZ);
bool oledOk = false;

// ════════════ 게임 상태 ════════════
enum UiState : uint8_t { MENU_LEVEL, MENU_COLOR, HUMAN_FROM, HUMAN_TO, PROMO_SELECT, ENGINE_THINKING, GAME_OVER };

Game     game;                   // 판 + 수 기록 (무르기, 기보, 반복 판정)
Board&   board = game.board;
UiState  ui        = MENU_LEVEL;
int      level     = 3;
Color    human     = WHITE;
bool     flipped   = false;       // 흑으로 두면 판을 뒤집어서 보여 줌
int      cursorSq  = SQ_E1;
int      selectedSq = -1;
int      hlFrom = -1, hlTo = -1;  // 마지막 수 강조

// 프로모션 선택
Move     promoChoices[4];         // 퀸, 룩, 비숍, 나이트 순서
int      promoCount = 0, promoIdx = 0;
const char* const PROMO_NAMES[4] = { "Queen", "Rook", "Bishop", "Knight" };

// 기보 저장
Preferences prefs;
char     pgnBuf[3800];            // NVS 문자열 한도(약 4000바이트) 안쪽
bool     pgnSaved = false;
MoveList legal;                   // 사람 차례의 합법 수
bool     isTarget[64];            // 선택한 말이 갈 수 있는 칸
int      cand[64];                // 커서가 멈출 수 있는 칸 (화면 순서)
int      nCand = 0, candIdx = 0;

// ════════════ 엔진 태스크 ════════════
enum EngineCmd : uint8_t { CMD_SEARCH, CMD_BENCH };

TaskHandle_t       engineTask = nullptr;
volatile EngineCmd engineCmd  = CMD_SEARCH;
volatile bool      engineDone = false;
Board              engineBoard;          // 엔진이 생각할 국면 (화면용 board와 분리)
SearchResult       engineResult;
uint32_t           engineMs = 0;
uint32_t           engineStackFree = 0;
uint32_t           thinkStart = 0;

// 엔진 태스크가 깊이마다 채우고, loop가 읽어서 OLED에 그린다
struct EngineInfo {
  bool     valid;       // 표시할 내용이 있는가
  int      depth, maxDepth;
  Move     best;
  int      whiteScore;  // 백 기준 점수 (+면 백 유리)
  uint64_t nodes;
  uint32_t ms;
  bool     stoppedEarly;
};
EngineInfo   info = {};
portMUX_TYPE infoMux = portMUX_INITIALIZER_UNLOCKED;
volatile bool infoChanged = false;
Color        engineSide = BLACK;   // 생각을 시작할 때 엔진의 색

// 반복 심화 콜백: 엔진 태스크 안에서 깊이 하나가 끝날 때마다 호출됨
bool onDepth(const SearchInfo& si, void*) {
  uint32_t elapsed = millis() - thinkStart;
  // 다음 깊이가 대략 GROWTH_FACTOR배 걸린다고 보고, 예산을 넘길 것 같으면 멈춘다
  bool goDeeper = (si.depth < si.maxDepth) && (elapsed * GROWTH_FACTOR < TIME_BUDGET_MS);

  portENTER_CRITICAL(&infoMux);
  info.valid        = true;
  info.depth        = si.depth;
  info.maxDepth     = si.maxDepth;
  info.best         = si.best;
  info.whiteScore   = (engineSide == WHITE) ? si.score : -si.score;
  info.nodes        = si.nodes;
  info.ms           = elapsed;
  info.stoppedEarly = !goDeeper && si.depth < si.maxDepth;
  portEXIT_CRITICAL(&infoMux);
  infoChanged = true;
  return goDeeper;
}

void runBench();

void engineTaskFn(void*) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);   // 일이 올 때까지 잠듦
    uint32_t t0 = millis();
    if (engineCmd == CMD_BENCH) {
      runBench();
    } else {
      SearchLimits lim = levelToLimits(level);
      lim.seed    = esp_random() | 1;           // 하드웨어 난수 (0이 아니게)
      lim.onDepth = onDepth;                    // 깊이마다 중간 결과 보고 + 시간 예산
      engineResult = search(engineBoard, lim);
    }
    engineMs        = millis() - t0;
    engineStackFree = uxTaskGetStackHighWaterMark(nullptr);   // 지금까지 가장 적게 남았던 스택
    engineDone      = true;
  }
}

void startEngine(EngineCmd cmd) {
  engineSide  = board.side;
  portENTER_CRITICAL(&infoMux);
  info.valid = false;
  portEXIT_CRITICAL(&infoMux);
  engineBoard = board;
  engineCmd   = cmd;
  engineDone  = false;
  thinkStart  = millis();
  xTaskNotifyGive(engineTask);
}

// 엔진 속도 측정 (PC 결과와 비교)
void runBench() {
  Board b;
  b.loadFen(START_FEN);
  uint32_t t0 = micros();
  uint64_t n  = perft(b, 4);
  uint32_t us = micros() - t0;
  Serial.printf("[bench] perft(start, 4) = %llu %s  %lu ms  %.0f knps\n",
                (unsigned long long)n, n == 197281 ? "OK" : "FAIL",
                (unsigned long)(us / 1000), n * 1000.0 / us);

  const char* fens[2]  = { START_FEN, KIWIPETE };
  const char* names[2] = { "start", "kiwipete" };
  for (int f = 0; f < 2; f++) {
    for (int d = 1; d <= 4; d++) {
      b.loadFen(fens[f]);
      SearchLimits lim;
      lim.depth = d;
      t0 = micros();
      SearchResult r = search(b, lim);
      us = micros() - t0;
      char s[6];
      moveToStr(r.best, s);
      Serial.printf("[bench] search %-8s d%d: %-5s %+6d  %8llu nodes  %7lu ms  %.0f knps\n",
                    names[f], d, s, r.score, (unsigned long long)r.nodes,
                    (unsigned long)(us / 1000), r.nodes * 1000.0 / us);
    }
  }
}

// ════════════ 화면 ════════════
int dispRow(int s) { return flipped ? 7 - rowOf(s) : rowOf(s); }
int dispCol(int s) { return flipped ? 7 - colOf(s) : colOf(s); }
int sqAtDisplay(int i) { return flipped ? 63 - i : i; }   // 화면 순서 i번째 칸

void drawPiece(Adafruit_GFX& g, int cx, int cy, Piece p) {
  if (p == EMPTY) return;
  bool white = (colorOf(p) == WHITE);
  int rad = SQ / 2 - 2;
  g.fillCircle(cx, cy, rad, white ? ST77XX_WHITE : ST77XX_BLACK);
  g.drawCircle(cx, cy, rad, white ? ST77XX_BLACK : ST77XX_WHITE);
  g.setTextSize(TEXT_SIZE);
  g.setTextColor(white ? ST77XX_BLACK : ST77XX_WHITE);
  g.setCursor(cx - (5 * TEXT_SIZE) / 2, cy - (7 * TEXT_SIZE) / 2);
  g.print((char)toupper(pieceToChar(p)));
}

void drawSquare(int s) {
  int  r = dispRow(s), c = dispCol(s);
  bool light = ((rowOf(s) + colOf(s)) % 2 == 0);
  bool hl    = (s == hlFrom || s == hlTo);
  uint16_t col = hl ? (light ? COL_HL_LIGHT : COL_HL_DARK)
                    : (light ? COL_LIGHT    : COL_DARK);
  if (s == selectedSq) col = COL_SELECT;

  sqCanvas.fillScreen(col);
  drawPiece(sqCanvas, SQ / 2, SQ / 2, board.sq[s]);
  if (isTarget[s]) {                                   // 갈 수 있는 칸 표시
    if (board.sq[s] == EMPTY) sqCanvas.fillCircle(SQ / 2, SQ / 2, 2, COL_DOT);
    else                      sqCanvas.drawCircle(SQ / 2, SQ / 2, SQ / 2 - 1, COL_DOT);
  }
  if (s == cursorSq && (ui == HUMAN_FROM || ui == HUMAN_TO)) {
    sqCanvas.drawRect(0, 0, SQ, SQ, COL_CURSOR);
    sqCanvas.drawRect(1, 1, SQ - 2, SQ - 2, COL_CURSOR);
  }
  tft.drawRGBBitmap(BOARD_X + c * SQ, BOARD_Y + r * SQ, sqCanvas.getBuffer(), SQ, SQ);
}

void drawBoard() {
  for (int s = 0; s < 64; s++) drawSquare(s);
}

void drawLabels() {
  tft.fillRect(0, BOARD_Y, BOARD_X, SQ * 8, ST77XX_BLACK);
  tft.fillRect(0, LABEL_Y, 128, 8, ST77XX_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(COL_LABEL);
  for (int i = 0; i < 8; i++) {
    tft.setCursor(1, BOARD_Y + i * SQ + SQ / 2 - 3);
    tft.print(flipped ? i + 1 : 8 - i);
    tft.setCursor(BOARD_X + i * SQ + SQ / 2 - 2, LABEL_Y);
    tft.print((char)(flipped ? 'h' - i : 'a' + i));
  }
}

void drawStatus(const char* l1, const char* l2,
                uint16_t c1 = ST77XX_WHITE, uint16_t c2 = ST77XX_YELLOW) {
  statusCanvas.fillScreen(ST77XX_BLACK);
  statusCanvas.setTextSize(1);
  statusCanvas.setTextColor(c1);
  statusCanvas.setCursor(2, 0);
  statusCanvas.print(l1);
  statusCanvas.setTextColor(c2);
  statusCanvas.setCursor(2, 12);
  statusCanvas.print(l2);
  tft.drawRGBBitmap(0, STATUS_Y, statusCanvas.getBuffer(), 128, STATUS_H);
}

void sqName(int s, char* out) {
  out[0] = 'a' + colOf(s);
  out[1] = '8' - rowOf(s);
  out[2] = '\0';
}

// ════════════ OLED ════════════
// 점수를 "+0.35" 또는 "M3"(3수 메이트) 형식으로
void formatScore(int whiteScore, char* out, size_t n) {
  int m = mateIn(whiteScore);
  if (m > 0)      snprintf(out, n, "M%d", m);       // 백이 m수 안에 메이트
  else if (m < 0) snprintf(out, n, "-M%d", -m);     // 흑이 메이트
  else            snprintf(out, n, "%+.2f", whiteScore / 100.0);
}

// 평가 막대: 가운데가 동점, 백이 유리할수록 왼쪽부터 흰 부분이 길어짐 (±10점에서 끝까지)
void drawEvalBar(int y, int whiteScore) {
  const int W = 128, H = 8;
  int clamped = constrain(whiteScore, -1000, 1000);
  if (mateIn(whiteScore) > 0) clamped = 1000;
  if (mateIn(whiteScore) < 0) clamped = -1000;
  int fill = (W / 2) + (clamped * (W / 2)) / 1000;
  oled.drawRect(0, y, W, H, SSD1306_WHITE);
  oled.fillRect(0, y, fill, H, SSD1306_WHITE);
  oled.drawFastVLine(W / 2, y - 2, H + 4, SSD1306_WHITE);   // 가운데 표시
}

void drawOledContent();

void drawOled() {
  if (!oledOk) return;
  uint32_t t0 = micros();
  drawOledContent();
  if (LOG_OLED_TIME) Serial.printf("[oled] %lu us\n", (unsigned long)(micros() - t0));
}

void drawOledContent() {
  EngineInfo snap;
  portENTER_CRITICAL(&infoMux);
  snap = info;
  portEXIT_CRITICAL(&infoMux);

  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);

  // 노란 영역 (y 0~15): 레벨과 상태
  oled.setCursor(0, 4);
  if (ui == ENGINE_THINKING)
    oled.printf("L%d  THINKING %4.1fs", level, (millis() - thinkStart) / 1000.0);
  else if (ui == HUMAN_FROM || ui == HUMAN_TO || ui == PROMO_SELECT)
    oled.printf("L%d  YOUR TURN", level);
  else if (ui == GAME_OVER)
    oled.printf("L%d  GAME OVER", level);
  else
    oled.print("CHESS ENGINE");

  // 파란 영역 (y 16~63): 엔진 정보
  if (!snap.valid) {
    oled.setCursor(0, 30);
    oled.print(ui == ENGINE_THINKING ? "searching..." : "no analysis yet");
    oled.display();
    return;
  }
  drawEvalBar(19, snap.whiteScore);

  char score[12], mv[6];
  formatScore(snap.whiteScore, score, sizeof(score));
  moveToStr(snap.best, mv);

  oled.setTextSize(2);                       // 점수는 크게
  oled.setCursor(0, 31);
  oled.print(score);
  oled.setTextSize(1);
  oled.setCursor(80, 31);
  oled.printf("d%d/%d%s", snap.depth, snap.maxDepth, snap.stoppedEarly ? "t" : "");
  oled.setCursor(80, 40);
  oled.print(mv);

  oled.setCursor(0, 50);
  double knps = snap.ms ? snap.nodes / (double)snap.ms : 0.0;
  if (snap.nodes >= 10000) oled.printf("%luk n", (unsigned long)(snap.nodes / 1000));
  else                     oled.printf("%lu n", (unsigned long)snap.nodes);
  oled.setCursor(52, 50);
  oled.printf("%.0fkn/s", knps);
  oled.setCursor(98, 50);
  oled.printf("%.1fs", snap.ms / 1000.0);
  oled.display();
}

// ════════════ 인코더 (02단계와 같음) ════════════
static const int8_t ENC_TABLE[16] = { 0,-1, 1, 0,  1, 0, 0,-1, -1, 0, 0, 1,  0, 1,-1, 0 };
volatile int32_t encCount = 0;
volatile uint8_t encState = 0;
portMUX_TYPE encMux = portMUX_INITIALIZER_UNLOCKED;

void IRAM_ATTR encISR() {
  portENTER_CRITICAL_ISR(&encMux);
  uint8_t cur = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  encState = ((encState << 2) | cur) & 0x0F;
  encCount += ENC_TABLE[encState];
  portEXIT_CRITICAL_ISR(&encMux);
}

int readDetents() {
  static int32_t consumed = 0;
  portENTER_CRITICAL(&encMux);
  int32_t c = encCount;
  portEXIT_CRITICAL(&encMux);
  int32_t steps = (c - consumed) / STEPS_PER_DETENT;
  consumed += steps * STEPS_PER_DETENT;
  return steps * ENC_DIR;
}

// ════════════ 버튼 (짧게 / 길게) ════════════
struct Button {
  int  pin;
  bool stable = HIGH, lastRaw = HIGH, longFired = false;
  uint32_t changedAt = 0, downAt = 0;
  bool pressEvent = false;   // 눌린 순간 (선택 버튼용: 반응이 빨라야 함)
  bool shortEvent = false;   // 짧게 눌렀다 뗀 순간 (길게 누르기와 구분해야 하는 취소 버튼용)
  bool longEvent  = false;   // LONG_PRESS_MS 이상 누르고 있는 순간

  explicit Button(int p) : pin(p) {}

  void update() {
    pressEvent = shortEvent = longEvent = false;
    bool raw = digitalRead(pin);
    uint32_t now = millis();
    if (raw != lastRaw) { lastRaw = raw; changedAt = now; }
    if (now - changedAt >= DEBOUNCE_MS && raw != stable) {
      stable = raw;
      if (stable == LOW) { pressEvent = true; downAt = now; longFired = false; }
      else if (!longFired) shortEvent = true;     // 길게 누르지 않고 뗌
    }
    if (stable == LOW && !longFired && now - downAt >= LONG_PRESS_MS) {
      longFired = true;
      longEvent = true;
    }
  }
};
Button btnSelect(ENC_SW);
Button btnCancel(BTN_CANCEL);

// ════════════ 커서 후보 ════════════
void placeCursor() {
  candIdx = 0;
  for (int i = 0; i < nCand; i++)
    if (cand[i] == cursorSq) { candIdx = i; break; }
  if (nCand > 0) cursorSq = cand[candIdx];
}

// 움직일 수 있는 내 말들
void buildFromCandidates() {
  bool movable[64] = { false };
  for (int i = 0; i < legal.count; i++) movable[legal.moves[i].from] = true;
  nCand = 0;
  for (int i = 0; i < 64; i++) {
    int s = sqAtDisplay(i);
    if (movable[s]) cand[nCand++] = s;
  }
  placeCursor();
}

// 선택한 말이 갈 수 있는 칸 + 자기 자리(다시 누르면 취소)
void buildToCandidates() {
  memset(isTarget, 0, sizeof(isTarget));
  for (int i = 0; i < legal.count; i++)
    if (legal.moves[i].from == selectedSq) isTarget[legal.moves[i].to] = true;
  nCand = 0;
  for (int i = 0; i < 64; i++) {
    int s = sqAtDisplay(i);
    if (isTarget[s] || s == selectedSq) cand[nCand++] = s;
  }
  placeCursor();
}

void moveCursor(int delta) {
  if (nCand == 0) return;
  int old = cursorSq;
  candIdx  = ((candIdx + delta) % nCand + nCand) % nCand;
  cursorSq = cand[candIdx];
  drawSquare(old);
  drawSquare(cursorSq);
}

// ════════════ 게임 흐름 ════════════
void showMenu() {
  char l1[24];
  if (ui == MENU_LEVEL) {
    snprintf(l1, sizeof(l1), "Level: < %d >", level);
    drawStatus(l1, "Turn knob, press");
  } else {
    snprintf(l1, sizeof(l1), "Play as: %s", human == WHITE ? "White" : "Black");
    drawStatus(l1, "Press to start");
  }
}

void enterMenu() {
  ui = MENU_LEVEL;
  showMenu();
}

void showTurnStatus() {
  char l1[24], l2[24];
  snprintf(l1, sizeof(l1), "Your move  (L%d)", level);
  if (selectedSq >= 0) {
    char n[3]; sqName(selectedSq, n);
    snprintf(l2, sizeof(l2), "%s -> ?", n);
  } else {
    snprintf(l2, sizeof(l2), "Last: %s", game.lastSan());
  }
  drawStatus(l1, l2);
}

void startHumanTurn() {
  generateLegalMoves(board, legal);
  selectedSq = -1;
  memset(isTarget, 0, sizeof(isTarget));
  ui = HUMAN_FROM;
  buildFromCandidates();
  drawBoard();
  showTurnStatus();
}

void startEngineTurn() {
  ui = ENGINE_THINKING;
  drawStatus("Thinking...", game.lastSan(), ST77XX_CYAN);
  startEngine(CMD_SEARCH);
}

// ── 기보 (PGN) ──
void buildPgn() {
  char engineName[16];
  snprintf(engineName, sizeof(engineName), "ESP32 L%d", level);
  const char* white = (human == WHITE) ? "Human" : engineName;
  const char* black = (human == BLACK) ? "Human" : engineName;
  game.toPgn(pgnBuf, sizeof(pgnBuf), white, black);
}

void printPgn() {
  buildPgn();
  Serial.println("----- PGN -----");
  Serial.print(pgnBuf);
  Serial.println("---------------");
}

// 대국이 끝났거나 새 게임으로 넘어갈 때 플래시에 저장 (같은 대국을 두 번 쓰지 않음)
void savePgn() {
  if (game.ply == 0 || pgnSaved) return;
  buildPgn();
  prefs.putString("pgn", pgnBuf);
  pgnSaved = true;
  Serial.printf("PGN saved to flash (%u bytes)\n", (unsigned)strlen(pgnBuf));
}

void printSavedPgn() {
  String saved = prefs.getString("pgn", "");
  if (saved.length() == 0) { Serial.println("no saved game"); return; }
  Serial.println("----- last saved game -----");
  Serial.print(saved.c_str());
  Serial.println("---------------------------");
}

bool checkGameOver() {
  GameStatus st = game.status();               // 체크메이트·스테일메이트·무승부 + 3회 반복
  if (st == ONGOING) return false;
  ui = GAME_OVER;
  const char* msg;
  if (st == CHECKMATE) msg = (board.side == human) ? "Checkmate. You lose" : "Checkmate! You win";
  else                 msg = statusToStr(st);
  drawStatus(msg, "X: undo  Hold X: new", ST77XX_GREEN, COL_LABEL);
  Serial.printf("game over: %s\n", msg);
  printPgn();
  savePgn();
  return true;
}

void setLastMoveHighlight() {
  if (game.ply > 0) { hlFrom = game.moves[game.ply - 1].from; hlTo = game.moves[game.ply - 1].to; }
  else              { hlFrom = hlTo = -1; }
}

void doMove(const Move& m) {
  if (!game.make(m)) {                         // 기록이 꽉 참 (600반수)
    Serial.println("game record full");
    return;
  }
  pgnSaved = false;
  setLastMoveHighlight();
  Serial.printf("%d%s %s\n", (game.ply + 1) / 2, (game.ply % 2) ? "." : "...", game.lastSan());
  selectedSq = -1;
  memset(isTarget, 0, sizeof(isTarget));
  drawBoard();

  if (checkGameOver()) return;
  if (board.side == human) startHumanTurn();
  else                     startEngineTurn();
}

// 사람 차례로 돌아올 때까지 되돌린다: 보통 2반수 (엔진의 응수 + 내 수)
// 내가 메이트를 걸어 끝난 경우처럼 엔진 차례에서 끝났으면 1반수만 되돌린다
void undoTurn() {
  if (game.ply == 0) return;
  if (human == BLACK && game.ply <= 1) return;   // 엔진의 첫 수만 있으면 되돌릴 게 없음
  int n = 0;
  do { game.undo(); n++; } while (game.ply > 0 && board.side != human);
  pgnSaved = false;
  Serial.printf("undo %d ply -> ply %d\n", n, game.ply);

  portENTER_CRITICAL(&infoMux);
  info.valid = false;                          // 되돌린 국면의 분석은 더 이상 맞지 않음
  portEXIT_CRITICAL(&infoMux);
  infoChanged = true;

  setLastMoveHighlight();
  startHumanTurn();
}

void newGame() {
  savePgn();                                   // 끝나지 않은 이전 대국도 저장
  portENTER_CRITICAL(&infoMux);
  info.valid = false;                          // 이전 게임의 분석 지우기
  portEXIT_CRITICAL(&infoMux);
  infoChanged = true;
  game.reset(START_FEN);
  pgnSaved = false;
  hlFrom = hlTo = -1;
  selectedSq = -1;
  memset(isTarget, 0, sizeof(isTarget));
  flipped  = (human == BLACK);
  cursorSq = (human == WHITE) ? SQ_E1 : SQ_E8;
  drawLabels();
  Serial.printf("new game: level %d, human %s\n", level, human == WHITE ? "white" : "black");
  if (human == WHITE) startHumanTurn();
  else { drawBoard(); startEngineTurn(); }
}

// ── 프로모션 선택 ──
void showPromoStatus() {
  char l1[24];
  snprintf(l1, sizeof(l1), "Promote: < %s >", PROMO_NAMES[promoIdx]);
  drawStatus(l1, "Press: OK  X: back");
}

void onSelect() {
  switch (ui) {
    case MENU_LEVEL:
      ui = MENU_COLOR;
      showMenu();
      break;
    case MENU_COLOR:
      newGame();
      break;
    case HUMAN_FROM:
      selectedSq = cursorSq;
      ui = HUMAN_TO;
      buildToCandidates();
      drawBoard();
      showTurnStatus();
      break;
    case HUMAN_TO: {
      if (cursorSq == selectedSq) { startHumanTurn(); break; }   // 같은 칸 = 취소
      // 출발·도착 칸이 같은 합법 수: 보통 1개, 프로모션이면 4개
      static const PieceType ORDER[4] = { QUEEN, ROOK, BISHOP, KNIGHT };
      promoCount = 0;
      for (int k = 0; k < 4; k++)
        for (int i = 0; i < legal.count; i++) {
          const Move& m = legal.moves[i];
          if (m.from == selectedSq && m.to == cursorSq && m.promo == ORDER[k])
            promoChoices[promoCount++] = m;
        }
      if (promoCount > 0) {                    // 프로모션 → 말 고르기
        promoIdx = 0;
        ui = PROMO_SELECT;
        showPromoStatus();
        break;
      }
      for (int i = 0; i < legal.count; i++) {
        const Move& m = legal.moves[i];
        if (m.from == selectedSq && m.to == cursorSq) { doMove(m); return; }
      }
      break;
    }
    case PROMO_SELECT:
      doMove(promoChoices[promoIdx]);
      break;
    default:
      break;
  }
}

void onRotate(int d) {
  switch (ui) {
    case MENU_LEVEL:
      level = constrain(level + d, 1, 5);
      showMenu();
      break;
    case MENU_COLOR:
      if (d % 2 != 0) human = other(human);
      showMenu();
      break;
    case HUMAN_FROM:
    case HUMAN_TO:
      moveCursor(d);
      break;
    case PROMO_SELECT:
      promoIdx = ((promoIdx + d) % promoCount + promoCount) % promoCount;
      showPromoStatus();
      break;
    default:
      break;
  }
}

// ════════════ setup / loop ════════════
void setup() {
  Serial.begin(115200);

  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT,  INPUT_PULLUP);
  pinMode(ENC_SW,  INPUT_PULLUP);
  pinMode(BTN_CANCEL, INPUT_PULLUP);
  encState = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  attachInterrupt(digitalPinToInterrupt(ENC_CLK), encISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_DT),  encISR, CHANGE);

  tft.initR(INITR_BLACKTAB);
  tft.setRotation(0);
  COL_LIGHT    = tft.color565(240, 217, 181);
  COL_DARK     = tft.color565(181, 136,  99);
  COL_HL_LIGHT = tft.color565(205, 210, 106);
  COL_HL_DARK  = tft.color565(170, 162,  58);
  COL_LABEL    = tft.color565(160, 160, 160);
  COL_CURSOR   = tft.color565(  0, 200, 255);
  COL_SELECT   = tft.color565( 80, 120, 230);
  COL_DOT      = tft.color565( 40, 160,  60);
  tft.fillScreen(ST77XX_BLACK);

  Wire.begin(OLED_SDA, OLED_SCL);
  Wire.setClock(OLED_I2C_HZ);                // begin() 전 초기화 명령에도 같은 속도 적용
  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
  Serial.println(oledOk ? "OLED ok" : "OLED not found (check wiring / address)");
  if (oledOk) drawOled();

  // 엔진 태스크: loop와 같은 코어 1, 같은 우선순위.
  // loop가 delay()로 쉬는 동안 엔진이 CPU를 쓴다 (코어 0은 Wi-Fi 등 시스템용으로 비워 둠)
  xTaskCreatePinnedToCore(engineTaskFn, "engine", ENGINE_STACK, nullptr, 1, &engineTask, 1);

  game.reset(START_FEN);
  drawLabels();
  drawBoard();

  if (RUN_BENCH_ON_BOOT) {
    drawStatus("Benchmark...", "see Serial", ST77XX_CYAN);
    startEngine(CMD_BENCH);
    while (!engineDone) delay(50);
    engineDone = false;
    Serial.printf("[bench] done in %lu ms, engine stack used %lu / %lu bytes\n",
                  (unsigned long)engineMs, (unsigned long)(ENGINE_STACK - engineStackFree),
                  (unsigned long)ENGINE_STACK);
  }
  prefs.begin("chess", false);               // NVS 이름 공간 "chess"
  printSavedPgn();                           // 껐다 켜도 마지막 대국이 남아 있음
  Serial.println("serial: p = print PGN, l = print last saved game, f = promotion test");
  Serial.printf("free heap: %lu bytes\n", (unsigned long)ESP.getFreeHeap());
  enterMenu();
}

void loop() {
  int d = readDetents();
  if (d) onRotate(d);

  btnSelect.update();
  btnCancel.update();
  if (btnSelect.pressEvent) onSelect();

  if (btnCancel.longEvent && ui != ENGINE_THINKING) {        // 길게 = 새 게임
    savePgn();
    enterMenu();
  } else if (btnCancel.shortEvent) {                        // 짧게 (뗄 때, 길게 누르지 않았으면)
    if (ui == HUMAN_TO)                         startHumanTurn();   // 선택 취소
    else if (ui == PROMO_SELECT)                { ui = HUMAN_TO; showTurnStatus(); }
    else if (ui == HUMAN_FROM || ui == GAME_OVER) undoTurn();       // 무르기
  }

  while (Serial.available()) {                 // 시리얼 명령
    char c = Serial.read();
    if (c == 'p') printPgn();
    else if (c == 'l') printSavedPgn();
    else if (c == 'f' && ui != ENGINE_THINKING) {   // 프로모션 연습 국면 (사람 = 백)
      savePgn();
      human = WHITE;
      flipped = false;
      game.reset(PROMO_FEN);
      pgnSaved = false;
      hlFrom = hlTo = -1;
      cursorSq = SQ_A1;
      drawLabels();
      Serial.println("promotion test position loaded: move a7a8");
      startHumanTurn();
    }
  }

  // OLED: 생각 중에는 0.25초마다, 그 밖에는 내용이 바뀌었을 때만
  static uint32_t lastOled = 0;
  static UiState  lastUi   = MENU_LEVEL;
  if (infoChanged || ui != lastUi ||
      (ui == ENGINE_THINKING && millis() - lastOled >= 250)) {
    infoChanged = false;
    lastUi      = ui;
    lastOled    = millis();
    drawOled();
  }

  if (ui == ENGINE_THINKING) {
    static uint32_t lastUpdate = 0;
    if (engineDone) {
      engineDone = false;
      // 무작위성 때문에 실제로 둔 수가 탐색 중 보고된 최선의 수와 다를 수 있다
      // → 다 정한 뒤에는 OLED도 실제로 둔 수와 그 점수로 바꾼다
      portENTER_CRITICAL(&infoMux);
      info.best       = engineResult.best;
      info.whiteScore = (engineSide == WHITE) ? engineResult.score : -engineResult.score;
      portEXIT_CRITICAL(&infoMux);
      infoChanged = true;

      char s[6];
      moveToStr(engineResult.best, s);
      Serial.printf("engine: %-5s score %+d  depth %d  %llu nodes  %lu ms  %.0f knps  stack %lu/%lu\n",
                    s, engineResult.score, engineResult.depth,
                    (unsigned long long)engineResult.nodes, (unsigned long)engineMs,
                    engineMs ? engineResult.nodes / (double)engineMs : 0.0,
                    (unsigned long)(ENGINE_STACK - engineStackFree), (unsigned long)ENGINE_STACK);
      doMove(engineResult.best);
    } else if (millis() - lastUpdate >= 200) {
      lastUpdate = millis();
      char l1[24];
      snprintf(l1, sizeof(l1), "Thinking... %.1fs", (millis() - thinkStart) / 1000.0);
      drawStatus(l1, game.lastSan(), ST77XX_CYAN);
    }
    delay(20);     // 생각하는 동안은 CPU를 엔진에 양보
  } else {
    delay(1);
  }
}