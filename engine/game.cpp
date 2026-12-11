#pragma GCC optimize("O2")   // ESP32 기본(-Os) 대신 속도 우선 (06단계 실험 B)
#include "game.h"
#include <stdio.h>
#include <string.h>

namespace chess {

// ── SAN ──
void moveToSan(Board& b, const Move& m, char out[8]) {
  int n = 0;
  Piece     moving = b.sq[m.from];
  PieceType type   = typeOf(moving);
  bool capture = (b.sq[m.to] != EMPTY) || (m.flag == MF_EN_PASSANT);

  if (m.flag == MF_CASTLE) {
    const char* c = (colOf(m.to) == 6) ? "O-O" : "O-O-O";
    while (*c) out[n++] = *c++;
  } else if (type == PAWN) {
    if (capture) { out[n++] = 'a' + colOf(m.from); out[n++] = 'x'; }   // exd5
    out[n++] = 'a' + colOf(m.to);
    out[n++] = '8' - rowOf(m.to);
    if (m.promo != NONE) { out[n++] = '='; out[n++] = " PNBRQK"[m.promo]; }
  } else {
    out[n++] = " PNBRQK"[type];

    // 같은 종류의 다른 말도 같은 칸에 갈 수 있으면 구분 표시 (Nbd2, R1a3, Qh4e1)
    MoveList list;
    generateLegalMoves(b, list);
    bool ambiguous = false, sameFile = false, sameRank = false;
    for (int i = 0; i < list.count; i++) {
      const Move& o = list.moves[i];
      if (o.to != m.to || o.from == m.from || b.sq[o.from] != moving) continue;
      ambiguous = true;
      if (colOf(o.from) == colOf(m.from)) sameFile = true;
      if (rowOf(o.from) == rowOf(m.from)) sameRank = true;
    }
    if (ambiguous) {
      if (!sameFile)      out[n++] = 'a' + colOf(m.from);   // 파일로 구분
      else if (!sameRank) out[n++] = '8' - rowOf(m.from);   // 랭크로 구분
      else { out[n++] = 'a' + colOf(m.from); out[n++] = '8' - rowOf(m.from); }
    }
    if (capture) out[n++] = 'x';
    out[n++] = 'a' + colOf(m.to);
    out[n++] = '8' - rowOf(m.to);
  }

  // 체크(+)·체크메이트(#): 두어 보고 상대 킹을 확인
  Undo u;
  b.makeMove(m, u);
  if (b.inCheck(b.side)) {
    MoveList replies;
    generateLegalMoves(b, replies);
    if (n < 7) out[n++] = (replies.count == 0) ? '#' : '+';
  }
  b.unmakeMove(m, u);
  out[n] = '\0';
}

// 앙파상 칸이 "실제로" 의미가 있는가: 둘 차례인 쪽의 폰이 그 칸 옆에서 잡을 수 있어야 한다.
// 체스 규칙에서 반복 국면은 앙파상 가능성까지 같아야 하는데, 두 칸 전진만으로 생긴
// 앙파상 칸은 잡을 폰이 없으면 국면을 구분하지 않는다.
static bool epMatters(const Board& b) {
  if (b.epSq == SQ_NONE) return false;
  int r = rowOf(b.epSq), c = colOf(b.epSq);
  int pr = (b.side == WHITE) ? r + 1 : r - 1;          // 잡는 폰이 서 있는 줄
  Piece pawn = makePiece(b.side, PAWN);
  return (onBoard(pr, c - 1) && b.sq[makeSq(pr, c - 1)] == pawn) ||
         (onBoard(pr, c + 1) && b.sq[makeSq(pr, c + 1)] == pawn);
}

// ── 국면 요약 (FNV-1a 해시) ──
uint32_t positionKey(const Board& b) {
  uint32_t h = 2166136261u;
  for (int i = 0; i < 64; i++) { h ^= (uint8_t)b.sq[i]; h *= 16777619u; }
  h ^= (uint8_t)b.side;     h *= 16777619u;
  h ^= b.castling;          h *= 16777619u;
  h ^= epMatters(b) ? (uint8_t)b.epSq : 0xFFu;
  h *= 16777619u;
  return h;
}

const char* resultString(GameStatus s, Color sideToMove) {
  switch (s) {
    case ONGOING:   return "*";
    case CHECKMATE: return (sideToMove == WHITE) ? "0-1" : "1-0";   // 둘 차례인 쪽이 짐
    default:        return "1/2-1/2";
  }
}

// ── Game ──
bool Game::reset(const char* fen) {
  ply = 0;
  strncpy(startFen, fen, sizeof(startFen) - 1);
  startFen[sizeof(startFen) - 1] = '\0';
  if (!board.loadFen(fen)) return false;
  startSide     = board.side;
  startFullmove = board.fullmove;
  keys[0] = positionKey(board);
  return true;
}

bool Game::make(const Move& m) {
  if (ply >= MAX_GAME_PLY) return false;
  moveToSan(board, m, san[ply]);        // 두기 전 국면 기준으로 기보 작성
  moves[ply] = m;
  board.makeMove(m, undos[ply]);
  ply++;
  keys[ply] = positionKey(board);
  return true;
}

bool Game::undo() {
  if (ply == 0) return false;
  ply--;
  board.unmakeMove(moves[ply], undos[ply]);
  return true;
}

// 같은 쪽이 둘 차례인 국면만(2반수 간격) 비교한다.
// 폰 이동·잡기 이후로는 같은 국면이 다시 나올 수 없으므로 halfmove만큼만 거슬러 본다.
int Game::repetitions() const {
  int count = 1;
  int limit = ply - board.halfmove;
  if (limit < 0) limit = 0;
  for (int i = ply - 2; i >= limit; i -= 2)
    if (keys[i] == keys[ply]) count++;
  return count;
}

GameStatus Game::status() {
  GameStatus s = gameStatus(board);
  if (s == ONGOING && repetitions() >= 3) return DRAW_REPETITION;
  return s;
}

int Game::toPgn(char* out, int size, const char* white, const char* black) {
  if (size <= 0) return 0;
  const char* result = resultString(status(), board.side);
  int n = snprintf(out, size,
                   "[Event \"ESP32 Chess Computer\"]\n"
                   "[White \"%s\"]\n[Black \"%s\"]\n[Result \"%s\"]\n",
                   white, black, result);
  bool standard = strncmp(startFen, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq", 51) == 0;
  if (!standard && n < size)
    n += snprintf(out + n, size - n, "[SetUp \"1\"]\n[FEN \"%s\"]\n", startFen);
  if (n < size) n += snprintf(out + n, size - n, "\n");

  int lineLen = 0;
  for (int i = 0; i < ply && n < size; i++) {
    bool whiteMove = ((startSide + i) % 2) == WHITE;
    int  number    = startFullmove + (i + (startSide == BLACK ? 1 : 0)) / 2;
    char token[24];
    if (whiteMove)   snprintf(token, sizeof(token), "%d. %s ", number, san[i]);
    else if (i == 0) snprintf(token, sizeof(token), "%d... %s ", number, san[i]);
    else             snprintf(token, sizeof(token), "%s ", san[i]);

    int len = (int)strlen(token);
    if (lineLen + len > 80) { n += snprintf(out + n, size - n, "\n"); lineLen = 0; }
    if (n < size) n += snprintf(out + n, size - n, "%s", token);
    lineLen += len;
  }
  if (n < size) n += snprintf(out + n, size - n, "%s\n", result);
  return n < size ? n : size - 1;
}

} // namespace chess
