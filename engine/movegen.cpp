#include "movegen.h"
#pragma GCC optimize("O2")

namespace chess {

// 나이트·킹(한 칸) 또는 비숍·룩·퀸(미끄러짐)의 수
static void addPieceMoves(const Board& b, MoveList& list, int from,
                          const int8_t (*dirs)[2], int dirCount, bool slide) {
  Color us = b.side;
  int r = rowOf(from), c = colOf(from);
  for (int i = 0; i < dirCount; i++) {
    int rr = r + dirs[i][0], cc = c + dirs[i][1];
    while (onBoard(rr, cc)) {
      int to = makeSq(rr, cc);
      Piece p = b.sq[to];
      if (p == EMPTY) {
        list.add(from, to);
      } else {
        if (colorOf(p) != us) list.add(from, to);   // 상대 말 잡기
        break;                                       // 막혀서 더 못 감
      }
      if (!slide) break;
      rr += dirs[i][0];
      cc += dirs[i][1];
    }
  }
}

// 끝 줄 도착이면 4가지 프로모션으로 나눠서 추가
static void addPawnMove(MoveList& list, int from, int to, bool promotion, uint8_t flag = MF_NONE) {
  if (promotion) {
    list.add(from, to, MF_NONE, QUEEN);
    list.add(from, to, MF_NONE, ROOK);
    list.add(from, to, MF_NONE, BISHOP);
    list.add(from, to, MF_NONE, KNIGHT);
  } else {
    list.add(from, to, flag);
  }
}

static void addPawnMoves(const Board& b, MoveList& list, int from) {
  Color us = b.side;
  int dir      = (us == WHITE) ? -1 : 1;   // 백은 위(행 감소), 흑은 아래
  int startRow = (us == WHITE) ? 6 : 1;
  int lastRow  = (us == WHITE) ? 0 : 7;
  int r = rowOf(from), c = colOf(from);
  int r1 = r + dir;
  bool promo = (r1 == lastRow);

  // 앞으로 한 칸, 처음 위치면 두 칸
  int one = makeSq(r1, c);
  if (b.sq[one] == EMPTY) {
    addPawnMove(list, from, one, promo);
    if (r == startRow) {
      int two = makeSq(r + 2 * dir, c);
      if (b.sq[two] == EMPTY) list.add(from, two, MF_DOUBLE_PUSH);
    }
  }
  // 대각선 잡기, 앙파상
  for (int dc = -1; dc <= 1; dc += 2) {
    if (!onBoard(r1, c + dc)) continue;
    int to = makeSq(r1, c + dc);
    Piece p = b.sq[to];
    if (p != EMPTY && colorOf(p) != us) addPawnMove(list, from, to, promo);
    else if (to == b.epSq)              list.add(from, to, MF_EN_PASSANT);
  }
}

// 캐슬링 조건: 권리가 남아 있고, 사이가 비었고, 킹이 출발·통과·도착하는 칸이 공격받지 않음
// (도착 칸 검사는 합법 수 필터가 다시 하지만, 여기서 같이 보는 편이 명확하다)
static void addCastling(const Board& b, MoveList& list) {
  Color us = b.side, them = other(us);
  if (us == WHITE) {
    if ((b.castling & CASTLE_WK) && b.sq[SQ_F1] == EMPTY && b.sq[SQ_G1] == EMPTY &&
        !b.isAttacked(SQ_E1, them) && !b.isAttacked(SQ_F1, them) && !b.isAttacked(SQ_G1, them))
      list.add(SQ_E1, SQ_G1, MF_CASTLE);
    if ((b.castling & CASTLE_WQ) && b.sq[SQ_D1] == EMPTY && b.sq[SQ_C1] == EMPTY && b.sq[SQ_B1] == EMPTY &&
        !b.isAttacked(SQ_E1, them) && !b.isAttacked(SQ_D1, them) && !b.isAttacked(SQ_C1, them))
      list.add(SQ_E1, SQ_C1, MF_CASTLE);
  } else {
    if ((b.castling & CASTLE_BK) && b.sq[SQ_F8] == EMPTY && b.sq[SQ_G8] == EMPTY &&
        !b.isAttacked(SQ_E8, them) && !b.isAttacked(SQ_F8, them) && !b.isAttacked(SQ_G8, them))
      list.add(SQ_E8, SQ_G8, MF_CASTLE);
    if ((b.castling & CASTLE_BQ) && b.sq[SQ_D8] == EMPTY && b.sq[SQ_C8] == EMPTY && b.sq[SQ_B8] == EMPTY &&
        !b.isAttacked(SQ_E8, them) && !b.isAttacked(SQ_D8, them) && !b.isAttacked(SQ_C8, them))
      list.add(SQ_E8, SQ_C8, MF_CASTLE);
  }
}

void generatePseudoMoves(const Board& b, MoveList& list) {
  list.count = 0;
  for (int from = 0; from < 64; from++) {
    Piece p = b.sq[from];
    if (p == EMPTY || colorOf(p) != b.side) continue;
    switch (typeOf(p)) {
      case PAWN:   addPawnMoves(b, list, from); break;
      case KNIGHT: addPieceMoves(b, list, from, KNIGHT_DIRS, 8, false); break;
      case BISHOP: addPieceMoves(b, list, from, DIAG_DIRS,   4, true);  break;
      case ROOK:   addPieceMoves(b, list, from, ORTH_DIRS,   4, true);  break;
      case QUEEN:  addPieceMoves(b, list, from, DIAG_DIRS,   4, true);
                   addPieceMoves(b, list, from, ORTH_DIRS,   4, true);  break;
      case KING:   addPieceMoves(b, list, from, KING_DIRS,   8, false); break;
      default: break;
    }
  }
  addCastling(b, list);
}

// 일단 두어 보고, 내 킹이 공격받으면 버린다.
// 같은 배열 안에서 앞으로 당겨 담아서 목록을 두 개 쓰지 않는다 (ESP32 스택 절약)
void generateLegalMoves(Board& b, MoveList& list) {
  generatePseudoMoves(b, list);
  Color us = b.side;
  int kept = 0;
  for (int i = 0; i < list.count; i++) {
    Undo u;
    b.makeMove(list.moves[i], u);
    if (!b.inCheck(us)) list.moves[kept++] = list.moves[i];
    b.unmakeMove(list.moves[i], u);
  }
  list.count = kept;
}

uint64_t perft(Board& b, int depth) {
  if (depth == 0) return 1;
  MoveList list;
  generateLegalMoves(b, list);
  if (depth == 1) return (uint64_t)list.count;   // 마지막 단계는 개수만 세면 됨

  uint64_t nodes = 0;
  for (int i = 0; i < list.count; i++) {
    Undo u;
    b.makeMove(list.moves[i], u);
    nodes += perft(b, depth - 1);
    b.unmakeMove(list.moves[i], u);
  }
  return nodes;
}

// 킹 외에 남은 말로 체크메이트가 불가능한가 (K vs K, K+B vs K, K+N vs K)
static bool insufficientMaterial(const Board& b) {
  int minors = 0;
  for (int s = 0; s < 64; s++) {
    PieceType t = typeOf(b.sq[s]);
    if (t == NONE || t == KING) continue;
    if (t == BISHOP || t == KNIGHT) { if (++minors > 1) return false; }
    else return false;                    // 폰·룩·퀸이 있으면 가능
  }
  return true;
}

GameStatus gameStatus(Board& b) {
  MoveList list;
  generateLegalMoves(b, list);
  if (list.count == 0) return b.inCheck(b.side) ? CHECKMATE : STALEMATE;
  if (b.halfmove >= 100)   return DRAW_FIFTY_MOVE;      // 양쪽 50수 = 100 반수
  if (insufficientMaterial(b)) return DRAW_INSUFFICIENT;
  return ONGOING;
}

const char* statusToStr(GameStatus s) {
  switch (s) {
    case ONGOING:           return "ongoing";
    case CHECKMATE:         return "checkmate";
    case STALEMATE:         return "stalemate";
    case DRAW_FIFTY_MOVE:   return "draw (50-move)";
    case DRAW_INSUFFICIENT: return "draw (material)";
    case DRAW_REPETITION:   return "draw (repetition)";
  }
  return "?";
}

} // namespace chess
