// search.h — 최선의 수 찾기 (네가맥스 + 알파-베타)
#pragma once
#include "board.h"
#include "movegen.h"

namespace chess {

const int MATE_SCORE = 100000;   // 체크메이트 점수 (빨리 메이트할수록 큼)
const int INF_SCORE  = 1000000;

// 반복 심화에서 깊이 하나가 끝날 때마다 알려 주는 정보
struct SearchInfo {
  int      depth;      // 방금 끝난 깊이
  int      maxDepth;   // 목표 깊이
  Move     best;       // 이 깊이에서의 최선의 수
  int      score;      // 둘 차례인 쪽 기준
  uint64_t nodes;      // 지금까지 방문한 국면 수 (누적)
};

// 깊이 하나가 끝날 때 호출된다. false를 돌려주면 더 깊이 들어가지 않고 멈춘다 (시간 제한 등)
typedef bool (*DepthCallback)(const SearchInfo& info, void* user);

struct SearchLimits {
  int  depth      = 4;
  bool alphaBeta  = true;   // false = 순수 미니맥스 (비교 실험용)
  bool ordering   = true;   // 좋아 보이는 수(잡기 등)를 먼저 탐색
  bool quiescence = true;   // 깊이 끝에서 잡기가 끝날 때까지 더 봄 (수평선 효과 방지)

  // 무작위성: 최선의 수와 점수 차이가 randomMargin 이하인 수 중에서 무작위로 고른다.
  // seed가 0이면 무작위를 쓰지 않는다 (테스트는 항상 같은 결과).
  int      randomMargin = 0;   // 센티폰
  uint32_t seed         = 0;

  // 반복 심화: 깊이 1, 2, ... depth 순서로 탐색. 이전 깊이의 최선의 수를 먼저 본다.
  bool          iterative = false;
  DepthCallback onDepth   = nullptr;   // 깊이마다 호출 (iterative일 때)
  void*         user      = nullptr;   // 콜백에 그대로 전달되는 값
};

struct SearchResult {
  Move     best;
  int      score;     // 둘 차례인 쪽 기준 (센티폰, 또는 메이트 점수)
  uint64_t nodes;     // 방문한 국면 수
  bool     hasMove;   // 둘 수 있는 수가 있었는가
  int      depth;     // 실제로 끝낸 깊이 (시간 제한으로 멈추면 목표보다 작음)
};

SearchResult search(Board& b, const SearchLimits& limits);

// 난이도 1~5 → 탐색 설정 (무작위 폭 포함, seed는 호출하는 쪽에서 넣는다)
SearchLimits levelToLimits(int level);

// 점수가 메이트면 몇 수 메이트인지 (양수 = 내가 메이트, 음수 = 당함, 0 = 메이트 아님)
int mateIn(int score);

// "e2e4", "e7e8q" 같은 문자열을 현재 국면의 합법 수로 변환
bool parseMove(Board& b, const char* str, Move& out);

} // namespace chess
