// perft_test.cpp — 수 생성과 게임 끝 판정이 정확한지 알려진 값과 비교한다 (PC 전용)
//
// 빌드:  g++ -std=c++17 -O2 -Wall -Iengine engine/*.cpp tests/perft_test.cpp -o perft
// 실행:  ./perft                 전체 테스트
//        ./perft quick           빠른 테스트 (큰 depth 제외)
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

// 체스 프로그래밍 커뮤니티에서 쓰는 표준 검증 국면 (Chess Programming Wiki "Perft Results")
static const char* KIWIPETE = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";
static const char* POS3     = "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1";
static const char* POS4     = "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1";
static const char* POS5     = "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8";
static const char* POS6     = "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10";

struct PerftCase {
  const char* name;
  const char* fen;
  int         depth;
  uint64_t    expected;
  bool        slow;       // quick 모드에서 건너뜀
};

static const PerftCase PERFT_CASES[] = {
  { "start",    START_FEN, 4,  197281, false },
  { "start",    START_FEN, 5, 4865609, true  },   // 앙파상 첫 등장
  { "kiwipete", KIWIPETE,  1,      48, false },   // 캐슬링·앙파상·프로모션·핀이 많은 국면
  { "kiwipete", KIWIPETE,  2,    2039, false },
  { "kiwipete", KIWIPETE,  3,   97862, false },
  { "kiwipete", KIWIPETE,  4, 4085603, true  },
  { "pos3",     POS3,      5,  674624, false },   // 앙파상으로 생기는 핀
  { "pos4",     POS4,      4,  422333, false },   // 프로모션 + 체크
  { "pos5",     POS5,      4, 2103487, true  },
  { "pos6",     POS6,      4, 3894594, true  },
};

struct StatusCase {
  const char* name;
  const char* fen;
  GameStatus  expected;
};

static const StatusCase STATUS_CASES[] = {
  { "start",          START_FEN,                                                         ONGOING },
  { "fool's mate",    "rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3",  CHECKMATE },
  { "stalemate",      "7k/5Q2/6K1/8/8/8/8/8 b - - 0 1",                                  STALEMATE },
  { "K vs K",         "8/8/8/4k3/8/8/8/4K3 w - - 0 1",                                   DRAW_INSUFFICIENT },
  { "K+N vs K",       "8/8/8/4k3/8/8/8/3NK3 w - - 0 1",                                  DRAW_INSUFFICIENT },
  { "K+R vs K",       "8/8/8/4k3/8/8/8/3RK3 w - - 0 1",                                  ONGOING },
  { "50-move",        "8/8/8/4k3/8/8/3Q4/4K3 w - - 100 80",                              DRAW_FIFTY_MOVE },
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
    char s[6];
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
  bool quick = (argc >= 2 && strcmp(argv[1], "quick") == 0);

  int fails = 0;
  double totalMs = 0;
  uint64_t totalNodes = 0;

  printf("== perft ==\n");
  for (const PerftCase& t : PERFT_CASES) {
    if (quick && t.slow) continue;
    Board b;
    b.loadFen(t.fen);
    Board before = b;

    auto t0 = clock::now();
    uint64_t n = perft(b, t.depth);
    double ms = std::chrono::duration<double, std::milli>(clock::now() - t0).count();
    totalMs += ms;
    totalNodes += n;

    bool ok       = (n == t.expected);
    bool restored = (memcmp(&before, &b, sizeof(Board)) == 0);   // 되돌리기가 완벽한가
    if (!ok || !restored) fails++;

    printf("%-9s depth %d : %10llu  (expected %10llu)  %-4s  restore %-4s  %8.1f ms\n",
           t.name, t.depth, (unsigned long long)n, (unsigned long long)t.expected,
           ok ? "OK" : "FAIL", restored ? "OK" : "FAIL", ms);
  }
  printf("total %llu nodes, %.1f ms, %.2f Mnps\n\n",
         (unsigned long long)totalNodes, totalMs, totalMs > 0 ? totalNodes / totalMs / 1000.0 : 0.0);

  printf("== game status ==\n");
  for (const StatusCase& t : STATUS_CASES) {
    Board b;
    b.loadFen(t.fen);
    GameStatus s = gameStatus(b);
    bool ok = (s == t.expected);
    if (!ok) fails++;
    printf("%-14s : %-16s (expected %-16s)  %s\n",
           t.name, statusToStr(s), statusToStr(t.expected), ok ? "OK" : "FAIL");
  }

  printf(fails ? "\n%d FAILED\n" : "\nALL PASSED\n", fails);
  return fails ? 1 : 0;
}
