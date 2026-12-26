// test.c -- drawing with vector unit 0: the pictures' textures, the actors, the pictures on the screen, the rain, the sea, lamps, and dark rooms
//
// Where assembly stands in a function, the comment in front of it says what it works out. It is for vector unit 0, for which C has no instructions.

#include "common.h"
#include "../disp/inline.h"

// The number behind a GIF tag lists the registers of the values that follow, a hexadecimal digit for each, the first one on the right: 1 a colour,
// 2 and 3 a place in the texture (ST, UV), 4 and 5 a place on the screen with fog and without, 6 and 7 a texture for each of the two sets of
// registers, and with E the register's number stands beside its value

// The scratchpad behind the packets, while an actor is drawn. Our names
#define SPR_PACKET ((QWdata *) 0x70000000)                  // kkApdMakePacketNormal: the packets of the actor itself
#define SPR_M_SHADOW ((sceVu0FVECTOR *) 0x70002EC0)         // the actor laid down on the ground, away from the sun
#define SPR_M_WORLD ((sceVu0FVECTOR *) 0x70002F00)          // the actor's place in the world
#define SPR_M_SCREEN ((sceVu0FVECTOR *) 0x70002F40)         // ... and on the screen, or in the picture of the shadow
#define SPR_RECT_VER ((sceVu0FVECTOR *) 0x70003E00)         // the corners of the rectangle that has the shadow of all parts (kkMakeShadowRect)
#define SPR_RECT_TEX ((sceVu0FVECTOR *) 0x70003E40)         // ... and their places in the picture of the shadow
#define SPR_M_WORLD2 ((sceVu0FVECTOR *) 0x70003F00)         // kkApdMakePacketNormal needs both at a time
#define SPR_M_SCREEN2 ((sceVu0FVECTOR *) 0x70003F40)
#define SPR_GIFTAG (*(u_long *) 0x70003F80)                 // the same for all parts

#define SHADOW_ADRS 0x1400                // the picture of the shadow in the GS's memory

#define RANDOM_RAIN(min, max) (kkRainRand() % ((max) + 1 - (min)) + (min))    // our names
#define RANDOM_WIND(min, max) (kkWindRand() % ((max) + 1 - (min)) + (min))

kkVu1TexObj plit_obj;
kkVu1TexObj sea_obj;
kkVu1TexObj wet_obj;
static u_int tex_adrs;

/*
================
kkRainRand

A random number from 0 to 32767 for the places of the drops: kkDrawRain starts it anew for each square, so they stay where they are
================
*/
static inline int kkRainRand(void)    // our name
{
    kke.rain_next = kke.rain_next * 1103515245 + 12345;
    return (kke.rain_next >> 16) & 0x7FFF;
}

/*
================
kkWindRand

... and one that differs with each picture
================
*/
static inline int kkWindRand(void)    // our name
{
    kke.rain_next2 = kke.rain_next2 * 1103515245 + 12345;
    return (kke.rain_next2 >> 16) & 0x7FFF;
}

/*
================
TrnsImage4

Sends the textures of all parts of a picture with 16 colours to the GS, one after the other, and notes their places in APD_PART.tex0. Each row goes
by itself: into the scratchpad, and from there to the GS.
================
*/
void TrnsImage4(APD_WORK *apdw)
{
    int i;
    int j;
    int w;
    APD_PART *part;
    u_long *trx_pkt_buf = (u_long *) 0x70000000;
    u_char *addr;

    trx_pkt_buf[0] = SCE_GIF_SET_TAG(4, 0, 0, 0, 0, 1);
    trx_pkt_buf[1] = SCE_GIF_PACKED_AD;
    trx_pkt_buf[3] = SCE_GS_BITBLTBUF;
    trx_pkt_buf[5] = SCE_GS_TRXPOS;
    trx_pkt_buf[7] = SCE_GS_TRXREG;
    trx_pkt_buf[8] = SCE_GS_SET_TRXDIR(0);
    trx_pkt_buf[9] = SCE_GS_TRXDIR;
    for (j = 0, part = apdw->part; j < apdw->part_nums; j++, part++) {
        w = (part->w + 15) / 16 * 16;
        addr = (u_char *) apdw->bmp->addr + (part->v * apdw->bmp->width + part->u) / 2;

        trx_pkt_buf[2] = SCE_GS_SET_BITBLTBUF(0, 0, 0, tex_adrs, part->tbw, SCE_GS_PSMT4);
        trx_pkt_buf[6] = SCE_GS_SET_TRXREG(w, 1);
        trx_pkt_buf[10] = SCE_GIF_SET_TAG(w / 32, 1, 0, 0, 2, 1);

        for (i = 0; i < part->h; i++) {
            *D9_SADR = 6 * 16;            // behind the packet's first six quadwords
            *D9_MADR = (u_int) addr;
            *D9_QWC = w / 32;
            *D_PCR = 1 << SCE_DMA_toSPR;
            *D_STAT = 1 << SCE_DMA_toSPR;
            *D9_CHCR = DMA_START;
            WAIT_DMA();

            trx_pkt_buf[4] = SCE_GS_SET_TRXPOS(0, 0, 0, i, 0);
            *D2_MADR = (u_int) trx_pkt_buf | DMA_SPR;
            *D2_QWC = w / 32 + 6;
            *D_PCR = 1 << SCE_DMA_GIF;
            *D_STAT = 1 << SCE_DMA_GIF;
            *D2_CHCR = DMA_START;
            SYNC_P();
            sceGsSyncPath(0, 0);
            addr += apdw->bmp->width / 2;
        }

        part->tex0 = SCE_GS_SET_TEX0(tex_adrs, part->tbw, SCE_GS_PSMT4, part->tw, part->th, 1, 0, TEX_CLUT_ADRS, SCE_GS_PSMCT32, 0, 0, 1);
        tex_adrs += (1 << part->tw << part->th) / 512;
    }
}

/*
================
TrnsImage8

The same for a picture with 256 colours, whose palette of 1024 bytes stands in front of it. While one packet is on its way, the next one is made in
the other half of the scratchpad.
================
*/
void TrnsImage8(APD_WORK *apdw)
{
    int i;
    int j;
    int sw;
    int cnt;
    int idx;
    APD_PART *part;
    u_char *addr;
    QWdata *trx_pkt_buf[2];
    QWdata *active_buffer;

    trx_pkt_buf[0] = (QWdata *) 0x70000000;
    trx_pkt_buf[1] = (QWdata *) 0x70002000;
    sw = 0;
    active_buffer = NULL;
    for (j = 0, part = apdw->part; j < apdw->part_nums + 1; j++, part++) {
        if (active_buffer) {
            sceGsSyncPath(0, 0);
            *D2_TADR = (u_int) trx_pkt_buf[1 - sw] | DMA_SPR;
            *D2_QWC = 0;
            *D_STAT = 1 << SCE_DMA_GIF;
            *D2_CHCR = DMA_START | DMA_TAGS | DMA_CHAIN;
            if (j >= apdw->part_nums) {
                break;
            }
        }

        // behind the palette
        addr = (u_char *) apdw->bmp->addr + 1024;
        addr += part->v * apdw->bmp->width + part->u;
        cnt = part->w / 16;

        // the DMA chain: these six quadwords, then each row where it lies in the picture, and an end
        active_buffer = trx_pkt_buf[sw];
        sw = 1 - sw;
        active_buffer[0].ul128 = 0;
        active_buffer[0].ui32[0] = DMA_TAG_CNT | 6;
        active_buffer[0].ui32[1] = 0;
        active_buffer[1].ul64[0] = SCE_GIF_SET_TAG(4, 0, 0, 0, 0, 1);
        active_buffer[1].ul64[1] = SCE_GIF_PACKED_AD;
        active_buffer[2].ul64[0] = SCE_GS_SET_BITBLTBUF(0, 0, 0, tex_adrs, part->tbw, SCE_GS_PSMT8);
        active_buffer[2].ul64[1] = SCE_GS_BITBLTBUF;
        active_buffer[3].ul64[0] = SCE_GS_SET_TRXPOS(0, 0, 0, 0, 0);
        active_buffer[3].ul64[1] = SCE_GS_TRXPOS;
        active_buffer[4].ul64[0] = SCE_GS_SET_TRXREG(part->w, part->h);
        active_buffer[4].ul64[1] = SCE_GS_TRXREG;
        active_buffer[5].ul64[0] = SCE_GS_SET_TRXDIR(0);
        active_buffer[5].ul64[1] = SCE_GS_TRXDIR;
        active_buffer[6].ul64[0] = SCE_GIF_SET_TAG(cnt * part->h, 1, 0, 0, 2, 1);
        active_buffer[6].ul64[1] = 0;
        for (i = 0, idx = 7; i < part->h; i++, idx++) {
            active_buffer[idx].ul128 = 0;
            active_buffer[idx].ui32[0] = DMA_TAG_REF | cnt;
            active_buffer[idx].ui32[1] = (u_int) addr;
            addr += apdw->bmp->width;
        }
        active_buffer[idx].ul128 = 0;
        active_buffer[idx].ui32[0] = DMA_TAG_END;
        active_buffer[idx].ui32[1] = 0;

        part->tex0 = SCE_GS_SET_TEX0(tex_adrs, part->tbw, SCE_GS_PSMT8, part->tw, part->th, 1, 0, TEX_CLUT_ADRS, SCE_GS_PSMCT32, 0, 0, 1);
        tex_adrs += (1 << part->tw << part->th) / 256;
    }
    sceGsSyncPath(0, 0);
}

