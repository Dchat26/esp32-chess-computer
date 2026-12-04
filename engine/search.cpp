#include "search.h"
#include "eval.h"
#include <string.h>

namespace chess {

struct Context {
  SearchLimits lim;
  uint64_t     nodes;
  Move         rootBest;
};

static bool isCapture(const Board& b, const Move& m) {
  return b.sq[m.to] != EMPTY || m.flag == MF_EN_PASSANT;
}

// 수 정렬: 잡기는 "싼 말로 비싼 말을 잡는 수"(MVV-LVA)부터, 프로모션도 앞쪽으로
// 좋은 수를 먼저 보면 알파-베타가 더 많은 가지를 잘라낸다.
static void orderMoves(const Board& b, MoveList& list) {
  int key[256];
  for (int i = 0; i < list.count; i++) {
    const Move& m = list.moves[i];
    int k = 0;
    if (isCapture(b, m)) {
      PieceType victim   = (m.flag == MF_EN_PASSANT) ? PAWN : typeOf(b.sq[m.to]);
      PieceType attacker = typeOf(b.sq[m.from]);
      k = 10000 + PIECE_VALUE[victim] * 10 - PIECE_VALUE[attacker];
    }
    if (m.promo != NONE) k += 9000 + PIECE_VALUE[m.promo];
    key[i] = k;
  }
  // 삽입 정렬 (목록이 짧아서 충분히 빠름)
  for (int i = 1; i < list.count; i++) {
    Move m = list.moves[i];
    int  k = key[i];
    int  j = i - 1;
    while (j >= 0 && key[j] < k) {
      list.moves[j + 1] = list.moves[j];
      key[j + 1] = key[j];
      j--;
    }
    list.moves[j + 1] = m;
    key[j + 1] = k;
  }
}

// 정지 탐색: 깊이가 끝나도 잡기가 이어지면 끝까지 본다.
// 안 그러면 "퀸으로 폰을 잡았는데 다음 수에 퀸이 잡히는" 상황을 이득으로 착각한다(수평선 효과).
static int quiesce(Board& b, int alpha, int beta, Context& ctx) {
  ctx.nodes++;
  int standPat = evaluate(b);            // 아무것도 안 잡고 멈췄을 때의 점수
  if (standPat >= beta) return standPat;
  if (standPat > alpha) alpha = standPat;

  MoveList list;
  generateLegalMoves(b, list);
  if (ctx.lim.ordering) orderMoves(b, list);

  for (int i = 0; i < list.count; i++) {
    const Move& m = list.moves[i];
    if (!isCapture(b, m) && m.promo == NONE) continue;   // 잡기·프로모션만
    Undo u;
    b.makeMove(m, u);
    int score = -quiesce(b, -beta, -alpha, ctx);
    b.unmakeMove(m, u);
    if (score >= beta) return score;
    if (score > alpha) alpha = score;
  }
  return alpha;
}

// 네가맥스: "상대에게 최선 = 나에게 최악"이라 점수 부호만 뒤집으면
// 백·흑을 따로 처리하지 않고 함수 하나로 미니맥스를 구현할 수 있다.
static int negamax(Board& b, int depth, int alpha, int beta, int ply, Context& ctx) {
  if (depth == 0) {
    if (ctx.lim.quiescence) return quiesce(b, alpha, beta, ctx);
    ctx.nodes++;
    return evaluate(b);
  }
  ctx.nodes++;

  MoveList list;
  generateLegalMoves(b, list);
  if (list.count == 0)                         // 메이트면 빨리 당할수록 나쁨
    return b.inCheck(b.side) ? -MATE_SCORE + ply : 0;
  if (ply > 0 && b.halfmove >= 100) return 0;  // 50수 무승부

  if (ctx.lim.ordering) orderMoves(b, list);

  int best = -INF_SCORE;
  for (int i = 0; i < list.count; i++) {
    Undo u;
    b.makeMove(list.moves[i], u);
    int score = -negamax(b, depth - 1, -beta, -alpha, ply + 1, ctx);
    b.unmakeMove(list.moves[i], u);

    if (score > best) {
      best = score;
      if (ply == 0) ctx.rootBest = list.moves[i];
    }
    if (ctx.lim.alphaBeta) {
      if (best > alpha) alpha = best;
      if (alpha >= beta) break;   // 상대가 이 가지를 고르지 않을 것이 확실 → 나머지 생략
    }
  }
  return best;
}

SearchResult search(Board& b, const SearchLimits& limits) {
  Context ctx;
  ctx.lim   = limits;
  ctx.nodes = 0;
  memset(&ctx.rootBest, 0, sizeof(Move));

  SearchResult r;
  MoveList list;
  generateLegalMoves(b, list);
  r.hasMove = list.count > 0;

  int depth = limits.depth < 1 ? 1 : limits.depth;
  r.score = negamax(b, depth, -INF_SCORE, INF_SCORE, 0, ctx);
  r.best  = ctx.rootBest;
  r.nodes = ctx.nodes;
  return r;
}

SearchLimits levelToLimits(int level) {
  SearchLimits l;
  if (level < 1) level = 1;
  if (level > 5) level = 5;
  l.depth      = level;
  l.quiescence = (level >= 2);   // 레벨 1은 눈앞의 이득만 보는 초보
  return l;
}

int mateIn(int score) {
  if (score >  MATE_SCORE - 1000) return  (MATE_SCORE - score + 1) / 2;
  if (score < -MATE_SCORE + 1000) return -(MATE_SCORE + score + 1) / 2;
  return 0;
}

bool parseMove(Board& b, const char* str, Move& out) {
  MoveList list;
  generateLegalMoves(b, list);
  for (int i = 0; i < list.count; i++) {
    char s[6];
    moveToStr(list.moves[i], s);
    // 프로모션 글자를 생략하면 퀸으로 간주 ("e7e8" = "e7e8q")
    if (strcmp(s, str) == 0 ||
        (strlen(str) == 4 && list.moves[i].promo == QUEEN && strncmp(s, str, 4) == 0)) {
      out = list.moves[i];
      return true;
    }
  }
  return false;
}

} // namespace chess
