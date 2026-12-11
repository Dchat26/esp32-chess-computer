// game.h — 대국 기록: 수 기록과 무르기, 기보(SAN·PGN), 3회 반복 판정
// 엔진(board, movegen)만 쓰고 아두이노에 의존하지 않는다.
#pragma once
#include "board.h"
#include "movegen.h"

namespace chess {

const int MAX_GAME_PLY = 600;   // 기록할 수 있는 최대 반수 (보통 대국은 100~200)

// 표준 대수 기보법(SAN): "e4", "Nf3", "Bxe6+", "O-O", "exd8=Q#", "Nbd2"
// b는 수를 두기 전 국면 (체크 판정을 위해 잠시 두었다가 되돌리므로 const가 아님)
void moveToSan(Board& b, const Move& m, char out[8]);

// 국면을 32비트 값으로 요약 (반복 판정용). 말 배치, 차례, 캐슬링 권리, 앙파상 칸을 반영
uint32_t positionKey(const Board& b);

// "1-0", "0-1", "1/2-1/2", 진행 중이면 "*"
const char* resultString(GameStatus s, Color sideToMove);

struct Game {
  Board    board;
  Move     moves[MAX_GAME_PLY];
  Undo     undos[MAX_GAME_PLY];
  char     san[MAX_GAME_PLY][8];
  uint32_t keys[MAX_GAME_PLY + 1];   // keys[i] = i수를 둔 뒤의 국면
  int      ply = 0;                  // 지금까지 둔 반수
  char     startFen[96];
  Color    startSide;
  int      startFullmove;

  bool reset(const char* fen);
  bool make(const Move& m);          // 기보 기록 + 수 두기 (기록이 꽉 차면 false)
  bool undo();                       // 한 수 되돌리기 (둔 수가 없으면 false)
  int  repetitions() const;          // 지금 국면이 나온 횟수 (지금 포함)
  GameStatus status();               // gameStatus() + 3회 반복
  const char* lastSan() const { return ply > 0 ? san[ply - 1] : "-"; }

  // PGN 문자열을 out에 쓴다. 쓴 길이를 돌려준다 (공간이 모자라면 잘림)
  int toPgn(char* out, int size, const char* white, const char* black);
};

} // namespace chess