/*
================
_send_image_i

Copies a rectangle of w x h points from a picture with 32 bits for each point into the GS's memory, behind what is there, and returns its place.
addr is the rectangle's first point.
================
*/
u_short _send_image_i(KKBMP_INFO *bmp, u_int *addr, int w, int h, int tw, int th, int tbw)
{
    u_long *trx_pkt_buf = (u_long *) 0x70000000;
    u_short adrs;                         // our name

    trx_pkt_buf[0] = SCE_GIF_SET_TAG(4, 0, 0, 0, 0, 1);
    trx_pkt_buf[1] = SCE_GIF_PACKED_AD;
    trx_pkt_buf[2] = SCE_GS_SET_BITBLTBUF(0, 0, 0, tex_adrs, tbw, SCE_GS_PSMCT32);
    trx_pkt_buf[3] = SCE_GS_BITBLTBUF;
    trx_pkt_buf[4] = SCE_GS_SET_TRXPOS(0, 0, 0, 0, 0);
    trx_pkt_buf[5] = SCE_GS_TRXPOS;
    trx_pkt_buf[6] = SCE_GS_SET_TRXREG(w, h);
    trx_pkt_buf[7] = SCE_GS_TRXREG;
    trx_pkt_buf[8] = SCE_GS_SET_TRXDIR(0);
    trx_pkt_buf[9] = SCE_GS_TRXDIR;

    // the DMA takes w quadwords of each row and leaves out the rest
    w >>= 2;
    trx_pkt_buf[10] = SCE_GIF_SET_TAG(w * h, 1, 0, 0, 2, 1);
    *D_SQWC = (w << 16) | ((bmp->width >> 2) - w);
    *D9_SADR = 6 * 16;
    *D9_MADR = (u_int) addr;
    *D9_QWC = w * h;
    *D_PCR = 1 << SCE_DMA_toSPR;
    *D_STAT = 1 << SCE_DMA_toSPR;
    *D9_CHCR = DMA_START | DMA_INTERLEAVE;
    WAIT_DMA();

    SEND_GIF((u_int) trx_pkt_buf | DMA_SPR, w * h + 6);
    sceGsSyncPath(0, 0);
    adrs = tex_adrs;
    tex_adrs += (1 << tw << th) / 64;
    return adrs;
}

/*
================
TrnsImage32

TrnsImage8 for a picture with 32 bits for each point, without a palette
================
*/
void TrnsImage32(APD_WORK *apdw)
{
    int i;
    int j;
    int sw;
    int cnt;
    int idx;
    APD_PART *part;
    u_char *addr;
    QWdata *trx_pkt_buf[2];
    QWdata *active_buffer;

    trx_pkt_buf[0] = (QWdata *) 0x70000000;
    trx_pkt_buf[1] = (QWdata *) 0x70002000;
    sw = 0;
    active_buffer = NULL;
    for (j = 0, part = apdw->part; j < apdw->part_nums + 1; j++, part++) {
        if (active_buffer) {
            sceGsSyncPath(0, 0);

            *D2_TADR = (u_int) trx_pkt_buf[1 - sw] | DMA_SPR;
            *D2_QWC = 0;
            *D_STAT = 1 << SCE_DMA_GIF;
            *D2_CHCR = DMA_START | DMA_TAGS | DMA_CHAIN;

            if (j >= apdw->part_nums) {
                break;
            }
        }

        // so many quadwords are in half the scratchpad
        if (part->h + 8 > 512) {
            scePrintf("\203T\203C\203Y\203I\201[\203o\201[ %d\n", part->h);    // サイズオーバー, "too large": in Shift-JIS
            exit(1);
        }

        addr = (u_char *) apdw->bmp->addr;
        addr += (part->v * apdw->bmp->width + part->u) * 4;
        cnt = part->w / 4;
        active_buffer = trx_pkt_buf[sw];
        sw = 1 - sw;

        active_buffer[0].ul128 = 0;
        active_buffer[0].ui32[0] = DMA_TAG_CNT | 6;
        active_buffer[0].ui32[1] = 0;
        active_buffer[1].ul64[0] = SCE_GIF_SET_TAG(4, 0, 0, 0, 0, 1);
        active_buffer[1].ul64[1] = SCE_GIF_PACKED_AD;
        active_buffer[2].ul64[0] = SCE_GS_SET_BITBLTBUF(0, 0, 0, tex_adrs, part->tbw, SCE_GS_PSMCT32);
        active_buffer[2].ul64[1] = SCE_GS_BITBLTBUF;
        active_buffer[3].ul64[0] = SCE_GS_SET_TRXPOS(0, 0, 0, 0, 0);
        active_buffer[3].ul64[1] = SCE_GS_TRXPOS;
        active_buffer[4].ul64[0] = SCE_GS_SET_TRXREG(part->w, part->h);
        active_buffer[4].ul64[1] = SCE_GS_TRXREG;
        active_buffer[5].ul64[0] = SCE_GS_SET_TRXDIR(0);
        active_buffer[5].ul64[1] = SCE_GS_TRXDIR;
        active_buffer[6].ul64[0] = SCE_GIF_SET_TAG(cnt * part->h, 1, 0, 0, 2, 1);
        active_buffer[6].ul64[1] = 0;

        for (i = 0, idx = 7; i < part->h; i++, idx++) {
            active_buffer[idx].ul128 = 0;
            active_buffer[idx].ui32[0] = DMA_TAG_REF | cnt;
            active_buffer[idx].ui32[1] = (u_int) addr;
            addr += apdw->bmp->width * 4;
        }
        active_buffer[idx].ul128 = 0;
        active_buffer[idx].ui32[0] = DMA_TAG_END;
        active_buffer[idx].ui32[1] = 0;

        part->tex0 = SCE_GS_SET_TEX0(tex_adrs, part->tbw, SCE_GS_PSMCT32, part->tw, part->th, 1, 0, 0, 0, 0, 0, 0);
        tex_adrs += (1 << part->tw << part->th) / 64;
    }
    sceGsSyncPath(0, 0);
}

static u_long tex_flush[4] = { SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1), SCE_GIF_PACKED_AD, 0, SCE_GS_TEXFLUSH };

/*
================
send_image

Sends the textures of a picture to the GS, from gs_addr on, and its palette to TEX_CLUT_ADRS. All pictures with 16 colours have the palettes of the
kanji font.
================
*/
void send_image(APD_WORK *apdw, u_int gs_addr)
{
    tex_adrs = gs_addr;
    switch (apdw->bmp->bitcount) {
    case 32:
        TrnsImage32(apdw);
        break;
    case 8:
        sceGsSetDefLoadImage((sceGsLoadImage *) 0x70000000, TEX_CLUT_ADRS, 0, 0, 0, 0, 16, 16);
        sceGsExecLoadImage((sceGsLoadImage *) 0x70000000, (u_long128 *) apdw->bmp->addr);
        sceGsSyncPath(0, 0);
        TrnsImage8(apdw);
        break;
    case 4:
        sceGsSetDefLoadImage((sceGsLoadImage *) 0x70000000, TEX_CLUT_ADRS, 0, 0, 0, 0, 8, 2);
        sceGsExecLoadImage((sceGsLoadImage *) 0x70000000, (u_long128 *) font2424_tex);
        sceGsSyncPath(0, 0);
        TrnsImage4(apdw);
        break;
    }

    *D2_MADR = (u_int) tex_flush;
    *D2_QWC = 2;
    *D_PCR = 1 << SCE_DMA_GIF;
    *D_STAT = 1 << SCE_DMA_GIF;
    *D2_CHCR = DMA_START;
    SYNC_P();
    sceGsSyncPath(0, 0);
}

sceVu0FVECTOR p_lit_tex[4] = {
    { 33.0f, 65.0f, 0.0f, 1.0f },
    { 33.0f, 95.0f, 0.0f, 1.0f },
    { 63.0f, 65.0f, 0.0f, 1.0f },
    { 63.0f, 95.0f, 0.0f, 1.0f }
};

/*
================
kkDrawPointLight2D

Draws the light of a lamp at a place on the screen: each part of the picture is the round light of the particles' texture, added to what is there
================
*/
void kkDrawPointLight2D(APD_WORK *apdw)
{
    int j;
    QWdata *buf = (QWdata *) 0x70002000;
    APD_PART *part;
    APD_PART *part2;
    sceVu0FMATRIX mWorld;
    sceVu0FMATRIX mUnit;
    sceVu0FMATRIX mScale;
    sceVu0FVECTOR *ptex;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(8, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    buf[3].ul64[0] = SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 1);
    buf[3].ul64[1] = SCE_GS_TEST_1;
    buf[4].ul64[0] = SCE_GS_SET_ALPHA(0, 2, 0, 1, 0);
    buf[4].ul64[1] = SCE_GS_ALPHA_1;
    buf[5].ul64[0] = 0;
    buf[5].ul64[1] = SCE_GS_FBA_1;
    buf[6].ul64[0] = 0;
    buf[6].ul64[1] = SCE_GS_TEXFLUSH;
    buf[7].ul64[0] = SCE_GS_SET_TEX0(PARTICLE_TEX_ADRS, 2, SCE_GS_PSMT8, 7, 8, 1, 0, PARTICLE_TEX_ADRS, SCE_GS_PSMCT32, 0, 0, 1);
    buf[7].ul64[1] = SCE_GS_TEX0_1;
    buf[8].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[8].ul64[1] = SCE_GS_TEX1_1;
    SEND_GIF((u_int) buf | DMA_SPR, 9);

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
        ptex = p_lit_tex;
        part2 = part;

        buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 0, 1, 0, 1, 0, 1, 0, 0), 0, 9);
        buf[0].ul64[1] = 0x535353531;
        kkFTOI0Vector(buf[1].ivec, apdw->rgba);

        // For each of the four corners: its place in the texture, and mWorld * part->mat * ver +
        // (1792, 1936, 0, 0), both as numbers with four bits behind the point
        __asm__(
                "lqc2 $vf1, 0(%5)\n"
                "lqc2 $vf2, 0x10(%5)\n"
                "lqc2 $vf3, 0x20(%5)\n"
                "lqc2 $vf4, 0x30(%5)\n"
                "lqc2 $vf5, 0(%6)\n"
                "lqc2 $vf6, 0x10(%6)\n"
                "lqc2 $vf7, 0x20(%6)\n"
                "lqc2 $vf8, 0x30(%6)\n"
                "vcallms 0x478\n"
                "vnop\n"
                "mfc1 $4, %3\n"
                "qmtc2 $4, $vf5\n"
                "mfc1 $4, %4\n"
                "qmtc2 $4, $vf6\n"
                "li $4, 4\n"
                "1:\n"
                "lqc2 $vf7, 0(%1)\n"
                "lqc2 $vf14, 0(%2)\n"
                "addi %1, %1, 0x10\n"
                "addi %2, %2, 0x10\n"
                "vmulax.xyzw ACC, $vf9, $vf7x\n"
                "vmadday.xyzw ACC, $vf10, $vf7y\n"
                "vmaddaz.xyzw ACC, $vf11, $vf7z\n"
                "vftoi4.xyzw $vf14, $vf14\n"
                "vmaddw.xyzw $vf8, $vf12, $vf7w\n"
                "vaddx.x $vf8, $vf8, $vf5x\n"
                "vaddx.y $vf8, $vf8, $vf6x\n"
                "vftoi4.xyzw $vf13, $vf8\n"
                "sqc2 $vf14, 0(%0)\n"
                "sqc2 $vf13, 0x10(%0)\n"
                "addi %0, %0, 0x20\n"
                "addi $4, $4, -1\n"
                "bne $0, $4, 1b\n"
                : : "r"(&buf[2]), "r"(part2), "r"(ptex), "f"(1792.0f), "f"(1936.0f), "r"(mWorld), "r"(part->mat) : "$4");

        *D2_MADR = (u_int) buf | DMA_SPR;
        *D2_QWC = 10;
        *D_PCR = 1 << SCE_DMA_GIF;
        *D_STAT = 1 << SCE_DMA_GIF;
        *D2_CHCR = DMA_START;
        SYNC_P();
        sceGsSyncPath(0, 0);
    }
}

