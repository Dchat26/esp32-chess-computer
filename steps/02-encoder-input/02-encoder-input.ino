// 02-encoder-input
// 로터리 인코더로 커서를 움직이고, 인코더 버튼으로 출발/도착 칸을 선택해 말을 옮긴다.
// 인코더는 인터럽트로 읽어서 loop가 바빠도(엔진이 생각하는 중이어도) 입력을 놓치지 않는다.

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

// ── 핀 ──
constexpr int TFT_CS     = 15;
constexpr int TFT_DC     = 16;   // RX2 (GPIO 2는 스트래핑 핀이라 피함)
constexpr int TFT_RST    = 4;
constexpr int ENC_CLK    = 32;
constexpr int ENC_DT     = 33;
constexpr int ENC_SW     = 25;   // 인코더 누르기 = 선택
constexpr int BTN_CANCEL = 26;   // 취소

// ── 입력 설정 ──
constexpr int  STEPS_PER_DETENT = 2;     // 이 인코더는 딸깍 한 번에 상태 2번 변화 (실험 A)
constexpr int  ENC_DIR          = 1;     // 방향이 반대면 -1
constexpr bool USE_INTERRUPT    = true;  // false = 폴링 (실험 B)
constexpr unsigned long DEBOUNCE_MS  = 30;
constexpr unsigned long FAKE_WORK_MS = 0; // 실험 B: 엔진이 생각하는 시간 흉내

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
uint16_t COL_LIGHT, COL_DARK, COL_HL_LIGHT, COL_HL_DARK, COL_LABEL, COL_CURSOR, COL_SELECT;

// ── 판 상태 ──
// 칸 번호 sq = row*8 + col  (0 = a8, 7 = h8, 56 = a1, 63 = h1)
char board[8][8];
int  hlFrom = -1, hlTo = -1;     // 마지막 수 강조
int  cursorSq   = 52;            // 커서 위치 (e2)
int  selectedSq = -1;            // 선택한 출발 칸, -1 = 없음
bool whiteToMove = true;
char lastMove[6] = "-";

const char* START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR";

void loadFen(const char* fen) {
  for (int r = 0; r < 8; r++)
    for (int c = 0; c < 8; c++) board[r][c] = '.';
  int r = 0, c = 0;
  for (const char* p = fen; *p && *p != ' '; p++) {
    if (*p == '/')        { r++; c = 0; }
    else if (isdigit(*p)) { c += *p - '0'; }
    else { if (r < 8 && c < 8) board[r][c] = *p; c++; }
  }
}

void sqName(int sq, char* out) {        // 52 → "e2"
  out[0] = 'a' + sq % 8;
  out[1] = '8' - sq / 8;
  out[2] = '\0';
}

// ════════════ 화면 ════════════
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

void drawSquare(int sq) {
  int  r = sq / 8, c = sq % 8;
  bool light = (r + c) % 2 == 0;
  bool hl    = (sq == hlFrom || sq == hlTo);
  uint16_t col = hl ? (light ? COL_HL_LIGHT : COL_HL_DARK)
                    : (light ? COL_LIGHT    : COL_DARK);
  if (sq == selectedSq) col = COL_SELECT;

  sqCanvas.fillScreen(col);
  drawPiece(sqCanvas, SQ / 2, SQ / 2, board[r][c]);
  if (sq == cursorSq) {                                  // 2px 테두리
    sqCanvas.drawRect(0, 0, SQ, SQ, COL_CURSOR);
    sqCanvas.drawRect(1, 1, SQ - 2, SQ - 2, COL_CURSOR);
  }
  tft.drawRGBBitmap(BOARD_X + c * SQ, BOARD_Y + r * SQ,
                    sqCanvas.getBuffer(), SQ, SQ);
}

void drawBoard() {
  for (int sq = 0; sq < 64; sq++) drawSquare(sq);
}

void drawLabels() {
  tft.setTextSize(1);
  tft.setTextColor(COL_LABEL);
  for (int i = 0; i < 8; i++) {
    tft.setCursor(1, BOARD_Y + i * SQ + SQ / 2 - 3);
    tft.print(8 - i);
    tft.setCursor(BOARD_X + i * SQ + SQ / 2 - 2, LABEL_Y);
    tft.print((char)('a' + i));
  }
}

void drawStatus() {
  statusCanvas.fillScreen(ST77XX_BLACK);
  statusCanvas.setTextSize(1);
  statusCanvas.setTextColor(ST77XX_WHITE);
  statusCanvas.setCursor(2, 0);
  statusCanvas.print(whiteToMove ? "White to move" : "Black to move");

  statusCanvas.setTextColor(ST77XX_YELLOW);
  statusCanvas.setCursor(2, 12);
  if (selectedSq >= 0) {
    char n[3]; sqName(selectedSq, n);
    statusCanvas.printf("%s -> ?", n);
  } else {
    statusCanvas.printf("Last: %s", lastMove);
  }
  tft.drawRGBBitmap(0, STATUS_Y, statusCanvas.getBuffer(), 128, STATUS_H);
}

// ════════════ 인코더 ════════════
// 인덱스 = (이전 상태 << 2) | 현재 상태,  값 = +1 / -1 / 0(무효 = 떨림 또는 건너뜀)
static const int8_t ENC_TABLE[16] = { 0,-1, 1, 0,  1, 0, 0,-1, -1, 0, 0, 1,  0, 1,-1, 0 };
volatile int32_t encCount = 0;
volatile uint8_t encState = 0;
portMUX_TYPE encMux = portMUX_INITIALIZER_UNLOCKED;

