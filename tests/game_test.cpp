// game_test.cpp — 기보(SAN), 무르기, 3회 반복, PGN 테스트 (PC 전용)
//
// 빌드:  g++ -std=c++17 -O2 -Wall -Iengine engine/*.cpp tests/game_test.cpp -o gametest
// 실행:  ./gametest

#include <cstdio>
#include <cstring>
#include "board.h"
#include "movegen.h"
#include "search.h"
#include "game.h"

using namespace chess;

static const char* START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
static const char* KIWIPETE  = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";

static int fails = 0;

// Board에는 정렬용 빈 바이트(패딩)가 있어서 memcmp는 새로 만든 Board끼리 비교할 때 틀릴 수 있다
// → 의미 있는 필드만 비교
static bool sameBoard(const Board& a, const Board& b) {
  return memcmp(a.sq, b.sq, sizeof(a.sq)) == 0 && a.side == b.side &&
         a.kingSq[0] == b.kingSq[0] && a.kingSq[1] == b.kingSq[1] &&
         a.castling == b.castling && a.epSq == b.epSq &&
         a.halfmove == b.halfmove && a.fullmove == b.fullmove;
}

static void check(bool ok, const char* what) {
  printf("  %-48s %s\n", what, ok ? "OK" : "FAIL");
  if (!ok) fails++;
}

// ── 1. SAN: 국면 + 좌표 수 → 기대하는 기보 ──
struct SanCase {
  const char* name;
  const char* fen;
  const char* move;
  const char* expected;
};

static const SanCase SAN_CASES[] = {
  { "pawn push",               START_FEN, "e2e4", "e4"     },
  { "knight",                  START_FEN, "g1f3", "Nf3"    },
  { "bishop capture",          KIWIPETE,  "e2a6", "Bxa6"   },
  { "pawn capture",            KIWIPETE,  "d5e6", "dxe6"   },
  { "castle king side",        KIWIPETE,  "e1g1", "O-O"    },
  { "castle queen side",       KIWIPETE,  "e1c1", "O-O-O"  },
  { "knight capture + check",  KIWIPETE,  "e5f7", "Nxf7"   },
  { "disambiguate by file",    "4k3/8/8/8/8/5N2/8/1N2K3 w - - 0 1",          "b1d2", "Nbd2"   },
  { "disambiguate by rank",    "4k3/8/8/R7/8/8/8/R3K3 w - - 0 1",            "a1a3", "R1a3"   },
  { "checkmate",               "r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5Q2/PPPP1PPP/RNB1K1NR w KQkq - 4 4", "f3f7", "Qxf7#" },
  { "promotion + checkmate",   "8/P7/8/8/8/8/8/k1K5 w - - 0 1",              "a7a8q", "a8=Q#" },
  { "promotion + check",       "8/P7/8/8/8/k7/8/2K5 w - - 0 1",              "a7a8q", "a8=Q+" },
  { "under-promotion",         "8/P7/8/8/8/8/8/k1K5 w - - 0 1",              "a7a8n", "a8=N"  },
  { "en passant",              "rnbqkbnr/ppp1p1pp/8/3pPp2/8/8/PPPP1PPP/RNBQKBNR w KQkq f6 0 3", "e5f6", "exf6" },
};

static void testSan() {
  printf("== SAN ==\n");
  for (const SanCase& t : SAN_CASES) {
    Board b;
    b.loadFen(t.fen);
    Board before = b;
    Move m;
    char label[96];
    if (!parseMove(b, t.move, m)) {
      snprintf(label, sizeof(label), "%s: %s is not legal", t.name, t.move);
      check(false, label);
      continue;
    }
    char san[8];
    moveToSan(b, m, san);
    snprintf(label, sizeof(label), "%-24s %-6s -> %-6s (want %s)", t.name, t.move, san, t.expected);
    check(strcmp(san, t.expected) == 0 && sameBoard(before, b), label);
  }
}

// 좌표 수 목록을 차례로 둔다
static bool play(Game& g, const char* const* moves, int count) {
  for (int i = 0; i < count; i++) {
    Move m;
    if (!parseMove(g.board, moves[i], m) || !g.make(m)) return false;
  }
  return true;
}

// ── 2. 무르기: 끝까지 되돌리면 처음 국면과 완전히 같아야 함 ──
static void testUndo() {
  printf("\n== undo ==\n");
  Game g;
  g.reset(KIWIPETE);
  Board start = g.board;

  // 캐슬링, 잡기, 앙파상 가능 국면이 섞인 수순
  const char* moves[] = { "e1g1", "b4c3", "d2c3", "a6e2", "f3e2", "e8c8" };
  bool ok = play(g, moves, 6);
  check(ok && g.ply == 6, "play 6 plies (castling, captures)");

  while (g.undo()) {}
  check(g.ply == 0 && sameBoard(start, g.board), "undo all -> identical to start");
  check(!g.undo(), "undo at ply 0 returns false");
}