/*
================
disp_2d_anime

Draws a picture at a place on the screen, and goes on with its animation
================
*/
int disp_2d_anime(APD_WORK *apdw)
{
    int j;
    QWdata *packet = (QWdata *) 0x70000000;
    APD_PART *part;
    APD_PART *part2;
    sceVu0FMATRIX mWork;
    sceVu0FMATRIX mWorld;
    sceVu0FMATRIX mScale;

    kkSetApdPart(apdw);
    kkApdPartTimer(apdw);

    if (apdw->flg & APD_LIGHT) {
        kkDrawPointLight2D(apdw);
        return 0;
    }

    send_image(apdw, TEX_ADRS);
    kkUnitMatrix(mWorld);

    packet[0].ul64[0] = SCE_GIF_SET_TAG(5, 1, 0, 0, 0, 1);
    packet[0].ul64[1] = SCE_GIF_PACKED_AD;
    packet[1].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
    packet[1].ul64[1] = SCE_GS_TEST_1;
    packet[2].ul64[0] = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
    packet[2].ul64[1] = SCE_GS_CLAMP_1;
    packet[3].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    packet[3].ul64[1] = SCE_GS_ALPHA_1;
    packet[4].ul128 = view.frame_rgb.ul128;
    packet[5].ul128 = view.zbuf_nw.ul128;
    SEND_GIF((u_int) packet | DMA_SPR, 6);
    sceGsSyncPath(0, 0);

    kkScaleMatrixVector(mScale, apdw->scale);
    if (apdw->flg & APD_MIRROR) {
        mScale[0][0] = -mScale[0][0];
    }
    mScale[1][1] *= 0.5f;
    sceVu0RotMatrix(mWorld, mWorld, apdw->rot);
    kkMulMatrix(mWorld, mScale, mWorld);
    mWorld[3][0] += apdw->pos[0];
    mWorld[3][1] += apdw->pos[1];
    mWorld[3][2] -= apdw->pos[2];

    for (j = 0, part = apdw->part; j < apdw->part_nums; j++, part++) {
        part2 = part;
        packet[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 0, 1, 0, 1, 0, 0, 0, 0), 0, 10);
        packet[0].ul64[1] = 0x5252525216;
        packet[1].ul64[0] = part->tex0;
        kkFTOI0Vector(packet[2].ivec, apdw->rgba);
        kkMulMatrix(mWork, mWorld, part->mat);

        // For each of the four corners: its place in the texture, and mWork * ver + (1792, 1936, 0, 0) as
        // numbers with four bits behind the point. The text doesn't use $5, but it stands in the list of changed registers: the original keeps
        // clear of that register, too
        __asm__(
                "lqc2 $vf1, 0(%5)\n"
                "lqc2 $vf2, 0x10(%5)\n"
                "lqc2 $vf3, 0x20(%5)\n"
                "lqc2 $vf4, 0x30(%5)\n"
                "mfc1 $4, %2\n"
                "qmtc2 $4, $vf5\n"
                "mfc1 $4, %3\n"
                "qmtc2 $4, $vf6\n"
                "li $4, 4\n"
                "1:\n"
                "lqc2 $vf7, 0(%1)\n"
                "lqc2 $vf10, 0(%4)\n"
                "addi %1, %1, 0x10\n"
                "addi %4, %4, 0x10\n"
                "vmulax.xyzw ACC, $vf1, $vf7x\n"
                "vmadday.xyzw ACC, $vf2, $vf7y\n"
                "vmaddaz.xyzw ACC, $vf3, $vf7z\n"
                "vmaddw.xyzw $vf8, $vf4, $vf7w\n"
                "vaddx.x $vf8, $vf8, $vf5x\n"
                "vaddx.y $vf8, $vf8, $vf6x\n"
                "vftoi4.xyzw $vf9, $vf8\n"
                "sqc2 $vf10, 0(%0)\n"
                "sqc2 $vf9, 0x10(%0)\n"
                "addi %0, %0, 0x20\n"
                "addi $4, $4, -1\n"
                "bne $0, $4, 1b\n"
                : : "r"(&packet[3]), "r"(part2), "f"(1792.0f), "f"(1936.0f), "r"(part->tex2), "r"(mWork) : "$4", "$5");

        *D2_MADR = (u_int) packet | DMA_SPR;
        *D2_QWC = 11;
        *D_PCR = 1 << SCE_DMA_GIF;
        *D_STAT = 1 << SCE_DMA_GIF;
        *D2_CHCR = DMA_START;
        SYNC_P();
        sceGsSyncPath(0, 0);
    }
    return 0;
}

/*
================
kkRepLine

Draws a picture as a bar of w x h points at x, y: the piece of the texture from u, v on, which begins again after umsk + 1 and vmsk + 1 points
================
*/
void kkRepLine(APD_WORK *apdw, float x, float y, float w, float h, float u, float v, int umsk, int vmsk)
{
    QWdata *buf = (QWdata *) 0x70000000;
    APD_PART *part;

    kkSetApdPart(apdw);
    kkApdPartTimer(apdw);
    send_image(apdw, TEX_ADRS);

    part = apdw->part;
    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 11);
    buf[0].ul64[1] = 0xEE53531EEEE;
    buf[1].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
    buf[1].ul64[1] = SCE_GS_TEST_1;
    buf[2].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[2].ul64[1] = SCE_GS_ALPHA_1;
    buf[3].ul64[0] = SCE_GS_SET_CLAMP(3, 3, umsk, 0, vmsk, 0);
    buf[3].ul64[1] = SCE_GS_CLAMP_1;
    buf[4].ul64[0] = part->tex0;
    buf[4].ul64[1] = SCE_GS_TEX0_1;
    kkFTOI0Vector(buf[5].ivec, apdw->rgba);
    kkFTOI4Vector2D(buf[6].ivec, u, v);
    kkFTOI4Vector2D(buf[7].ivec, x + 1792.0f, y + 1936.0f);
    kkFTOI4Vector2D(buf[8].ivec, u + w, v + h);
    kkFTOI4Vector2D(buf[9].ivec, x + w + 1792.0f, y + h * 0.5f + 1936.0f);
    buf[10].ul64[0] = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
    buf[10].ul64[1] = SCE_GS_CLAMP_1;
    buf[11].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
    buf[11].ul64[1] = SCE_GS_TEST_1;
    SEND_GIF((u_int) buf | DMA_SPR, 12);
    sceGsSyncPath(0, 0);
}

/*
================
kkRClampBar

The same, but behind umsk and vmsk the texture's last point goes on
================
*/
void kkRClampBar(APD_WORK *apdw, float x, float y, float w, float h, float u, float v, int umsk, int vmsk)
{
    QWdata *buf = (QWdata *) 0x70000000;
    APD_PART *part;

    kkSetApdPart(apdw);
    kkApdPartTimer(apdw);
    send_image(apdw, TEX_ADRS);

    part = apdw->part;
    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 11);
    buf[0].ul64[1] = 0xEE53531EEEE;
    buf[1].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
    buf[1].ul64[1] = SCE_GS_TEST_1;
    buf[2].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[2].ul64[1] = SCE_GS_ALPHA_1;
    buf[3].ul64[0] = SCE_GS_SET_CLAMP(2, 2, 0, umsk, 0, vmsk);
    buf[3].ul64[1] = SCE_GS_CLAMP_1;
    buf[4].ul64[0] = part->tex0;
    buf[4].ul64[1] = SCE_GS_TEX0_1;
    kkFTOI0Vector(buf[5].ivec, apdw->rgba);
    kkFTOI4Vector2D(buf[6].ivec, u, v);
    kkFTOI4Vector2D(buf[7].ivec, x + 1792.0f, y + 1936.0f);
    kkFTOI4Vector2D(buf[8].ivec, u + w, v + h);
    kkFTOI4Vector2D(buf[9].ivec, x + w + 1792.0f, y + h * 0.5f + 1936.0f);
    buf[10].ul64[0] = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
    buf[10].ul64[1] = SCE_GS_CLAMP_1;
    buf[11].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
    buf[11].ul64[1] = SCE_GS_TEST_1;
    SEND_GIF((u_int) buf | DMA_SPR, 12);
    sceGsSyncPath(0, 0);
}

