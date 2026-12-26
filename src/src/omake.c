// omake.c -- extras (omake): effects of the whole screen, stars and splashes, and the menus for the bed and the memory card
//
// Most of it are tasks. pTask->mode is a task's step; the effects with a mode 9999 free what they have when they are killed. What is drawn is put
// together in the scratchpad (SPR), a packet for the GS for each piece, and sent at once.

#include "common.h"
#include "../disp/inline.h"

static void ExecSaveStep(TASK *pTask);
static void ExecLoadStep(TASK *pTask);

RAIN_WK rain_wk;
static TASK *pTaskFade;
static TASK *pTaskDeadEffect;
static sceVu0FVECTOR rgba;
int splash_timer;
int scr_pause_mode;
static BALL_WORK ball[500];
static sceVu0FVECTOR vertex[38];
sceVu0FVECTOR hexa_vertex[6];
sceVu0FVECTOR ball_vertex[37];
HEXAGRAM hexa_table[50];
static sceVu0FMATRIX mWorld;
FLOWING_LIGHT wkFlowingLight[50];
static int fEndSaveTask;
static TASK *pSaveTask;
static TASK *pLoadTask;
static int fEndLoadTask;
BED_MENU_WORK bed_menu_work;

/*
================
Rader

For the programmer: a radar. L2 switches it on and off. A grey field stands for the world of 12 x 10 areas, with a point for each actor: red the
system's, light blue those of the world, green those of the area, and yellow the player
================
*/
void Rader(TASK *pTask)
{
    u_long *pkt;
    sceDmaChan *d;
    ACTOR *pActor;

    pkt = (u_long *) 0x70000000;
    switch (pTask->mode) {
    case 0:
        if (system_data.PadTrig & SCE_PADL2) {
            pTask->mode = 1;
        }
        break;
    case 1:
        if (system_data.PadTrig & SCE_PADL2) {
            pTask->mode = 0;
        }
        d = sceDmaGetChan(SCE_DMA_GIF);

        pkt[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 1, 6);
        pkt[1] = 0x444410;
        pkt[2] = SCE_GS_SET_PRIM(4, 0, 0, 0, 0, 0, 0, 0, 0);
        pkt[3] = SCE_GS_SET_RGBAQ(0, 0, 0, 0x80, 0);
        pkt[4] = SCE_GS_SET_XYZ((2048 - 256) << 4, (2048 - 112) << 4, 4096);
        pkt[5] = SCE_GS_SET_XYZ((2048 + 256) << 4, (2048 - 112) << 4, 4096);
        pkt[6] = SCE_GS_SET_XYZ((2048 - 256) << 4, (2048 + 112) << 4, 4096);
        pkt[7] = SCE_GS_SET_XYZ((2048 + 256) << 4, (2048 + 112) << 4, 4096);
        FlushCache(WRITEBACK_DCACHE);
        sceDmaSendN(d, (void *) ((u_int) pkt | DMA_SPR), 4);
        sceGsSyncPath(0, 0);

        pActor = pGameWork->actor_list;
        while (pActor) {
            float x;
            float y;

            x = pActor->pos[0] * 512.0f / 49152.0f;
            y = pActor->pos[2] * 224.0f / 40960.0f;
            pkt[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 1, 4);
            pkt[1] = 0xF410;
            pkt[2] = SCE_GS_SET_PRIM(0, 0, 0, 0, 1, 0, 0, 0, 0);
            if (pActor->id == ACTOR_ID_SYSTEM) {
                pkt[3] = SCE_GS_SET_RGBAQ(0xFF, 0, 0, 0x80, 0);
            } else if (pActor->type == 0) {
                pkt[3] = SCE_GS_SET_RGBAQ(0, 0xFF, 0xFF, 0x80, 0);
            } else {
                pkt[3] = SCE_GS_SET_RGBAQ(0, 0x80, 0, 0x80, 0);
            }
            pkt[4] = SCE_GS_SET_XYZ((2048 - 256 + (int) x) << 4, (2048 - 112 + (int) y) << 4, 4096);
            FlushCache(WRITEBACK_DCACHE);
            sceDmaSendN(d, (void *) ((u_int) pkt | DMA_SPR), 3);
            sceGsSyncPath(0, 0);
            pActor = pActor->next;
        }
        {
            float x;
            float y;

            x = pGameWork->pactPlayer->pos[0] * 512.0f / 49152.0f;
            y = pGameWork->pactPlayer->pos[2] * 224.0f / 40960.0f;
            pkt[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 1, 4);
            pkt[1] = 0xF410;
            pkt[2] = SCE_GS_SET_PRIM(0, 0, 0, 0, 1, 0, 0, 0, 0);
            pkt[3] = SCE_GS_SET_RGBAQ(0xFF, 0xFF, 0, 0x80, 0);
            pkt[4] = SCE_GS_SET_XYZ((2048 - 256 + (int) x) << 4, (2048 - 112 + (int) y) << 4, 4096);
            sceDmaSendN(d, (void *) ((u_int) pkt | DMA_SPR), 3);
            sceGsSyncPath(0, 0);
        }
        break;
    }
}

/*
================
DispRange

For the programmer: a circle on the ground for the range in which each actor notices the player. GAME_WORK.flg 0x400 switches it on
================
*/
void DispRange(TASK *pTask)
{
    ACTOR *pActor;
    QWdata *pkt;
    sceVu0FVECTOR p;
    sceVu0FVECTOR vf0;
    sceVu0FMATRIX mUnit;
    sceVu0FMATRIX mWorld;
    sceVu0FMATRIX mScreen;
    sceDmaChan *d;
    int i;

    pkt = (QWdata *) 0x70000000;
    pkt[0].ul64[0] = SCE_GIF_SET_TAG(1, 0, 0, 0, 0, 2);
    pkt[0].ul64[1] = 0x10;
    pkt[1].ul64[0] = SCE_GS_SET_PRIM(2, 0, 0, 0, 0, 1, 0, 0, 0);
    pkt[1].ul64[1] = 0;
    pkt[2].ui32[0] = 255;
    pkt[2].ui32[1] = 255;
    pkt[2].ui32[2] = 255;
    pkt[2].ui32[3] = 128;
    switch (pTask->mode) {
    case 0:
        if (pGameWork->flg & GAME_SHOW_RANGE) {
            d = sceDmaGetChan(SCE_DMA_GIF);
            for (pActor = pGameWork->actor_list; pActor; pActor = pActor->next) {
                if ((pActor->flg & ACTOR_SHOWN) && pActor->range != 0) {
                    sceVu0CopyVector(p, pActor->pos);
                    p[0] += pActor->rx;
                    p[2] += pActor->rz;
                    kkSetY(p);
                    p[2] = -p[2];
                    sceVu0UnitMatrix(mUnit);
                    sceVu0TransMatrix(mWorld, mUnit, p);
                    sceVu0MulMatrix(mScreen, view.ws, mWorld);

                    pkt[3].ul64[0] = SCE_GIF_SET_TAG(37, 1, 0, 0, 0, 1);
                    pkt[3].ul64[1] = 0x5;
                    for (i = 0; i < 37; i++) {
                        float x;
                        float z;

                        x = cosf(i * M_PI * 10.0f / 180.0f) * pActor->range;
                        z = sinf(i * M_PI * 10.0f / 180.0f) * pActor->range;
                        vf0[0] = x;
                        vf0[1] = 0.0f;
                        vf0[2] = z;
                        vf0[3] = 1.0f;
                        sceVu0RotTransPers(pkt[4 + i].ivec, mScreen, vf0, 0);
                    }
                    sceDmaSendN(d, (void *) ((u_int) pkt | DMA_SPR), 4 + 37);
                    sceGsSyncPath(0, 0);
                }
            }
        }
        break;
    }
}

/*
================
Rain

Does nothing in this demo
================
*/
void Rain(TASK *pTask)
{
}

