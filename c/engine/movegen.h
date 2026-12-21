/* movegen.h — 수 생성 (03단계)
 *
 * "수(move)"는 출발 칸과 도착 칸으로 표현한다.
 * 이 단계에서는 말의 기본 움직임만 만든다.
 *   - 나이트, 킹, 룩, 비숍, 퀸
 *   - 폰: 한 칸 전진, 처음 두 칸 전진, 대각선 잡기
 * 캐슬링, 앙파상, 프로모션, "내 킹이 체크에 남는 수 제외"는 06단계에서 한다.
 * (이렇게 규칙만 지킨 수를 pseudo-legal(유사 합법) 수라고 부른다.)       */
#ifndef MOVEGEN_H
#define MOVEGEN_H

#include "board.h"

/* ── 수 하나 ─────────────────────────────────────────────────── */
typedef struct {
    int from;   /* 출발 칸 (0~63) */
    int to;     /* 도착 칸 (0~63) */
} Move;

/* ── 수 목록 ─────────────────────────────────────────────────────
 * 한 국면에서 가능한 수는 많아야 218개라서 256칸 배열이면 충분하다.
 * malloc 같은 동적 할당 없이, 개수(count)와 함께 고정 배열을 쓴다.     */
#define MAX_MOVES 256

typedef struct {
    Move moves[MAX_MOVES];
    int  count;
} MoveList;

/* ── 03단계에서 직접 구현할 함수 ──────────────────────────────── */

/* 목록에 수 하나 추가 (count가 MAX_MOVES를 넘지 않게) */
void movelist_add(MoveList *list, int from, int to);

/* sq에 있는 나이트 / 킹의 수를 list에 추가 */
void gen_knight_moves(const Board *b, int sq, MoveList *list);
void gen_king_moves(const Board *b, int sq, MoveList *list);

/* sq에 있는 슬라이딩 말(룩·비숍·퀸)의 수를 list에 추가.
 * dr[i], dc[i]: i번째 방향의 행·열 변화, ndir: 방향 개수              */
void gen_slider_moves(const Board *b, int sq,
                      const int dr[], const int dc[], int ndir,
                      MoveList *list);

/* sq에 있는 폰의 수를 list에 추가 (전진 1칸, 처음 2칸, 대각선 잡기) */
void gen_pawn_moves(const Board *b, int sq, MoveList *list);

/* 둘 차례인 쪽의 모든 수를 list에 담는다 (list는 비우고 시작) */
void generate_moves(const Board *b, MoveList *list);

/* 수 → 문자열 "e2e4" (out은 5칸 이상) */
void move_to_str(Move m, char out[5]);

#endif /* MOVEGEN_H */