/*
================
kkDispShadowText

Draws a picture on the screen with a shadow: first in black and half as strong, then in its own colour, 2 points further left and 1 higher
================
*/
void kkDispShadowText(APD_WORK *apdw)
{
    QWdata *packet = (QWdata *) 0x70000000;
    APD_PART *part;
    sceVu0FMATRIX mWorld;

    kkSetApdPart(apdw);
    kkApdPartTimer(apdw);
    part = apdw->part;

    send_image(apdw, TEX_ADRS);

    packet[0].ul64[0] = SCE_GIF_SET_TAG(5, 1, 0, 0, 0, 1);
    packet[0].ul64[1] = SCE_GIF_PACKED_AD;
    packet[1].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
    packet[1].ul64[1] = SCE_GS_TEST_1;
    packet[2].ul64[0] = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
    packet[2].ul64[1] = SCE_GS_CLAMP_1;
    packet[3].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    packet[3].ul64[1] = SCE_GS_ALPHA_1;
    packet[4].ul128 = view.frame_rgb.ul128;
    packet[5].ul128 = view.zbuf_nw.ul128;
    SEND_GIF((u_int) packet | DMA_SPR, 6);
    sceGsSyncPath(0, 0);

    kkScaleMatrixVector(mWorld, apdw->scale);
    if (apdw->flg & APD_MIRROR) {
        mWorld[0][0] = -mWorld[0][0];
    }
    mWorld[1][1] *= 0.5f;
    mWorld[3][0] += apdw->pos[0];
    mWorld[3][1] += apdw->pos[1];
    mWorld[3][2] -= apdw->pos[2];

    packet[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 0, 1, 0, 1, 0, 0, 0, 0), 0, 10);
    packet[0].ul64[1] = 0x5252525216;
    packet[1].ul64[0] = part->tex0;

    // The shadow's colour: (0, 0, 0, rgba[3] / 2) as whole numbers
    __asm__(
            "vsub.xyzw $vf1, $vf1, $vf1\n"
            "mfc1 $4, %1\n"
            "qmtc2 $4, $vf2\n"
            "vaddx.w $vf1, $vf1, $vf2x\n"
            "vftoi0.xyzw $vf3, $vf1\n"
            "sqc2 $vf3, 0(%0)\n"
            : : "r"(&packet[2]), "f"(apdw->rgba[3] * 0.5f) : "$4");

    // For each of the four corners: its place in the texture, and mWorld * part->mat * ver + (1792, 1936, 0, 0) as numbers with four bits behind
    // the point
    __asm__(
            "lqc2 $vf1, 0(%5)\n"
            "lqc2 $vf2, 0x10(%5)\n"
            "lqc2 $vf3, 0x20(%5)\n"
            "lqc2 $vf4, 0x30(%5)\n"
            "lqc2 $vf5, 0(%6)\n"
            "lqc2 $vf6, 0x10(%6)\n"
            "lqc2 $vf7, 0x20(%6)\n"
            "lqc2 $vf8, 0x30(%6)\n"
            "vcallms 0x478\n"
            "vnop\n"
            "mfc1 $4, %2\n"
            "qmtc2 $4, $vf5\n"
            "mfc1 $4, %3\n"
            "qmtc2 $4, $vf6\n"
            "li $4, 4\n"
            "1:\n"
            "lqc2 $vf7, 0(%1)\n"
            "lqc2 $vf14, 0(%4)\n"
            "addi %1, %1, 0x10\n"
            "addi %4, %4, 0x10\n"
            "vmulax.xyzw ACC, $vf9, $vf7x\n"
            "vmadday.xyzw ACC, $vf10, $vf7y\n"
            "vmaddaz.xyzw ACC, $vf11, $vf7z\n"
            "vmaddw.xyzw $vf8, $vf12, $vf7w\n"
            "vaddx.x $vf8, $vf8, $vf5x\n"
            "vaddx.y $vf8, $vf8, $vf6x\n"
            "vftoi4.xyzw $vf13, $vf8\n"
            "sqc2 $vf14, 0(%0)\n"
            "sqc2 $vf13, 0x10(%0)\n"
            "addi %0, %0, 0x20\n"
            "addi $4, $4, -1\n"
            "bne $0, $4, 1b\n"
            : : "r"(&packet[3]), "r"(part), "f"(1792.0f), "f"(1936.0f), "r"(part->tex2), "r"(mWorld), "r"(part->mat) : "$4");
    SEND_GIF((u_int) packet | DMA_SPR, 11);
    sceGsSyncPath(0, 0);

    kkFTOI0Vector(packet[2].ivec, apdw->rgba);
    // the four corners 2 points to the left and 1 up
    __asm__(
            "li $4, 4\n"
            "1:\n"
            "lqc2 $vf1, 0(%0)\n"
            "vitof4.xyzw $vf2, $vf1\n"
            "vsubw.xy $vf3, $vf2, $vf0w\n"
            "vsubw.x $vf3, $vf3, $vf0w\n"
            "vftoi4.xyzw $vf4, $vf3\n"
            "sqc2 $vf4, 0(%0)\n"
            "addi %0, %0, 0x20\n"
            "addi $4, $4, -1\n"
            "bne $0, $4, 1b\n"
            : : "r"(&packet[4]) : "$4");
    *D2_MADR = (u_int) packet | DMA_SPR;
    *D2_QWC = 11;
    *D_PCR = 1 << SCE_DMA_GIF;
    *D_STAT = 1 << SCE_DMA_GIF;
    *D2_CHCR = DMA_START;
    SYNC_P();
    sceGsSyncPath(0, 0);
}

/*
================
kkDrawRain

Draws rows of rain, a drop for each square of the field: a line of 512 down to the water or the ground. While a row is on its way to vector unit 1,
the next one is made in the other half of the scratchpad. room_alpha says how much of it is seen while a room is entered (f).
================
*/
void kkDrawRain(KK_APD_LINE **prain, int f, float room_alpha, int rcnt)
{
    kkRainObjPacket *objhead[2] = { (kkRainObjPacket *) 0x70000000, (kkRainObjPacket *) 0x70002000 };
    kkRainObjPacket *current;
    int ab;
    int i;
    int lx;
    KK_FIELD_POLY *poly;

    current = objhead[0];
    kkSetGsDrawEnv(1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 2), SCE_GS_SET_ALPHA(0, 1, 0, 1, 0));

    for (i = 0, ab = 0; i < rcnt; i++) {
        for (lx = 2; lx < 14; lx++, current++) {
            poly = &kkf->poly[prain[i]->lz][lx];
            kke.rain_next = (kkf->pz + prain[i]->lz) * (12 * 64) + kkf->px + lx;
            current->vtx[0][0] = current->vtx[1][0] = poly->ver[0][0] + RANDOM_RAIN(-24, 24);
            current->vtx[0][1] = current->vtx[1][1] = poly->rain;
            current->vtx[0][2] = current->vtx[1][2] = poly->ver[0][2] + RANDOM_RAIN(-24, 24);
            current->vtx[0][1] -= 512.0f;
            current->vtx[1][0] += RANDOM_WIND(-8, 8);
            current->vtx[1][2] += RANDOM_WIND(-8, 8);
            current->vtx[0][3] = current->vtx[1][3] = 1.0f;
            if (f) {
                current->alpha[3] = room_alpha;
            } else {
                current->alpha[3] = 1.0f;
            }
            current->dmatag.ul128 = rain_vu1.dmatag.ul128;
            current->Vifend.ul128 = rain_vu1.Vifend.ul128;
        }

        current->dmatag.ul128 = 0;
        current->dmatag.ui32[0] = DMA_TAG_END;
        sceGsSyncPath(0, 0);
        SEND_VIF1((u_int) objhead[ab] | DMA_SPR);
        ab = !ab;
        current = objhead[ab];
    }
    sceGsSyncPath(0, 0);
}