/*
================
SleepEffect

The player sleeps: waves of blue light over the whole screen, a net of 32 x 14 squares. They come within 256 pictures and stay until somebody sets
bit 2 of GAME_WORK.flg, then they go. The task's work is an int that tells the caller how far it is: 1 all is blue, 99 it is over
================
*/
void SleepEffect(TASK *pTask)
{
    static sceVu0IVECTOR col[15][33];
    static float alpha;
    sceDmaChan *d;
    int i;
    int j;
    QWdata *pkt;    // our name
    int n;    // our name: the quadword of the packet

    pkt = (QWdata *) 0x70000000;
    d = sceDmaGetChan(SCE_DMA_GIF);
    FntPrint("sleep\n");
    switch (pTask->mode) {
    case 0:
        alpha = 0.0f;
        for (j = 0; j < 15; j++) {
            for (i = 0; i < 33; i++) {
                col[j][i][0] = rand() % 257 * 4096;
                col[j][i][1] = rand() % 0x4001 - 0x2000;
                col[j][i][2] = col[j][i][0];
                col[j][i][3] = 128;
            }
        }
        pTask->mode++;
        return;
    case 1:
        if ((int) alpha >= 128) {
            *(int *) pTask->work = 1;
            pTask->mode++;
        } else {
            alpha += 0.5f;
        }
        break;
    case 2:
        if (pGameWork->flg & GAME_SLEEP_OFF) {
            pTask->mode = 3;
        }
        break;
    case 3:
        if ((int) alpha <= 0) {
            *(int *) pTask->work = 99;
            KillTask(pTask);
            pTask->mode++;
        } else {
            alpha -= 0.5f;
        }
        break;
    case TASK_MODE_KILL:
        *(int *) pTask->work = 99;
        return;
    }

    for (j = 0; j < 15; j++) {
        for (i = 0; i < 33; i++) {
            int a;

            col[j][i][0] += col[j][i][1];
            a = col[j][i][0];
            if (a > 255 * 4096) {
                a = 255 * 4096;
                col[j][i][1] = -col[j][i][1];
            } else if (a < 0) {
                a = 0;
                col[j][i][1] = -col[j][i][1];
            }
            col[j][i][2] = a / 4096;
            col[j][i][3] = alpha;
        }
    }

    for (j = 0; j < 14; j++) {
        for (i = 0; i < 32; i++) {
            n = 0;
            pkt[n].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 9);
            pkt[n].ul64[1] = 0x515151510;
            n++;
            pkt[n].ul64[0] = SCE_GS_SET_PRIM(4, 1, 0, 0, 1, 0, 0, 0, 0);
            pkt[n].ul64[1] = 0;
            n++;

            pkt[n].ui32[0] = 0;
            pkt[n].ui32[1] = 0;
            pkt[n].ui32[2] = col[j][i][2];
            pkt[n].ui32[3] = col[j][i][3];
            n++;

            pkt[n].ui32[0] = (2048 - 256 + i * 16) << 4;
            pkt[n].ui32[1] = (2048 - 112 + j * 16) << 4;
            pkt[n].ui32[2] = 0;
            // BUG: ui32[3] isn't set, only in the other three
            n++;

            pkt[n].ui32[0] = 0;
            pkt[n].ui32[1] = 0;
            pkt[n].ui32[2] = col[j][i + 1][2];
            pkt[n].ui32[3] = col[j][i + 1][3];
            n++;

            pkt[n].ui32[0] = (2048 - 256 + (i + 1) * 16) << 4;
            pkt[n].ui32[1] = (2048 - 112 + j * 16) << 4;
            pkt[n].ui32[2] = 0;
            pkt[n].ui32[3] = 0;
            n++;

            pkt[n].ui32[0] = 0;
            pkt[n].ui32[1] = 0;
            pkt[n].ui32[2] = col[j + 1][i][2];
            pkt[n].ui32[3] = col[j + 1][i][3];
            n++;

            pkt[n].ui32[0] = (2048 - 256 + i * 16) << 4;
            pkt[n].ui32[1] = (2048 - 112 + (j + 1) * 16) << 4;
            pkt[n].ui32[2] = 0;
            pkt[n].ui32[3] = 0;
            n++;

            pkt[n].ui32[0] = 0;
            pkt[n].ui32[1] = 0;
            pkt[n].ui32[2] = col[j + 1][i + 1][2];
            pkt[n].ui32[3] = col[j + 1][i + 1][3];
            n++;

            pkt[n].ui32[0] = (2048 - 256 + (i + 1) * 16) << 4;
            pkt[n].ui32[1] = (2048 - 112 + (j + 1) * 16) << 4;
            pkt[n].ui32[2] = 0;
            pkt[n].ui32[3] = 0;
            n++;

            sceDmaSendN(d, (void *) ((u_int) pkt | DMA_SPR), n);
            sceGsSyncPath(0, 0);
        }
    }
}

/*
================
SetFadeIn

These work with the task FadeOut, which has to be there
================
*/
void SetFadeIn(void)
{
    pTaskFade->mode = 4;
}

/*
================
SetFadeOut
================
*/
void SetFadeOut(void)
{
    pTaskFade->mode = 1;
}

/*
================
DeadOut

The picture goes with the effect of the last day (kkFinalDayEffect)
================
*/
void DeadOut(void)
{
    pTaskFade->mode = 6;
}

/*
================
WaitFade

Returns TRUE when nothing is fading
================
*/
int WaitFade(void)
{
    return pTaskFade->mode == 100;
}

/*
================
SetFadeInit

The colour that the picture fades to
================
*/
void SetFadeInit(int r, int g, int b)
{
    pTaskFade->mode = 0;
    rgba[0] = r;
    rgba[1] = g;
    rgba[2] = b;
    rgba[3] = 128.0f;
}

/*
================
FadeOut

The task that covers the picture with a colour. mode 0 begins with all covered, 1 and 2 cover it within 256 pictures, 4 and 5 uncover it, 6 and 7 are
DeadOut. In 100 it stays as it is
================
*/
void FadeOut(TASK *pTask)
{
    static sceDmaChan *d;
    static float alpha;
    static float rot;
    static float d_rot;
    static float eff_now;
    u_long *pkt = (u_long *) 0x70000000;    // guess: nothing reads this value, but the registers show that pkt is set twice

    switch (pTask->mode) {
    case 0:
        pTaskFade = pTask;
        d = sceDmaGetChan(SCE_DMA_GIF);
        alpha = 128.0f;
        pTask->mode = 100;
        break;

    case 1:
        alpha = 0.0f;
        rot = 0.0f;
        d_rot = M_PI / 512.0f;
        pTask->mode = 2;
        break;
    case 2:
        rot += d_rot;
        alpha = sinf(rot) * 128.0f;
        if ((int) alpha >= 127) {
            pTask->mode = 100;
        }
        break;

    case 4:
        alpha = 128.0f;
        pTask->mode = 5;
        break;
    case 5:
        alpha -= 0.5f;
        if ((int) alpha <= 0) {
            pTask->mode = 100;
        }
        break;

    case 6:
        pTask->timer = 256;
        eff_now = 0.0f;
        pTask->mode = 7;
        // and on at once
    case 7:
        if (--pTask->timer < 0) {
            pTask->mode = 100;
        }
        kkFinalDayEffect(128.0f, eff_now);
        eff_now += 1.28f;
        break;

    case 100:
        break;
    }

    pkt = (u_long *) 0x70000000;
    pkt[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 1, 10);
    pkt[1] = 0x414141410;
    pkt[2] = SCE_GS_SET_PRIM(4, 1, 0, 0, 1, 0, 0, 0, 0);
    pkt[3] = SCE_GS_SET_RGBAQ((int) rgba[0], (int) rgba[1], (int) rgba[2], (int) alpha, 0);
    pkt[4] = SCE_GS_SET_XYZ((2048 - 256) << 4, (2048 - 112) << 4, 4096);
    pkt[5] = SCE_GS_SET_RGBAQ((int) rgba[0], (int) rgba[1], (int) rgba[2], (int) alpha, 0);
    pkt[6] = SCE_GS_SET_XYZ((2048 + 256) << 4, (2048 - 112) << 4, 4096);
    pkt[7] = SCE_GS_SET_RGBAQ((int) rgba[0], (int) rgba[1], (int) rgba[2], (int) alpha, 0);
    pkt[8] = SCE_GS_SET_XYZ((2048 - 256) << 4, (2048 + 112) << 4, 4096);
    pkt[9] = SCE_GS_SET_RGBAQ((int) rgba[0], (int) rgba[1], (int) rgba[2], (int) alpha, 0);
    pkt[10] = SCE_GS_SET_XYZ((2048 + 256) << 4, (2048 + 112) << 4, 4096);
    sceDmaSendN(d, (void *) ((u_int) pkt | DMA_SPR), 6);
    sceGsSyncPath(0, 0);
}

/*
================
DeadEffect

The player dies: the picture turns round and drifts away for 256 pictures (kkFinalFantasy), then it is white until bit 12 of GAME_WORK.flg is set
================
*/
void DeadEffect(TASK *pTask)
{
    static int timer;
    static sceDmaChan *d;
    static float alpha;
    static int c;
    u_long *pkt;

    switch (pTask->mode) {
    case 0:
        timer = 256;
        c = 255;
        alpha = 0.0f;
        d = sceDmaGetChan(SCE_DMA_GIF);
        pTask->mode++;
        break;
    case 1:
        if (--timer > 0) {
            kkFinalFantasy(-3.0f, 7.0f, 7.0f, 16.0f);
        } else {
            alpha = 128.0f;
            pTask->mode = 2;
        }
        break;
    case 2:
        if (pGameWork->flg & GAME_RUNNING) {
            pTask->mode = 3;
        }
        break;
    case 3:
        KillTask(pTask);
        break;
    case TASK_MODE_KILL:
        return;
    }

    pkt = (u_long *) 0x70000000;
    pkt[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 1, 6);
    pkt[1] = 0x444410;
    pkt[2] = SCE_GS_SET_PRIM(4, 0, 0, 0, 1, 0, 0, 0, 0);
    pkt[3] = SCE_GS_SET_RGBAQ(c, c, c, (int) alpha, 0);
    pkt[4] = SCE_GS_SET_XYZ((2048 - 256) << 4, (2048 - 112) << 4, 4096);
    pkt[5] = SCE_GS_SET_XYZ((2048 + 256) << 4, (2048 - 112) << 4, 4096);
    pkt[6] = SCE_GS_SET_XYZ((2048 - 256) << 4, (2048 + 112) << 4, 4096);
    pkt[7] = SCE_GS_SET_XYZ((2048 + 256) << 4, (2048 + 112) << 4, 4096);
    sceDmaSendN(d, (void *) ((u_int) pkt | DMA_SPR), 4);
    sceGsSyncPath(0, 0);
}

