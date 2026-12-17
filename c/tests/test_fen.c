/* test_fen.c — 02단계 채점기
 *
 * 빌드와 실행 (c 폴더에서):
 *   gcc -std=c11 -Wall -Wextra -g -Iengine engine/board.c tests/test_fen.c -o test_fen
 *   ./test_fen
 *
 * 01단계 채점기(test_board)도 계속 통과해야 한다.                      */
#include <stdio.h>
#include <string.h>
#include "board.h"

static int passed = 0, failed = 0;

#define CHECK(cond)                                                    \
    do {                                                               \
        if (cond) passed++;                                            \
        else { failed++; printf("  FAIL  %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

static void test_bits(void)
{
    /* 비트 연산 감 잡기: 이 항목들은 board.c와 상관없이 통과한다 */
    CHECK((CASTLE_WK | CASTLE_WQ) == 3);
    CHECK((CASTLE_WK | CASTLE_WQ | CASTLE_BK | CASTLE_BQ) == 15);
    CHECK((15 & CASTLE_BK) != 0);          /* 15에는 흑 킹사이드 비트가 있다 */
    CHECK((3 & CASTLE_BK) == 0);           /* 3에는 없다 */
    CHECK((15 & ~CASTLE_WK) == 14);        /* 백 킹사이드 비트만 끄기 */
    CHECK(make_piece(BLACK, QUEEN) == (QUEEN | (BLACK << 3)));
}

static void test_square_from_str(void)
{
    CHECK(square_from_str("a8") == 0);
    CHECK(square_from_str("h8") == 7);
    CHECK(square_from_str("a1") == 56);
    CHECK(square_from_str("h1") == 63);
    CHECK(square_from_str("e3") == 44);
    CHECK(square_from_str("d6") == 19);
    CHECK(square_from_str("i3") == SQ_NONE);   /* 열은 a~h */
    CHECK(square_from_str("a9") == SQ_NONE);   /* 행은 1~8 */
    CHECK(square_from_str("a0") == SQ_NONE);
    CHECK(square_from_str("E3") == SQ_NONE);   /* 대문자 아님 */
    CHECK(square_from_str("e")  == SQ_NONE);   /* 글자 부족 */
    CHECK(square_from_str("")   == SQ_NONE);
}

static void test_square_to_str(void)
{
    char s[3];
    square_to_str(0, s);  CHECK(strcmp(s, "a8") == 0);
    square_to_str(63, s); CHECK(strcmp(s, "h1") == 0);
    square_to_str(44, s); CHECK(strcmp(s, "e3") == 0);
    square_to_str(19, s); CHECK(strcmp(s, "d6") == 0);
}

static void test_castling_to_str(void)
{
    char s[5];
    castling_to_str(0, s);                        CHECK(strcmp(s, "-") == 0);
    castling_to_str(15, s);                       CHECK(strcmp(s, "KQkq") == 0);
    castling_to_str(CASTLE_WK | CASTLE_BQ, s);    CHECK(strcmp(s, "Kq") == 0);
    castling_to_str(CASTLE_BK, s);                CHECK(strcmp(s, "k") == 0);
    castling_to_str(CASTLE_WQ | CASTLE_BK, s);    CHECK(strcmp(s, "Qk") == 0);
}

static void test_clear_new_fields(void)
{
    Board b;
    b.castling = 7; b.ep_sq = 20; b.halfmove = 9; b.fullmove = 9;
    board_clear(&b);
    CHECK(b.castling == 0);
    CHECK(b.ep_sq == SQ_NONE);
    CHECK(b.halfmove == 0);
    CHECK(b.fullmove == 1);
}

static void test_fen_fields(void)
{
    Board b;

    CHECK(board_load_fen(&b, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1") == 1);
    CHECK(b.castling == 15);
    CHECK(b.ep_sq == SQ_NONE);
    CHECK(b.halfmove == 0);
    CHECK(b.fullmove == 1);

    /* 1.e4 직후: 흑 차례, 앙파상 칸 e3 */
    CHECK(board_load_fen(&b, "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1") == 1);
    CHECK(b.side == BLACK);
    CHECK(b.ep_sq == 44);

    /* 1.e4 e5 직후: 백 차례, 앙파상 칸 e6, 2수째 */
    CHECK(board_load_fen(&b, "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq e6 0 2") == 1);
    CHECK(b.ep_sq == 20);
    CHECK(b.fullmove == 2);

    /* 권리 일부, 두 자리 숫자 */
    CHECK(board_load_fen(&b, "r3k2r/8/8/8/8/8/8/R3K2R w Kq - 12 34") == 1);
    CHECK(b.castling == (CASTLE_WK | CASTLE_BQ));
    CHECK(b.halfmove == 12);
    CHECK(b.fullmove == 34);

    CHECK(board_load_fen(&b, "8/8/8/8/8/8/8/K6k b - - 99 150") == 1);
    CHECK(b.castling == 0);
    CHECK(b.halfmove == 99);
    CHECK(b.fullmove == 150);

    /* ⑤⑥ 생략 → 0, 1 */
    CHECK(board_load_fen(&b, "8/8/8/8/8/8/8/K6k w - -") == 1);
    CHECK(b.halfmove == 0);
    CHECK(b.fullmove == 1);

    /* 다시 읽으면 이전 값이 남지 않아야 한다 */
    board_load_fen(&b, "r3k2r/8/8/8/8/8/8/R3K2R w Kq - 12 34");
    CHECK(board_load_fen(&b, "8/8/8/8/8/8/8/K6k w - -") == 1);
    CHECK(b.castling == 0);
    CHECK(b.halfmove == 0);
}

static void test_fen_invalid(void)
{
    Board b;
    CHECK(board_load_fen(&b, "8/8/8/8/8/8/8/K6k w") == 0);           /* 캐슬링 칸 없음 */
    CHECK(board_load_fen(&b, "8/8/8/8/8/8/8/K6k w KX - 0 1") == 0);  /* 모르는 글자 */
    CHECK(board_load_fen(&b, "8/8/8/8/8/8/8/K6k w KK - 0 1") == 0);  /* 같은 권리 두 번 */
    CHECK(board_load_fen(&b, "8/8/8/8/8/8/8/K6k w - z3 0 1") == 0);  /* 없는 칸 */
    CHECK(board_load_fen(&b, "8/8/8/8/8/8/8/K6k w - e4 0 1") == 0);  /* 백 차례면 앙파상 칸은 6행 */
    CHECK(board_load_fen(&b, "8/8/8/8/8/8/8/K6k b - e6 0 1") == 0);  /* 흑 차례면 3행 */
    CHECK(board_load_fen(&b, "8/8/8/8/8/8/8/K6k w - - x 1") == 0);   /* 숫자가 아님 */
    CHECK(board_load_fen(&b, "8/8/8/8/8/8/8/K6k w - - 0 0") == 0);   /* 수 번호는 1부터 */
    CHECK(board_load_fen(&b, "8/8/8/8/8/8/8/K6k w - - -5 1") == 0);  /* 음수 */
}

int main(void)
{
    test_bits();
    test_square_from_str();
    test_square_to_str();
    test_castling_to_str();
    test_clear_new_fields();
    test_fen_fields();
    test_fen_invalid();

    printf("\n결과: %d개 통과, %d개 실패\n\n", passed, failed);

    Board b;
    if (board_load_fen(&b, "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w Kq e6 3 2")) {
        printf("board_print 확인:\n");
        board_print(&b);
    }
    return failed == 0 ? 0 : 1;
}