/*
================
kkDrawSea

Draws rows of water: a square with the waves' texture on each square of the field that has water above it, and a second one along the water's edge,
which is added like light. Each square of the field goes to vector unit 1 by itself.
================
*/
void kkDrawSea(KK_APD_LINE **psea, int wcnt)
{
    kkVu1TexObj *objhead[2] = { (kkVu1TexObj *) 0x70000000, (kkVu1TexObj *) 0x70002000 };
    kkVu1TexObj *current;
    QWdata *buf = (QWdata *) 0x70002000;
    KK_FIELD_POLY *poly;
    int lx;
    int ab;
    int i;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(6, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    buf[3].ul64[0] = 0;
    buf[3].ul64[1] = SCE_GS_FBA_1;
    buf[4].ul64[0] = 0;
    buf[4].ul64[1] = SCE_GS_TEXFLUSH;
    buf[5].ul64[0] = SCE_GS_SET_TEX0(PARTICLE_TEX_ADRS, 2, SCE_GS_PSMT8, 7, 8, 1, 0, PARTICLE_TEX_ADRS, SCE_GS_PSMCT32, 0, 0, 1);
    buf[5].ul64[1] = SCE_GS_TEX0_1;
    buf[6].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[6].ul64[1] = SCE_GS_TEX1_1;
    SEND_GIF((u_int) buf | DMA_SPR, 7);

    for (i = 0, ab = 0, current = objhead[ab]; i < wcnt; i++) {
        poly = &kkf->poly[psea[i]->lz][1];
        for (lx = 1; lx < 15; lx++, poly++) {
            if (poly->flg & POLY_WATER) {
                *current = sea_obj;

                kkCopyMatrix(current->mat, poly->wmat);
                if (poly->water == WATER_SEA) {
                    current->mat[3][0] += sinf(poly->wshake) * 12.0f;
                    current->mat[3][1] += kke.wave + poly->woy;
                    current->mat[3][2] += cosf(poly->wshake) * 12.0f;
                } else {
                    current->mat[3][0] += sinf(poly->wshake) * 8.0f;
                    current->mat[3][1] += poly->woy;
                    current->mat[3][2] += cosf(poly->wshake) * 8.0f;
                    if (poly->water == WATER_RIVER) {
                        current->st[0][0] = current->st[1][0] = 65.0f / 128.0f;
                        current->st[0][1] = current->st[2][1] = 65.0f / 256.0f;
                        current->st[2][0] = current->st[3][0] = 95.0f / 128.0f;
                        current->st[1][1] = current->st[3][1] = 95.0f / 256.0f;
                    } else if (poly->flg & POLY_CLOUD) {
                        current->st[0][0] = current->st[1][0] = 97.0f / 128.0f;
                        current->st[0][1] = current->st[2][1] = 33.0f / 256.0f;
                        current->st[2][0] = current->st[3][0] = 127.0f / 128.0f;
                        current->st[1][1] = current->st[3][1] = 63.0f / 256.0f;
                    }
                }
                kkCopyVector(current->col, poly->wcol);

                if (poly->flg & POLY_SHORE) {
                    *(current + 1) = *current;
                    (current + 1)->alpha.ul64[0] = SCE_GS_SET_ALPHA(0, 2, 0, 1, 0);
                    (current + 1)->alpha.ul64[1] = SCE_GS_ALPHA_1;
                    kkCopyVector((current + 1)->col, poly->wavecol);
                    current++;
                }
                current++;
            }
            current->dmatag.ul128 = 0;
            current->dmatag.ui32[0] = DMA_TAG_END;
            sceGsSyncPath(0, 0);
            SEND_VIF1((u_int) objhead[ab] | DMA_SPR);
            ab = !ab;
            current = objhead[ab];
        }
    }
    sceGsSyncPath(0, 0);
    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[1].ul64[1] = SCE_GS_ALPHA_1;
    SEND_GIF((u_int) buf | DMA_SPR, 2);
    sceGsSyncPath(0, 0);
}

/*
================
kkDrawApdParticle

Draws the particles that stand among the actors, ten in one go. room_alpha says how much of them is seen while a room is entered (f).
================
*/
void kkDrawApdParticle(KK_PARTICLE **ppar, int f, float room_alpha, int pcnt)
{
    kkVu1TexObj *objhead[2] = { (kkVu1TexObj *) 0x70000000, (kkVu1TexObj *) 0x70002000 };
    kkVu1TexObj *current;
    int i;
    int count;
    int ab;
    QWdata *buf = (QWdata *) 0x70002000;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(6, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    buf[3].ul64[0] = 0;
    buf[3].ul64[1] = SCE_GS_FBA_1;
    buf[4].ul64[0] = 0;
    buf[4].ul64[1] = SCE_GS_TEXFLUSH;
    buf[5].ul64[0] = SCE_GS_SET_TEX0(PARTICLE_TEX_ADRS, 2, SCE_GS_PSMT8, 7, 8, 1, 0, PARTICLE_TEX_ADRS, SCE_GS_PSMCT32, 0, 0, 1);
    buf[5].ul64[1] = SCE_GS_TEX0_1;
    buf[6].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[6].ul64[1] = SCE_GS_TEX1_1;
    SEND_GIF((u_int) buf | DMA_SPR, 7);

    count = 0;
    ab = 0;
    current = objhead[ab];
    for (i = 0; i < pcnt; i++) {
        *current = ppar[i]->obj;
        if (f) {
            current->col[3] *= room_alpha;
        }
        current++;
        count++;
        if ((i == pcnt - 1 && count) || count == 10) {
            count = 0;
            current->dmatag.ul128 = 0;
            current->dmatag.ui32[0] = DMA_TAG_END;
            sceGsSyncPath(0, 0);
            SEND_VIF1((u_int) objhead[ab] | DMA_SPR);
            ab = !ab;
            current = objhead[ab];
        }
    }
    sceGsSyncPath(0, 0);
    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[1].ul64[1] = SCE_GS_ALPHA_1;
    SEND_GIF((u_int) buf | DMA_SPR, 2);
    sceGsSyncPath(0, 0);
}

/*
================
kkInitPointLight

Gets the packets ready that kkDrawPointLight, kkDrawSea and kkWetMakePacket copy: the round light of the particles' texture, and the waves
================
*/
void kkInitPointLight(void)
{
    kkSetTexObjST(&plit_obj, 33.0f, 65.0f, 30.0f, 30.0f);
    plit_obj.light[0] = plit_obj.light[1] = plit_obj.light[2] = 1.0f;

    kkSetTexObj(&sea_obj, 1, SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 2), SCE_GS_SET_ALPHA(0, 1, 0, 1, 0));
    kkSetTexObjST(&sea_obj, 65.0f, 33.0f, 30.0f, 30.0f);
    sea_obj.light[0] = sea_obj.light[1] = sea_obj.light[2] = 0.0f;

    kkSetTexObj(&wet_obj, 1, SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 2), SCE_GS_SET_ALPHA(0, 1, 0, 1, 0));
    kkSetTexObjST(&wet_obj, 33.0f, 65.0f, 30.0f, 30.0f);
    kkSetTexObjRGBL(&wet_obj, 0.0f, 0.0f, 0.0f, 0.0f);
    wet_obj.col[3] = 16.0f;
}

/*
================
kkDrawPointLight

Draws the light of a lamp in the field: each part of the picture is a round light, added to what is there. room_alpha says how much of it is seen
while a room is entered (f): what isn't in that room fades.
================
*/
void kkDrawPointLight(APD_WORK *apdw, int f, float room_alpha)
{
    QWdata *buf = (QWdata *) 0x70002000;
    kkVu1TexObj *objhead[2] = { (kkVu1TexObj *) 0x70000000, (kkVu1TexObj *) 0x70002000 };
    kkVu1TexObj *current;
    sceVu0FMATRIX mWorld;
    APD_PART *part;
    int i;
    int ab;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(6, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    buf[3].ul64[0] = 0;
    buf[3].ul64[1] = SCE_GS_FBA_1;
    buf[4].ul64[0] = 0;
    buf[4].ul64[1] = SCE_GS_TEXFLUSH;
    buf[5].ul64[0] = SCE_GS_SET_TEX0(PARTICLE_TEX_ADRS, 2, SCE_GS_PSMT8, 7, 8, 1, 0, PARTICLE_TEX_ADRS, SCE_GS_PSMCT32, 0, 0, 1);
    buf[5].ul64[1] = SCE_GS_TEX0_1;
    buf[6].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[6].ul64[1] = SCE_GS_TEX1_1;
    SEND_GIF((u_int) buf | DMA_SPR, 7);

    if (apdw->flg & APD_IN_FRONT) {
        kkSetTexObj(&plit_obj, 1, SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 1), SCE_GS_SET_ALPHA(0, 2, 0, 1, 0));
    } else {
        kkSetTexObj(&plit_obj, 1, SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 2), SCE_GS_SET_ALPHA(0, 2, 0, 1, 0));
    }

    ab = 0;
    current = objhead[0];
    kkScaleMatrixVector(mWorld, apdw->scale);
    if (apdw->flg & APD_MIRROR) {
        mWorld[0][0] = -mWorld[0][0];
    }
    sceVu0RotMatrix(mWorld, mWorld, apdw->rot);
    mWorld[3][0] += apdw->pos[0];
    mWorld[3][1] += apdw->pos[1];
    mWorld[3][2] -= apdw->pos[2];

    for (i = 0, part = apdw->part; i < apdw->part_nums; i++, part++) {
        *current = plit_obj;
        kkVu0MulMatrix(current->mat, mWorld, part->mat);
        sceVu0CopyVector(current->col, apdw->rgba);
        if (view.room_no && view.room_no != apdw->room_no && f) {
            current->col[3] *= room_alpha;
        }
        current++;
        current->dmatag.ul128 = 0;
        current->dmatag.ui32[0] = DMA_TAG_END;
        sceGsSyncPath(0, 0);
        SEND_VIF1((u_int) objhead[ab] | DMA_SPR);
        ab = !ab;
        current = objhead[ab];
    }
    sceGsSyncPath(0, 0);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[1].ul64[1] = SCE_GS_ALPHA_1;
    SEND_GIF((u_int) buf | DMA_SPR, 2);
    sceGsSyncPath(0, 0);
}

/*
================
kkMaskRoom

Covers all that has been drawn so far with the colour view.room_rgb, as strong as view.room_alpha, but not the windows that kkApdMakePacketWindow has
marked. What is in the room comes after it.
================
*/
void kkMaskRoom(void)
{
    QWdata *buf = (QWdata *) 0x70000000;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(8, 1, 1, SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 0, 0, 0), 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    buf[3].ul64[0] = 0;
    buf[3].ul64[1] = SCE_GS_FBA_1;
    buf[4].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 1, 0, 1, 1);
    buf[4].ul64[1] = SCE_GS_TEST_1;
    buf[5].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[5].ul64[1] = SCE_GS_ALPHA_1;
    buf[6].ul64[0] = SCE_GS_SET_RGBAQ(view.room_rgb[0], view.room_rgb[1], view.room_rgb[2], (int) view.room_alpha, 1);
    buf[6].ul64[1] = SCE_GS_RGBAQ;
    buf[7].ul64[0] = SCE_GS_SET_XYZ(1792 << 4, 1936 << 4, 0);
    buf[7].ul64[1] = SCE_GS_XYZ2;
    buf[8].ul64[0] = SCE_GS_SET_XYZ(2304 << 4, 2160 << 4, 0);
    buf[8].ul64[1] = SCE_GS_XYZ2;
    SEND_GIF((u_int) buf | DMA_SPR, 9);
    sceGsSyncPath(0, 0);
}

// how otkApdMakePacket wants the graphics unit to draw
static u_long test_gif_list0[20] = {
    SCE_GIF_SET_TAG(9, 1, 0, 0, 0, 1), SCE_GIF_PACKED_AD,
    SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0), SCE_GS_TEX1_1,
    SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0), SCE_GS_CLAMP_1,
    SCE_GS_SET_ALPHA(0, 1, 0, 1, 0), SCE_GS_ALPHA_1,
    0, SCE_GS_PABE_1,
    SCE_GS_SET_ALPHA(0, 1, 0, 1, 0), SCE_GS_ALPHA_2,
    0, SCE_GS_TEX1_2,
    SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0), SCE_GS_CLAMP_2,
    SCE_GS_SET_TEXA(127, 1, 129), SCE_GS_TEXA,
    SCE_GS_SET_ZBUF(0, 0, 1), SCE_GS_ZBUF_2
};