/*
================
DrownAction

The player drowns: it sinks, a little for each picture
================
*/
void DrownAction(TASK *pTask)
{
    switch (pTask->mode) {
    case 0:
        set_anime(pGameWork->pactPlayer->anm, 292);
        pGameWork->pactPlayer->anm->flg |= APD_LOOP;
        pGameWork->pactPlayer->anm->flg |= APD_IN_FRONT;
        pTask->mode++;
        break;
    case 1:
        pGameWork->pactPlayer->pos[1] += 0.75f;
        break;
    }
}

/*
================
DispRippleTask

A ring on the water, at pos: ten lines round it. It grows until it has a radius of 26. Its alpha counts down, too, but nobody uses it
================
*/
void DispRippleTask(TASK *pTask)
{
    QWdata *pkt;
    sceVu0FVECTOR p;
    sceVu0FVECTOR vf0;
    sceVu0IVECTOR vi0;
    sceVu0FMATRIX mUnit;
    sceVu0FMATRIX mWorld;
    sceVu0FMATRIX mScreen;
    int i;
    DISP_RIPPLE_WORK *pDRW;

    pkt = (QWdata *) 0x70000000;

    pkt[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 3);
    pkt[0].ul64[1] = 0xEEE;
    pkt[1].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 3);
    pkt[1].ul64[1] = SCE_GS_TEST_1;
    pkt[2].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    pkt[2].ul64[1] = SCE_GS_ALPHA_1;
    pkt[3].ul64[0] = SCE_GS_SET_ZBUF(db.draw0.zbuf1.ZBP, SCE_GS_PSMZ16S, 0);
    pkt[3].ul64[1] = SCE_GS_ZBUF_1;

    *D2_MADR = (u_int) pkt | DMA_SPR;
    *D2_QWC = 4;
    *D_PCR = 1 << SCE_DMA_GIF;
    *D_STAT = 1 << SCE_DMA_GIF;
    *D2_CHCR = DMA_START;
    sceGsSyncPath(0, 0);

    pkt[0].ul64[0] = SCE_GIF_SET_TAG(1, 0, 0, 0, 0, 2);
    pkt[0].ul64[1] = 0x10;
    pkt[1].ul64[0] = SCE_GS_SET_PRIM(2, 0, 0, 0, 1, 0, 0, 0, 0);
    pkt[1].ul64[1] = 0;
    pkt[2].ui32[0] = 128;
    pkt[2].ui32[1] = 128;
    pkt[2].ui32[2] = 128;
    pkt[2].ui32[3] = 128;
    pkt[3].ul64[0] = SCE_GIF_SET_TAG(11, 1, 0, 0, 0, 1);
    pkt[3].ul64[1] = 0x5;

    pDRW = pTask->work;
    switch (pTask->mode) {
    case 0:
        sceVu0CopyVector(p, pDRW->pos);
        p[2] = -p[2];
        sceVu0UnitMatrix(mUnit);
        sceVu0TransMatrix(mWorld, mUnit, p);
        sceVu0MulMatrix(mScreen, view.ws, mWorld);
        for (i = 0; i < 11; i++) {
            float x = cosf(i * M_PI * 36.0f / 180.0f) * pDRW->rad;
            float z = sinf(i * M_PI * 36.0f / 180.0f) * pDRW->rad;

            vf0[0] = x;
            vf0[1] = 0.0f;
            vf0[2] = z;
            vf0[3] = 1.0f;
            sceVu0RotTransPers(vi0, mScreen, vf0, 0);
            pkt[4 + i].ui32[0] = vi0[0];
            pkt[4 + i].ui32[1] = vi0[1];
            pkt[4 + i].ui32[2] = vi0[2];
            pkt[4 + i].ui32[3] = 0;
        }

        *D2_MADR = (u_int) pkt | DMA_SPR;
        *D2_QWC = 15;
        *D_PCR = 1 << SCE_DMA_GIF;
        *D_STAT = 1 << SCE_DMA_GIF;
        *D2_CHCR = DMA_START;
        sceGsSyncPath(0, 0);

        pDRW->alpha -= 2;
        if (pDRW->alpha < 0) {
            pDRW->alpha = 0;
        }
        pDRW->rad += 1.0f;
        if ((int) pDRW->rad >= 26) {
            KillTask(pTask);
        }
        break;

    case TASK_MODE_KILL:
        debug_free(pDRW);
        break;
    }
}

/*
================
DispSplashTask

A drop of a splash: a point that flies up and falls until it is back at its height
================
*/
void DispSplashTask(TASK *pTask)
{
    DISP_SPLASH_WORK *pDSW;
    sceVu0FVECTOR p;
    sceVu0FVECTOR vf;
    sceVu0IVECTOR vi;
    sceVu0FMATRIX mUnit;
    sceVu0FMATRIX mWorld;
    sceVu0FMATRIX mScreen;
    QWdata *pkt = (QWdata *) 0x70000000;

    pDSW = pTask->work;
    switch (pTask->mode) {
    case 0:
        kkAddVector(pDSW->v, pDSW->a);
        kkAddVector(pDSW->pos, pDSW->v);
        if ((int) pDSW->height <= (int) pDSW->pos[1]) {
            KillTask(pTask);
            return;
        }
        break;
    case TASK_MODE_KILL:
        debug_free(pDSW);
        return;
    }

    pkt[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 3);
    pkt[0].ul64[1] = 0xEEE;
    pkt[1].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 3);
    pkt[1].ul64[1] = SCE_GS_TEST_1;
    pkt[2].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    pkt[2].ul64[1] = SCE_GS_ALPHA_1;
    pkt[3].ul64[0] = SCE_GS_SET_ZBUF(db.draw0.zbuf1.ZBP, SCE_GS_PSMZ16S, 0);
    pkt[3].ul64[1] = SCE_GS_ZBUF_1;

    *D2_MADR = (u_int) pkt | DMA_SPR;
    *D2_QWC = 4;
    *D_PCR = 1 << SCE_DMA_GIF;
    *D_STAT = 1 << SCE_DMA_GIF;
    *D2_CHCR = DMA_START;
    sceGsSyncPath(0, 0);

    sceVu0CopyVector(p, pDSW->pos);
    p[2] = -p[2];
    sceVu0UnitMatrix(mUnit);
    sceVu0TransMatrix(mWorld, mUnit, p);
    sceVu0MulMatrix(mScreen, view.ws, mWorld);

    pkt[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 3);
    pkt[0].ul64[1] = 0x510;
    pkt[1].ul64[0] = SCE_GS_SET_PRIM(0, 0, 0, 0, 0, 0, 0, 0, 0);
    pkt[1].ul64[1] = 0;
    pkt[2].ui32[0] = 255;
    pkt[2].ui32[1] = 255;
    pkt[2].ui32[2] = 255;
    pkt[2].ui32[3] = 128;

    vf[0] = 0.0f;
    vf[1] = 0.0f;
    vf[2] = 0.0f;
    vf[3] = 1.0f;
    sceVu0RotTransPers(vi, mScreen, vf, 0);
    pkt[3].ui32[0] = vi[0];
    pkt[3].ui32[1] = vi[1];
    pkt[3].ui32[2] = vi[2];
    pkt[3].ui32[3] = 0;

    *D2_MADR = (u_int) pkt | DMA_SPR;
    *D2_QWC = 4;
    *D_PCR = 1 << SCE_DMA_GIF;
    *D_STAT = 1 << SCE_DMA_GIF;
    *D2_CHCR = DMA_START;
    sceGsSyncPath(0, 0);
}

/*
================
DispSplash

Lets drops splash up round an actor in the water, a new one every one to three calls
================
*/
void DispSplash(ACTOR *pActor)
{
    DISP_SPLASH_WORK *pDSW;
    float ang;
    float rad;

    if (--splash_timer > 0) {
        return;
    }
    splash_timer = rand() % 4;
    pDSW = debug_malloc(sizeof(DISP_SPLASH_WORK));
    kkCopyVector(pDSW->pos, pActor->pos);
    ang = rand() % 361 - 180;
    rad = (rand() % 901 + 100) / 100.0f;
    pDSW->pos[0] += cosf(ang * M_PI / 180.0f) * rad * 3.0f;
    pDSW->pos[2] += sinf(ang * M_PI / 180.0f) * rad * 3.0f;

    pDSW->v[0] = cosf(ang * M_PI / 180.0f);
    pDSW->v[1] = 0.0f;
    pDSW->v[2] = sinf(ang * M_PI / 180.0f);
    pDSW->v[3] = 0.0f;
    sceVu0ScaleVector(pDSW->v, pDSW->v, rad / 10.0f);
    pDSW->v[1] = -5.5f;

    kkInitVector(pDSW->a);
    pDSW->a[1] = 0.15f;
    pDSW->timer = 100;
    pDSW->height = pActor->pos[1] + 1.0f;
    SetTask(sub_task, DispSplashTask, pDSW, 2);
}

