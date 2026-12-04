#include "board.h"
#include <ctype.h>
#include <stdlib.h>
#pragma GCC optimize("O2")

namespace chess {

const int8_t KNIGHT_DIRS[8][2] = { {-2,-1},{-2,1},{-1,-2},{-1,2},{1,-2},{1,2},{2,-1},{2,1} };
const int8_t KING_DIRS[8][2]   = { {-1,-1},{-1,0},{-1,1},{0,-1},{0,1},{1,-1},{1,0},{1,1} };
const int8_t DIAG_DIRS[4][2]   = { {-1,-1},{-1,1},{1,-1},{1,1} };
const int8_t ORTH_DIRS[4][2]   = { {-1,0},{1,0},{0,-1},{0,1} };

// 이 칸에서 말이 출발하거나 도착하면 남는 캐슬링 권리
// (킹이 움직이면 양쪽 다, 룩이 움직이거나 잡히면 그쪽만 사라짐)
static uint8_t castleMask(int s) {
  switch (s) {
    case SQ_E1: return (uint8_t)~(CASTLE_WK | CASTLE_WQ);
    case SQ_H1: return (uint8_t)~CASTLE_WK;
    case SQ_A1: return (uint8_t)~CASTLE_WQ;
    case SQ_E8: return (uint8_t)~(CASTLE_BK | CASTLE_BQ);
    case SQ_H8: return (uint8_t)~CASTLE_BK;
    case SQ_A8: return (uint8_t)~CASTLE_BQ;
    default:    return 0xFF;
  }
}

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

void moveToStr(const Move& m, char out[6]) {
  static const char PROMO[] = "  nbrq ";
  out[0] = 'a' + colOf(m.from);
  out[1] = '8' - rowOf(m.from);
  out[2] = 'a' + colOf(m.to);
  out[3] = '8' - rowOf(m.to);
  if (m.promo != NONE) { out[4] = PROMO[m.promo]; out[5] = '\0'; }
  else                 { out[4] = '\0'; }
}

// FEN: 말 배치 / 차례 / 캐슬링 / 앙파상 칸 / 50수 카운터 / 수 번호
bool Board::loadFen(const char* fen) {
  for (int i = 0; i < 64; i++) sq[i] = EMPTY;
  kingSq[WHITE] = kingSq[BLACK] = SQ_NONE;
  side = WHITE; castling = 0; epSq = SQ_NONE; halfmove = 0; fullmove = 1;

  // 1. 말 배치
  int row = 0, col = 0;
  const char* p = fen;
  for (; *p && *p != ' '; p++) {
    if (*p == '/')                       { row++; col = 0; }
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
  if (kingSq[WHITE] < 0 || kingSq[BLACK] < 0) return false;

  // 2. 차례
  while (*p == ' ') p++;
  if (*p == 'b') side = BLACK;
  if (*p) p++;

  // 3. 캐슬링
  while (*p == ' ') p++;
  for (; *p && *p != ' '; p++) {
    if (*p == 'K') castling |= CASTLE_WK;
    if (*p == 'Q') castling |= CASTLE_WQ;
    if (*p == 'k') castling |= CASTLE_BK;
    if (*p == 'q') castling |= CASTLE_BQ;
  }

  // 4. 앙파상 칸 ("e3" 또는 "-")
  while (*p == ' ') p++;
  if (*p >= 'a' && *p <= 'h' && p[1] >= '1' && p[1] <= '8') {
    epSq = (int8_t)makeSq('8' - p[1], *p - 'a');
    p += 2;
  } else if (*p) {
    p++;
  }

  // 5~6. 카운터 (없어도 됨)
  while (*p == ' ') p++;
  if (isdigit((unsigned char)*p)) halfmove = (uint8_t)strtol(p, (char**)&p, 10);
  while (*p == ' ') p++;
  if (isdigit((unsigned char)*p)) fullmove = (uint16_t)strtol(p, (char**)&p, 10);
  return true;
}

// 캐슬링할 때 룩이 움직이는 칸 (킹 도착 칸 기준)
static void castleRookSquares(int kingTo, int& rookFrom, int& rookTo) {
  switch (kingTo) {
    case SQ_G1: rookFrom = SQ_H1; rookTo = SQ_F1; break;
    case SQ_C1: rookFrom = SQ_A1; rookTo = SQ_D1; break;
    case SQ_G8: rookFrom = SQ_H8; rookTo = SQ_F8; break;
    default:    rookFrom = SQ_A8; rookTo = SQ_D8; break;   // SQ_C8
  }
}

void Board::makeMove(const Move& m, Undo& u) {
  u.castling = castling;
  u.epSq     = epSq;
  u.halfmove = halfmove;

  Piece moving = sq[m.from];

  // 잡히는 말 (앙파상은 도착 칸이 아니라 옆 칸의 폰)
  if (m.flag == MF_EN_PASSANT) {
    int capSq = makeSq(rowOf(m.from), colOf(m.to));
    u.captured = sq[capSq];
    sq[capSq]  = EMPTY;
  } else {
    u.captured = sq[m.to];
  }

  sq[m.to]   = (m.promo != NONE) ? makePiece(side, (PieceType)m.promo) : moving;
  sq[m.from] = EMPTY;

  if (m.flag == MF_CASTLE) {
    int rf, rt;
    castleRookSquares(m.to, rf, rt);
    sq[rt] = sq[rf];
    sq[rf] = EMPTY;
  }
  if (typeOf(moving) == KING) kingSq[side] = m.to;

  castling &= castleMask(m.from) & castleMask(m.to);
  epSq      = (m.flag == MF_DOUBLE_PUSH) ? (int8_t)((m.from + m.to) / 2) : (int8_t)SQ_NONE;
  halfmove  = (typeOf(moving) == PAWN || u.captured != EMPTY) ? 0 : (uint8_t)(halfmove + 1);
  if (side == BLACK) fullmove++;
  side = other(side);
}

void Board::unmakeMove(const Move& m, const Undo& u) {
  side = other(side);
  if (side == BLACK) fullmove--;

  Piece moving = (m.promo != NONE) ? makePiece(side, PAWN) : sq[m.to];
  sq[m.from] = moving;

  if (m.flag == MF_EN_PASSANT) {
    sq[m.to] = EMPTY;
    sq[makeSq(rowOf(m.from), colOf(m.to))] = u.captured;
  } else {
    sq[m.to] = u.captured;
  }

  if (m.flag == MF_CASTLE) {
    int rf, rt;
    castleRookSquares(m.to, rf, rt);
    sq[rf] = sq[rt];
    sq[rt] = EMPTY;
  }
  if (typeOf(moving) == KING) kingSq[side] = m.from;

  castling = u.castling;
  epSq     = u.epSq;
  halfmove = u.halfmove;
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
