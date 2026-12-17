/* board.h — 체스판 표현 (01~02단계)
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

/* 칸이 없음을 나타내는 값 (앙파상 칸이 없을 때 등) */
#define SQ_NONE (-1)

/* ── 캐슬링 권리 (02단계) ─────────────────────────────────────────
 * 네 가지 권리를 int 하나의 비트 4개에 담는다 (비트마스크).
 *   비트 0 (값 1) = 백 킹사이드    비트 1 (값 2) = 백 퀸사이드
 *   비트 2 (값 4) = 흑 킹사이드    비트 3 (값 8) = 흑 퀸사이드
 * 예: 백만 양쪽 가능 = 1 | 2 = 3 (이진수 0011)                        */
enum {
    CASTLE_WK = 1 << 0,
    CASTLE_WQ = 1 << 1,
    CASTLE_BK = 1 << 2,
    CASTLE_BQ = 1 << 3
};

/* ── 판 전체 ─────────────────────────────────────────────────────
 * struct는 여러 값을 하나로 묶은 "사용자 정의 자료형"이다.             */
typedef struct {
    int sq[64];     /* 각 칸의 기물 (EMPTY 또는 make_piece 값) */
    int side;       /* 둘 차례: WHITE 또는 BLACK               */
    int castling;   /* 캐슬링 권리: CASTLE_* 비트 조합 (02단계) */
    int ep_sq;      /* 앙파상으로 잡을 수 있는 칸, 없으면 SQ_NONE (02단계) */
    int halfmove;   /* 50수 규칙 카운터 (02단계)               */
    int fullmove;   /* 수 번호, 1부터 시작 (02단계)            */
} Board;

/* ── 01단계에서 직접 구현할 함수 ──────────────────────────────── */

/* 판을 모두 빈칸으로, 차례는 백으로 */
void board_clear(Board *b);

/* 기물 → 문자. 백은 대문자 "PNBRQK", 흑은 소문자 "pnbrqk", 빈칸은 '.' */
char piece_to_char(int piece);

/* FEN 문자열을 읽어 b에 채운다. 성공하면 1, 형식이 틀리면 0을 돌려준다.
 *   01단계: ① 기물 배치  ② 둘 차례
 *   02단계: ③ 캐슬링  ④ 앙파상 칸  ⑤ 50수 카운터  ⑥ 수 번호
 *           (⑤⑥은 생략 가능 → 0, 1)
 * 예: "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"     */
int board_load_fen(Board *b, const char *fen);

/* 판을 화면에 그린다 (모양은 01단계 README 참고) */
void board_print(const Board *b);

/* ── 02단계에서 직접 구현할 함수 ──────────────────────────────── */

/* "e3" 같은 칸 이름 → 칸 번호 (e3 = 44). 형식이 틀리면 SQ_NONE */
int square_from_str(const char *s);

/* 칸 번호 → 칸 이름. out에 "e3"처럼 글자 2개 + '\0'을 쓴다 (out은 3칸 이상) */
void square_to_str(int sq, char out[3]);

/* 캐슬링 권리 → 문자열. "KQkq", "Kq", 권리가 없으면 "-" (out은 5칸 이상) */
void castling_to_str(int rights, char out[5]);

#endif /* BOARD_H */