/*
================
init_screen_pause
================
*/
void init_screen_pause(void)
{
    scr_pause_mode = 0;
}

/*
================
screen_pause

Stops the pictures of all actors. The next call only sets the mode back: nothing lets them go on. Returns 0
================
*/
int screen_pause(void)
{
    ACTOR *pActor;

    switch (scr_pause_mode) {
    case 0:
        for (pActor = pGameWork->actor_list; pActor != NULL; pActor = pActor->next) {
            if (pActor->anm != NULL) {
                pActor->anm->flg |= APD_PAUSED;
            }
        }
        scr_pause_mode++;
        break;
    case 1:
        scr_pause_mode = 0;
        break;
    }
    return 0;
}

static sceVu0FVECTOR col[8] = {
    { 0.0f, 0.0f, 255.0f, 128.0f },
    { 0.0f, 255.0f, 0.0f, 128.0f },
    { 0.0f, 255.0f, 255.0f, 128.0f },
    { 255.0f, 0.0f, 0.0f, 128.0f },
    { 255.0f, 0.0f, 255.0f, 128.0f },
    { 255.0f, 255.0f, 0.0f, 128.0f },
    { 255.0f, 255.0f, 255.0f, 128.0f },
};

/*
================
testtest

An experiment: 500 balls of light all over the picture, which glow and fade. They could fly about and turn round at its edges, but their vec is 0
================
*/
void testtest(TASK *pTask)
{
    QWdata *pkt = (QWdata *) 0x70000000;
    sceVu0FVECTOR vf0;
    sceVu0FMATRIX mUnit;
    sceVu0FMATRIX mWorld;
    int i;
    int j;

    pkt[0].ul64[0] = SCE_GIF_SET_TAG(1, 0, 0, 0, 0, 2);
    pkt[0].ul64[1] = 0x10;
    pkt[1].ul64[0] = SCE_GS_SET_PRIM(5, 1, 0, 0, 1, 1, 0, 0, 0);
    pkt[1].ul64[1] = 0;
    pkt[2].ui32[0] = 255;
    pkt[2].ui32[1] = 255;
    pkt[2].ui32[2] = 255;
    pkt[2].ui32[3] = 128;

    switch (pTask->mode) {
    case 0:
        for (i = 0; i < 500; i++) {
            int c;    // our name

            ball[i].pos[0] = rand() % 513 - 256 + 2048.0f;
            ball[i].pos[1] = rand() % 225 - 112 + 2048.0f;
            ball[i].pos[2] = 0.0f;
            ball[i].pos[3] = 1.0f;

            c = rand() % 7;
            ball[i].col[0] = col[c][0];
            ball[i].col[1] = col[c][1];
            ball[i].col[2] = col[c][2];
            ball[i].col[3] = col[c][3];

            c = rand() % 361;    // guess: a direction for vec. The original works it out, and nothing reads it
            ball[i].vec[0] = 0.0f;
            ball[i].vec[1] = 0.0f;
            ball[i].vec[2] = 0.0f;

            ball[i].rot = rand() % 361 - 180.0f;
            ball[i].rot = ball[i].rot * M_PI / 180.0f;
        }

        for (i = 0; i < 37; i++) {
            float x = cosf(i * 10.0f * M_PI / 180.0f) * 32.0f;
            float z = sinf(i * 10.0f * M_PI / 180.0f) * 32.0f;

            vertex[i][0] = x;
            vertex[i][1] = z;
            vertex[i][2] = 0.0f;
            vertex[i][3] = 1.0f;
        }
        pTask->mode++;
        break;

    case 1:
        for (j = 0; j < 500; j++) {
            sceVu0AddVector(ball[j].pos, ball[j].pos, ball[j].vec);
            if (ball[j].pos[0] < 2048.0f - 256.0f || ball[j].pos[0] > 2048.0f + 256.0f) {
                ball[j].vec[0] = -ball[j].vec[0];
            }
            if (ball[j].pos[1] < 2048.0f - 112.0f || ball[j].pos[1] > 2048.0f + 112.0f) {
                ball[j].vec[1] = -ball[j].vec[1];
            }

            ball[j].col[3] = sinf(ball[j].rot) * 128.0f;
            ball[j].rot += M_PI / 180.0f;

            sceVu0UnitMatrix(mUnit);
            mUnit[1][1] = 0.5f;
            sceVu0TransMatrix(mWorld, mUnit, ball[j].pos);

            pkt[3].ul64[0] = SCE_GIF_SET_TAG(38, 1, 0, 0, 0, 2);
            pkt[3].ul64[1] = 0x51;
            pkt[4].ui32[0] = ball[j].col[0];
            pkt[4].ui32[1] = ball[j].col[1];
            pkt[4].ui32[2] = ball[j].col[2];
            pkt[4].ui32[3] = ball[j].col[3];
            vf0[0] = 0.0f;
            vf0[1] = 0.0f;
            vf0[2] = 0.0f;
            vf0[3] = 1.0f;
            sceVu0ApplyMatrix(vf0, mWorld, vf0);
            sceVu0FTOI4Vector(pkt[5].ivec, vf0);

            for (i = 0; i < 37; i++) {
                pkt[6 + i * 2].ui32[0] = 255;
                pkt[6 + i * 2].ui32[1] = 255;
                pkt[6 + i * 2].ui32[2] = 255;
                pkt[6 + i * 2].ui32[3] = 0;
                sceVu0ApplyMatrix(vf0, mWorld, vertex[i]);
                sceVu0FTOI4Vector(pkt[7 + i * 2].ivec, vf0);
            }

            *D2_MADR = (u_int) pkt | DMA_SPR;
            *D2_QWC = 80;
            *D_PCR = 1 << SCE_DMA_GIF;
            *D_STAT = 1 << SCE_DMA_GIF;
            *D2_CHCR = DMA_START;
            sceGsSyncPath(0, 0);
        }
        break;
    }
}

/*
================
MakeHexagramVertex

The six points of the star
================
*/
void MakeHexagramVertex(void)
{
    int i;
    float ang;

    for (i = 0, ang = 0.0f; i < 6; i++, ang += M_PI / 3.0f) {
        hexa_vertex[i][0] = cosf(ang);
        hexa_vertex[i][1] = sinf(ang);
        hexa_vertex[i][2] = 0.0f;
        hexa_vertex[i][3] = 1.0f;
    }
}

/*
================
DispHexagram

Writes the packet of a yellow star, two triangles, to buf. Returns its length in quadwords
================
*/
int DispHexagram(QWdata *buf, float (*mWorld)[4])
{
    QWdata *top;
    sceVu0FVECTOR vf0;
    int i;
    int n = 0;    // our name: the quadwords so far

    buf->ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    buf->ul64[1] = 0x0;
    buf++;
    n++;
    buf->ul64[0] = SCE_GS_SET_PRIM(3, 1, 0, 0, 1, 1, 0, 0, 0);
    buf->ul64[1] = 0;
    buf++;
    n++;

    top = buf;
    buf++;
    n++;
    for (i = 0; i < 3; i++) {
        buf->ui32[0] = 255;
        buf->ui32[1] = 255;
        buf->ui32[2] = 0;
        buf->ui32[3] = 128;
        buf++;
        n++;

        sceVu0ApplyMatrix(vf0, mWorld, hexa_vertex[i * 2 % 6]);
        sceVu0FTOI4Vector(buf->ivec, vf0);
        buf++;
        n++;
    }
    for (i = 0; i < 3; i++) {
        buf->ui32[0] = 255;
        buf->ui32[1] = 255;
        buf->ui32[2] = 0;
        buf->ui32[3] = 128;
        buf++;
        n++;

        sceVu0ApplyMatrix(vf0, mWorld, hexa_vertex[(i * 2 + 1) % 6]);
        sceVu0FTOI4Vector(buf->ivec, vf0);
        buf++;
        n++;
    }

    top->ul64[0] = SCE_GIF_SET_TAG(6, 0, 0, 0, 0, 2);
    top->ul64[1] = 0x51;
    return n;
}

/*
================
MakeBallVertex

The points round a ball, one for every ten degrees. "vold" is a misprint for "void" that the compiler took: a parameter without a type, an int, which
no caller gives
================
*/
void MakeBallVertex(vold)
{
    int i;

    for (i = 0; i < 37; i++) {
        float x = cosf(i * 10.0f * M_PI / 180.0f);
        float y = sinf(i * 10.0f * M_PI / 180.0f);    // our name

        ball_vertex[i][0] = x;
        ball_vertex[i][1] = y;
        ball_vertex[i][2] = 0.0f;
        ball_vertex[i][3] = 1.0f;
    }
}

