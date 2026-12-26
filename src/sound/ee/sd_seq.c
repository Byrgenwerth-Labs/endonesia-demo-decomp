// sd_seq.c -- music that the I/O processor plays from notes: one piece at a time, with a volume that can fade

#include "common.h"

static void Fade(int pStartVol, int pEndVol, int pTime);

#define VOL_MAX 200

static int gFadeCount;
static float gFadeVar;
static float gFadeVol;
static u_short gVol;
static u_short gSystemVol;

/*
================
Seq_Branch

The part of SD_Call for the codes 0x2nn.
================
*/
int Seq_Branch(u_int pFuncCode)
{
    int ret = 0;

    switch (pFuncCode) {
    case 0x10204:
        Seq_Play(SDCD[0], -1);
        break;
    case 0x10203:
        gRpcHD->code = SDCD[0];
        IOP_Call(0x300000C, 0);
        if (gRpcHD->code == 0xFF) {
            ret = -1;
        } else {
            ret = gRpcHD->code;
        }
        break;
    case 0x00205:
        IOP_Call(0x300000D, 0);
        ret = gRpcHD->code;
        break;
    case 0x00201:
        Seq_Stop();
        break;
    case 0x10206:
        Seq_SetVol(SDCD[0]);
        break;
    case 0x10207:
        Fade(0, 100, SDCD[0]);
        break;
    case 0x10208:
        Fade(100, 0, SDCD[0]);
        break;
    case 0x30202:
        Fade(SDCD[0], SDCD[1], SDCD[2]);
        break;
    case 0x1020A:
        gRpcHD->code = SDCD[0];
        IOP_Call(0x3000007, 0);
        break;
    case 0x1020E: {
        int ch = SDCD[0];

        if (ch < 1 || ch > 16) {
            break;
        }
        ch = (ch - 1) | 0x10000000;
        gRpcHD->code = ch;
        IOP_Call(0x3000005, 0);
        break;
    }
    case 0x1020F: {
        int ch = SDCD[0];

        if (ch < 1 || ch > 16) {
            break;
        }
        ch = ch - 1;
        gRpcHD->code = ch;
        IOP_Call(0x3000005, 0);
        break;
    }
    case 0x1020B:
        gRpcHD->code = SDCD[0];
        IOP_Call(0x3000010, 0);
        break;
    case 0x1020C:
        gRpcHD->code = SDCD[0];
        if (!sd_work->is_seq_play) {
            break;
        }
        IOP_Call(0x3000011, 0);
        break;
    case 0x2020D:
        if (SDCD[0] < 0 || SDCD[0] > 16) {
            scePrintf("<SEQ_CH_TRANSPOSE> ERROR Illegal Midi ch (%d)\n", SDCD[0]);
            break;
        }
        gRpcHD->code = SDCD[0] - 1;
        gRpcHD->opt0 = SDCD[1];
        IOP_Call(0x3000012, 0);
        break;
    case 0x00210:
        IOP_Call(0x300000A, 0);
        break;
    case 0x10211:
        if (sd_work->is_seq_play) {
            ret = sd_work->cur_seq_no == SDCD[0];
        }
        break;
    default:
        scePrintf("<SEQ_Branch(0x%08x)> ERROR Unknown FuncCode\n", pFuncCode);
        break;
    }
    return ret;
}

/*
================
Seq_VTask

Called once for every picture. When a piece has ended the music of the feelings may go on.
================
*/
void Seq_VTask(void)
{
    if (!sd_work->is_seq_play) {
        return;
    }
    IOP_Call(0x3000008, 0);
    if (gRpcHD->code == 0) {
        gVol = VOL_MAX;
        IOP_Call(0x3000013, 0);
        sd_work->is_seq_play = FALSE;
        Emo_PauseOff(EMO_PAUSE_SEQ);
        scePrintf("<SD:SEQ End>\n");
        return;
    }
    if (gFadeCount > 0) {
        gFadeVol += gFadeVar;
        Seq_SetVol(gFadeVol);
        gFadeCount--;
    }
}

/*
================
Seq_Reset
================
*/
void Seq_Reset(void)
{
    Seq_Stop();
    gFadeCount = 0;
    gSystemVol = VOL_MAX;
    gVol = VOL_MAX;
    IOP_Call(0x3000013, 0);
}

/*
================
Fade

Changes the volume evenly within pTime pictures. Seq_VTask does it.
================
*/
static void Fade(int pStartVol, int pEndVol, int pTime)
{
    float val;

    if (pStartVol > VOL_MAX || pEndVol > VOL_MAX) {
        scePrintf("<SD:SEQ Fade> ERROR Illegal value\n");
        return;
    }
    val = pEndVol - pStartVol;
    gFadeVar = val / pTime;
    gFadeCount = pTime;
    gFadeVol = pStartVol;
}

/*
================
Seq_SetVol

The volume of the piece, in percent of the system's volume.
================
*/
void Seq_SetVol(short pVol)
{
    float fv;
    float vol;

    if (pVol < 0) {
        vol = 0.0f;
    } else if (pVol >= VOL_MAX) {
        vol = VOL_MAX;
    } else {
        vol = pVol;
    }
    fv = vol / 100.0f * gSystemVol;
    gVol = fv;
    gRpcHD->code = gVol;
    IOP_Call(0x300000B, 0);
}

/*
================
Seq_SetSystemVol

Turns the music down as a whole, for as long as something else is to be heard.
================
*/
void Seq_SetSystemVol(u_short pVol)
{
    gSystemVol = pVol;
    gRpcHD->code = gVol * gSystemVol / VOL_MAX;
    IOP_Call(0x300000B, 0);
}

/*
================
Seq_Play

Plays a piece in place of the music of the feelings. pVol -1 keeps the volume.
================
*/
void Seq_Play(u_int pCode, int pVol)
{
    SEQ_PLAY_DATA *Dt = (SEQ_PLAY_DATA *) gRpcDT;

    Emo_PauseOn(EMO_PAUSE_SEQ);
    gFadeCount = 0;
    gRpcHD->code = 0xFFFF;
    IOP_Call(0x3000007, 0);

    Dt->no = pCode;
    Dt->pos = 0;
    Dt->emo = FALSE;
    if (pVol != -1) {
        Seq_SetVol(pVol);
    }
    Dt->vol = gVol;
    IOP_Call(0x3000002, sizeof(SEQ_PLAY_DATA));
    sd_work->is_seq_play = TRUE;
    sd_work->cur_seq_no = pCode;
    scePrintf("<SD:SD_Seq_Play(%d)>\n", pCode);
}

/*
================
Seq_Play_Emo

Plays a piece as music of the feelings. pVol -1 keeps the volume.
================
*/
void Seq_Play_Emo(u_int pCode, int pVol)
{
    SEQ_PLAY_DATA *Dt = (SEQ_PLAY_DATA *) gRpcDT;

    gFadeCount = 0;
    Dt->no = pCode;
    Dt->pos = 0;
    Dt->emo = TRUE;
    if (pVol != -1) {
        Seq_SetVol(pVol);
    }
    Dt->vol = gVol;
    IOP_Call(0x3000002, sizeof(SEQ_PLAY_DATA));
    sd_work->is_seq_play = TRUE;
    sd_work->cur_seq_no = pCode;
    scePrintf("<SD:SD_Seq_Play_Emo(%d)>\n", pCode);
}

/*
================
Seq_Stop
================
*/
void Seq_Stop(void)
{
    IOP_Call(0x3000003, 0);
}