void IRAM_ATTR encUpdate() {
  uint8_t cur = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  encState = ((encState << 2) | cur) & 0x0F;
  encCount += ENC_TABLE[encState];
}

void IRAM_ATTR encISR() {
  portENTER_CRITICAL_ISR(&encMux);
  encUpdate();
  portEXIT_CRITICAL_ISR(&encMux);
}

// 마지막 호출 이후 몇 칸(딸깍) 움직였는지
int readDetents() {
  static int32_t consumed = 0;
  if (!USE_INTERRUPT) {                    // 폴링: loop가 돌 때만 확인
    portENTER_CRITICAL(&encMux);
    encUpdate();
    portEXIT_CRITICAL(&encMux);
  }
  portENTER_CRITICAL(&encMux);
  int32_t c = encCount;
  portEXIT_CRITICAL(&encMux);

  int32_t steps = (c - consumed) / STEPS_PER_DETENT;
  consumed += steps * STEPS_PER_DETENT;
  return steps * ENC_DIR;
}

// ════════════ 버튼 (디바운스) ════════════
struct Button {
  int  pin;
  bool stable = HIGH, lastRaw = HIGH;
  unsigned long changedAt = 0;

  bool pressed() {                          // 눌린 순간 한 번만 true
    bool raw = digitalRead(pin);
    if (raw != lastRaw) { lastRaw = raw; changedAt = millis(); }
    if (millis() - changedAt >= DEBOUNCE_MS && raw != stable) {
      stable = raw;
      return stable == LOW;
    }
    return false;
  }
};
Button btnSelect{ENC_SW};
Button btnCancel{BTN_CANCEL};

// ════════════ 입력 처리 ════════════
void moveCursor(int delta) {
  int old = cursorSq;
  cursorSq = ((cursorSq + delta) % 64 + 64) % 64;   // 음수도 0~63으로
  drawSquare(old);
  drawSquare(cursorSq);
}

void cancelSelect() {
  int old = selectedSq;
  selectedSq = -1;
  drawSquare(old);
  drawStatus();
}

void makeMove(int from, int to) {
  int oldFrom = hlFrom, oldTo = hlTo;
  board[to / 8][to % 8]     = board[from / 8][from % 8];
  board[from / 8][from % 8] = '.';
  hlFrom = from; hlTo = to;
  selectedSq = -1;
  sqName(from, lastMove);
  sqName(to, lastMove + 2);
  whiteToMove = !whiteToMove;

  if (oldFrom >= 0) { drawSquare(oldFrom); drawSquare(oldTo); }
  drawSquare(from);
  drawSquare(to);
  drawStatus();
  Serial.printf("move %s\n", lastMove);
}

bool isMine(char p) {
  return p != '.' && (bool)isupper(p) == whiteToMove;
}

void onSelect() {
  char p = board[cursorSq / 8][cursorSq % 8];

  if (selectedSq < 0) {                     // 출발 칸 고르는 중
    if (!isMine(p)) return;                 // 빈칸이나 상대 말은 무시
    selectedSq = cursorSq;
    drawSquare(selectedSq);
    drawStatus();
    return;
  }
  if (cursorSq == selectedSq) { cancelSelect(); return; }   // 같은 칸 = 취소
  if (isMine(p)) {                                           // 내 다른 말 = 선택 변경
    int old = selectedSq;
    selectedSq = cursorSq;
    drawSquare(old);
    drawSquare(selectedSq);
    drawStatus();
    return;
  }
  makeMove(selectedSq, cursorSq);            // 아직 규칙 검사 없음 (03단계부터)
}

// ════════════ setup / loop ════════════
void setup() {
  Serial.begin(115200);

  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT,  INPUT_PULLUP);
  pinMode(ENC_SW,  INPUT_PULLUP);
  pinMode(BTN_CANCEL, INPUT_PULLUP);
  encState = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  if (USE_INTERRUPT) {
    attachInterrupt(digitalPinToInterrupt(ENC_CLK), encISR, CHANGE);
    attachInterrupt(digitalPinToInterrupt(ENC_DT),  encISR, CHANGE);
  }

  tft.initR(INITR_BLACKTAB);
  tft.setRotation(2);
  COL_LIGHT    = tft.color565(240, 217, 181);
  COL_DARK     = tft.color565(181, 136,  99);
  COL_HL_LIGHT = tft.color565(205, 210, 106);
  COL_HL_DARK  = tft.color565(170, 162,  58);
  COL_LABEL    = tft.color565(160, 160, 160);
  COL_CURSOR   = tft.color565(  0, 200, 255);   // 하늘색
  COL_SELECT   = tft.color565( 80, 120, 230);   // 파란색

  tft.fillScreen(ST77XX_BLACK);
  drawLabels();
  loadFen(START_FEN);
  drawBoard();
  drawStatus();
  Serial.println(USE_INTERRUPT ? "mode: interrupt" : "mode: polling");
}

void loop() {
  int d = readDetents();
  if (d) moveCursor(d);

  if (btnSelect.pressed()) onSelect();
  if (btnCancel.pressed() && selectedSq >= 0) cancelSelect();

  if (FAKE_WORK_MS) delay(FAKE_WORK_MS);   // 실험 B
}
