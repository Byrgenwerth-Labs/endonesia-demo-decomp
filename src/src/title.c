// title.c -- the title picture

#include "common.h"

#define TITLE_TIME 300                    // pictures that the title stays
#define TITLE_TEXTURE 0x3000              // in the GS's memory, in blocks of 256 bytes: the table of colours, and the picture behind it
#define TITLE_CLUT_SIZE 4

static u_int tex_adrs = TITLE_TEXTURE;

// The tag says two registers, but means one of the kind "value and number", twice: so 68 goes into PRIM
u_long init_packet[] = {
    SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 2), SCE_GIF_PACKED_AD,
    0, SCE_GS_TEST_1,
    SCE_GS_SET_ALPHA(0, 1, 0, 1, 0), SCE_GS_ALPHA_1
};

// The picture as a strip of two triangles over the whole screen. DispTitle sets the brightness, in tex_packet[3]
u_long tex_packet[] = {
    SCE_GIF_SET_TAG(1, 1, 0, 0, 1, 12), 0xF43434343610L,    // the registers of the values below, from the right to the left: PRIM, RGBAQ, TEX0 ...
    SCE_GS_SET_PRIM(4, 0, 1, 0, 1, 0, 1, 0, 0), SCE_GS_SET_RGBAQ(0x80, 0x80, 0x80, 0x80, 0),
    SCE_GS_SET_TEX0(TITLE_TEXTURE + TITLE_CLUT_SIZE, 8, SCE_GS_PSMT8, 9, 9, 1, 0, TITLE_TEXTURE, 0, 0, 0, 1),
    SCE_GS_SET_UV(0, 0), SCE_GS_SET_XYZ((2048 - 256) << 4, (2048 - 112) << 4, 0),
    SCE_GS_SET_UV(512 << 4, 0), SCE_GS_SET_XYZ((2048 + 256) << 4, (2048 - 112) << 4, 0),
    SCE_GS_SET_UV(0, 448 << 4), SCE_GS_SET_XYZ((2048 - 256) << 4, (2048 + 112) << 4, 0xE00),
    SCE_GS_SET_UV(512 << 4, 448 << 4), SCE_GS_SET_XYZ((2048 + 256) << 4, (2048 + 112) << 4, 0xE00),
    0
};
static sceDmaChan *dmaGIF;
int title_mode;

/*
================
LoadImage

Copies a picture into the GS's memory, in pieces of up to 64 KB, with its 256 colours in front if it has them.
================
*/
static void LoadImage(TEXTURE_INFO *pTexInfo)
{
    sceGsLoadImage image;
    u_char *p;
    int block;
    int y;
    short dpsm;

    p = pTexInfo->addr;
    if (pTexInfo->bitcount == 8) {
        sceGsSetDefLoadImage(&image, tex_adrs, 1, SCE_GS_PSMCT32, 0, 0, 16, 16);
        FlushCache(WRITEBACK_DCACHE);
        sceGsExecLoadImage(&image, (u_long128 *) p);
        sceGsSyncPath(0, 0);
        tex_adrs += TITLE_CLUT_SIZE;
        p += 256 * 4;
        dpsm = SCE_GS_PSMT8;
    } else {
        dpsm = SCE_GS_PSMCT32;
    }

    if (0x10000 / pTexInfo->width * pTexInfo->bitcount / 8 < pTexInfo->height) {
        block = 0x10000 / pTexInfo->width * pTexInfo->bitcount / 8;
    } else {
        block = pTexInfo->height;
    }

    y = 0;
    while (y < pTexInfo->height) {
        sceGsSetDefLoadImage(&image, tex_adrs, pTexInfo->width / 64, dpsm, 0, y, pTexInfo->width, block);
        FlushCache(WRITEBACK_DCACHE);
        sceGsExecLoadImage(&image, (u_long128 *) p);
        sceGsSyncPath(0, 0);
        p += block * pTexInfo->width * pTexInfo->bitcount / 8;
        y += block;
    }

    if (pTexInfo->bitcount == 8) {
        tex_adrs += pTexInfo->width * pTexInfo->height / 256;
    } else {
        tex_adrs += pTexInfo->width * pTexInfo->height / 64;
    }
}

/*
================
InitTitle

Doesn't use its parameter, the address of the picture.
================
*/
void InitTitle(u_int work)
{
    APD_DATA *pApdData;    // our name

    tex_adrs = TITLE_TEXTURE;
    title_mode = 0;
    pApdData = LoadApdData(READ_BUFFER);
    LoadImage(&pApdData->texture_info);
}

/*
================
DispTitle

Shows the picture for five seconds, darkens it in two, and removes itself.
================
*/
void DispTitle(TASK *pTask)
{
    static int c;

    switch (pTask->mode) {
    case 0:
        c = 128;
        pTask->timer = TITLE_TIME;
        pTask->mode = 1;
        // falls through
    case 1:
        if (pTask->timer-- < 0) {
            pTask->mode++;
        }
        break;
    case 2:
        c--;
        if (c <= 0) {
            pTask->mode = 3;
        }
        break;
    case 3:
        SetTask(sys_task, FadeOut, NULL, 5);
        SetFadeInit(0, 0, 0);
        KillTask(pTask);
        return;
    case TASK_MODE_KILL:
        break;
    }

    tex_packet[3] = SCE_GS_SET_RGBAQ(c, c, c, 0x80, 0);

    dmaGIF = sceDmaGetChan(SCE_DMA_GIF);
    FlushCache(WRITEBACK_DCACHE);
    sceDmaSendN(dmaGIF, init_packet, 3);
    sceGsSyncPath(0, 0);

    sceDmaSendN(dmaGIF, tex_packet, 7);
    sceGsSyncPath(0, 0);
}
