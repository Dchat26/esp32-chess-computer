// movegen.h — 수 생성과 perft
#pragma once
#include "board.h"

namespace chess {

// 한 국면의 최대 합법 수는 218이라 256칸이면 충분 (동적 할당 없음)
struct MoveList {
  Move moves[256];
  int  count = 0;
  void add(int from, int to) {
    moves[count].from = (uint8_t)from;
    moves[count].to   = (uint8_t)to;
    count++;
  }
};

// 말의 움직임 규칙만 지킨 수 (킹이 체크에 남는 수 포함)
void generatePseudoMoves(const Board& b, MoveList& list);

// 실제로 둘 수 있는 수 (두고 나서 내 킹이 공격받지 않는 수만)
void generateLegalMoves(Board& b, MoveList& list);

// depth 수 앞까지 가능한 모든 경우의 수 (수 생성 정확도 검증용)
uint64_t perft(Board& b, int depth);

} // namespace chess
