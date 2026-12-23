/* movegen.c — 03단계: 직접 채워 넣을 파일 */
#include "movegen.h"

/* ── 방향 표 (코테의 dx, dy와 같은 것) ───────────────────────────
 * row는 아래로 갈수록(8행 → 1행) 커지고, col은 오른쪽으로 갈수록 커진다.
 * 이 표들은 직접 채운다.                                             */

/* TODO: 나이트 8방향 */
static const int KNIGHT_DR[8] = { -2, -1, -2, -1, 2, 1, 2, 1};
static const int KNIGHT_DC[8] = { 1, 2, -1, -2, 1, 2, -1, -2};

/* TODO: 킹 8방향 (상하좌우 + 대각선) */
static const int KING_DR[8] = { -1, 0, 1, 0, -1, -1, 1, 1};
static const int KING_DC[8] = { 0, 1, 0, -1, 1, -1, 1, -1};

/* TODO: 룩 4방향 (상하좌우), 비숍 4방향 (대각선) */
static const int ROOK_DR[4]   = { -1, 0, 1, 0 };
static const int ROOK_DC[4]   = { 0, 1, 0, -1 };
static const int BISHOP_DR[4] = { -1, -1, 1, 1 };
static const int BISHOP_DC[4] = { 1, -1, 1, -1 };

void movelist_add(MoveList *list, int from, int to)
{
    /* TODO */
    if (list->count < MAX_MOVES) {
        list->moves[list->count].from = from;
        list->moves[list->count].to = to;
        list->count++;
    }
}

void gen_knight_moves(const Board *b, int sq, MoveList *list)
{
    /* TODO: 8방향 각각에 대해
     *   1) 도착 칸의 row, col 계산
     *   2) 판 밖이면 건너뛰기
     *   3) 내 말이 있으면 건너뛰기 (빈칸이거나 상대 말이면 추가)          */
    (void)b; (void)sq; (void)list;
}

void gen_king_moves(const Board *b, int sq, MoveList *list)
{
    /* TODO: 나이트와 같은 방식, 방향 표만 다름 */
    (void)b; (void)sq; (void)list;
}

void gen_slider_moves(const Board *b, int sq,
                      const int dr[], const int dc[], int ndir,
                      MoveList *list)
{
    /* TODO: 방향마다 한 칸씩 계속 나아가며
     *   빈칸이면 추가하고 계속, 상대 말이면 추가하고 멈춤,
     *   내 말이거나 판 밖이면 멈춤                                       */
    (void)b; (void)sq; (void)dr; (void)dc; (void)ndir; (void)list;
}

void gen_pawn_moves(const Board *b, int sq, MoveList *list)
{
    /* TODO: 백은 row가 줄어드는 쪽(위), 흑은 row가 커지는 쪽(아래)으로 전진
     *   1) 앞 칸이 비었으면 한 칸 전진
     *   2) 시작 행(백 row 6, 흑 row 1)이고 앞 두 칸이 다 비었으면 두 칸 전진
     *   3) 앞 대각선 두 칸에 상대 말이 있으면 잡기                       */
    (void)b; (void)sq; (void)list;
}

void generate_moves(const Board *b, MoveList *list)
{
    /* TODO: list를 비우고, 64칸을 돌며 둘 차례인 쪽의 말이면
     *       종류에 맞는 gen_* 함수를 부른다 (switch).
     *       퀸 = 룩 방향 + 비숍 방향                                     */
    (void)b; (void)list;
}

void move_to_str(Move m, char out[5])
{
    /* TODO: square_to_str을 재사용해서 "e2" + "e4" → "e2e4" */
    (void)m;
    out[0] = '\0';
}
