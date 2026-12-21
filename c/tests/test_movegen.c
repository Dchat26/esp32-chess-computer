/* test_movegen.c — 03단계 채점기
 *
 * 빌드와 실행 (c 폴더에서):
 *   gcc -std=c11 -Wall -Wextra -g -Iengine engine/board.c engine/movegen.c tests/test_movegen.c -o test_movegen
 *   ./test_movegen
 *
 * 수의 개수는 C++ 버전 엔진(검증 완료)의 결과와 대조한 값이다.          */
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "movegen.h"

static int passed = 0, failed = 0;

#define CHECK(cond)                                                    \
    do {                                                               \
        if (cond) passed++;                                            \
        else { failed++; printf("  FAIL  %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

/* list에 "e2e4" 같은 수가 있으면 1 */
static int has_move(const MoveList *list, const char *s)
{
    for (int i = 0; i < list->count; i++) {
        char buf[5];
        move_to_str(list->moves[i], buf);
        if (strcmp(buf, s) == 0) return 1;
    }
    return 0;
}

/* FEN을 읽고 한 칸의 수만 만들어 개수를 돌려준다 */
typedef void (*GenFn)(const Board *, int, MoveList *);   /* 함수 포인터 (09단계에서 자세히) */

static int count_one(const char *fen, const char *square, GenFn gen)
{
    Board b;
    MoveList list;
    list.count = 0;
    if (!board_load_fen(&b, fen)) return -1;
    gen(&b, square_from_str(square), &list);
    return list.count;
}

static void test_movelist_and_str(void)
{
    MoveList list;
    list.count = 0;
    movelist_add(&list, 52, 36);                 /* e2 → e4 */
    CHECK(list.count == 1);
    CHECK(list.moves[0].from == 52 && list.moves[0].to == 36);

    char s[5];
    move_to_str(list.moves[0], s);
    CHECK(strcmp(s, "e2e4") == 0);
    Move m = { 6, 21 };                          /* g8 → f6 */
    move_to_str(m, s);
    CHECK(strcmp(s, "g8f6") == 0);

    list.count = MAX_MOVES;                      /* 가득 찬 목록 */
    movelist_add(&list, 0, 1);
    CHECK(list.count == MAX_MOVES);              /* 넘치면 안 된다 */
}

static void test_knight(void)
{
    CHECK(count_one("8/8/8/8/3N4/8/8/8 w - - 0 1", "d4", gen_knight_moves) == 8);   /* 가운데 */
    CHECK(count_one("8/8/8/8/8/8/8/N7 w - - 0 1",  "a1", gen_knight_moves) == 2);   /* 구석 */
    CHECK(count_one("8/8/8/8/8/8/8/7N w - - 0 1",  "h1", gen_knight_moves) == 2);
    CHECK(count_one("N7/8/8/8/8/8/8/8 w - - 0 1",  "a8", gen_knight_moves) == 2);
    CHECK(count_one("8/8/8/8/8/8/6N1/8 w - - 0 1", "g2", gen_knight_moves) == 4);
    /* 내 말이 있는 칸은 못 가고, 상대 말은 잡을 수 있다 */
    CHECK(count_one("8/8/2P1p3/8/3N4/8/8/8 w - - 0 1", "d4", gen_knight_moves) == 7);
    CHECK(count_one("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", "b1", gen_knight_moves) == 2);
}

static void test_king(void)
{
    CHECK(count_one("8/8/8/8/4K3/8/8/8 w - - 0 1", "e4", gen_king_moves) == 8);
    CHECK(count_one("8/8/8/8/8/8/8/K7 w - - 0 1",  "a1", gen_king_moves) == 3);
    CHECK(count_one("7K/8/8/8/8/8/8/8 w - - 0 1",  "h8", gen_king_moves) == 3);
    CHECK(count_one("8/8/8/8/8/8/8/4K3 w - - 0 1", "e1", gen_king_moves) == 5);
    CHECK(count_one("8/8/8/3Pp3/4K3/8/8/8 w - - 0 1", "e4", gen_king_moves) == 7);   /* 내 폰 d5 제외, e5 잡기 */
}

static void test_sliders(void)
{
    static const int RDR[4] = { -1, 1, 0, 0 }, RDC[4] = { 0, 0, -1, 1 };
    static const int BDR[4] = { -1, -1, 1, 1 }, BDC[4] = { -1, 1, -1, 1 };
    Board b;
    MoveList list;

    board_load_fen(&b, "8/8/8/8/3R4/8/8/8 w - - 0 1");
    list.count = 0; gen_slider_moves(&b, square_from_str("d4"), RDR, RDC, 4, &list);
    CHECK(list.count == 14);                                  /* 빈 판의 룩 */

    board_load_fen(&b, "8/8/8/8/8/8/8/R7 w - - 0 1");
    list.count = 0; gen_slider_moves(&b, square_from_str("a1"), RDR, RDC, 4, &list);
    CHECK(list.count == 14);

    board_load_fen(&b, "8/8/8/8/3B4/8/8/8 w - - 0 1");
    list.count = 0; gen_slider_moves(&b, square_from_str("d4"), BDR, BDC, 4, &list);
    CHECK(list.count == 13);                                  /* 빈 판의 비숍 */

    board_load_fen(&b, "8/8/8/8/8/8/8/B7 w - - 0 1");
    list.count = 0; gen_slider_moves(&b, square_from_str("a1"), BDR, BDC, 4, &list);
    CHECK(list.count == 7);

    /* 막힘: 위 d5 상대 폰(잡고 멈춤), 왼쪽 b4 내 폰(c4까지) */
    board_load_fen(&b, "8/8/8/3p4/1P1R4/8/8/8 w - - 0 1");
    list.count = 0; gen_slider_moves(&b, square_from_str("d4"), RDR, RDC, 4, &list);
    CHECK(list.count == 9);
    CHECK(has_move(&list, "d4d5"));                           /* 잡기 */
    CHECK(!has_move(&list, "d4d6"));                          /* 잡은 뒤 계속 가면 안 됨 */
    CHECK(has_move(&list, "d4c4"));
    CHECK(!has_move(&list, "d4b4"));                          /* 내 말 칸 */
    CHECK(!has_move(&list, "d4a4"));                          /* 내 말 너머 */
}

static void test_pawn(void)
{
    CHECK(count_one("8/8/8/8/8/8/4P3/8 w - - 0 1", "e2", gen_pawn_moves) == 2);       /* e3, e4 */
    CHECK(count_one("8/8/8/8/8/4P3/8/8 w - - 0 1", "e3", gen_pawn_moves) == 1);       /* 시작 행 아님 */
    CHECK(count_one("8/8/8/8/8/4n3/4P3/8 w - - 0 1", "e2", gen_pawn_moves) == 0);     /* 바로 앞이 막힘 */
    CHECK(count_one("8/8/8/8/4n3/8/4P3/8 w - - 0 1", "e2", gen_pawn_moves) == 1);     /* 두 칸 앞만 막힘 */
    CHECK(count_one("8/8/8/3pnp2/4P3/8/8/8 w - - 0 1", "e4", gen_pawn_moves) == 2);   /* 앞 막힘, 대각선 잡기 2 */
    CHECK(count_one("8/8/8/3PnP2/4P3/8/8/8 w - - 0 1", "e4", gen_pawn_moves) == 0);   /* 대각선이 내 말 */
    CHECK(count_one("8/8/8/8/8/8/P7/8 w - - 0 1", "a2", gen_pawn_moves) == 2);         /* 가장자리 */
    CHECK(count_one("8/8/8/8/8/1p6/P7/8 w - - 0 1", "a2", gen_pawn_moves) == 3);       /* a3, a4, axb3 */

    /* 흑 폰은 반대 방향 */
    Board b;
    MoveList list;
    board_load_fen(&b, "8/4p3/8/8/8/8/8/8 b - - 0 1");
    list.count = 0; gen_pawn_moves(&b, square_from_str("e7"), &list);
    CHECK(list.count == 2);
    CHECK(has_move(&list, "e7e6"));
    CHECK(has_move(&list, "e7e5"));

    board_load_fen(&b, "8/8/8/4p3/3P1P2/8/8/8 b - - 0 1");
    list.count = 0; gen_pawn_moves(&b, square_from_str("e5"), &list);
    CHECK(list.count == 3);                                   /* e4, exd4, exf4 */
    CHECK(has_move(&list, "e5d4"));
    CHECK(has_move(&list, "e5f4"));
}

static void test_generate(void)
{
    Board b;
    MoveList list;

    board_load_fen(&b, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    list.count = 99;                                          /* 비우고 시작하는지 확인 */
    generate_moves(&b, &list);
    CHECK(list.count == 20);
    CHECK(has_move(&list, "e2e4"));
    CHECK(has_move(&list, "g1f3"));
    CHECK(!has_move(&list, "e7e5"));                          /* 상대 말의 수가 섞이면 안 됨 */

    board_load_fen(&b, "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1");
    generate_moves(&b, &list);
    CHECK(list.count == 20);
    CHECK(has_move(&list, "e7e5"));

    /* Kiwipete: 캐슬링 2개를 뺀 46개 (캐슬링은 06단계) */
    board_load_fen(&b, "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    generate_moves(&b, &list);
    CHECK(list.count == 46);
    CHECK(has_move(&list, "f3f6"));                           /* 퀸이 나이트 잡기 */
    CHECK(has_move(&list, "e5f7"));

    board_load_fen(&b, "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R b KQkq - 0 1");
    generate_moves(&b, &list);
    CHECK(list.count == 41);

    board_load_fen(&b, "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1");
    generate_moves(&b, &list);
    CHECK(list.count == 16);
}

int main(void)
{
    test_movelist_and_str();
    test_knight();
    test_king();
    test_sliders();
    test_pawn();
    test_generate();

    printf("\n결과: %d개 통과, %d개 실패\n\n", passed, failed);

    Board b;
    MoveList list;
    board_load_fen(&b, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    generate_moves(&b, &list);
    printf("시작 국면의 수 %d개:\n", list.count);
    for (int i = 0; i < list.count; i++) {
        char s[5];
        move_to_str(list.moves[i], s);
        printf("%s%s", s, (i + 1) % 10 == 0 ? "\n" : " ");
    }
    printf("\n");
    return failed == 0 ? 0 : 1;
}
