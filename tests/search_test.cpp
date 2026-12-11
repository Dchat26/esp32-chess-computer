// search_test.cpp — 탐색 검증, 미니맥스 vs 알파-베타 비교, 터미널 대국 (PC 전용)
//
// 빌드:  g++ -std=c++17 -O2 -Wall -Iengine engine/*.cpp tests/search_test.cpp -o search
// 실행:  ./search                      퍼즐 테스트 + 탐색 방식 비교
//        ./search think 4 "FEN"        한 국면에서 최선의 수
//        ./search think 4 "FEN" noq    정지 탐색 끄고 (수평선 효과 실험)
//        ./search play 3 [white|black] 엔진과 대국 (레벨 1~5, 내가 둘 색)

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include "board.h"
#include "movegen.h"
#include "eval.h"
#include "search.h"

using namespace chess;
using Clock = std::chrono::steady_clock;

static const char* START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
static const char* KIWIPETE  = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";

static double msSince(Clock::time_point t0) {
  return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

static void printBoard(const Board& b) {
  printf("\n");
  for (int r = 0; r < 8; r++) {
    printf("  %d  ", 8 - r);
    for (int c = 0; c < 8; c++) printf("%c ", pieceToChar(b.sq[makeSq(r, c)]));
    printf("\n");
  }
  printf("\n     a b c d e f g h    (%s to move)\n\n", b.side == WHITE ? "white" : "black");
}

static void printScore(int score) {
  int m = mateIn(score);
  if (m > 0)      printf("mate in %d", m);
  else if (m < 0) printf("mated in %d", -m);
  else            printf("%+d cp", score);
}

// ── 1. 퍼즐: 정답이 하나뿐인 국면에서 엔진이 찾는가 ──
struct Puzzle {
  const char* name;
  const char* fen;
  int         depth;
  const char* answer;
};

static const Puzzle PUZZLES[] = {
  { "mate in 1 (back rank)", "6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1",                                  2, "d1d8" },
  { "mate in 1 (scholar)",   "r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5Q2/PPPP1PPP/RNB1K1NR w KQkq - 4 4",     2, "f3f7" },
  { "mate in 2",             "kbK5/pp6/1P6/8/8/8/8/R7 w - - 0 1",                                      4, "a1a6" },
  { "win the queen",         "4k3/8/8/3q4/8/8/3R4/4K3 w - - 0 1",                                      2, "d2d5" },
  { "don't take (defended)", "4k3/4r3/8/4p3/8/8/4Q3/4K3 w - - 0 1",                                    3, nullptr },
};

static int runPuzzles() {
  printf("== puzzles ==\n");
  int fails = 0;
  for (const Puzzle& p : PUZZLES) {
    Board b;
    b.loadFen(p.fen);
    SearchLimits lim;
    lim.depth = p.depth;
    SearchResult r = search(b, lim);
    char s[6];
    moveToStr(r.best, s);

    bool ok;
    if (p.answer) ok = strcmp(s, p.answer) == 0;
    else          ok = strcmp(s, "e2e5") != 0;   // 지켜진 폰을 퀸으로 잡으면 안 됨
    if (!ok) fails++;

    printf("%-22s depth %d : %-5s (", p.name, p.depth, s);
    printScore(r.score);
    printf(")  expected %-5s  %s\n", p.answer ? p.answer : "!e2e5", ok ? "OK" : "FAIL");
  }
  return fails;
}

// ── 2. 비교: 미니맥스 / 알파-베타 / 알파-베타 + 수 정렬 ──
// 정지 탐색은 끄고 비교한다 (같은 깊이에서 점수가 정확히 같아야 함)
static int runComparison(const char* name, const char* fen, int maxDepth) {
  printf("\n== search comparison: %s ==\n", name);
  printf("depth | %-22s | %-22s | %-22s | score\n", "minimax", "alpha-beta", "alpha-beta + ordering");
  int fails = 0;
  for (int d = 1; d <= maxDepth; d++) {
    SearchResult res[3];
    double       ms[3];
    for (int k = 0; k < 3; k++) {
      Board b;
      b.loadFen(fen);
      SearchLimits lim;
      lim.depth      = d;
      lim.quiescence = false;
      lim.alphaBeta  = (k >= 1);
      lim.ordering   = (k == 2);
      auto t0 = Clock::now();
      res[k] = search(b, lim);
      ms[k]  = msSince(t0);
    }
    bool same = res[0].score == res[1].score && res[1].score == res[2].score;
    if (!same) fails++;
    printf("%5d |", d);
    for (int k = 0; k < 3; k++)
      printf(" %10llu n %8.1f ms |", (unsigned long long)res[k].nodes, ms[k]);
    printf(" %+d %s\n", res[0].score, same ? "(same)" : "(DIFFERENT!)");
  }
  return fails;
}

// ── 2-2. 반복 심화: 깊이 1~N을 차례로 보면 국면 수가 늘까, 줄까? ──
// 점수는 한 번에 깊이 N을 본 것과 같아야 한다 (정지 탐색 켠 실제 설정으로 비교)
static int runIterativeComparison(const char* name, const char* fen, int maxDepth) {
  printf("\n== iterative deepening: %s ==\n", name);
  printf("depth | %-24s | %-24s | score\n", "direct", "iterative (1..depth)");
  int fails = 0;
  for (int d = 1; d <= maxDepth; d++) {
    SearchResult res[2];
    double       ms[2];
    for (int k = 0; k < 2; k++) {
      Board b;
      b.loadFen(fen);
      SearchLimits lim;
      lim.depth     = d;
      lim.iterative = (k == 1);
      auto t0 = Clock::now();
      res[k] = search(b, lim);
      ms[k]  = msSince(t0);
    }
    bool same = res[0].score == res[1].score;
    if (!same) fails++;
    printf("%5d |", d);
    for (int k = 0; k < 2; k++)
      printf(" %10llu n %9.1f ms |", (unsigned long long)res[k].nodes, ms[k]);
    printf(" %+d %s\n", res[0].score, same ? "(same)" : "(DIFFERENT!)");
  }
  return fails;
}

// ── 3. 한 국면 생각하기 ──
static void think(int depth, const char* fen, bool quiescence) {
  Board b;
  if (!b.loadFen(fen)) { printf("bad FEN\n"); return; }
  printBoard(b);
  printf("quiescence: %s\n", quiescence ? "on" : "off");
  for (int d = 1; d <= depth; d++) {
    SearchLimits lim;
    lim.depth      = d;
    lim.quiescence = quiescence;
    auto t0 = Clock::now();
    SearchResult r = search(b, lim);
    char s[6];
    moveToStr(r.best, s);
    printf("depth %d : %-5s  ", d, s);
    printScore(r.score);
    printf("  %10llu nodes  %8.1f ms\n", (unsigned long long)r.nodes, msSince(t0));
  }
}

// ── 4. 터미널 대국 ──
static void play(int level, Color human) {
  Board b;
  b.loadFen(START_FEN);
  SearchLimits lim = levelToLimits(level);
  uint32_t seed = (uint32_t)time(nullptr) | 1;   // 대국은 무작위 사용 (0이 아니게)
  printf("level %d (depth %d)  you are %s. moves like e2e4, e7e8q. 'quit' to stop.\n",
         level, lim.depth, human == WHITE ? "white" : "black");

  char line[64];
  while (true) {
    printBoard(b);
    GameStatus st = gameStatus(b);
    if (st != ONGOING) {
      printf("game over: %s", statusToStr(st));
      if (st == CHECKMATE) printf(" — %s wins", b.side == WHITE ? "black" : "white");
      printf("\n");
      return;
    }
    if (b.inCheck(b.side)) printf("check!\n");

    Move m;
    if (b.side == human) {
      printf("your move: ");
      if (!fgets(line, sizeof(line), stdin)) return;
      line[strcspn(line, "\r\n")] = '\0';
      if (strcmp(line, "quit") == 0) return;
      if (!parseMove(b, line, m)) { printf("illegal move: %s\n", line); continue; }
    } else {
      auto t0 = Clock::now();
      lim.seed = seed = seed * 1664525u + 1013904223u;   // 수마다 다른 시드
      if (lim.seed == 0) lim.seed = 1;
      SearchResult r = search(b, lim);
      m = r.best;
      char s[6];
      moveToStr(m, s);
      printf("engine: %s  (", s);
      printScore(r.score);
      printf(", %llu nodes, %.0f ms)\n", (unsigned long long)r.nodes, msSince(t0));
    }
    Undo u;
    b.makeMove(m, u);
  }
}

int main(int argc, char** argv) {
  if (argc >= 3 && strcmp(argv[1], "think") == 0) {
    bool q = !(argc >= 5 && strcmp(argv[4], "noq") == 0);
    think(atoi(argv[2]), argc >= 4 ? argv[3] : START_FEN, q);
    return 0;
  }
  if (argc >= 3 && strcmp(argv[1], "play") == 0) {
    Color human = (argc >= 4 && strcmp(argv[3], "black") == 0) ? BLACK : WHITE;
    play(atoi(argv[2]), human);
    return 0;
  }

  int fails = runPuzzles();
  fails += runComparison("start", START_FEN, 5);
  fails += runComparison("kiwipete", KIWIPETE, 4);
  fails += runIterativeComparison("start", START_FEN, 6);
  fails += runIterativeComparison("kiwipete", KIWIPETE, 5);
  printf(fails ? "\n%d FAILED\n" : "\nALL PASSED\n", fails);
  return fails ? 1 : 0;
}
