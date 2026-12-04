// board.h — 판 표현, 수 적용/되돌리기, 공격 판정
// 아두이노 의존 없음: PC(g++)와 ESP32에서 같은 코드를 쓴다.
#pragma once
#include <stdint.h>

namespace chess {

enum Color : int8_t { WHITE = 0, BLACK = 1 };
enum PieceType : int8_t { NONE = 0, PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING };

// 칸에 저장하는 값: 0 = 빈칸, 그 외 = 종류 | (색 << 3)
//   백 폰 = 1 ... 백 킹 = 6,  흑 폰 = 9 ... 흑 킹 = 14
typedef int8_t Piece;
const Piece EMPTY = 0;

inline Piece     makePiece(Color c, PieceType t) { return (Piece)(t | (c << 3)); }
inline PieceType typeOf(Piece p)  { return (PieceType)(p & 7); }
inline Color     colorOf(Piece p) { return (Color)(p >> 3); }
inline Color     other(Color c)   { return (Color)(c ^ 1); }

// 칸 번호: 0 = a8, 7 = h8, 56 = a1, 63 = h1  (화면 코드와 같은 방식)
inline int  rowOf(int sq)              { return sq >> 3; }
inline int  colOf(int sq)              { return sq & 7; }
inline int  makeSq(int row, int col)   { return row * 8 + col; }
inline bool onBoard(int row, int col)  { return row >= 0 && row < 8 && col >= 0 && col < 8; }

// 이동 방향 (행 변화, 열 변화)
extern const int8_t KNIGHT_DIRS[8][2];
extern const int8_t KING_DIRS[8][2];
extern const int8_t DIAG_DIRS[4][2];
extern const int8_t ORTH_DIRS[4][2];

struct Move {
  uint8_t from;
  uint8_t to;
};

// 수를 되돌리는 데 필요한 정보 (04단계에서 캐슬링·앙파상 정보가 추가됨)
struct Undo {
  Piece captured;
};

struct Board {
  Piece sq[64];
  Color side;          // 둘 차례
  int   kingSq[2];     // 킹 위치 (체크 판정을 빠르게)

  bool loadFen(const char* fen);
  void makeMove(const Move& m, Undo& u);
  void unmakeMove(const Move& m, const Undo& u);
  bool isAttacked(int target, Color by) const;
  bool inCheck(Color c) const { return isAttacked(kingSq[c], other(c)); }
};

char pieceToChar(Piece p);                 // 'P', 'n', '.' ...
void moveToStr(const Move& m, char out[5]); // "e2e4"

} // namespace chess
