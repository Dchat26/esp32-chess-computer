/* test_board.c — 01단계 채점기
 *
 * 빌드와 실행 (c 폴더에서):
 *   gcc -std=c11 -Wall -Wextra -g -Iengine engine/board.c tests/test_board.c -o test_board
 *   ./test_board
 *
 * 이 파일은 고치지 않는다. 모든 항목이 PASS가 될 때까지 board.c를 고친다. */
#include <stdio.h>
#include "board.h"

static int passed = 0, failed = 0;

/* 매크로: 컴파일 전에 글자 그대로 바꿔 넣는 "코드 틀".
 * #cond 는 조건식을 문자열로 바꿔서, 실패한 식을 그대로 보여 준다.     */
#define CHECK(cond)                                                    \
    do {                                                               \
        if (cond) passed++;                                            \
        else { failed++; printf("  FAIL  %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

static void test_clear(void)
{
    Board b;
    b.sq[10] = 5; b.side = BLACK;          /* 일부러 값을 넣어 둔 뒤 */
    board_clear(&b);
    int all_empty = 1;
    for (int i = 0; i < 64; i++)
        if (b.sq[i] != EMPTY) all_empty = 0;
    CHECK(all_empty);
    CHECK(b.side == WHITE);
}

static void test_piece_to_char(void)
{
    CHECK(piece_to_char(EMPTY) == '.');
    CHECK(piece_to_char(make_piece(WHITE, PAWN))   == 'P');
    CHECK(piece_to_char(make_piece(WHITE, KNIGHT)) == 'N');
    CHECK(piece_to_char(make_piece(WHITE, BISHOP)) == 'B');
    CHECK(piece_to_char(make_piece(WHITE, ROOK))   == 'R');
    CHECK(piece_to_char(make_piece(WHITE, QUEEN))  == 'Q');
    CHECK(piece_to_char(make_piece(WHITE, KING))   == 'K');
    CHECK(piece_to_char(make_piece(BLACK, PAWN))   == 'p');
    CHECK(piece_to_char(make_piece(BLACK, KNIGHT)) == 'n');
    CHECK(piece_to_char(make_piece(BLACK, QUEEN))  == 'q');
    CHECK(piece_to_char(make_piece(BLACK, KING))   == 'k');
}

static void test_start_position(void)
{
    Board b;
    int ok = board_load_fen(&b, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    CHECK(ok == 1);
    CHECK(b.sq[0]  == make_piece(BLACK, ROOK));     /* a8 */
    CHECK(b.sq[3]  == make_piece(BLACK, QUEEN));    /* d8 */
    CHECK(b.sq[4]  == make_piece(BLACK, KING));     /* e8 */
    CHECK(b.sq[8]  == make_piece(BLACK, PAWN));     /* a7 */
    CHECK(b.sq[15] == make_piece(BLACK, PAWN));     /* h7 */
    CHECK(b.sq[48] == make_piece(WHITE, PAWN));     /* a2 */
    CHECK(b.sq[57] == make_piece(WHITE, KNIGHT));   /* b1 */
    CHECK(b.sq[60] == make_piece(WHITE, KING));     /* e1 */
    CHECK(b.sq[63] == make_piece(WHITE, ROOK));     /* h1 */
    int middle_empty = 1;
    for (int i = 16; i < 48; i++)
        if (b.sq[i] != EMPTY) middle_empty = 0;
    CHECK(middle_empty);                            /* 3~6행은 비어 있어야 함 */
    CHECK(b.side == WHITE);
}

static void test_kiwipete(void)
{
    /* 숫자(빈칸 개수)와 기물이 섞인 복잡한 국면 */
    Board b;
    int ok = board_load_fen(&b, "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    CHECK(ok == 1);
    CHECK(b.sq[0]  == make_piece(BLACK, ROOK));     /* a8 */
    CHECK(b.sq[1]  == EMPTY);                       /* b8 */
    CHECK(b.sq[4]  == make_piece(BLACK, KING));     /* e8 */
    CHECK(b.sq[7]  == make_piece(BLACK, ROOK));     /* h8 */
    CHECK(b.sq[9]  == EMPTY);                       /* b7 */
    CHECK(b.sq[12] == make_piece(BLACK, QUEEN));    /* e7 */
    CHECK(b.sq[14] == make_piece(BLACK, BISHOP));   /* g7 */
    CHECK(b.sq[15] == EMPTY);                       /* h7 */
    CHECK(b.sq[27] == make_piece(WHITE, PAWN));     /* d5 */
    CHECK(b.sq[28] == make_piece(WHITE, KNIGHT));   /* e5 */
    CHECK(b.sq[45] == make_piece(WHITE, QUEEN));    /* f3 */
    CHECK(b.sq[47] == make_piece(BLACK, PAWN));     /* h3 */
}

static void test_side_and_reload(void)
{
    Board b;
    board_load_fen(&b, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    int ok = board_load_fen(&b, "8/8/8/8/8/8/8/K6k b - - 0 1");   /* 다시 불러오기 */
    CHECK(ok == 1);
    CHECK(b.side == BLACK);
    CHECK(b.sq[56] == make_piece(WHITE, KING));     /* a1 */
    CHECK(b.sq[63] == make_piece(BLACK, KING));     /* h1 */
    CHECK(b.sq[0]  == EMPTY);                       /* 이전 국면의 룩이 남아 있으면 안 됨 */
    CHECK(b.sq[52] == EMPTY);                       /* 이전 국면의 폰이 남아 있으면 안 됨 */
}

static void test_invalid(void)
{
    Board b;
    CHECK(board_load_fen(&b, "rnbqkbnrr/8/8/8/8/8/8/8 w - - 0 1") == 0);   /* 한 줄에 9칸 */
    CHECK(board_load_fen(&b, "9/8/8/8/8/8/8/8 w - - 0 1") == 0);           /* 빈칸 9개 */
    CHECK(board_load_fen(&b, "7/8/8/8/8/8/8/8 w - - 0 1") == 0);           /* 한 줄에 7칸 */
    CHECK(board_load_fen(&b, "8/8/8/8/8/8/8 w - - 0 1") == 0);             /* 7줄뿐 */
    CHECK(board_load_fen(&b, "8/8/8/8/8/8/8/8/8 w - - 0 1") == 0);         /* 9줄 */
    CHECK(board_load_fen(&b, "8/8/8/8/x7/8/8/8 w - - 0 1") == 0);          /* 모르는 글자 */
    CHECK(board_load_fen(&b, "8/8/8/8/8/8/8/8 x - - 0 1") == 0);           /* 차례가 w/b가 아님 */
    CHECK(board_load_fen(&b, "8/8/8/8/8/8/8/8") == 0);                     /* 차례 정보 없음 */
}

int main(void)
{
    test_clear();
    test_piece_to_char();
    test_start_position();
    test_kiwipete();
    test_side_and_reload();
    test_invalid();

    printf("\n결과: %d개 통과, %d개 실패\n\n", passed, failed);

    Board b;
    if (board_load_fen(&b, "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1")) {
        printf("board_print 확인 (Kiwipete):\n");
        board_print(&b);
    }
    return failed == 0 ? 0 : 1;
}
