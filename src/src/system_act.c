/*
====================================================================================================

    system_act.c -- the script of the system's actor, as the compiler for scripts has put it out

    CreateSystemActor makes the actor. How an instruction is built stands in act_func.c.

====================================================================================================
*/
#include "common.h"

char *system_act_str[] = { NULL };    // its texts: none

int system_act[] = {
    0x00000213, -2,      // act_pushi
    0x0100011D,          // act_set_id: ACTOR_ID_SYSTEM
    0x00000213, 1,       // act_pushi: a flag of the actor
    0x00000213, 512,     // act_pushi: act_freeze_world leaves it alone
    0x0200018D,          // act_flg_on
    0x00000213, 0,       // act_pushi: a flag of the game
    0x00000213, 1154,    // act_pushi
    0x0200018D,          // act_flg_on
    0x00030100           // act_end
};
