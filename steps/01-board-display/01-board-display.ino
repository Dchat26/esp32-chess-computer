// 01-board-display
// 1.8" TFT(ST7735, 128x160)에 체스판과 말을 그리고, 수를 두면 바뀐 칸만 다시 그린다.
// 칸 하나와 상태 영역을 메모리 캔버스에 먼저 그린 뒤 한 번에 전송해 깜빡임을 없앤다.

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

// ── 핀 ──
constexpr int TFT_CS  = 15;
constexpr int TFT_DC  = 16;   // 모듈의 A0 (보드 표기 RX2) — GPIO 2는 스트래핑 핀이라 피함
constexpr int TFT_RST = 4;

// ── 화면 배치 (화면이 바뀌면 여기만 수정) ──
constexpr int SQ        = 15;                    // 한 칸 크기(px)
constexpr int BOARD_X   = 8;                     // 왼쪽 8px은 랭크 숫자 자리
constexpr int BOARD_Y   = 0;
constexpr int LABEL_Y   = BOARD_Y + SQ * 8 + 2;
constexpr int STATUS_Y  = LABEL_Y + 12;
constexpr int STATUS_H  = 24;                    // 상태 글자 두 줄 높이
constexpr int TEXT_SIZE = (SQ >= 24) ? 2 : 1;    // 칸 크기에 따라 글자 크기 자동

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);
GFXcanvas16 sqCanvas(SQ, SQ);                    // 칸 하나 크기의 메모리 버퍼 (450B)
GFXcanvas16 statusCanvas(128, STATUS_H);         // 상태 영역 버퍼 (약 6KB)
uint16_t COL_LIGHT, COL_DARK, COL_HL_LIGHT, COL_HL_DARK, COL_LABEL;

// ── 판 상태 ──
// board[row][col]: row 0 = 8랭크(위), col 0 = a파일
// 대문자 = 백, 소문자 = 흑, '.' = 빈칸
char board[8][8];
int hlFrom = -1, hlTo = -1;   // 강조할 칸 (row*8+col), -1 = 없음

const char* START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR";

void loadFen(const char* fen) {
  for (int r = 0; r < 8; r++)
    for (int c = 0; c < 8; c++) board[r][c] = '.';

  int r = 0, c = 0;
  for (const char* p = fen; *p && *p != ' '; p++) {
    if (*p == '/')        { r++; c = 0; }        // 다음 줄
    else if (isdigit(*p)) { c += *p - '0'; }     // 숫자 = 빈칸 개수
    else { if (r < 8 && c < 8) board[r][c] = *p; c++; }
  }
}

// 화면(tft)이든 캔버스든 Adafruit_GFX를 상속하므로 둘 다 받을 수 있음
void drawPiece(Adafruit_GFX& g, int cx, int cy, char p) {
  if (p == '.') return;
  bool white = isupper(p);
  int rad = SQ / 2 - 2;

  g.fillCircle(cx, cy, rad, white ? ST77XX_WHITE : ST77XX_BLACK);
  g.drawCircle(cx, cy, rad, white ? ST77XX_BLACK : ST77XX_WHITE);
  g.setTextSize(TEXT_SIZE);
  g.setTextColor(white ? ST77XX_BLACK : ST77XX_WHITE);
  g.setCursor(cx - (5 * TEXT_SIZE) / 2, cy - (7 * TEXT_SIZE) / 2);
  g.print((char)toupper(p));
}

// 메모리에 칸을 완성한 뒤 화면에 한 번에 전송 (깜빡임 방지)
void drawSquare(int r, int c) {
  int  idx   = r * 8 + c;
  bool light = (r + c) % 2 == 0;              // a8이 밝은 칸
  bool hl    = (idx == hlFrom || idx == hlTo);
  uint16_t col = hl ? (light ? COL_HL_LIGHT : COL_HL_DARK)
                    : (light ? COL_LIGHT    : COL_DARK);

  sqCanvas.fillScreen(col);
  drawPiece(sqCanvas, SQ / 2, SQ / 2, board[r][c]);
  tft.drawRGBBitmap(BOARD_X + c * SQ, BOARD_Y + r * SQ,
                    sqCanvas.getBuffer(), SQ, SQ);
}