/*
================
DispBall

Writes the packet of a ball of yellow light to buf: a fan that is bright in the middle and clear at its edge. Returns its length in quadwords
================
*/
int DispBall(QWdata *buf, float (*mWorld)[4])
{
    QWdata *top;
    sceVu0FVECTOR vf0;
    int i;
    int n = 0;    // our name: the quadwords so far

    buf->ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    buf->ul64[1] = 0x0;
    buf++;
    n++;
    buf->ul64[0] = SCE_GS_SET_PRIM(5, 1, 0, 0, 1, 1, 0, 0, 0);
    buf->ul64[1] = 0;
    buf++;
    n++;

    top = buf;
    buf++;
    n++;

    buf->ui32[0] = 255;
    buf->ui32[1] = 255;
    buf->ui32[2] = 0;
    buf->ui32[3] = 128;
    buf++;
    n++;

    vf0[0] = 0.0f;
    vf0[1] = 0.0f;
    vf0[2] = 0.0f;
    vf0[3] = 1.0f;
    sceVu0ApplyMatrix(vf0, mWorld, vf0);
    sceVu0FTOI4Vector(buf->ivec, vf0);
    buf++;
    n++;

    for (i = 0; i < 37; i++) {
        buf->ui32[0] = 255;
        buf->ui32[1] = 255;
        buf->ui32[2] = 0;
        buf->ui32[3] = 0;
        buf++;
        n++;

        sceVu0ApplyMatrix(vf0, mWorld, ball_vertex[i]);
        sceVu0FTOI4Vector(buf->ivec, vf0);
        buf++;
        n++;
    }

    top->ul64[0] = SCE_GIF_SET_TAG(38, 0, 0, 0, 0, 2);
    top->ul64[1] = 0x51;
    return n;
}

/*
================
InitFallingStar

Puts a star somewhere above the picture. scale is its least size
================
*/
void InitFallingStar(HEXAGRAM *pHexagram, float scale)
{
    float r;

    pHexagram->pos[0] = rand() % 513 - 256;
    pHexagram->pos[1] = rand() % 449 - 736;
    pHexagram->pos[2] = 0.0f;
    pHexagram->pos[3] = 1.0f;

    r = rand() % 11;
    scale += r;
    pHexagram->scale[1] = pHexagram->scale[0] = scale;
    pHexagram->scale[2] = 1.0f;
    pHexagram->scale[3] = 1.0f;

    pHexagram->vec[0] = 0.0f;
    pHexagram->vec[1] = 0.0f;
    pHexagram->vec[2] = 0.0f;
    pHexagram->vec[3] = 0.0f;

    pHexagram->acc[0] = 0.0f;
    pHexagram->acc[1] = (rand() % 1000 + 1) / 16000.0f;
    pHexagram->acc[2] = 0.0f;
    pHexagram->acc[3] = 0.0f;

    pHexagram->rot = 0.0f;
    pHexagram->rot_speed = (rand() % 91 + 30) * M_PI / 180.0f;
    pHexagram->timer = rand() % 16 + 15;
}

/*
================
FallingStarDust

What a star leaves behind when it is gone: a ball that gets smaller for 300 pictures
================
*/
void FallingStarDust(TASK *pTask)
{
    QWdata *pkt = (QWdata *) 0x70000000;
    FALLING_STAR_DUST_WORK *dust;
    sceVu0FMATRIX mParts;
    sceVu0FMATRIX mUnit;
    sceVu0FMATRIX mRotate;
    sceVu0FMATRIX mScale;
    int n;    // our name: the quadwords of the packet

    dust = pTask->work;
    switch (pTask->mode) {
    case 0:
        sceVu0CopyVector(dust->pos, dust->hexagram->pos);
        pTask->timer = 300;
        pTask->mode++;
        break;
    case 1:
        if (pTask->timer-- < 0) {
            KillTask(pTask);
            return;
        }
        break;
    case TASK_MODE_KILL:
        debug_free(dust);
        return;
    }

    sceVu0UnitMatrix(mUnit);
    sceVu0CopyMatrix(mScale, mUnit);
    mScale[0][0] = pTask->timer * 0.053f;
    mScale[1][1] = mScale[0][0];
    sceVu0RotMatrixZ(mRotate, mUnit, 0.0f);
    sceVu0MulMatrix(mParts, mRotate, mScale);
    sceVu0TransMatrix(mParts, mParts, dust->pos);
    sceVu0MulMatrix(mParts, mWorld, mParts);

    n = 0;
    n += DispBall(&pkt[n], mParts);
    pkt[n].ul64[0] = SCE_GIF_SET_TAG(0, 1, 0, 0, 0, 0);
    pkt[n].ul64[1] = 0;

    *D2_MADR = (u_int) pkt | DMA_SPR;
    *D2_QWC = n + 1;
    *D_PCR = 1 << SCE_DMA_GIF;
    *D_STAT = 1 << SCE_DMA_GIF;
    *D2_CHCR = DMA_START;
    sceGsSyncPath(0, 0);
}

/*
================
FallingStars

Stars fall down the picture for 500 pictures: 50 of them, which turn as they fall and begin again at the top. The later one begins, the larger it is
================
*/
void FallingStars(TASK *pTask)
{
    static float rot;
    static float scale;
    QWdata *pkt = (QWdata *) 0x70000000;    // our name
    sceVu0FVECTOR pos;
    sceVu0FMATRIX mParts;
    sceVu0FMATRIX mUnit;
    sceVu0FMATRIX mRotate;
    sceVu0FMATRIX mScale;
    int i;
    int n;    // our name: the quadwords of the packet

    switch (pTask->mode) {
    case 0:
        MakeHexagramVertex();
        MakeBallVertex();
        rot = 0.0f;

        pos[0] = 2048.0f;
        pos[1] = 2048.0f;
        pos[2] = 0.0f;
        pos[3] = 1.0f;
        sceVu0UnitMatrix(mWorld);
        mWorld[1][1] = 0.5f;
        sceVu0TransMatrix(mWorld, mWorld, pos);

        for (i = 0; i < 50; i++) {
            InitFallingStar(&hexa_table[i], 10.0f);
        }
        scale = 10.0f;
        pTask->timer = 500;
        pTask->mode++;
        break;

    case 1:
        if (pTask->timer-- < 0) {
            KillTask(pTask);
            return;
        }

        scale += 0.5f;
        for (i = 0; i < 50; i++) {
            sceVu0AddVector(hexa_table[i].vec, hexa_table[i].vec, hexa_table[i].acc);
            sceVu0AddVector(hexa_table[i].pos, hexa_table[i].pos, hexa_table[i].vec);
            if (hexa_table[i].pos[1] >= 256.0f) {
                InitFallingStar(&hexa_table[i], scale);
            }
            hexa_table[i].rot += hexa_table[i].rot_speed;
            if (hexa_table[i].rot > 180.0f) {
                hexa_table[i].rot -= 360.0f;
            }

            sceVu0UnitMatrix(mUnit);
            sceVu0CopyMatrix(mScale, mUnit);
            mScale[0][0] *= hexa_table[i].scale[0];
            mScale[1][1] *= hexa_table[i].scale[1];
            sceVu0RotMatrixZ(mRotate, mUnit, hexa_table[i].rot * M_PI / 180.0f);
            sceVu0MulMatrix(mParts, mRotate, mScale);
            sceVu0TransMatrix(mParts, mParts, hexa_table[i].pos);
            sceVu0MulMatrix(mParts, mWorld, mParts);

            n = 0;
            n += DispHexagram(&pkt[n], mParts);
            pkt[n].ul64[0] = SCE_GIF_SET_TAG(0, 1, 0, 0, 0, 0);
            pkt[n].ul64[1] = 0;
            *D2_MADR = (u_int) pkt | DMA_SPR;
            *D2_QWC = n + 1;
            *D_PCR = 1 << SCE_DMA_GIF;
            *D_STAT = 1 << SCE_DMA_GIF;
            *D2_CHCR = DMA_START;
            sceGsSyncPath(0, 0);
        }
        break;
    }
}

/*
================
DispBall3D

As DispBall, but mWorld goes to the screen, with the depth: the ball stands in the world
================
*/
int DispBall3D(QWdata *buf, float (*mWorld)[4])
{
    QWdata *top;
    sceVu0FVECTOR vf0;
    int i;
    int n = 0;    // our name: the quadwords so far

    buf->ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    buf->ul64[1] = 0x0;
    buf++;
    n++;
    buf->ul64[0] = SCE_GS_SET_PRIM(5, 1, 0, 0, 1, 1, 0, 0, 0);
    buf->ul64[1] = 0;
    buf++;
    n++;

    top = buf;
    buf++;
    n++;

    buf->ui32[0] = 255;
    buf->ui32[1] = 255;
    buf->ui32[2] = 0;
    buf->ui32[3] = 128;
    buf++;
    n++;

    vf0[0] = 0.0f;
    vf0[1] = 0.0f;
    vf0[2] = 0.0f;
    vf0[3] = 1.0f;
    sceVu0RotTransPers(buf->ivec, mWorld, vf0, 0);
    buf++;
    n++;

    for (i = 0; i < 37; i++) {
        buf->ui32[0] = 255;
        buf->ui32[1] = 255;
        buf->ui32[2] = 0;
        buf->ui32[3] = 0;
        buf++;
        n++;

        sceVu0RotTransPers(buf->ivec, mWorld, ball_vertex[i], 0);
        buf++;
        n++;
    }

    top->ul64[0] = SCE_GIF_SET_TAG(38, 0, 0, 0, 0, 2);
    top->ul64[1] = 0x51;
    return n;
}

