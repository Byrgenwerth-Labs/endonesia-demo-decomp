/*
====================================================================================================

    kanji_anm.c -- how the rows of a text are cut out of its picture

    A text is drawn like an actor, with an APD_DATA of its own. Its picture is 512 pixels wide, and each
    row is 24 pixels high: the animation n shows the row n, and has just this one pattern. InitText
    (util.c) and InitText2 (text.c) make a copy of apd_kanji for each text and put its picture into it.

====================================================================================================
*/
#include "common.h"

static PATTERN_OBJ pattern_obj0[] = { { 0, 256, -16, 0, 0, 512, 24, 0, 0, 0, 100, 100, 0, 0, 0, 100, 100 } };
static PATTERN_OBJ pattern_obj1[] = { { 0, 256, -16, 0, 24, 512, 48, 0, 0, 0, 100, 100, 0, 0, 0, 100, 100 } };
static PATTERN_OBJ pattern_obj2[] = { { 0, 256, -16, 0, 48, 512, 72, 0, 0, 0, 100, 100, 0, 0, 0, 100, 100 } };
static PATTERN_OBJ pattern_obj3[] = { { 0, 256, -16, 0, 72, 512, 96, 0, 0, 0, 100, 100, 0, 0, 0, 100, 100 } };
static PATTERN_OBJ pattern_obj4[] = { { 0, 256, -16, 0, 96, 512, 120, 0, 0, 0, 100, 100, 0, 0, 0, 100, 100 } };
static PATTERN_HEADER pattern_table[] = {
    { 1, pattern_obj0 },
    { 1, pattern_obj1 },
    { 1, pattern_obj2 },
    { 1, pattern_obj3 },
    { 1, pattern_obj4 }
};
static ANIME_TIMER anime_timer0[] = { { 0, 4 } };
static ANIME_TIMER anime_timer1[] = { { 1, 4 } };
static ANIME_TIMER anime_timer2[] = { { 2, 4 } };
static ANIME_TIMER anime_timer3[] = { { 3, 4 } };
static ANIME_TIMER anime_timer4[] = { { 4, 4 } };
static ANIME_HEADER anime_table[] = {
    { 1, 4, anime_timer0, 0, NULL },
    { 1, 4, anime_timer1, 0, NULL },
    { 1, 4, anime_timer2, 0, NULL },
    { 1, 4, anime_timer3, 0, NULL },
    { 1, 4, anime_timer4, 0, NULL }
};
APD_DATA apd_kanji = { 5, 5, pattern_table, anime_table, { NULL, 512, 24, 4, NULL, 0, NULL, 0 } };
