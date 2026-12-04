#include "board.h"
#include <ctype.h>

namespace chess {

const int8_t KNIGHT_DIRS[8][2] = { {-2,-1},{-2,1},{-1,-2},{-1,2},{1,-2},{1,2},{2,-1},{2,1} };
const int8_t KING_DIRS[8][2]   = { {-1,-1},{-1,0},{-1,1},{0,-1},{0,1},{1,-1},{1,0},{1,1} };
const int8_t DIAG_DIRS[4][2]   = { {-1,-1},{-1,1},{1,-1},{1,1} };
const int8_t ORTH_DIRS[4][2]   = { {-1,0},{1,0},{0,-1},{0,1} };

static Piece charToPiece(char ch) {
  Color c = isupper((unsigned char)ch) ? WHITE : BLACK;
  switch (tolower((unsigned char)ch)) {
    case 'p': return makePiece(c, PAWN);
    case 'n': return makePiece(c, KNIGHT);
    case 'b': return makePiece(c, BISHOP);
    case 'r': return makePiece(c, ROOK);
    case 'q': return makePiece(c, QUEEN);
    case 'k': return makePiece(c, KING);
    default:  return EMPTY;
  }
}

char pieceToChar(Piece p) {
  static const char NAMES[] = ".pnbrqk";
  if (p == EMPTY) return '.';
  char ch = NAMES[typeOf(p)];
  return colorOf(p) == WHITE ? (char)toupper((unsigned char)ch) : ch;
}

void moveToStr(const Move& m, char out[5]) {
  out[0] = 'a' + colOf(m.from);
  out[1] = '8' - rowOf(m.from);
  out[2] = 'a' + colOf(m.to);
  out[3] = '8' - rowOf(m.to);
  out[4] = '\0';
}

// FEN의 말 배치와 차례만 읽는다 (캐슬링·앙파상은 04단계)
bool Board::loadFen(const char* fen) {
  for (int i = 0; i < 64; i++) sq[i] = EMPTY;
  kingSq[WHITE] = kingSq[BLACK] = -1;

  int row = 0, col = 0;
  const char* p = fen;
  for (; *p && *p != ' '; p++) {
    if (*p == '/')                      { row++; col = 0; }
    else if (isdigit((unsigned char)*p)) { col += *p - '0'; }
    else {
      Piece pc = charToPiece(*p);
      if (pc == EMPTY || !onBoard(row, col)) return false;
      int s = makeSq(row, col);
      sq[s] = pc;
      if (typeOf(pc) == KING) kingSq[colorOf(pc)] = s;
      col++;
    }
  }
  side = (*p == ' ' && p[1] == 'b') ? BLACK : WHITE;
  return kingSq[WHITE] >= 0 && kingSq[BLACK] >= 0;
}

void Board::makeMove(const Move& m, Undo& u) {
  Piece moving = sq[m.from];
  u.captured  = sq[m.to];
  sq[m.to]    = moving;
  sq[m.from]  = EMPTY;
  if (typeOf(moving) == KING) kingSq[side] = m.to;
  side = other(side);
}

void Board::unmakeMove(const Move& m, const Undo& u) {
  side = other(side);
  Piece moving = sq[m.to];
  sq[m.from] = moving;
  sq[m.to]   = u.captured;
  if (typeOf(moving) == KING) kingSq[side] = m.from;
}

// target 칸을 by 색이 공격하고 있는가?
// "target에서 거꾸로 각 말의 움직임으로 뻗어 봤을 때 그 말이 있는가"로 판정한다.
bool Board::isAttacked(int target, Color by) const {
  int r = rowOf(target), c = colOf(target);

  // 폰: 백 폰은 위(행 -1)로 공격하므로, 공격하는 백 폰은 target보다 한 행 아래에 있다
  int pr = (by == WHITE) ? r + 1 : r - 1;
  Piece pawn = makePiece(by, PAWN);
  if (onBoard(pr, c - 1) && sq[makeSq(pr, c - 1)] == pawn) return true;
  if (onBoard(pr, c + 1) && sq[makeSq(pr, c + 1)] == pawn) return true;

  Piece knight = makePiece(by, KNIGHT);
  for (int i = 0; i < 8; i++) {
    int rr = r + KNIGHT_DIRS[i][0], cc = c + KNIGHT_DIRS[i][1];
    if (onBoard(rr, cc) && sq[makeSq(rr, cc)] == knight) return true;
  }

  Piece king = makePiece(by, KING);
  for (int i = 0; i < 8; i++) {
    int rr = r + KING_DIRS[i][0], cc = c + KING_DIRS[i][1];
    if (onBoard(rr, cc) && sq[makeSq(rr, cc)] == king) return true;
  }

  // 미끄러지는 말: 첫 번째로 만나는 말만 확인
  Piece bishop = makePiece(by, BISHOP), rook = makePiece(by, ROOK), queen = makePiece(by, QUEEN);
  for (int i = 0; i < 4; i++) {
    int rr = r + DIAG_DIRS[i][0], cc = c + DIAG_DIRS[i][1];
    while (onBoard(rr, cc)) {
      Piece p = sq[makeSq(rr, cc)];
      if (p != EMPTY) { if (p == bishop || p == queen) return true; break; }
      rr += DIAG_DIRS[i][0]; cc += DIAG_DIRS[i][1];
    }
  }
  for (int i = 0; i < 4; i++) {
    int rr = r + ORTH_DIRS[i][0], cc = c + ORTH_DIRS[i][1];
    while (onBoard(rr, cc)) {
      Piece p = sq[makeSq(rr, cc)];
      if (p != EMPTY) { if (p == rook || p == queen) return true; break; }
      rr += ORTH_DIRS[i][0]; cc += ORTH_DIRS[i][1];
    }
  }
  return false;
}

} // namespace chess
