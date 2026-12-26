// sd_sys.c -- the sound system as a whole: start and end of a game

#include "common.h"

/*
================
Sys_Branch

The part of SD_Call for the codes 0xFnn.
================
*/
int Sys_Branch(u_int pFuncCode)
{
    switch (pFuncCode) {
    case 0x00F02:
        IOP_Call(0x1000006, 0);
        break;
    case 0x20F03:
        gRpcHD->code = SDCD[0];
        gRpcHD->opt0 = SDCD[1];
        IOP_Call(0x2000004, 0);
        break;
    case 0x00F05:
        IOP_Call(0x2000005, 0);
        break;
    case 0x00F06:
        IOP_Call(0x2000006, 0);
        break;
    default:
        scePrintf("<Sys_Branch(0x%08x)> ERROR . Unknown FuncCode\n", pFuncCode);
        break;
    }
    return 0;
}

/*
================
SD_Game_ReStart

Only reports that it was called.
================
*/
void SD_Game_ReStart(void)
{
    scePrintf("\e[36m<SD_Game_ReStart>\e[0m\n");
}

/*
================
SD_GameStart

Silences everything, and starts the music that follows the player's feelings.
================
*/
void SD_GameStart(void)
{
    scePrintf("\e[36m<SD_GameStart>\e[0m\n");
    SE_Init();
    Seq_Reset();
    Emo_Reset();
    File_Reset();
    IOP_Call(0x1000004, 0);
    Emo_Start();
}

/*
================
SD_GameOver
================
*/
void SD_GameOver(void)
{
    scePrintf("\e[36m<SD_GameOver>\e[0m\n");
    SE_Init();
    Seq_Reset();
    Emo_Reset();
    File_Reset();
    IOP_Call(0x1000004, 0);
}
