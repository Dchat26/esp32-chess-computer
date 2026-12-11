#pragma GCC optimize("O2")   // ESP32 기본(-Os) 대신 속도 우선: 1.65배 빠름, 크기 +0.2% (06단계 실험 B)
#include "search.h"
#include "eval.h"
#include <string.h>

namespace chess {

struct Context {
  SearchLimits lim;
  uint64_t     nodes;
};

// 가벼운 난수 생성기 (xorshift32). 엔진이 아두이노에 의존하지 않도록 직접 구현
static uint32_t nextRandom(uint32_t& state) {
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}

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

    if (score > best) best = score;
    if (ctx.lim.alphaBeta) {
      if (best > alpha) alpha = best;
      if (alpha >= beta) break;   // 상대가 이 가지를 고르지 않을 것이 확실 → 나머지 생략
    }
  }
  return best;
}

// 루트(지금 둘 수)를 한 깊이로 탐색한다. 수마다 점수를 scores[]에 기록한다
static int searchRoot(Board& b, MoveList& list, int depth, int margin,
                      int scores[], Context& ctx) {
  int best = -INF_SCORE, bestIdx = 0, alpha = -INF_SCORE;
  for (int i = 0; i < list.count; i++) {
    // 무작위를 쓸 때는 "최선 - margin"보다 나은 수의 점수를 정확히 알아야 하므로 창을 넓힌다
    int lower = -INF_SCORE;
    if (ctx.lim.alphaBeta) lower = (margin > 0 && best > -INF_SCORE) ? best - margin - 1 : alpha;

    Undo u;
    b.makeMove(list.moves[i], u);
    int score = -negamax(b, depth - 1, -INF_SCORE, -lower, 1, ctx);
    b.unmakeMove(list.moves[i], u);

    scores[i] = score;
    if (score > best) { best = score; bestIdx = i; }
    if (best > alpha) alpha = best;
  }
  return bestIdx;
}

// 이전 깊이의 최선의 수를 목록 맨 앞으로 (나머지 순서는 유지)
static void moveToFront(MoveList& list, const Move& m) {
  for (int i = 0; i < list.count; i++) {
    const Move& x = list.moves[i];
    if (x.from == m.from && x.to == m.to && x.promo == m.promo) {
      Move keep = list.moves[i];
      for (int j = i; j > 0; j--) list.moves[j] = list.moves[j - 1];
      list.moves[0] = keep;
      return;
    }
  }
}

SearchResult search(Board& b, const SearchLimits& limits) {
  Context ctx;
  ctx.lim   = limits;
  ctx.nodes = 1;   // 루트 국면

  SearchResult r;
  memset(&r.best, 0, sizeof(Move));
  r.score = 0;
  r.depth = 0;

  MoveList list;
  generateLegalMoves(b, list);
  r.hasMove = list.count > 0;
  if (!r.hasMove) {
    r.score = b.inCheck(b.side) ? -MATE_SCORE : 0;
    r.nodes = ctx.nodes;
    return r;
  }
  if (limits.ordering) orderMoves(b, list);

  int maxDepth = limits.depth < 1 ? 1 : limits.depth;
  int margin   = (limits.seed != 0) ? limits.randomMargin : 0;
  int scores[256];

  // 반복 심화가 아니면 목표 깊이 한 번만
  for (int d = limits.iterative ? 1 : maxDepth; d <= maxDepth; d++) {
    bool last    = (d == maxDepth);
    int  bestIdx = searchRoot(b, list, d, last ? margin : 0, scores, ctx);
    int  best    = scores[bestIdx];

    int chosen = bestIdx;
    if (last && margin > 0) {   // 무작위는 마지막 깊이에서만
      int cand[256], n = 0;
      for (int i = 0; i < list.count; i++)
        if (scores[i] >= best - margin) cand[n++] = i;
      uint32_t state = limits.seed;
      chosen = cand[nextRandom(state) % n];
    }
    r.best  = list.moves[chosen];
    r.score = scores[chosen];
    r.depth = d;

    Move bestMove = list.moves[bestIdx];
    if (limits.iterative && limits.onDepth) {
      SearchInfo info;
      info.depth    = d;
      info.maxDepth = maxDepth;
      info.best     = bestMove;
      info.score    = best;
      info.nodes    = ctx.nodes;
      if (!limits.onDepth(info, limits.user)) break;   // 호출한 쪽이 그만하자고 함
    }
    if (limits.iterative) moveToFront(list, bestMove);  // 다음 깊이는 이 수부터
  }

  r.nodes = ctx.nodes;
  return r;
}

SearchLimits levelToLimits(int level) {
  SearchLimits l;
  if (level < 1) level = 1;
  if (level > 5) level = 5;
  static const int MARGIN[6] = { 0, 60, 40, 25, 10, 0 };   // 레벨이 낮을수록 들쭉날쭉
  l.depth        = level;
  l.quiescence   = (level >= 2);   // 레벨 1은 눈앞의 이득만 보는 초보
  l.randomMargin = MARGIN[level];
  l.iterative    = true;           // 대국에서는 반복 심화 (중간 결과 표시, 시간 제한)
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
