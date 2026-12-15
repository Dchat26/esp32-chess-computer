/* board.c — 01단계: 직접 채워 넣을 파일
 *
 * TODO 부분을 직접 구현한다. 함수 이름과 매개변수는 바꾸지 말 것
 * (테스트 코드가 이 이름으로 호출한다).                               */
#include <stdio.h>
#include "board.h"

void board_clear(Board *b)
{
    /* TODO: 64칸을 모두 EMPTY로, 둘 차례를 WHITE로 */
}

char piece_to_char(int piece)
{
    /* TODO: EMPTY면 '.', 아니면 종류에 맞는 문자. 흑이면 소문자로
     * 힌트: 문자열도 배열이다.  "?PNBRQK"[2] 는 'N' 이다.               */
    return '?';
}

int board_load_fen(Board *b, const char *fen)
{
    /* TODO: 1) board_clear로 비우기
     *       2) 기물 배치 부분을 한 글자씩 읽기 (공백을 만나면 끝)
     *       3) 공백 다음 글자로 둘 차례 정하기 ('w' 또는 'b')
     *       4) 형식이 틀리면 0, 정상이면 1 반환                          */
    return 0;
}

void board_print(const Board *b)
{
    /* TODO: README의 "출력 예"와 같은 모양으로 출력 */
}