/*
================
FlowingLight

50 balls of light rise at a place of the world and sway from side to side. At a height of 200 they begin again
================
*/
void FlowingLight(TASK *pTask)
{
    QWdata *pkt = (QWdata *) 0x70000000;    // our name
    FLOWING_LIGHT *pwkFlowingLight;
    sceVu0FVECTOR pos;
    sceVu0FMATRIX mUnit;
    sceVu0FMATRIX mWorld;
    sceVu0FMATRIX mScreen;
    int i;
    int n;    // our name: the quadwords of the packet

    switch (pTask->mode) {
    case 0:
        pwkFlowingLight = wkFlowingLight;
        for (i = 0; i < 50; i++) {
            pwkFlowingLight->pos[0] = rand() % 257 * 4 - 512 + 8990.0f;
            pwkFlowingLight->pos[1] = 0.0f;
            pwkFlowingLight->pos[2] = rand() % 257 * 4 - 512 + 32029.0f;
            pwkFlowingLight->pos[3] = 0.0f;

            pwkFlowingLight->vec[0] = 0.0f;
            pwkFlowingLight->vec[1] = -(rand() % 1001 / 10000.0f);
            pwkFlowingLight->vec[2] = 0.0f;
            pwkFlowingLight->vec[3] = 0.0f;

            pwkFlowingLight->rot = rand() % 91 * M_PI / 180.0f;
            pwkFlowingLight->d_rot = (rand() % 700 + 1) / 100.0f * M_PI / 180.0f;
            pwkFlowingLight++;
        }
        MakeBallVertex();
        pTask->mode++;
        break;
    case 1:
        break;
    case TASK_MODE_KILL:
        return;
    }

    pkt[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 3);
    pkt[0].ul64[1] = 0xEEE;
    pkt[1].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 3);
    pkt[1].ul64[1] = SCE_GS_TEST_1;
    pkt[2].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    pkt[2].ul64[1] = SCE_GS_ALPHA_1;
    pkt[3].ul64[0] = SCE_GS_SET_ZBUF(db.draw0.zbuf1.ZBP, SCE_GS_PSMZ16S, 0);
    pkt[3].ul64[1] = SCE_GS_ZBUF_1;

    *D2_MADR = (u_int) pkt | DMA_SPR;
    *D2_QWC = 4;
    *D_PCR = 1 << SCE_DMA_GIF;
    *D_STAT = 1 << SCE_DMA_GIF;
    *D2_CHCR = DMA_START;
    sceGsSyncPath(0, 0);

    pwkFlowingLight = wkFlowingLight;
    for (i = 0; i < 50; i++) {
        sceVu0AddVector(pwkFlowingLight->pos, pwkFlowingLight->pos, pwkFlowingLight->vec);
        if (pwkFlowingLight->pos[1] < -200.0f) {
            pwkFlowingLight->pos[1] = 0.0f;
        }
        sceVu0CopyVector(pos, pwkFlowingLight->pos);
        pos[0] += sin(pwkFlowingLight->rot) * 32.0f;
        pos[2] = -pos[2];
        pwkFlowingLight->rot += pwkFlowingLight->d_rot;

        sceVu0UnitMatrix(mUnit);
        mUnit[0][0] = 15.0f;
        mUnit[1][1] = 15.0f;
        sceVu0TransMatrix(mWorld, mUnit, pos);
        sceVu0MulMatrix(mScreen, view.ws, mWorld);

        n = 0;
        n += DispBall3D(&pkt[n], mScreen);
        pkt[n].ul64[0] = SCE_GIF_SET_TAG(0, 1, 0, 0, 0, 0);
        pkt[n].ul64[1] = 0;
        *D2_MADR = (u_int) pkt | DMA_SPR;
        *D2_QWC = n + 1;
        *D_PCR = 1 << SCE_DMA_GIF;
        *D_STAT = 1 << SCE_DMA_GIF;
        *D2_CHCR = DMA_START;
        sceGsSyncPath(0, 0);
        pwkFlowingLight++;
    }
}

/*
================
Filter

A trial of a coloured veil over the picture: red and blue by turns, a new colour each time
================
*/
void Filter(TASK *pTask)
{
    static sceVu0FVECTOR rgba;
    static sceDmaChan *d;
    u_long *pkt;

    d = sceDmaGetChan(SCE_DMA_GIF);
    FntPrint("nannde\n");
    switch (pTask->mode) {
    case 0:
        rgba[0] = 128.0f;
        rgba[1] = 0.0f;
        rgba[2] = 0.0f;
        rgba[3] = 64.0f;
        pTask->mode++;
        break;
    case 1:
        rgba[0] = 0.0f;
        rgba[1] = 64.0f;
        rgba[2] = 128.0f;
        rgba[3] = 64.0f;
        pTask->mode = 0;
        break;
    }

    pkt = (u_long *) 0x70000000;
    pkt[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 1, 6);
    pkt[1] = 0x444410;
    pkt[2] = SCE_GS_SET_PRIM(4, 0, 0, 0, 1, 0, 0, 0, 0);
    pkt[3] = SCE_GS_SET_RGBAQ((int) rgba[0], (int) rgba[1], (int) rgba[2], (int) rgba[3], 0);
    pkt[4] = SCE_GS_SET_XYZ((2048 - 256) << 4, (2048 - 112) << 4, 4096);
    pkt[5] = SCE_GS_SET_XYZ((2048 + 256) << 4, (2048 - 112) << 4, 4096);
    pkt[6] = SCE_GS_SET_XYZ((2048 - 256) << 4, (2048 + 112) << 4, 4096);
    pkt[7] = SCE_GS_SET_XYZ((2048 + 256) << 4, (2048 + 112) << 4, 4096);
    sceDmaSendN(d, (void *) ((u_int) pkt | DMA_SPR), 4);
    sceGsSyncPath(0, 0);
}

/*
================
DispMessage

Does nothing
================
*/
int DispMessage(APD_WORK *apdw)
{
    return 0;
}

/*
================
InitSaveStep

Starts the task that saves the game to the memory card, with all questions it has
================
*/
void InitSaveStep(void)
{
    fEndSaveTask = FALSE;
    pSaveTask = SetTask(sys_task, ExecSaveStep, &fEndSaveTask, 6);
    init_card_write();
}

/*
================
WaitSaveStep

Returns TRUE when the task is over
================
*/
int WaitSaveStep(void)
{
    return fEndSaveTask;
}

