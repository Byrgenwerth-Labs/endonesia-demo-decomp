/*
====================================================================================================

    disp_font.c -- texts for the programmers, of 8 x 8 points, on top of the picture

    FntPrint only collects the letters: each one is a packet for the graphics interface with a
    strip of two triangles. FntFlush sends them all, once for every picture.

====================================================================================================
*/
#include "common.h"

#define FNT_CLUT 0x1200                   // where the font's colours and points are in the GS's memory
#define FNT_TEXTURE 0x1204
#define FNT_SIZE 8                        // of a letter, in points
#define FNT_PACKET_SIZE 7                 // of a letter's packet, in quadwords
#define FNT_MARGIN 16                     // where the first letter stands

static char msgbuf[4096];
static u_long pktbuf[65536];              // room for 4681 letters. Nothing checks it

static FNT_PACKET *pCurrent;
static sceDmaChan *chanGif;
static int pos_x;
static int pos_y;
static int num_letter;
static int fnt_pitch;
static int scrw;
static int scrh;

int print_flg;

static u_long fnt_init_pkt[8] __attribute__((aligned(16))) = {
    SCE_GIF_SET_TAG(3, 1, 0, 0, 0, 1), SCE_GIF_PACKED_AD,
    0, SCE_GS_TEST_1,
    SCE_GS_SET_ALPHA(0, 1, 0, 1, 0x80), SCE_GS_ALPHA_1,
    SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0), SCE_GS_TEX1_1
};

// a letter: everything but its position and that of its picture is always the same
static u_long fnt_packet[14] __attribute__((aligned(16))) = {
    SCE_GIF_SET_TAG(1, 0, 0, 0, 1, 12), 0xF43434343160,
    SCE_GS_SET_PRIM(4, 0, 1, 0, 0, 0, 1, 0, 0), SCE_GS_SET_TEX0(FNT_TEXTURE, 2, SCE_GS_PSMT8, 7, 7, 1, 1, FNT_CLUT, 0, 0, 0, 1),
    SCE_GS_SET_RGBAQ(0x80, 0x80, 0x80, 0x80, 0), SCE_GS_SET_UV(0, 0),
    SCE_GS_SET_XYZ(0, 0, 1), SCE_GS_SET_UV(0x80 << 4, 0),
    SCE_GS_SET_XYZ(0x10 << 4, 0, 1), SCE_GS_SET_UV(0, 0x80 << 4),
    SCE_GS_SET_XYZ(0, 0x8 << 4, 1), SCE_GS_SET_UV(0x80 << 4, 0x80 << 4),
    SCE_GS_SET_XYZ(0x10 << 4, 0x8 << 4, 1), 0
};

u_int fnt_clut[256] __attribute__((aligned(16)));

/*
================
FntInit

Makes the font's 256 greys and copies them and its picture into the memory of the GS.
================
*/
void FntInit(int width, int height)
{
    int i;
    sceGsLoadImage cp;

    print_flg = 1;
    scrw = width;
    scrh = height;
    fnt_pitch = width / 320 * FNT_SIZE;

    for (i = 0; i < 256; i++) {
        fnt_clut[i] = SCE_GS_SET_RGBAQ(i, i, i, 0x80, 0);
    }
    fnt_clut[0] = 0;
    FlushCache(WRITEBACK_DCACHE);

    chanGif = sceDmaGetChan(SCE_DMA_GIF);

    sceGsSetDefLoadImage(&cp, FNT_CLUT, 1, SCE_GS_PSMCT32, 0, 0, 16, 16);
    FlushCache(WRITEBACK_DCACHE);
    sceGsExecLoadImage(&cp, (u_long128 *) fnt_clut);
    sceDmaSync(chanGif, 0, 0);
    sceGsSyncPath(0, 0);

    sceGsSetDefLoadImage(&cp, FNT_TEXTURE, 2, SCE_GS_PSMT8, 0, 0, 128, 128);
    FlushCache(WRITEBACK_DCACHE);
    sceGsExecLoadImage(&cp, (u_long128 *) ascii_font);
    sceDmaSync(chanGif, 0, 0);
    sceGsSyncPath(0, 0);
}

/*
================
FntReset
================
*/
void FntReset(void)
{
    pCurrent = (FNT_PACKET *) pktbuf;
    pos_x = FNT_MARGIN;
    pos_y = FNT_MARGIN;
    num_letter = 0;
}