/*
================
otkApdMakePacket

Draws the list of actors, pictures, particles, rows of the sea and rows of rain, from back to front. Neighbours of the same kind are drawn in one go.
In front of the first actor of the room that is entered, everything behind it is covered (kkMaskRoom).
================
*/
void otkApdMakePacket(APD_WORK **apdw_buff, int buff_max)
{
    APD_WORK *apdw;
    int i;
    int f;
    int pcnt;
    int wcnt;
    int rcnt;
    float room_alpha;
    QWdata *buf = (QWdata *) 0x70000000;  // our name

    room_alpha = (128.0f - view.room_alpha) / 128.0f;
    view.room_z = 0.0f;

    SEND_VIF1((u_int) &tex_env);
    sceGsSyncPath(0, 0);
    SEND_VIF1((u_int) &rain_vu1);
    sceGsSyncPath(0, 0);
    SEND_VIF1((u_int) &spot_vu1);
    sceGsSyncPath(0, 0);

    f = pcnt = wcnt = rcnt = 0;
    kke.rain_next2 = kke.rain_seed;
    SEND_GIF((u_int) test_gif_list0, 10);
    sceGsSyncPath(0, 0);

    for (i = 0; i < buff_max; i++) {
        apdw = apdw_buff[i];
        if (apdw->flg & APD_SEA) {
            if (i < buff_max - 1 && (apdw_buff[i + 1]->flg & APD_SEA)) {
                wcnt++;
            } else {
                kkDrawSea((KK_APD_LINE **) &apdw_buff[i - wcnt], wcnt + 1);
                wcnt = 0;
            }
        } else if (apdw->flg & APD_PARTICLE) {
            if (i < buff_max - 1 && (apdw_buff[i + 1]->flg & APD_PARTICLE)) {
                pcnt++;
            } else {
                kkDrawApdParticle((KK_PARTICLE **) &apdw_buff[i - pcnt], f, room_alpha, pcnt + 1);
                pcnt = 0;
            }
        } else if (apdw->flg & APD_RAIN) {
            if (i < buff_max - 1 && (apdw_buff[i + 1]->flg & APD_RAIN)) {
                rcnt++;
            } else {
                kkDrawRain((KK_APD_LINE **) &apdw_buff[i - rcnt], f, room_alpha, rcnt + 1);
                rcnt = 0;
            }
        } else {
            if (apdw->flg & APD_HIDDEN) {
                continue;
            }
            if ((apdw->flg & APD_SPECIAL) && !(view.flg & VIEW_SPECIAL_ANIM)) {
                continue;
            }
            if (view.room_no && view.room_no == apdw->room_no && !(apdw->flg & APD_WINDOW) && !f) {
                f = 1;
                view.room_z = apdw->pos[2];
                kkMaskRoom();
            }
            kkSetApdPart(apdw);
            if (kkApdPartTimer(apdw)) {
                if (apdw->flg & APD_LIGHT) {
                    kkDrawPointLight(apdw, f, room_alpha);
                } else if (apdw->flg & APD_WINDOW) {
                    kkApdMakePacketWindow(apdw);
                } else if (apdw->flg & APD_NO_SHADOW) {
                    kkApdMakePacketSOff(apdw, f, room_alpha);
                } else if (apdw->flg & APD_ONLY_SHADOW) {
                    kkApdMakePacketSOnly(apdw, f, room_alpha);
                } else {
                    kkApdMakePacketNormal(apdw, f, room_alpha);
                }
            }
        }
    }

    buf[0].ul64[0] = SCE_GIF_SET_TAG(4, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
    buf[1].ul64[1] = SCE_GS_TEST_1;
    buf[2].ul128 = view.frame_rgba.ul128;
    buf[3].ul128 = view.zbuf_w.ul128;
    buf[4].ul64[0] = 0;
    buf[4].ul64[1] = SCE_GS_FBA_1;
    SEND_GIF((u_int) buf | DMA_SPR, 5);
    sceGsSyncPath(0, 0);
}

/*
================
kkApdMakePacketSOff

Draws an actor without a shadow. room_alpha says how much of it is seen while a room is entered (f): what isn't in that room fades.
================
*/
void kkApdMakePacketSOff(APD_WORK *apdw, int f, float room_alpha)
{
    sceVu0FVECTOR col[4];
    APD_PART *part;
    int i;
    QWdata *bBuf = (QWdata *) 0x70000000;
    u_int bCnt;
    KK_LIGHT *lp;

    if (!(apdw->flg & APD_TEX_SENT)) {
        send_image(apdw, TEX_ADRS);
    }
    kkScaleMatrixVector(SPR_M_WORLD, apdw->scale);
    if (apdw->flg & APD_MIRROR) {
        SPR_M_WORLD[0][0] = -SPR_M_WORLD[0][0];
    }
    sceVu0RotMatrix(SPR_M_WORLD, SPR_M_WORLD, apdw->rot);
    SPR_M_WORLD[3][0] += apdw->pos[0];
    SPR_M_WORLD[3][1] += apdw->pos[1];
    SPR_M_WORLD[3][2] -= apdw->pos[2];

    bBuf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 4);
    bBuf[0].ul64[1] = 0xEEEE;
    if (apdw->flg & APD_IN_FRONT) {
        bBuf[1].ul64[0] = SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 1);
        if (apdw->flg & APD_NO_DEPTH) {
            bBuf[2].ul128 = view.zbuf_nw.ul128;
        } else {
            bBuf[2].ul128 = view.zbuf_w.ul128;
        }
    } else {
        bBuf[1].ul64[0] = SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 2);
        bBuf[2].ul128 = view.zbuf_nw.ul128;
    }
    bBuf[1].ul64[1] = SCE_GS_TEST_1;
    bBuf[3].ul128 = view.frame_rgb.ul128;
    bBuf[4].ul64[0] = 0;
    bBuf[4].ul64[1] = SCE_GS_FBA_1;
    SEND_GIF((u_int) bBuf | DMA_SPR, 5);

    if (apdw->room_no) {
        room_light.k[0][0] = room_light.k[0][1] = room_light.k[0][2] = apdw->light_per;
        lp = &room_light;
    } else {
        light.k[0][0] = light.k[0][1] = light.k[0][2] = apdw->light_per;
        lp = &light;
    }
    kkFillMatrix(col, apdw->rgba);
    if (view.room_no && view.room_no != apdw->room_no && f) {
        col[0][3] = col[1][3] = col[2][3] = col[3][3] = col[0][3] * room_alpha;
    }

    // the room that the player is in has no fog
    if ((apdw->flg & APD_NO_FOG) || (view.room_no && view.room_no == apdw->room_no)) {
        SPR_GIFTAG = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 1, 1, 0, 1, 0, 0, 0, 0), 0, 13);
    } else {
        SPR_GIFTAG = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 1, 1, 1, 1, 0, 0, 0, 0), 0, 13);
    }

    for (bCnt = 5, i = 0, part = apdw->part; i < apdw->part_nums; i++, bCnt += 12, part++) {
        kkVu0MulMatrix3(SPR_M_SCREEN, SPR_M_WORLD, part->mat, view.ws);
        bBuf[bCnt].ul64[0] = SPR_GIFTAG;
        bBuf[bCnt++].ul64[1] = 0x412412412412E;
        if (apdw->flg & APD_TEX_SENT) {
            bBuf[bCnt].ul64[0] = apdw->bmp->packet[6];
            bBuf[bCnt++].ul64[1] = SCE_GS_TEX0_1;
            kkVu0PolyTex4(&bBuf[bCnt].ul128, SPR_M_SCREEN, part->ver, part->tex, col, lp);
        } else {
            bBuf[bCnt].ul64[0] = part->tex0;
            bBuf[bCnt++].ul64[1] = SCE_GS_TEX0_1;
            kkVu0PolyTex4(&bBuf[bCnt].ul128, SPR_M_SCREEN, part->ver, part->tex2, col, lp);
        }
        sceGsSyncPath(0, 0);
        SEND_GIF((u_int) &bBuf[bCnt - 2] | DMA_SPR, 14);
    }

    // once more, only for the depth
    if (!(apdw->flg & APD_IN_FRONT) && !(apdw->flg & APD_NO_DEPTH)) {
        bBuf[2].ul128 = view.zbuf_w.ul128;
        bBuf[3].ul128 = view.frame_non.ul128;
        sceGsSyncPath(0, 0);
        SEND_GIF((u_int) bBuf | DMA_SPR, apdw->part_nums * 14 + 5);
    }
    sceGsSyncPath(0, 0);
}

