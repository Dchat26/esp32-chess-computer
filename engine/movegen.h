// movegen.h — 수 생성, perft, 게임 끝 판정
#pragma once
#include "board.h"

namespace chess {

// 한 국면의 최대 합법 수는 218이라 256칸이면 충분 (동적 할당 없음)
struct MoveList {
  Move moves[256];
  int  count = 0;
  void add(int from, int to, uint8_t flag = MF_NONE, uint8_t promo = NONE) {
    Move& m = moves[count++];
    m.from  = (uint8_t)from;
    m.to    = (uint8_t)to;
    m.flag  = flag;
    m.promo = promo;
  }
};

// 말의 움직임 규칙만 지킨 수 (킹이 체크에 남는 수 포함)
void generatePseudoMoves(const Board& b, MoveList& list);

// 실제로 둘 수 있는 수 (두고 나서 내 킹이 공격받지 않는 수만)
void generateLegalMoves(Board& b, MoveList& list);

// depth 수 앞까지 가능한 모든 경우의 수 (수 생성 정확도 검증용)
uint64_t perft(Board& b, int depth);

enum GameStatus : uint8_t {
  ONGOING,
  CHECKMATE,            // 둘 차례인 쪽이 졌음
  STALEMATE,            // 둘 수 없지만 체크도 아님 → 무승부
  DRAW_FIFTY_MOVE,      // 50수 동안 폰 이동·잡기 없음
  DRAW_INSUFFICIENT,    // 체크메이트할 수 있는 말이 부족함
  DRAW_REPETITION,      // 같은 국면 3회 반복 (국면 기록이 필요해서 Game에서 판정, 08단계)
};

GameStatus gameStatus(Board& b);
const char* statusToStr(GameStatus s);

} // namespace chess
