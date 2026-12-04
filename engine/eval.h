// eval.h — 국면 평가 (센티폰 단위: 폰 1개 = 100)
#pragma once
#include "board.h"

namespace chess {

// 말 가치 (Tomasz Michniewski의 "Simplified Evaluation Function" 기준)
extern const int PIECE_VALUE[7];   // [NONE, PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING]

// 둘 차례인 쪽 기준 점수: +면 둘 차례인 쪽이 유리
int evaluate(const Board& b);

} // namespace chess
