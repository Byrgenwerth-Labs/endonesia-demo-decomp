// kj_sdat.c -- what sleep does to the player's feelings, for each of the three kinds of sleep

#include "common.h"

/*
KJ_SleepEvent (kj_sys.cc) takes one of these by pGameWork->sleep_type and goes through all feelings in the order of
kj_dat.c. A feeling with 1 in the first list gets its def_value back. The others change by the number in the second list
for each minute of sleep: Manpuku (0, how full), Suimin (1, how sleepy) and Life (21).
*/

static SLEEP_EVT_DATA Sleep_Data_0 = {
    { 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 },
    {
        -0.3f, -0.25f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 1.06f
    }
};
static SLEEP_EVT_DATA Sleep_Data_1 = {
    { 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 },
    {
        -0.3f, -1.06f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.39f
    }
};
static SLEEP_EVT_DATA Sleep_Data_2 = {
    { 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 },
    {
        -0.03f, -2.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 1.06f
    }
};
SLEEP_EVT_DATA *Sleep_Data[] = { &Sleep_Data_0, &Sleep_Data_1, &Sleep_Data_2 };