/*
================
ExecSaveStep

mode 1 looks for a card, 5 and 6 save, 10 and 11 ask whether to format the card, 12 and 13 do it, 20 and 21 make the file, 30 and 31 ask whether to go
on without a card, 40 and 41 with a full one. 50 and 51 say that it failed, and stay so. The answer select is 0 for yes and 1 for no
================
*/
static void ExecSaveStep(TASK *pTask)
{
    static TEXT_MESSAGE *caution;
    static TEXT_MESSAGE *text;
    static TEXT_MESSAGE *yn;
    static int select;
    int *pfEnd;
    int result;

    pfEnd = pTask->work;
    *pfEnd = FALSE;
    switch (pTask->mode) {
    case 0:
        caution = CreateTextMessage(mcard_msg02, 256, 84, 0.75f);
        pTask->mode++;
        break;
    case 1:
        result = get_mcard(1);
        if (result < -9) {
            pTask->mode = 30;
            break;
        }
        pTask->mode = 5;
        // and on at once
    case 5:
        init_card_write();
        pTask->mode = 6;
        // and on at once
    case 6:
        result = card_write_step();
        switch (result) {
        case 1:
            KillTask(pTask);
            return;
        case -1:
            result = get_mcard(5);
            if (result < 0) {
                switch (result) {
                case sceMcResNoFormat:
                    pTask->mode = 10;
                    break;
                case sceMcResNoEntry:
                    pTask->mode = 20;
                    break;
                default:
                    pTask->mode = 50;
                    break;
                }
            }
            break;
        }
        DispTextMessage(caution);
        break;

    case 10:
        text = CreateTextMessage(mcard_msg05, 256, 84, 0.75f);
        yn = CreateTextMessage(mcard_msg01, 256, 154, 0.75f);
        select = 1;
        pTask->mode++;
        // and on at once
    case 11:
        if (system_data.PadTrig & SCE_PADLup) {
            select = 1 - select;
        } else if (system_data.PadTrig & SCE_PADLdown) {
            select = 1 - select;
        } else if (system_data.PadTrig & SCE_PADRright) {
            DeleteTextMessage(text);
            DeleteTextMessage(yn);
            if (select == 0) {
                pTask->mode = 12;
            } else {
                pTask->mode = 0;
            }
            break;
        }
        yn->rows[select].anm->rgba[3] = 128.0f;
        yn->rows[1 - select].anm->rgba[3] = 64.0f;
        DispTextMessage(text);
        DispTextMessage(yn);
        break;
    case 12:
        init_card_format();
        pTask->mode++;
        // and on at once
    case 13:
        result = card_format_step();
        switch (result) {
        case 1:
            pTask->mode = 0;
            break;
        case -1:
            BREAKPOINT();
            break;
        }
        DispTextMessage(caution);
        break;

    case 20:
        init_card_create();
        pTask->mode++;
        // and on at once
    case 21:
        result = card_create();
        switch (result) {
        case 1:
            pTask->mode = 0;
            break;
        case -1:
            BREAKPOINT();
            break;
        }
        DispTextMessage(caution);
        break;

    case 30:
        text = CreateTextMessage(mcard_msg00, 256, 84, 0.75f);
        yn = CreateTextMessage(mcard_msg01, 256, 154, 0.75f);
        select = 1;
        pTask->mode++;
        // and on at once
    case 31:
        if (system_data.PadTrig & SCE_PADLup) {
            select = 1 - select;
        } else if (system_data.PadTrig & SCE_PADLdown) {
            select = 1 - select;
        } else if (system_data.PadTrig & SCE_PADRright) {
            DeleteTextMessage(text);
            DeleteTextMessage(yn);
            if (select == 0) {
                KillTask(pTask);
                return;
            }
            pTask->mode = 0;
            break;
        }
        yn->rows[select].anm->rgba[3] = 128.0f;
        yn->rows[1 - select].anm->rgba[3] = 64.0f;
        DispTextMessage(text);
        DispTextMessage(yn);
        break;

    case 40:
        text = CreateTextMessage(mcard_msg03, 256, 84, 0.75f);
        yn = CreateTextMessage(mcard_msg01, 256, 154, 0.75f);
        select = 1;
        pTask->mode++;
        // and on at once
    case 41:
        if (system_data.PadTrig & SCE_PADLup) {
            select = 1 - select;
        } else if (system_data.PadTrig & SCE_PADLdown) {
            select = 1 - select;
        } else if (system_data.PadTrig & SCE_PADRright) {
            DeleteTextMessage(text);
            DeleteTextMessage(yn);
            if (select == 0) {
                KillTask(pTask);
                return;
            }
            pTask->mode = 0;
            break;
        }
        yn->rows[select].anm->rgba[3] = 128.0f;
        yn->rows[1 - select].anm->rgba[3] = 64.0f;
        DispTextMessage(text);
        DispTextMessage(yn);
        break;

    case 50:
        text = CreateTextMessage(mcard_msg06, 256, 84, 0.75f);
        pTask->mode++;
        // and on at once
    case 51:
        DispTextMessage(text);
        break;

    case TASK_MODE_KILL:
        DeleteTextMessage(caution);
        *pfEnd = TRUE;
        break;
    }
}

/*
================
InitLoadStep

Starts the task that loads the game from the memory card
================
*/
void InitLoadStep(void)
{
    pLoadTask = SetTask(sys_task, ExecLoadStep, &fEndLoadTask, 6);
    init_card_read();
}

/*
================
WaitLoadStep

Returns TRUE when the task is over
================
*/
int WaitLoadStep(void)
{
    return fEndLoadTask;
}

/*
================
ExecLoadStep

mode 1 looks for a card, 10 and 11 load. The others say what is wrong and wait for another card: 20 and 21 there is none, 30 and 31 it is of another
kind, 40, 41, 50 and 51 it has no game. 12, 60 and 61 stay: the game is of an old version, or can't be read
================
*/
static void ExecLoadStep(TASK *pTask)
{
    static TEXT_MESSAGE *caution;
    static TEXT_MESSAGE *text;
    static TEXT_MESSAGE *yn;
    int result;
    int *pfEnd;

    pfEnd = pTask->work;
    *pfEnd = FALSE;
    FntPrint("pTask->mode = %d\n", pTask->mode);
    switch (pTask->mode) {
    case 0:
        caution = CreateTextMessage(mcard_msg02, 256, 84, 0.75f);
        pTask->mode++;
        break;
    case 1:
        result = get_mcard(0);
        switch (result) {
        case 0:
            pTask->mode = 20;
            break;
        case 2:
            pTask->mode = 10;
            break;
        default:
            pTask->mode = 30;
            break;
        }
        break;

    case 10:
        init_card_read();
        pTask->mode++;
        // and on at once
    case 11:
        result = card_read_step();
        switch (result) {
        case 1:
            if (((GAME_WORK *) READ_BUFFER)->ver != 1) {
                text = CreateTextMessage(mcard_msg11, 256, 84, 0.75f);
                pTask->mode = 12;
                break;
            }
            KillTask(pTask);
            return;
        case -1:
            result = get_mcard(5);
            if (result < 0) {
                switch (result) {
                case sceMcResNoFormat:
                    pTask->mode = 40;
                    break;
                case sceMcResNoEntry:
                    pTask->mode = 50;
                    break;
                default:
                    pTask->mode = 60;
                    break;
                }
            }
            break;
        }
        DispTextMessage(caution);
        break;

    case 20:
        text = CreateTextMessage(mcard_msg07, 256, 84, 0.75f);
        pTask->mode++;
        // and on at once
    case 21:
        DispTextMessage(text);
        if (get_mcard(0) != 0) {
            DeleteTextMessage(text);
            pTask->mode = 1;
        }
        break;

    case 30:
        text = CreateTextMessage(mcard_msg08, 256, 84, 0.75f);
        pTask->mode++;
        // and on at once
    case 31:
        DispTextMessage(text);
        if (get_mcard(0) == 2) {
            DeleteTextMessage(text);
            pTask->mode = 1;
        }
        break;

    case 40:
    case 50:
        text = CreateTextMessage(mcard_msg09, 256, 84, 0.75f);
        pTask->mode++;
        // and on at once
    case 41:
    case 51:
        DispTextMessage(text);
        if (get_mcard(0) == 0) {
            DeleteTextMessage(text);
            pTask->mode = 1;
        }
        break;

    case 60:
        text = CreateTextMessage(mcard_msg06, 256, 84, 0.75f);
        pTask->mode++;
        // and on at once
    case 12:
    case 61:
        DispTextMessage(text);
        break;

    case TASK_MODE_KILL:
        DeleteTextMessage(caution);
        *pfEnd = TRUE;
        break;
    }
}

/*
================
_disp_2d_anime

Draws a picture flat on the screen, without the queue of the others: sends its texture and a packet for each part. pos counts from the picture's top
left. Always 0
================
*/
int _disp_2d_anime(APD_WORK *apdw)
{
    QWdata *pkt = (QWdata *) 0x70000000;    // our name
    int j;
    int k;
    APD_PART *part;
    sceVu0FMATRIX mWork;
    sceVu0FMATRIX mWorld;
    sceVu0FMATRIX mUnit;
    sceVu0FMATRIX mScale;
    sceVu0FVECTOR ver[4];

    kkSetApdPart(apdw);
    kkApdPartTimer(apdw);
    send_image(apdw, 0x1600);

    kkUnitMatrix(mUnit);
    kkScaleMatrixVector(mScale, apdw->scale);
    if (apdw->flg & APD_MIRROR) {
        mScale[0][0] = -mScale[0][0];
    }
    mScale[1][1] *= 0.5f;
    sceVu0RotMatrix(mWorld, mUnit, apdw->rot);
    kkMulMatrix(mWorld, mScale, mWorld);
    mWorld[3][0] += apdw->pos[0];
    mWorld[3][1] += apdw->pos[1];
    mWorld[3][2] -= apdw->pos[2];

    for (j = 0, part = apdw->part; j < apdw->part_nums; j++, part++) {
        kkMulMatrix(mWork, mWorld, part->mat);
        for (k = 0; k < 4; k++) {
            kkApplyMatrix(ver[k], mWork, part->ver[k]);
            ver[k][0] += 2048.0f - 256.0f;
            ver[k][1] += 2048.0f - 112.0f;
        }

        pkt[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 0, 1, 0, 1, 0, 0, 0, 0), 0, 10);
        pkt[0].ul64[1] = 0x5252525216;
        pkt[1].ul64[0] = part->tex0;
        kkFTOI0Vector(pkt[2].ivec, apdw->rgba);
        kkCopyVector(pkt[3].fvec, part->tex2[0]);
        kkFTOI4Vector(pkt[4].ivec, ver[0]);
        kkCopyVector(pkt[5].fvec, part->tex2[1]);
        kkFTOI4Vector(pkt[6].ivec, ver[1]);
        kkCopyVector(pkt[7].fvec, part->tex2[2]);
        kkFTOI4Vector(pkt[8].ivec, ver[2]);
        kkCopyVector(pkt[9].fvec, part->tex2[3]);
        kkFTOI4Vector(pkt[10].ivec, ver[3]);

        *D2_MADR = (u_int) pkt | DMA_SPR;
        *D2_QWC = 11;
        *D_PCR = 1 << SCE_DMA_GIF;
        *D_STAT = 1 << SCE_DMA_GIF;
        *D2_CHCR = DMA_START;
        SYNC_P();
        sceGsSyncPath(0, 0);
    }
    return 0;
}