void drawBoard() {
  for (int r = 0; r < 8; r++)
    for (int c = 0; c < 8; c++) drawSquare(r, c);
}

void drawLabels() {
  tft.setTextSize(1);
  tft.setTextColor(COL_LABEL);
  for (int i = 0; i < 8; i++) {
    tft.setCursor(1, BOARD_Y + i * SQ + SQ / 2 - 3);
    tft.print(8 - i);                                  // 랭크 8~1
    tft.setCursor(BOARD_X + i * SQ + SQ / 2 - 2, LABEL_Y);
    tft.print((char)('a' + i));                        // 파일 a~h
  }
}

// 상태 영역도 캔버스에 완성한 뒤 한 번에 전송
void drawStatus(const char* lastMove, bool whiteToMove) {
  statusCanvas.fillScreen(ST77XX_BLACK);
  statusCanvas.setTextSize(1);

  statusCanvas.setTextColor(ST77XX_WHITE);
  statusCanvas.setCursor(2, 0);
  statusCanvas.print(whiteToMove ? "White to move" : "Black to move");

  statusCanvas.setTextColor(ST77XX_YELLOW);
  statusCanvas.setCursor(2, 12);
  statusCanvas.print("Last: ");
  statusCanvas.print(lastMove);

  tft.drawRGBBitmap(0, STATUS_Y, statusCanvas.getBuffer(), 128, STATUS_H);
}

// "e2e4" 형식의 수를 적용하고 바뀐 칸만 다시 그림
void applyMove(const char* m) {
  int fc = m[0] - 'a', fr = '8' - m[1];
  int tc = m[2] - 'a', tr = '8' - m[3];
  int oldFrom = hlFrom, oldTo = hlTo;

  board[tr][tc] = board[fr][fc];
  board[fr][fc] = '.';
  hlFrom = fr * 8 + fc;
  hlTo   = tr * 8 + tc;

  if (oldFrom >= 0) {                      // 이전 강조 지우기
    drawSquare(oldFrom / 8, oldFrom % 8);
    drawSquare(oldTo / 8,   oldTo % 8);
  }
  drawSquare(fr, fc);
  drawSquare(tr, tc);
}

// ── 데모: 2초마다 한 수씩 ──
const char* DEMO[] = { "e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6" };
constexpr int DEMO_N = sizeof(DEMO) / sizeof(DEMO[0]);
int demoIdx = 0;
unsigned long lastStep = 0;

void resetGame() {
  loadFen(START_FEN);
  hlFrom = hlTo = -1;
  demoIdx = 0;

  unsigned long t = micros();
  drawBoard();
  Serial.printf("full redraw: %lu us\n", micros() - t);
  drawStatus("-", true);
}

void setup() {
  Serial.begin(115200);
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(2);            // 세로 128x160, 180도 뒤집음

  COL_LIGHT    = tft.color565(240, 217, 181);
  COL_DARK     = tft.color565(181, 136,  99);
  COL_HL_LIGHT = tft.color565(205, 210, 106);
  COL_HL_DARK  = tft.color565(170, 162,  58);
  COL_LABEL    = tft.color565(160, 160, 160);

  tft.fillScreen(ST77XX_BLACK);
  drawLabels();
  resetGame();
}

void loop() {
  if (millis() - lastStep < 2000) return;
  lastStep = millis();

  if (demoIdx >= DEMO_N) { resetGame(); return; }

  unsigned long t = micros();
  applyMove(DEMO[demoIdx]);
  Serial.printf("move %s redraw: %lu us\n", DEMO[demoIdx], micros() - t);

  demoIdx++;
  drawStatus(DEMO[demoIdx - 1], demoIdx % 2 == 0);
}