// ── 3. 3회 반복 ──
static void testRepetition() {
  printf("\n== threefold repetition ==\n");
  Game g;
  g.reset(START_FEN);
  const char* shuffle[] = { "g1f3", "g8f6", "f3g1", "f6g8" };   // 나이트가 나갔다 들어옴

  play(g, shuffle, 4);
  check(g.repetitions() == 2 && g.status() == ONGOING, "start position twice -> ongoing");
  play(g, shuffle, 4);
  check(g.repetitions() == 3 && g.status() == DRAW_REPETITION, "start position 3 times -> draw");

  g.undo();
  check(g.status() == ONGOING, "undo one ply -> ongoing again");

  // 폰을 움직이면 그 전 국면은 다시 나올 수 없음
  Game h;
  h.reset(START_FEN);
  const char* withPawn[] = { "g1f3", "g8f6", "f3g1", "f6g8", "e2e4", "e7e5",
                             "g1f3", "g8f6", "f3g1", "f6g8" };
  play(h, withPawn, 10);
  check(h.repetitions() == 2, "pawn move resets history; unusable e.p. square ignored");

  // 앙파상이 실제로 가능하면 다른 국면으로 친다
  Board a, b;
  a.loadFen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");   // 백 e5 폰이 d6로 앙파상 가능
  b.loadFen("4k3/8/8/3pP3/8/8/8/4K3 w - - 0 1");
  check(positionKey(a) != positionKey(b), "usable e.p. square changes the position key");
}

// ── 4. PGN ──
static void testPgn() {
  printf("\n== PGN ==\n");
  Game g;
  g.reset(START_FEN);
  const char* scholar[] = { "e2e4", "e7e5", "f1c4", "b8c6", "d1h5", "g8f6", "h5f7" };
  play(g, scholar, 7);

  char pgn[1024];
  g.toPgn(pgn, sizeof(pgn), "Human", "ESP32 L3");
  printf("%s\n", pgn);

  check(strstr(pgn, "1. e4 e5 2. Bc4 Nc6 3. Qh5 Nf6 4. Qxf7# 1-0") != nullptr, "movetext and result");
  check(strstr(pgn, "[Result \"1-0\"]") != nullptr, "result tag");
  check(g.status() == CHECKMATE, "status checkmate");

  // 흑부터 시작하는 국면: "1... " 표기와 FEN 태그
  Game h;
  h.reset("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1");
  const char* reply[] = { "c7c5", "g1f3" };
  play(h, reply, 2);
  h.toPgn(pgn, sizeof(pgn), "A", "B");
  check(strstr(pgn, "1... c5 2. Nf3 *") != nullptr, "black to move first: 1... c5 2. Nf3 *");
  check(strstr(pgn, "[FEN \"") != nullptr, "FEN tag for non-standard start");
}

// ── 5. 엔진과 끝까지 두어 보기: 기보 길이와 일관성 ──
static void testSelfPlay() {
  printf("\n== self-play (level 2 vs level 2) ==\n");
  Game g;
  g.reset(START_FEN);
  SearchLimits lim = levelToLimits(2);
  uint32_t seed = 12345;
  while (g.status() == ONGOING && g.ply < 300) {
    seed = seed * 1664525u + 1013904223u;
    lim.seed = seed | 1;
    SearchResult r = search(g.board, lim);
    if (!r.hasMove || !g.make(r.best)) break;
  }
  printf("  ended after %d plies: %s (%s)\n", g.ply, statusToStr(g.status()),
         resultString(g.status(), g.board.side));

  Board end = g.board;
  int plies = g.ply;
  // 기보를 처음부터 다시 두면 같은 국면이 나와야 함 (SAN 생성이 판을 바꾸지 않았는지)
  Game replay;
  replay.reset(START_FEN);
  bool ok = true;
  for (int i = 0; i < plies && ok; i++) ok = replay.make(g.moves[i]);
  check(ok && sameBoard(end, replay.board), "replay moves -> same final position");
  while (g.undo()) {}
  Board start;
  start.loadFen(START_FEN);
  check(sameBoard(start, g.board), "undo whole game -> start position");
}

int main() {
  testSan();
  testUndo();
  testRepetition();
  testPgn();
  testSelfPlay();
  printf(fails ? "\n%d FAILED\n" : "\nALL PASSED\n", fails);
  return fails ? 1 : 0;
}
