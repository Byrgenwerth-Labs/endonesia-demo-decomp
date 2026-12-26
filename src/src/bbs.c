/*
====================================================================================================

    bbs.c -- which articles stand on the message board, and in which order

    GAME_WORK.bbs_array has the numbers of the articles in bbs_db, an answer directly below what it
    answers, and -1 behind the last one. The scripts submit articles, which wait in a queue until
    flush_bbs puts them on the board.

====================================================================================================
*/
#include "common.h"

static short bbs_que[BBS_MAX];
static int que_index;

/*
================
InitBBS

The board has four articles from the start.
================
*/
void InitBBS(short *array)
{
    int i;

    que_index = 0;
    for (i = 0; i < BBS_MAX; i++) {
        array[i] = -1;
    }
    array[0] = 0;
    array[1] = 1;
    array[2] = 2;
    array[3] = 3;
    for (i = 0; i < BBS_MAX; i++) {
        bbs_que[i] = -1;
    }
}

/*
================
submit
================
*/
void submit(int no)
{
    ASSERT(que_index<BBS_MAX, 31);
    bbs_que[que_index] = no;
    que_index++;
}

/*
================
add_bbs

Puts an article into a place of the board. Those from there on move down, the last one falls off.
================
*/
static void add_bbs(short *array, int index, int no)
{
    int i;

    for (i = BBS_MAX - 1; i > index; i--) {
        array[i] = array[i - 1];
    }
    array[index] = no;
}

/*
================
add_bbs_bottom
================
*/
static void add_bbs_bottom(short *array, short no)
{
    int i;

    for (i = 0; i < BBS_MAX; i++) {
        if (array[i] == -1) {
            array[i] = no;
            return;
        }
    }
}

/*
================
search

The place of an article on the board, or -1.
================
*/
static int search(short *array, int no)
{
    int i;

    for (i = 0; i < BBS_MAX; i++) {
        if ((array[i] & BBS_NO) == no) {
            return i;
        }
    }
    return -1;
}

/*
================
check

Is the article on the board?
================
*/
static int check(short *array, int no)
{
    int i;

    for (i = 0; i < BBS_MAX; i++) {
        if ((array[i] & BBS_NO) == no) {
            return TRUE;
        }
    }
    return FALSE;
}

/*
================
flush_bbs

Puts the submitted articles on the board: first those that begin a subject, at the bottom, then the answers, each directly below its article.
================
*/
void flush_bbs(short *array)
{
    int i;
    int j;

    for (i = j = 0; i < que_index; i++) {
        if (!check(array, bbs_que[i])) {
            j++;
        }
    }
    if (j == 0) {
        for (i = 0; i < BBS_MAX; i++) {
            bbs_que[i] = -1;
        }
        que_index = 0;
        return;
    }

    for (i = 0; i < BBS_MAX; i++) {
        if (array[i] != -1) {
            array[i] &= BBS_NO;
        }
    }

    for (i = 0; i < que_index; i++) {
        if (check(array, bbs_que[i])) {
            continue;
        }
        if (bbs_db[bbs_que[i]].parent < 0) {
            add_bbs_bottom(array, bbs_que[i] | BBS_NEW);
        }
    }

    for (i = 0; i < que_index; i++) {
        if (check(array, bbs_que[i])) {
            continue;
        }
        if (bbs_db[bbs_que[i]].parent >= 0) {
            scePrintf("child=%d,parent=%d\n", bbs_que[i], bbs_db[bbs_que[i]].parent);
            j = search(array, bbs_db[bbs_que[i]].parent);
            scePrintf("index=%d\n", j);
            if (j >= 0) {
                add_bbs(array, j + 1, bbs_que[i] | BBS_NEW);
            }
        }
    }

    for (i = 0; i < BBS_MAX; i++) {
        bbs_que[i] = -1;
    }
    que_index = 0;
}