/*
================
kkApdMakePacketNormal

Draws an actor and its shadow: each part of the picture goes into the picture of the shadow, too, which is drawn first then, laid down on the ground
================
*/
void kkApdMakePacketNormal(APD_WORK *apdw, int f, float room_alpha)
{
    sceVu0FVECTOR col[4];
    sceVu0FVECTOR ground;
    APD_PART *part;
    int j;
    QWdata *sBuf = (QWdata *) 0x70003000;
    QWdata *buf = (QWdata *) 0x70003000;
    u_int bCnt;
    KK_LIGHT *lp;
    QWdata *bBuf = (QWdata *) 0x70000000;    // our name, as in kkApdMakePacketSOff

    if (!(apdw->flg & APD_TEX_SENT)) {
        send_image(apdw, TEX_ADRS);
    }

    // empties the picture of the shadow, and lets only the highest bit of its alpha be written after that
    sBuf[0].ul64[0] = SCE_GIF_SET_TAG(9, 1, 1, SCE_GS_SET_PRIM(6, 0, 0, 0, 0, 0, 0, 1, 0), 0, 1);
    sBuf[0].ul64[1] = SCE_GIF_PACKED_AD;
    sBuf[1].ul64[0] = 0;
    sBuf[1].ul64[1] = SCE_GS_FBA_2;
    sBuf[2].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
    sBuf[2].ul64[1] = SCE_GS_TEST_2;
    sBuf[3].ul64[0] = kks.de.frame2.FBP | kks.de.frame2.FBW << 16 | kks.de.frame2.PSM << 24;
    sBuf[3].ul64[1] = SCE_GS_FRAME_2;
    sBuf[4].ul64[0] = SCE_GS_SET_RGBAQ(0, 0, 0, 0, 1);
    sBuf[4].ul64[1] = SCE_GS_RGBAQ;
    sBuf[5].ul64[0] = SCE_GS_SET_XYZ(1920 << 4, 1920 << 4, 0);
    sBuf[5].ul64[1] = SCE_GS_XYZ2;
    sBuf[6].ul64[0] = SCE_GS_SET_XYZ(2176 << 4, 2176 << 4, 0);
    sBuf[6].ul64[1] = SCE_GS_XYZ2;
    sBuf[7].ul64[0] = 1;
    sBuf[7].ul64[1] = SCE_GS_FBA_2;
    sBuf[8].ul64[0] = SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 1);
    sBuf[8].ul64[1] = SCE_GS_TEST_2;
    sBuf[9].ul64[0] = kks.de.frame2.FBP | kks.de.frame2.FBW << 16 | kks.de.frame2.PSM << 24 | 0x7FFFFFFFL << 32;
    sBuf[9].ul64[1] = SCE_GS_FRAME_2;
    SEND_GIF((u_int) sBuf | DMA_SPR, 10);
    sceGsSyncPath(0, 0);

    kkScaleMatrixVector(SPR_M_WORLD, apdw->scale);
    if (apdw->flg & APD_MIRROR) {
        SPR_M_WORLD[0][0] = -SPR_M_WORLD[0][0];
    }
    sceVu0RotMatrix(SPR_M_WORLD, SPR_M_WORLD, apdw->rot);
    // SPR_M_WORLD2 = SPR_M_WORLD, moved to the actor's place
    __asm__(
            "lqc2 $vf5, 0(%2)\n"
            "lqc2 $vf1, 0(%1)\n"
            "lqc2 $vf2, 0x10(%1)\n"
            "lqc2 $vf3, 0x20(%1)\n"
            "lqc2 $vf4, 0x30(%1)\n"
            "vadd.xy $vf4, $vf4, $vf5\n"
            "vsub.z $vf4, $vf4, $vf5\n"
            "sqc2 $vf1, 0(%0)\n"
            "sqc2 $vf2, 0x10(%0)\n"
            "sqc2 $vf3, 0x20(%0)\n"
            "sqc2 $vf4, 0x30(%0)\n"
            : : "r"(SPR_M_WORLD2), "r"(SPR_M_WORLD), "r"(apdw->pos));

    bBuf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 4);
    bBuf[0].ul64[1] = 0xEEEE;
    if (apdw->flg & APD_IN_FRONT) {
        bBuf[1].ul64[0] = SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 1);
        if (apdw->flg & APD_NO_DEPTH) {
            bBuf[2].ul128 = view.zbuf_nw.ul128;
        } else {
            bBuf[2].ul128 = view.zbuf_w.ul128;
        }
    } else {
        bBuf[1].ul64[0] = SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 2);
        bBuf[2].ul128 = view.zbuf_nw.ul128;
    }
    bBuf[1].ul64[1] = SCE_GS_TEST_1;
    bBuf[3].ul128 = view.frame_rgb.ul128;
    bBuf[4].ul64[0] = 0;
    bBuf[4].ul64[1] = SCE_GS_FBA_1;

    // all four corners = (0, 0, 0, 1), as kkInitVector does it for one
    __asm__(
            "sqc2 $vf0, 0(%0)\n"
            "sqc2 $vf0, 0x10(%0)\n"
            "sqc2 $vf0, 0x20(%0)\n"
            "sqc2 $vf0, 0x30(%0)\n"
            : : "r"(SPR_RECT_VER));
    SPR_RECT_VER[0][0] = SPR_RECT_VER[0][1] = 256.0f;
    SPR_RECT_VER[2][0] = SPR_RECT_VER[1][1] = -256.0f;

    if (apdw->room_no) {
        room_light.k[0][0] = room_light.k[0][1] = room_light.k[0][2] = apdw->light_per;
        lp = &room_light;
    } else {
        light.k[0][0] = light.k[0][1] = light.k[0][2] = apdw->light_per;
        lp = &light;
    }
    kkFillMatrix(col, apdw->rgba);
    if (view.room_no && view.room_no != apdw->room_no && f) {
        col[0][3] = col[1][3] = col[2][3] = col[3][3] = col[0][3] * room_alpha;
    }

    // the room that the player is in has no fog
    if ((apdw->flg & APD_NO_FOG) || (view.room_no && view.room_no == apdw->room_no)) {
        SPR_GIFTAG = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 1, 1, 0, 1, 0, 0, 0, 0), 0, 13);
    } else {
        SPR_GIFTAG = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 1, 1, 1, 1, 0, 0, 0, 0), 0, 13);
    }

    sBuf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 1, 1, 0, 1, 0, 0, 1, 0), 0, 13);
    sBuf[0].ul64[1] = 0x412412412412E;
    sBuf[1].ul64[1] = SCE_GS_TEX0_2;
    for (bCnt = 5, j = 0, part = apdw->part; j < apdw->part_nums; j++, bCnt += 12, part++) {
        kkVu0MulMatrix3(SPR_M_SCREEN2, SPR_M_WORLD2, part->mat, view.ws);
        kkMakeShadowRect(part);
        bBuf[bCnt].ul64[0] = SPR_GIFTAG;
        bBuf[bCnt++].ul64[1] = 0x412412412412E;
        if (apdw->flg & APD_TEX_SENT) {
            sBuf[1].ul64[0] = bBuf[bCnt].ul64[0] = apdw->bmp->packet[6];
            bBuf[bCnt++].ul64[1] = SCE_GS_TEX0_1;
            kkVu0PolyTex4Shadow(&sBuf[2].ul128, SPR_M_SCREEN, part->ver, part->tex);
            kkVu0PolyTex4(&bBuf[bCnt].ul128, SPR_M_SCREEN2, part->ver, part->tex, col, lp);
        } else {
            sBuf[1].ul64[0] = bBuf[bCnt].ul64[0] = part->tex0;
            bBuf[bCnt++].ul64[1] = SCE_GS_TEX0_1;
            kkVu0PolyTex4Shadow(&sBuf[2].ul128, SPR_M_SCREEN, part->ver, part->tex2);
            kkVu0PolyTex4(&bBuf[bCnt].ul128, SPR_M_SCREEN2, part->ver, part->tex2, col, lp);
        }
        sceGsSyncPath(0, 0);
        SEND_GIF((u_int) sBuf | DMA_SPR, 14);
    }

    // the shadow on the ground, or at the actor's feet
    kkUnitMatrix(SPR_M_WORLD);
    sceVu0RotMatrix(SPR_M_WORLD, SPR_M_WORLD, apdw->rot);
    SPR_M_WORLD[3][0] += apdw->pos[0];
    SPR_M_WORLD[3][1] += apdw->pos[1];
    SPR_M_WORLD[3][2] -= apdw->pos[2];
    if (apdw->flg & APD_SHADOW_AT_FEET) {
        SPR_M_WORLD[3][1] = 0.0f;
        kkVu0MulMatrix(SPR_M_SHADOW, kks.sm, SPR_M_WORLD);
        SPR_M_SHADOW[3][1] = apdw->pos[1];
    } else {
        ground[1] = kkGetY(apdw->pos);
        SPR_M_WORLD[3][1] = apdw->pos[1] - ground[1];
        kkVu0MulMatrix(SPR_M_SHADOW, kks.sm, SPR_M_WORLD);
        SPR_M_SHADOW[3][1] = ground[1] - 2.0f;
    }
    kkVu0MulMatrix(SPR_M_SCREEN, view.ws, SPR_M_SHADOW);

    kkCopyMatrix(col, kks.col);
    col[1][3] = col[3][3] = kks.col[1][3] * apdw->rgba[3] / 128.0f;
    if (view.room_no && view.room_no != apdw->room_no && f) {
        col[1][3] *= room_alpha;
        col[3][3] *= room_alpha;
    }
    sceGsSyncPath(0, 0);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(6, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = 0;
    buf[1].ul64[1] = SCE_GS_TEXFLUSH;
    buf[2].ul64[0] = SCE_GS_SET_TEX0(SHADOW_ADRS, 4, SCE_GS_PSMCT16S, 8, 8, 1, 0, 0, 0, 0, 0, 0);
    buf[2].ul64[1] = SCE_GS_TEX0_1;
    if (apdw->flg & APD_IN_FRONT) {
        buf[3].ul64[0] = SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 1);
        buf[3].ul64[1] = SCE_GS_TEST_1;
    } else {
        buf[3].ul64[0] = SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 2);
        buf[3].ul64[1] = SCE_GS_TEST_1;
    }
    buf[4].ul128 = view.frame_rgb.ul128;
    buf[5].ul128 = view.zbuf_nw.ul128;
    buf[6].ul64[0] = 0;
    buf[6].ul64[1] = SCE_GS_FBA_1;
    buf[7].ul64[0] = SCE_GIF_SET_TAG(4, 1, 1, SCE_GS_SET_PRIM(4, 1, 1, 1, 1, 0, 0, 0, 0), 0, 3);
    buf[7].ul64[1] = 0x412;
    kkVu0PolyTex4(&buf[8].ul128, SPR_M_SCREEN, SPR_RECT_VER, SPR_RECT_TEX, col, lp);
    SEND_GIF((u_int) buf | DMA_SPR, 20);
    sceGsSyncPath(0, 0);

    // the actor itself, and once more, only for the depth
    SEND_GIF((u_int) bBuf | DMA_SPR, apdw->part_nums * 14 + 5);
    sceGsSyncPath(0, 0);
    if (!(apdw->flg & APD_IN_FRONT) && !(apdw->flg & APD_NO_DEPTH)) {
        bBuf[2].ul128 = view.zbuf_w.ul128;
        bBuf[3].ul128 = view.frame_non.ul128;
        SEND_GIF((u_int) bBuf | DMA_SPR, apdw->part_nums * 14 + 5);
        sceGsSyncPath(0, 0);
    }
}

