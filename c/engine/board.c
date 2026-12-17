/* board.c — 01~02단계: 직접 채워 넣을 파일
 *
 * TODO 부분을 직접 구현한다. 함수 이름과 매개변수는 바꾸지 말 것
 * (테스트 코드가 이 이름으로 호출한다).                               */
#include <stdio.h>
#include "board.h"

void board_clear(Board* b)
{
    /* TODO: 64칸을 모두 EMPTY로, 둘 차례를 WHITE로 */
    for (int i = 0; i < 64; i++) {
        b->sq[i] = EMPTY;
    }
    b->side = WHITE;
    /* TODO(02): castling = 0, ep_sq = SQ_NONE, halfmove = 0, fullmove = 1 */
}

char piece_to_char(int piece)
{
    /* TODO: EMPTY면 '.', 아니면 종류에 맞는 문자. 흑이면 소문자로
     * 힌트: 문자열도 배열이다.  "?PNBRQK"[2] 는 'N' 이다.               */
    if (piece == EMPTY) return '.';

    if (color_of(piece) == WHITE) {
        return "?PNBRQK"[type_of(piece)];
    }
    return "?PNBRQK"[type_of(piece)] + ('a' - 'A');
}

int board_load_fen(Board* b, const char* fen)
{
    /* TODO: 1) board_clear로 비우기
     *       2) 기물 배치 부분을 한 글자씩 읽기 (공백을 만나면 끝)
     *       3) 공백 다음 글자로 둘 차례 정하기 ('w' 또는 'b')
     *       4) 형식이 틀리면 0, 정상이면 1 반환                          */
    board_clear(b);

    const char* p = fen;
    int j = 0;                          /* 지금 채울 칸 번호 (0 = a8) */
    int row = 0;                        /* 지금 읽는 행 (0 = 8행, 7 = 1행) */

    while (*p != '\0' && *p != ' ') {   /* 공백 또는 문자열 끝에서 멈춤 */
        char c = *p;
        int row_end = (row + 1) * 8;    /* 이 행의 마지막 칸 다음 번호 (8, 16, ... 64) */

        if (c == '/') {
            /* 한 행이 정확히 8칸이어야 다음 행으로 넘어갈 수 있다 */
            if (j != row_end) return 0;
            row++;
        }
        else if ('1' <= c && c <= '8') {
            /* 빈칸 n개: 이 행을 넘어가면 안 된다 */
            j += c - '0';
            if (j > row_end) return 0;
        }
        else {
            /* 기물: 놓기 전에 이 행에 자리가 남았는지 확인 */
            if (j >= row_end) return 0;

            const char* st = "?PNBRQK";
            int found = 0;
            for (int i = PAWN; i <= KING; i++) {
                if (st[i] == c) {
                    b->sq[j++] = make_piece(WHITE, i);
                    found = 1;
                    break;
                }

                if (st[i] + ('a' - 'A') == c) {
                    b->sq[j++] = make_piece(BLACK, i);
                    found = 1;
                    break;
                }
            }
            if (!found) return 0;       /* 모르는 글자 (x, 9 등) */
        }
        p++;
    }
    /* 8개 행을 모두 읽었고(마지막 행 번호 7), 64칸이 정확히 채워졌어야 한다 */
    if (row != 7 || j != 64 || *p != ' ') return 0;

    /* 여기서 *p는 공백 → 한 칸 더 가서 'w' / 'b' 확인 */
    p++;
    if (*p == 'w') b->side = WHITE;
    else if (*p == 'b') b->side = BLACK;
    else return 0;

    /* TODO(02): ③ 캐슬링  ④ 앙파상 칸  ⑤ 50수 카운터  ⑥ 수 번호 읽기
     *           ⑤⑥이 없으면(문자열 끝) 그대로 성공                     */

    return 1;
}

void board_print(const Board* b)
{
    /* TODO: README의 "출력 예"와 같은 모양으로 출력 */
    for (int i = 0; i < 8; i++) {
        printf("%d ", 8 - i);
        for (int j = 0; j < 8; j++) {
            printf("%c ", piece_to_char(b->sq[make_sq(i, j)]));
        }
        printf("\n");
    }
    printf("  a b c d e f g h\n");
    printf("%s to move\n", b->side == WHITE ? "white" : "black");
    /* TODO(02): "castling Kq  ep e6  halfmove 3  fullmove 2" 한 줄 추가 */
}

/* ── 02단계 ─────────────────────────────────────────────────────── */

int square_from_str(const char *s)
{
    /* TODO: "e3" → 44. 첫 글자는 'a'~'h', 둘째 글자는 '1'~'8'이 아니면 SQ_NONE */
    (void)s;
    return SQ_NONE;
}

void square_to_str(int sq, char out[3])
{
    /* TODO: 44 → "e3". 마지막에 '\0'을 꼭 넣는다 */
    (void)sq;
    out[0] = '\0';
}

void castling_to_str(int rights, char out[5])
{
    /* TODO: 켜진 비트마다 K Q k q 순서로 글자를 붙이고, 하나도 없으면 "-" */
    (void)rights;
    out[0] = '\0';
}
