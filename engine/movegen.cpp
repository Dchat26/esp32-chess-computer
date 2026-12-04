#include "movegen.h"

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

static void addPawnMoves(const Board& b, MoveList& list, int from) {
  Color us = b.side;
  int dir      = (us == WHITE) ? -1 : 1;   // 백은 위(행 감소), 흑은 아래
  int startRow = (us == WHITE) ? 6 : 1;
  int r = rowOf(from), c = colOf(from);
  int r1 = r + dir;
  if (!onBoard(r1, c)) return;             // 끝 줄 (프로모션은 04단계)

  // 앞으로 한 칸, 처음 위치면 두 칸
  int one = makeSq(r1, c);
  if (b.sq[one] == EMPTY) {
    list.add(from, one);
    if (r == startRow) {
      int two = makeSq(r + 2 * dir, c);
      if (b.sq[two] == EMPTY) list.add(from, two);
    }
  }
  // 대각선 잡기
  for (int dc = -1; dc <= 1; dc += 2) {
    if (!onBoard(r1, c + dc)) continue;
    int to = makeSq(r1, c + dc);
    Piece p = b.sq[to];
    if (p != EMPTY && colorOf(p) != us) list.add(from, to);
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
}

// 일단 두어 보고, 내 킹이 공격받으면 버린다
void generateLegalMoves(Board& b, MoveList& list) {
  MoveList pseudo;
  generatePseudoMoves(b, pseudo);
  Color us = b.side;
  list.count = 0;
  for (int i = 0; i < pseudo.count; i++) {
    Undo u;
    b.makeMove(pseudo.moves[i], u);
    if (!b.inCheck(us)) list.moves[list.count++] = pseudo.moves[i];
    b.unmakeMove(pseudo.moves[i], u);
  }
}

uint64_t perft(Board& b, int depth) {
  if (depth == 0) return 1;
  MoveList list;
  generateLegalMoves(b, list);
  //generateLegalMoves(b, list);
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

} // namespace chess