/*
================
kkApdMakePacketSOnly

kkApdMakePacketNormal without the actor: only its shadow
================
*/
void kkApdMakePacketSOnly(APD_WORK *apdw, int f, float room_alpha)
{
    sceVu0FVECTOR col[4];
    sceVu0FVECTOR ground;
    APD_PART *part;
    int j;
    QWdata *sBuf = (QWdata *) 0x70003000;
    KK_LIGHT *lp;

    if (!(apdw->flg & APD_TEX_SENT)) {
        send_image(apdw, TEX_ADRS);
    }

    // empties the picture of the shadow, and lets only the highest bit of its alpha be written after that
    sBuf[0].ul64[0] = SCE_GIF_SET_TAG(9, 1, 1, SCE_GS_SET_PRIM(6, 0, 0, 0, 0, 0, 0, 1, 0), 0, 1);
    sBuf[0].ul64[1] = SCE_GIF_PACKED_AD;
    sBuf[1].ul64[0] = 0;
    sBuf[1].ul64[1] = SCE_GS_FBA_2;
    sBuf[2].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
    sBuf[2].ul64[1] = SCE_GS_TEST_2;
    sBuf[3].ul64[0] = kks.de.frame2.FBP | kks.de.frame2.FBW << 16 | kks.de.frame2.PSM << 24;
    sBuf[3].ul64[1] = SCE_GS_FRAME_2;
    sBuf[4].ul64[0] = SCE_GS_SET_RGBAQ(0, 0, 0, 0, 1);
    sBuf[4].ul64[1] = SCE_GS_RGBAQ;
    sBuf[5].ul64[0] = SCE_GS_SET_XYZ(1920 << 4, 1920 << 4, 0);
    sBuf[5].ul64[1] = SCE_GS_XYZ2;
    sBuf[6].ul64[0] = SCE_GS_SET_XYZ(2176 << 4, 2176 << 4, 0);
    sBuf[6].ul64[1] = SCE_GS_XYZ2;
    sBuf[7].ul64[0] = 1;
    sBuf[7].ul64[1] = SCE_GS_FBA_2;
    sBuf[8].ul64[0] = SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 1);
    sBuf[8].ul64[1] = SCE_GS_TEST_2;
    sBuf[9].ul64[0] = kks.de.frame2.FBP | kks.de.frame2.FBW << 16 | kks.de.frame2.PSM << 24 | 0x7FFFFFFFL << 32;
    sBuf[9].ul64[1] = SCE_GS_FRAME_2;
    SEND_GIF((u_int) sBuf | DMA_SPR, 10);
    sceGsSyncPath(0, 0);

    kkScaleMatrixVector(SPR_M_WORLD, apdw->scale);
    if (apdw->flg & APD_MIRROR) {
        SPR_M_WORLD[0][0] = -SPR_M_WORLD[0][0];
    }
    sceVu0RotMatrix(SPR_M_WORLD, SPR_M_WORLD, apdw->rot);

    // all four corners = (0, 0, 0, 1), as kkInitVector does it for one
    __asm__(
            "sqc2 $vf0, 0(%0)\n"
            "sqc2 $vf0, 0x10(%0)\n"
            "sqc2 $vf0, 0x20(%0)\n"
            "sqc2 $vf0, 0x30(%0)\n"
            : : "r"(SPR_RECT_VER));
    SPR_RECT_VER[0][0] = SPR_RECT_VER[0][1] = 256.0f;
    SPR_RECT_VER[2][0] = SPR_RECT_VER[1][1] = -256.0f;

    if (apdw->room_no) {
        room_light.k[0][0] = room_light.k[0][1] = room_light.k[0][2] = apdw->light_per;
        lp = &room_light;
    } else {
        light.k[0][0] = light.k[0][1] = light.k[0][2] = apdw->light_per;
        lp = &light;
    }

    for (j = 0, part = apdw->part; j < apdw->part_nums; j++, part++) {
        kkMakeShadowRect(part);
        sBuf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 1, 1, 0, 1, 0, 0, 1, 0), 0, 13);
        sBuf[0].ul64[1] = 0x412412412412E;
        if (apdw->flg & APD_TEX_SENT) {
            sBuf[1].ul64[0] = apdw->bmp->packet[6];
            sBuf[1].ul64[1] = SCE_GS_TEX0_2;
            kkVu0PolyTex4Shadow(&sBuf[2].ul128, SPR_M_SCREEN, part->ver, part->tex);
        } else {
            sBuf[1].ul64[0] = part->tex0;
            sBuf[1].ul64[1] = SCE_GS_TEX0_2;
            kkVu0PolyTex4Shadow(&sBuf[2].ul128, SPR_M_SCREEN, part->ver, part->tex2);
        }
        sceGsSyncPath(0, 0);
        SEND_GIF((u_int) sBuf | DMA_SPR, 14);
    }

    // the shadow on the ground, or at the actor's feet
    kkUnitMatrix(SPR_M_WORLD);
    sceVu0RotMatrix(SPR_M_WORLD, SPR_M_WORLD, apdw->rot);
    SPR_M_WORLD[3][0] += apdw->pos[0];
    SPR_M_WORLD[3][1] += apdw->pos[1];
    SPR_M_WORLD[3][2] -= apdw->pos[2];
    if (apdw->flg & APD_SHADOW_AT_FEET) {
        SPR_M_WORLD[3][1] = 0.0f;
        kkVu0MulMatrix(SPR_M_SHADOW, kks.sm, SPR_M_WORLD);
        SPR_M_SHADOW[3][1] = apdw->pos[1];
    } else {
        ground[1] = kkGetY(apdw->pos);
        SPR_M_WORLD[3][1] = apdw->pos[1] - ground[1];
        kkVu0MulMatrix(SPR_M_SHADOW, kks.sm, SPR_M_WORLD);
        SPR_M_SHADOW[3][1] = ground[1] - 2.0f;
    }
    kkVu0MulMatrix(SPR_M_SCREEN, view.ws, SPR_M_SHADOW);

    kkCopyMatrix(col, kks.col);
    col[1][3] = col[3][3] = kks.col[1][3] * apdw->rgba[3] / 128.0f;
    if (view.room_no && view.room_no != apdw->room_no && f) {
        col[1][3] *= room_alpha;
        col[3][3] *= room_alpha;
    }
    sceGsSyncPath(0, 0);

    sBuf[0].ul64[0] = SCE_GIF_SET_TAG(6, 1, 0, 0, 0, 1);
    sBuf[0].ul64[1] = SCE_GIF_PACKED_AD;
    sBuf[1].ul64[0] = 0;
    sBuf[1].ul64[1] = SCE_GS_TEXFLUSH;
    sBuf[2].ul64[0] = SCE_GS_SET_TEX0(SHADOW_ADRS, 4, SCE_GS_PSMCT16S, 8, 8, 1, 0, 0, 0, 0, 0, 0);
    sBuf[2].ul64[1] = SCE_GS_TEX0_1;
    sBuf[3].ul64[0] = SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 1);
    sBuf[3].ul64[1] = SCE_GS_TEST_1;
    sBuf[4].ul128 = view.frame_rgb.ul128;
    sBuf[5].ul128 = view.zbuf_nw.ul128;
    sBuf[6].ul64[0] = 0;
    sBuf[6].ul64[1] = SCE_GS_FBA_1;
    sBuf[7].ul64[0] = SCE_GIF_SET_TAG(4, 1, 1, SCE_GS_SET_PRIM(4, 1, 1, 1, 1, 0, 0, 0, 0), 0, 3);
    sBuf[7].ul64[1] = 0x412;
    kkVu0PolyTex4(&sBuf[8].ul128, SPR_M_SCREEN, SPR_RECT_VER, SPR_RECT_TEX, col, lp);
    SEND_GIF((u_int) sBuf | DMA_SPR, 20);
    sceGsSyncPath(0, 0);
}

/*
================
kkApdMakePacketWindow

Marks a window of the room that is entered: the points of the picture's parts get the highest bit of their alpha, and keep their colour. kkMaskRoom
doesn't cover them.
================
*/
void kkApdMakePacketWindow(APD_WORK *apdw)
{
    APD_PART *part;
    int i;
    QWdata *bBuf = (QWdata *) 0x70000000;
    u_int bCnt;

    if (view.room_no && view.room_no == apdw->room_no) {
        kkScaleMatrixVector(SPR_M_WORLD, apdw->scale);
        if (apdw->flg & APD_MIRROR) {
            SPR_M_WORLD[0][0] = -SPR_M_WORLD[0][0];
        }
        sceVu0RotMatrix(SPR_M_WORLD, SPR_M_WORLD, apdw->rot);
        SPR_M_WORLD[3][0] += apdw->pos[0];
        SPR_M_WORLD[3][1] += apdw->pos[1];
        SPR_M_WORLD[3][2] -= apdw->pos[2];

        bBuf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 4);
        bBuf[0].ul64[1] = 0xEEEE;
        bBuf[1].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
        bBuf[1].ul64[1] = SCE_GS_TEST_1;
        bBuf[2].ul128 = view.frame_a.ul128;
        bBuf[3].ul128 = view.zbuf_nw.ul128;
        bBuf[4].ul64[0] = 1;
        bBuf[4].ul64[1] = SCE_GS_FBA_1;
        for (bCnt = 5, i = 0, part = apdw->part; i < apdw->part_nums; i++, bCnt += 4, part++) {
            kkVu0MulMatrix3(SPR_M_SCREEN, SPR_M_WORLD, part->mat, view.ws);
            bBuf[bCnt].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 0, 0, 0, 0, 0, 0, 0, 0), 0, 4);
            bBuf[bCnt++].ul64[1] = 0x5555;
            kkVu0Poly4UnLit(&bBuf[bCnt].ul128, SPR_M_SCREEN, part->ver);
        }
        SEND_GIF((u_int) bBuf | DMA_SPR, apdw->part_nums * 5 + 5);
        sceGsSyncPath(0, 0);
    }
}
