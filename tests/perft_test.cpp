// perft_test.cpp — 수 생성이 정확한지 알려진 값과 비교한다 (PC 전용)
//
// 빌드:  g++ -std=c++17 -O2 -Wall -Iengine engine/*.cpp tests/perft_test.cpp -o perft
// 실행:  ./perft                 전체 테스트
//        ./perft divide 3        시작 국면에서 첫 수별 개수 (버그 위치 찾기용)
//        ./perft divide 2 "FEN"  원하는 국면에서

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "board.h"
#include "movegen.h"

using namespace chess;

static const char* START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

struct TestCase {
  const char* name;
  const char* fen;
  int         depth;
  uint64_t    expected;   // 알려진 정답 (체스 프로그래밍 커뮤니티 공인 값)
};

// 03단계: 특수 규칙(캐슬링·앙파상·프로모션)이 나오지 않는 깊이까지만
static const TestCase CASES[] = {
  { "start", START_FEN, 1,     20 },
  { "start", START_FEN, 2,    400 },
  { "start", START_FEN, 3,   8902 },
  { "start", START_FEN, 4, 197281 },
};

static void printBoard(const Board& b) {
  for (int r = 0; r < 8; r++) {
    printf("  %d  ", 8 - r);
    for (int c = 0; c < 8; c++) printf("%c ", pieceToChar(b.sq[makeSq(r, c)]));
    printf("\n");
  }
  printf("\n     a b c d e f g h    (%s to move)\n\n", b.side == WHITE ? "white" : "black");
}

// 첫 수마다 그 아래 경우의 수를 따로 출력 → 정답과 비교해 틀린 가지를 찾는다
static void divide(Board& b, int depth) {
  MoveList list;
  generateLegalMoves(b, list);
  uint64_t total = 0;
  for (int i = 0; i < list.count; i++) {
    Undo u;
    b.makeMove(list.moves[i], u);
    uint64_t n = perft(b, depth - 1);
    b.unmakeMove(list.moves[i], u);
    char s[5];
    moveToStr(list.moves[i], s);
    printf("%s: %llu\n", s, (unsigned long long)n);
    total += n;
  }
  printf("\nmoves: %d   total: %llu\n", list.count, (unsigned long long)total);
}

int main(int argc, char** argv) {
  using clock = std::chrono::steady_clock;

  if (argc >= 3 && strcmp(argv[1], "divide") == 0) {
    Board b;
    if (!b.loadFen(argc >= 4 ? argv[3] : START_FEN)) { printf("bad FEN\n"); return 2; }
    printBoard(b);
    divide(b, atoi(argv[2]));
    return 0;
  }

  Board start;
  start.loadFen(START_FEN);
  printBoard(start);

  int fails = 0;
  for (const TestCase& t : CASES) {
    Board b;
    b.loadFen(t.fen);
    Board before = b;

    auto t0 = clock::now();
    uint64_t n = perft(b, t.depth);
    double ms = std::chrono::duration<double, std::milli>(clock::now() - t0).count();

    bool ok       = (n == t.expected);
    bool restored = (memcmp(&before, &b, sizeof(Board)) == 0);   // 되돌리기가 완벽한가
    if (!ok || !restored) fails++;

    printf("%-6s depth %d : %10llu  (expected %10llu)  %-4s  restore %-4s  %8.1f ms  %6.2f Mnps\n",
           t.name, t.depth, (unsigned long long)n, (unsigned long long)t.expected,
           ok ? "OK" : "FAIL", restored ? "OK" : "FAIL",
           ms, ms > 0 ? n / ms / 1000.0 : 0.0);
  }

  printf(fails ? "\n%d FAILED\n" : "\nALL PASSED\n", fails);
  return fails ? 1 : 0;
}