/*
================
FntFlush
================
*/
void FntFlush(void)
{
    FlushCache(WRITEBACK_DCACHE);
    sceDmaSendN(chanGif, fnt_init_pkt, sizeof(fnt_init_pkt) / 16);
    sceGsSyncPath(0, 0);

    if (num_letter > 0) {
        (pCurrent - 1)->GifTagL |= SCE_GIF_SET_TAG(0, 1, 0, 0, 0, 0);          // the end of the packet
        FlushCache(WRITEBACK_DCACHE);
        sceDmaSendN(chanGif, pktbuf, num_letter * FNT_PACKET_SIZE);
        sceGsSyncPath(0, 0);
    }
}

/*
================
FntPut

The font's picture has 16 letters in a row, from the space on.
================
*/
void FntPut(int c)
{
    int u;
    int v;

    if (c == '\n') {
        pos_x = FNT_MARGIN;
        pos_y += FNT_SIZE;
        return;
    }
    if (c - ' ' < 0) {
        return;
    }
    u = ((c - ' ') & 15) * FNT_SIZE;
    v = (c - ' ') / 16 * FNT_SIZE;
    *pCurrent = *(FNT_PACKET *) fnt_packet;
    pCurrent->uv0 = SCE_GS_SET_UV(u << 4, v << 4);
    pCurrent->uv1 = SCE_GS_SET_UV((u + FNT_SIZE) << 4, v << 4);
    pCurrent->uv2 = SCE_GS_SET_UV(u << 4, (v + FNT_SIZE) << 4);
    pCurrent->uv3 = SCE_GS_SET_UV((u + FNT_SIZE) << 4, (v + FNT_SIZE) << 4);

    pCurrent->xyzf0 = SCE_GS_SET_XYZ((2048 - scrw / 2 + pos_x) << 4, (2048 - scrh / 2 + pos_y) << 4, 256);
    pCurrent->xyzf1 = SCE_GS_SET_XYZ((2048 - scrw / 2 + (pos_x + fnt_pitch)) << 4, (2048 - scrh / 2 + pos_y) << 4, 256);
    pCurrent->xyzf2 = SCE_GS_SET_XYZ((2048 - scrw / 2 + pos_x) << 4, (2048 - scrh / 2 + (pos_y + FNT_SIZE)) << 4, 256);
    pCurrent->xyzf3 = SCE_GS_SET_XYZ((2048 - scrw / 2 + (pos_x + fnt_pitch)) << 4, (2048 - scrh / 2 + (pos_y + FNT_SIZE)) << 4, 256);

    pos_x += fnt_pitch;
    pCurrent++;
    num_letter++;
}

/*
================
_print
================
*/
void _print(char *str)
{
    char *p = str;
    int c;

    while ((c = *p++)) {
        FntPut(c);
    }
}

/*
================
FntPrint
================
*/
void FntPrint(char *fmt, ...)
{
    if (print_flg) {
        va_list ap;    // our name

        va_start(ap, fmt);
        vsprintf(msgbuf, fmt, ap);
        _print(msgbuf);
    }
}

// what test_put shows: all of the font's picture, on a square of 16 x 8 points
static u_long test_ascii[14] __attribute__((aligned(16))) = {
    SCE_GIF_SET_TAG(1, 1, 0, 0, 1, 12), 0xF43434343160,
    SCE_GS_SET_PRIM(4, 0, 1, 0, 0, 0, 1, 0, 0), SCE_GS_SET_TEX0(FNT_TEXTURE, 2, SCE_GS_PSMT8, 7, 7, 1, 1, FNT_CLUT, 0, 0, 0, 1),
    SCE_GS_SET_RGBAQ(0x80, 0x80, 0x80, 0x80, 0x3F800000), SCE_GS_SET_UV(0, 0),
    SCE_GS_SET_XYZ(0, 0, 1), SCE_GS_SET_UV(0x80 << 4, 0),
    SCE_GS_SET_XYZ(0x10 << 4, 0, 1), SCE_GS_SET_UV(0, 0x80 << 4),
    SCE_GS_SET_XYZ(0, 0x8 << 4, 1), SCE_GS_SET_UV(0x80 << 4, 0x80 << 4),
    SCE_GS_SET_XYZ(0x10 << 4, 0x8 << 4, 1), 0
};

/*
================
test_put
================
*/
void test_put(void)
{
    FlushCache(WRITEBACK_DCACHE);
    sceDmaSendN(chanGif, test_ascii, sizeof(test_ascii) / 16);
    sceDmaSync(chanGif, 0, 0);
}