// The beds of the menu, in the order of their ring: the pictures of the places, the beds (actors both), and the flags that say whether one is known.
// The last is the bed that the player lies in: DoBedMenu fills it in
static int bed_back_id[8] = { 342, 339, 340, 341, 343, 344, 345, -1 };
static int bed_id[8] = { 226, 61, 109, 160, 252, 253, 254, -1 };
static int bed_flg[8] = { 2108, 2105, 2106, 2107, 2109, 2110, 2111, -1 };

BED_MENU_WORK *wkBedMenu = &bed_menu_work;

/*
================
InitBedMenu
================
*/
void InitBedMenu(void)
{
    wkBedMenu->step = 0;
}

/*
================
get_bed_no

Returns the place of a bed in the menu, -1 if it has none
================
*/
int get_bed_no(int id)
{
    int j;

    for (j = 0; j < 8; j++) {
        if (id == bed_id[j]) {
            return j;
        }
    }
    return -1;
}

/*
================
DoBedMenu

The menu that asks in which bed the player wants to wake up: a ring of pictures of the places, which left and right turn. step 0 begins, 1 waits for a
button, 2 and 3 turn the ring, 4 fades it out. Returns 1 when a bed is chosen; its actor is in the global variable 0 then, and its place in 6
================
*/
int DoBedMenu(void)
{
    ACTOR *pActor;
    int i;
    float deg;
    VAR v;
    int w;    // our name

    switch (wkBedMenu->step) {
    case 0:
        v = GetGV(GV_BED_ACTOR);
        if (v.v.i == 0) {
            v.v.i = bed_id[0];
        }
        i = get_bed_no(v.v.i);
        bed_flg[7] = bed_flg[i];
        bed_back_id[7] = bed_back_id[i];
        bed_id[7] = bed_id[i];

        for (i = 0; i < 8; i++) {
            pActor = search_actor(bed_back_id[i]);
            ASSERT(pActor!=NULL, 2445);
            wkBedMenu->back[i].anm = create_anime(pActor->apd, 0);
            set_anime(wkBedMenu->back[i].anm, 0);

            InitText2(&wkBedMenu->back[i].name, zone_name[i]);
            w = SetFontTexture2(&wkBedMenu->back[i].name);
            SetTextPos(&wkBedMenu->back[i].name, 256 - w / 2, 86);
        }

        for (i = 0; i < 7; i++) {
            pActor = search_actor(bed_id[i]);
            if (pActor != NULL) {
                break;
            }
        }
        wkBedMenu->nSelect = i;
        wkBedMenu->bed_anm = create_anime(pActor->apd, 0);
        set_anime(wkBedMenu->bed_anm, 3);
        wkBedMenu->bed_anm->pos[0] = 256.0f;
        wkBedMenu->bed_anm->pos[1] = 168.0f;
        wkBedMenu->bed_anm->pos[2] = 0.0f;
        wkBedMenu->bed_anm->scale[0] = 0.5f;
        wkBedMenu->bed_anm->scale[1] = 0.5f;
        wkBedMenu->fade = 1.0f;
        wkBedMenu->angle = 90.0f - wkBedMenu->nSelect * 45.0f;
        if (wkBedMenu->angle > 180.0f) {
            wkBedMenu->angle -= 360.0f;
        }
        wkBedMenu->angle += 360.0f;
        wkBedMenu->step++;
        break;

    case 1:
        if (system_data.PadTrig & SCE_PADLright) {
            wkBedMenu->step = 2;
            wkBedMenu->timer = 8;
        } else if (system_data.PadTrig & SCE_PADLleft) {
            wkBedMenu->step = 3;
            wkBedMenu->timer = 8;
        } else if (system_data.PadTrig & SCE_PADRright) {
            wkBedMenu->timer = 128;
            wkBedMenu->step = 4;
        }
        break;

    case 2:
        wkBedMenu->angle += 4.5f;
        if (wkBedMenu->timer-- < 0) {
            wkBedMenu->nSelect--;
            if (wkBedMenu->nSelect < 0) {
                wkBedMenu->nSelect = 7;
            }
            if ((pGameWork->flg_array[bed_flg[wkBedMenu->nSelect] / 8] >> (bed_flg[wkBedMenu->nSelect] % 8)) & 1) {
                wkBedMenu->step = 1;
            } else {
                wkBedMenu->timer = 8;
                wkBedMenu->step = 2;
            }
        }
        break;

    case 3:
        wkBedMenu->angle -= 4.5f;
        if (wkBedMenu->timer-- < 0) {
            wkBedMenu->nSelect++;
            wkBedMenu->nSelect %= 8;
            if ((pGameWork->flg_array[bed_flg[wkBedMenu->nSelect] / 8] >> (bed_flg[wkBedMenu->nSelect] % 8)) & 1) {
                wkBedMenu->step = 1;
            } else {
                wkBedMenu->timer = 8;
                wkBedMenu->step = 3;
            }
        }
        break;

    case 4:
        if (wkBedMenu->timer-- > 0) {
            wkBedMenu->fade -= 1.0f / 128.0f;
        } else {
            scePrintf("bed_id=%d\n", bed_id[wkBedMenu->nSelect]);
            SetGV(GV_BED_ACTOR, bed_id[wkBedMenu->nSelect]);
            SetGV(GV_BED, wkBedMenu->nSelect);
            for (i = 0; i < 8; i++) {
                delete_anime(wkBedMenu->back[i].anm);
                DeleteText2(&wkBedMenu->back[i].name);
            }
            delete_anime(wkBedMenu->bed_anm);
            return 1;
        }
        break;
    }

    for (i = 0, deg = wkBedMenu->angle * M_PI / 180.0f; i < 8; i++, deg += M_PI / 4.0f) {
        float light;
        float scale;

        light = sinf(deg) + 1.0f;
        light *= 0.25f;
        light += 0.5f;
        scale = light;
        light *= 128.0f;
        wkBedMenu->back[i].anm->pos[0] = cosf(deg) * 200.0f + 256.0f;
        wkBedMenu->back[i].anm->pos[1] = sinf(deg) * 50.0f + 112.0f;
        wkBedMenu->back[i].anm->pos[2] = 500.0f - wkBedMenu->back[i].anm->pos[1];
        wkBedMenu->back[i].anm->rgba[0] = light * wkBedMenu->fade;
        wkBedMenu->back[i].anm->rgba[1] = light * wkBedMenu->fade;
        wkBedMenu->back[i].anm->rgba[2] = light * wkBedMenu->fade;
        wkBedMenu->back[i].anm->scale[0] = scale * 1.25f;
        wkBedMenu->back[i].anm->scale[1] = scale * 1.25f;
        if ((pGameWork->flg_array[bed_flg[i] / 8] >> (bed_flg[i] % 8)) & 1) {
            otkSetScreenAnm(wkBedMenu->back[i].anm);
        }
    }

    wkBedMenu->bed_anm->rgba[0] = wkBedMenu->fade * 128.0f;
    wkBedMenu->bed_anm->rgba[1] = wkBedMenu->fade * 128.0f;
    wkBedMenu->bed_anm->rgba[2] = wkBedMenu->fade * 128.0f;

    wkBedMenu->back[wkBedMenu->nSelect].name.anm->rgba[0] = wkBedMenu->fade * 128.0f;
    wkBedMenu->back[wkBedMenu->nSelect].name.anm->rgba[1] = wkBedMenu->fade * 128.0f;
    wkBedMenu->back[wkBedMenu->nSelect].name.anm->rgba[2] = wkBedMenu->fade * 128.0f;
    if ((pGameWork->flg_array[bed_flg[wkBedMenu->nSelect] / 8] >> (bed_flg[wkBedMenu->nSelect] % 8)) & 1) {
        otkSetScreenAnm(wkBedMenu->back[wkBedMenu->nSelect].name.anm);
    }
    otkSetScreenAnm(wkBedMenu->bed_anm);
    kkDrawCloud(64.0f);
    return 0;
}

/*
================
RestoreMasterEmotion

Starts the emotions over, but keeps three of them: 0, 1 and 21
================
*/
void RestoreMasterEmotion(void)
{
    float emo0 = pGameWork->emotion[EMO_HUNGRY];
    float emo1 = pGameWork->emotion[EMO_SLEEPY];
    float emo21 = pGameWork->emotion[21];

    KJ_Reset();
    KJ_SetValue(0, emo0);
    KJ_SetValue(1, emo1);
    KJ_SetValue(21, emo21);
}
