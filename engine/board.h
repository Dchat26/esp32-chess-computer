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

// 자주 쓰는 칸
enum : int { SQ_A8 = 0, SQ_B8 = 1, SQ_C8 = 2, SQ_D8 = 3, SQ_E8 = 4, SQ_F8 = 5, SQ_G8 = 6, SQ_H8 = 7,
             SQ_A1 = 56, SQ_B1 = 57, SQ_C1 = 58, SQ_D1 = 59, SQ_E1 = 60, SQ_F1 = 61, SQ_G1 = 62, SQ_H1 = 63,
             SQ_NONE = -1 };

// 캐슬링 권리 (비트)
enum : uint8_t { CASTLE_WK = 1, CASTLE_WQ = 2, CASTLE_BK = 4, CASTLE_BQ = 8 };

// 이동 방향 (행 변화, 열 변화)
extern const int8_t KNIGHT_DIRS[8][2];
extern const int8_t KING_DIRS[8][2];
extern const int8_t DIAG_DIRS[4][2];
extern const int8_t ORTH_DIRS[4][2];

// 수의 특수 종류
enum : uint8_t { MF_NONE = 0, MF_DOUBLE_PUSH = 1, MF_EN_PASSANT = 2, MF_CASTLE = 3 };

struct Move {
  uint8_t from;
  uint8_t to;
  uint8_t promo;   // 프로모션할 말 종류 (NONE이면 아님)
  uint8_t flag;    // MF_*
};

// 수를 되돌리는 데 필요한 정보: 수를 두면 사라지는 값들
struct Undo {
  Piece   captured;
  uint8_t castling;
  int8_t  epSq;
  uint8_t halfmove;
};

struct Board {
  Piece    sq[64];
  Color    side;          // 둘 차례
  int      kingSq[2];     // 킹 위치 (체크 판정을 빠르게)
  uint8_t  castling;      // CASTLE_* 비트 조합
  int8_t   epSq;          // 앙파상으로 잡을 수 있는 칸 (없으면 SQ_NONE)
  uint8_t  halfmove;      // 50수 규칙 카운터 (폰 이동·잡기 후 0)
  uint16_t fullmove;      // 수 번호 (흑이 두면 +1)

  bool loadFen(const char* fen);
  void makeMove(const Move& m, Undo& u);
  void unmakeMove(const Move& m, const Undo& u);
  bool isAttacked(int target, Color by) const;
  bool inCheck(Color c) const { return isAttacked(kingSq[c], other(c)); }
};

char pieceToChar(Piece p);                  // 'P', 'n', '.' ...
void moveToStr(const Move& m, char out[6]);  // "e2e4", 프로모션은 "e7e8q"

} // namespace chess
