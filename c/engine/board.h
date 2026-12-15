/* board.h — 체스판 표현 (01단계)
 *
 * 헤더 파일(.h)에는 "무엇이 있는지"(선언)만 적고,
 * 실제 동작(정의)은 board.c에 적는다.
 */
#ifndef BOARD_H          /* 같은 헤더를 두 번 include해도 한 번만 읽히게 막는 장치 (include guard) */
#define BOARD_H

/* ── 색과 기물 종류 ─────────────────────────────────────────────
 * enum은 "이름 붙인 정수 상수"다. WHITE는 0, BLACK은 1과 같다.        */
enum { WHITE = 0, BLACK = 1 };
enum { NONE = 0, PAWN = 1, KNIGHT = 2, BISHOP = 3, ROOK = 4, QUEEN = 5, KING = 6 };

/* ── 칸에 저장하는 값 ────────────────────────────────────────────
 * 0 = 빈칸, 그 외 = 종류 + 색 * 8
 *   백: 폰 1, 나이트 2, 비숍 3, 룩 4, 퀸 5, 킹 6
 *   흑: 폰 9, 나이트 10, 비숍 11, 룩 12, 퀸 13, 킹 14
 * (8을 곱하는 대신 비트 연산 << 3 으로 쓴다. 3단계에서 자세히 다룸)  */
#define EMPTY 0

static inline int make_piece(int color, int type) { return type | (color << 3); }
static inline int type_of(int piece)              { return piece & 7; }
static inline int color_of(int piece)             { return piece >> 3; }

/* ── 칸 번호 ─────────────────────────────────────────────────────
 * 64칸을 2차원(8x8)이 아니라 1차원 배열 sq[64]로 저장한다.
 *
 *      a  b  c  d  e  f  g  h        row(행) = 위에서부터 0~7
 *   8  0  1  2  3  4  5  6  7        col(열) = 왼쪽부터 0~7
 *   7  8  9 10 11 12 13 14 15        칸 번호 = row * 8 + col
 *   ...
 *   1 56 57 58 59 60 61 62 63                                       */
static inline int make_sq(int row, int col) { return row * 8 + col; }
static inline int row_of(int sq)            { return sq / 8; }
static inline int col_of(int sq)            { return sq % 8; }

/* ── 판 전체 ─────────────────────────────────────────────────────
 * struct는 여러 값을 하나로 묶은 "사용자 정의 자료형"이다.             */
typedef struct {
    int sq[64];   /* 각 칸의 기물 (EMPTY 또는 make_piece 값) */
    int side;     /* 둘 차례: WHITE 또는 BLACK               */
} Board;

/* ── 01단계에서 직접 구현할 함수 ──────────────────────────────── */

/* 판을 모두 빈칸으로, 차례는 백으로 */
void board_clear(Board *b);

/* 기물 → 문자. 백은 대문자 "PNBRQK", 흑은 소문자 "pnbrqk", 빈칸은 '.' */
char piece_to_char(int piece);

/* FEN 문자열의 앞 두 부분(기물 배치, 둘 차례)을 읽어 b에 채운다.
 * 성공하면 1, 형식이 틀리면 0을 돌려준다.
 * 예: "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"     */
int board_load_fen(Board *b, const char *fen);

/* 판을 화면에 그린다 (모양은 01단계 README 참고) */
void board_print(const Board *b);

#endif /* BOARD_H */
