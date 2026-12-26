/*
====================================================================================================

    menu.c -- the menu of the items, the message board with the collection of gods, and the map

    The menu shows the items as a ring around the player. kkInitMenu opens it, kkExecMenu has the
    buttons, kkDispMenu draws it, and kkEndMenu does what the player wants with the item.

    The message board lists the articles that bbs.c puts on it, and the collection of gods and the map
    of the island are pages of it. kkStartCollection and kkStartMap show such a page alone, when the
    player gets a new god or comes to know a place.

    The letters of a text go into the picture of a KK_TEXT first, which has six rows for them.

====================================================================================================
*/
#include "common.h"
#include "../disp/inline.h"

#define TEXT_TEX_ROW_BYTES 256            // a row of a KK_TEXT is a picture of 512 x 24 pixels of 4 bits
#define TEXT_ROW_SIZE (FONT_SIZE * TEXT_TEX_ROW_BYTES)
#define TEXT_ROWS 6                       // KK_TEXT.anm
#define TEXT_TEX_SIZE (8 * TEXT_ROW_SIZE)    // there is room for two more
#define ITEM_MAX 32                       // places for items

#define MENU_USE 0x2                      // KK_MENU.flg: what kkEndMenu does
#define MENU_DROP 0x4
#define MENU_EXCHANGE 0x8                 // the item is given away for another one
#define MENU_STEPS 24                     // the steps from one item to the next: KK_MENU.px
#define ITEM_KEEP 16                      // the item that the player can't part with
#define GOD_MAX 50

#define BBS_MORE_ABOVE 0x1                // KK_BBS.flg: which arrows are there
#define BBS_MORE_BELOW 0x2

#define BBS_LIST 0                        // KK_BBS.mode: the list
#define BBS_READ 1                        // articles are open
#define BBS_OPEN 2                        // they open: the rows make room, then the texts come
#define BBS_TEXT_IN 3
#define BBS_TEXT_OUT 4                    // and close
#define BBS_CLOSE 5
#define BBS_GODS 6                        // the collection of gods
#define BBS_TO_GODS 7
#define BBS_FROM_GODS 8
#define BBS_NEW_GOD 9                     // a new god comes into the collection, with a flash
#define BBS_NEW_GOD_SHOW 10
#define BBS_MAP 11                        // the map
#define BBS_TO_MAP 12
#define BBS_FROM_MAP 13
#define BBS_MAP_MOVE 14                   // the map moves to a place, the cloud over it goes away, a pause in front of each
#define BBS_MAP_CLOUD 15
#define BBS_MAP_WAIT 16
#define BBS_NEW_GOD_FLASH 17
#define NEW_GOD_FRAMES 240                // KK_BBS.get_cnt
#define MAP_STEPS 15                      // the steps of a movement of the map
#define CLOUD_MAX 24                      // places of the map with a cloud

#define SE_CURSOR 0x10010001              // sounds for SD_SE_FIXON
#define SE_OK 0x10020002
#define SE_CANCEL 0x10030003
#define SE_NEW_GOD_END 0x10130013
#define SE_NEW_GOD 0x10140014

static u_int r_next = 1;
// The animated picture of a KK_TEXT: animation n is row n
static PATTERN_OBJ pat_obj0[] = { { 0, 0, 0, 0, 0, 512, 24, 0, 0, 0, 100, 100, 0, 0, 0, 100, 100 } };
static PATTERN_OBJ pat_obj1[] = { { 0, 0, 0, 0, 24, 512, 48, 0, 0, 0, 100, 100, 0, 0, 0, 100, 100 } };
static PATTERN_OBJ pat_obj2[] = { { 0, 0, 0, 0, 48, 512, 72, 0, 0, 0, 100, 100, 0, 0, 0, 100, 100 } };
static PATTERN_OBJ pat_obj3[] = { { 0, 0, 0, 0, 72, 512, 96, 0, 0, 0, 100, 100, 0, 0, 0, 100, 100 } };
static PATTERN_OBJ pat_obj4[] = { { 0, 0, 0, 0, 96, 512, 120, 0, 0, 0, 100, 100, 0, 0, 0, 100, 100 } };
static PATTERN_OBJ pat_obj5[] = { { 0, 0, 0, 0, 120, 512, 144, 0, 0, 0, 100, 100, 0, 0, 0, 100, 100 } };
static PATTERN_HEADER pat_table[] = {
    { 1, pat_obj0 },
    { 1, pat_obj1 },
    { 1, pat_obj2 },
    { 1, pat_obj3 },
    { 1, pat_obj4 },
    { 1, pat_obj5 }
};
static ANIME_TIMER anm_timer0[] = { { 0, 4 } };
static ANIME_TIMER anm_timer1[] = { { 1, 4 } };
static ANIME_TIMER anm_timer2[] = { { 2, 4 } };
static ANIME_TIMER anm_timer3[] = { { 3, 4 } };
static ANIME_TIMER anm_timer4[] = { { 4, 4 } };
static ANIME_TIMER anm_timer5[] = { { 5, 4 } };
static ANIME_HEADER anm_table[] = {
    { 1, 4, anm_timer0, 0, NULL },
    { 1, 4, anm_timer1, 0, NULL },
    { 1, 4, anm_timer2, 0, NULL },
    { 1, 4, anm_timer3, 0, NULL },
    { 1, 4, anm_timer4, 0, NULL },
    { 1, 4, anm_timer5, 0, NULL }
};
APD_DATA apd_bbs = { 6, 6, pat_table, anm_table, { NULL, 512, 24, 4, NULL, 0, NULL, 0 } };
// The gods in the order of their places in the collection: the animation of actor 150 with the picture, the number of the god's actor, and
// the flag in GAME_WORK.flg_array that says that the player has it
KK_BBS_GOD kkgod[GOD_MAX] = {
    { 1, 93, 2070 },
    { 14, 92, 2072 },
    { 13, 88, 2050 },
    { 3, 94, 2071 },
    { 7, 146, 2080 },
    { 5, 148, 2068 },
    { 17, 170, 2074 },
    { 9, 173, 2049 },
    { 18, 176, 2054 },
    { 16, 193, 2064 },
    { 15, 179, 2048 },
    { 19, 182, 2063 },
    { 20, 183, 2067 },
    { 12, 189, 2098 },
    { 26, 227, 2053 },
    { 27, 228, 2056 },
    { 28, 231, 2058 },
    { 22, 233, 2051 },
    { 21, 238, 2052 },
    { 23, 239, 2057 },
    { 29, 240, 2055 },
    { 24, 241, 2060 },
    { 25, 242, 2061 },
    { 0, 404, 2099 },
    { 30, 321, 2065 },
    { 31, 324, 2066 },
    { 33, 347, 2075 },
    { 34, 348, 2076 },
    { 6, 349, 2077 },
    { 32, 350, 2073 },
    { 35, 354, 2078 },
    { 2, 375, 2069 },
    { 38, 376, 2079 },
    { 11, 380, 2082 },
    { 46, 381, 2083 },
    { 39, 382, 2081 },
    { 47, 383, 2084 },
    { 49, 384, 2085 },
    { 44, 385, 2086 },
    { 4, 386, 2087 },
    { 40, 387, 2088 },
    { 43, 388, 2089 },
    { 41, 392, 2091 },
    { 36, 391, 2090 },
    { 8, 395, 2092 },
    { 45, 398, 2093 },
    { 10, 399, 2094 },
    { 42, 400, 2096 },
    { 37, 402, 2095 },
    { 48, 401, 2097 }
};
KK_MENU kk_menu;
KK_BBS kk_bbs;
char map_work[98304];

/*
================
kk_rand

A random number from 0 to 32767. disp/field.c has the same as pp_rand.
================
*/
static inline int kk_rand(void)           // our name
{
    r_next = r_next * 1103515245 + 12345;
    return (r_next >> 16) & 0x7FFF;
}

/*
================
kkViewAreaMap

Draws the block of the field below the camera from above, for the programmers: its 64 x 64 squares
with their textures, blue where the ground lies below the water. Each texture goes through the
scratchpad on its own.
================
*/
void kkViewAreaMap(void)
{
    KK_FIELD_BLOCK *kkfb;
    QWdata *buf = (QWdata *) 0x70000000;    // our name
    QWdata *buf2 = (QWdata *) 0x70003000;
    sceVu0FVECTOR col = { 0.0f, 0.0f, 0.0f, 128.0f };
    sceVu0FVECTOR vtx[4];
    float x0;
    float z0;
    int bx;
    int bz;
    int lx;
    int lz;
    int bank;
    u_long128 *src_addr;

    // the palettes of all the textures that are in memory
    buf[0].ul64[0] = SCE_GIF_SET_TAG(4, 0, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[1] = SCE_GS_BITBLTBUF;
    buf[2].ul64[0] = SCE_GS_SET_TRXPOS(0, 0, 0, 0, 0);
    buf[2].ul64[1] = SCE_GS_TRXPOS;
    buf[3].ul64[0] = SCE_GS_SET_TRXREG(16, 16);
    buf[3].ul64[1] = SCE_GS_TRXREG;
    buf[4].ul64[0] = SCE_GS_SET_TRXDIR(0);
    buf[4].ul64[1] = SCE_GS_TRXDIR;
    buf[5].ul64[0] = SCE_GIF_SET_TAG(64, 1, 0, 0, 2, 1);
    for (lz = 0; lz < 2; lz++) {
        for (lx = 0; lx < 2; lx++) {
            for (bank = 0; bank < kkf->block[lz][lx].use_tex; bank++) {
                *D9_SADR = 0x60;          // buf[6]
                *D9_MADR = (u_int) kkf->block[lz][lx].tex_buf[bank].clut;
                *D9_QWC = 64;
                *D_PCR = 1 << SCE_DMA_toSPR;
                *D_STAT = 1 << SCE_DMA_toSPR;
                *D9_CHCR = DMA_START;
                WAIT_DMA();

                buf[1].ul64[0] = SCE_GS_SET_BITBLTBUF(0, 0, 0, 0x1300 + (lz * 16 + lx * 8 + bank) * 4, 1, SCE_GS_PSMCT32);
                SEND_GIF((u_int) buf | DMA_SPR, 70);
                sceGsSyncPath(0, 0);
            }
        }
    }

    // a black ground
    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 0, 0, 0), 0, 9);
    buf[0].ul64[1] = 0xEE551EEEE;
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    buf[3].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[3].ul64[1] = SCE_GS_ALPHA_1;
    buf[4].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
    buf[4].ul64[1] = SCE_GS_TEST_1;
    sceVu0FTOI0Vector(buf[5].ivec, col);
    kkFTOI4Vector2D(buf[6].ivec, 1792.0f, 1936.0f);
    kkFTOI4Vector2D(buf[7].ivec, 2304.0f, 2160.0f);
    buf[8].ul64[0] = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
    buf[8].ul64[1] = SCE_GS_CLAMP_1;
    buf[9].ul64[0] = SCE_GS_SET_RGBAQ(0x80, 0x80, 0x80, 0x80, 1);
    buf[9].ul64[1] = SCE_GS_RGBAQ;
    SEND_GIF((u_int) buf | DMA_SPR, 10);
    sceGsSyncPath(0, 0);

    // nothing reads these corners
    vtx[0][0] = vtx[1][0] = 0.0f;
    vtx[2][0] = vtx[3][0] = 64.0f;
    vtx[0][2] = vtx[2][2] = 0.0f;
    vtx[1][2] = vtx[3][2] = -64.0f;

    bx = (int) (view.tpos[0] / 4096.0f) - kkf->wx;
    bz = (int) (-view.tpos[2] / 4096.0f) - kkf->wz;
    kkfb = &kkf->block[bz][bx];
    FntPrint("VIEW MAP[ %d, %d ][ %d, %d ]\n", kkf->wx, kkf->wz, bx, bz);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(4, 0, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[1] = SCE_GS_BITBLTBUF;
    buf[2].ul64[0] = SCE_GS_SET_TRXPOS(0, 0, 0, 0, 0);
    buf[2].ul64[1] = SCE_GS_TRXPOS;
    buf[3].ul64[0] = SCE_GS_SET_TRXREG(32, 32);
    buf[3].ul64[1] = SCE_GS_TRXREG;
    buf[4].ul64[0] = SCE_GS_SET_TRXDIR(0);
    buf[4].ul64[1] = SCE_GS_TRXDIR;
    buf[5].ul64[0] = SCE_GIF_SET_TAG(64, 1, 0, 0, 2, 1);

    buf2[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 1, 1, 0, 1, 0, 1, 0, 0), 0, 7);
    buf2[0].ul64[1] = 0x5353EEE;
    buf2[1].ul64[0] = 0;
    buf2[1].ul64[1] = SCE_GS_TEXFLUSH;
    kkFTOI4Vector2D(buf2[4].ivec, 0.0f, 0.0f);
    kkFTOI4Vector2D(buf2[6].ivec, 32.0f, 32.0f);

    for (lz = 0; lz < 64; lz++) {
        for (lx = 0; lx < 64; lx++) {
            x0 = lx * 6.4f + 256.0f - 204.8f;
            z0 = lz * 3.2f + 112.0f - 102.4f;
            bank = kkfb->bank[lz][lx];

            if (bank < 0) {
                src_addr = (u_long128 *) kkfb->tex_buf[0].tex;
                buf2[2].ul64[0] = SCE_GS_SET_TEX0(0x1400, 1, SCE_GS_PSMT8, 5, 5, 0, 0, 0x1300, SCE_GS_PSMCT32, 0, 0, 1);
                buf2[2].ul64[1] = SCE_GS_TEX0_1;
            } else {
                src_addr = (u_long128 *) &kkfb->tex_buf[bank].tex[kkfb->tex[lz][lx] * 1024];
                buf2[2].ul64[0] = SCE_GS_SET_TEX0(0x1400, 1, SCE_GS_PSMT8, 5, 5, 0, 0, 0x1300 + (bz * 16 + bx * 8 + bank) * 4,
                        SCE_GS_PSMCT32, 0, 0, 1);
                buf2[2].ul64[1] = SCE_GS_TEX0_1;
            }

            *D9_SADR = 0x60;              // buf[6]
            *D9_MADR = (u_int) src_addr;
            *D9_QWC = 64;
            *D_PCR = 1 << SCE_DMA_toSPR;
            *D_STAT = 1 << SCE_DMA_toSPR;
            *D9_CHCR = DMA_START;
            WAIT_DMA();

            buf[1].ul64[0] = SCE_GS_SET_BITBLTBUF(0, 0, 0, 0x1400, 1, SCE_GS_PSMT8);
            SEND_GIF((u_int) 0x70000000 | DMA_SPR, 70);    // buf, with its address written out
            sceGsSyncPath(0, 0);

            if (kkfb->y[lz][lx] > kkfb->wy[lz][lx]) {
                col[0] = col[1] = col[2] = 127.0f;
            } else {
                col[0] = 16.0f;
                col[1] = 64.0f;
                col[2] = 127.0f;
            }
            buf2[3].ul64[0] = SCE_GS_SET_RGBAQ((int) col[0], (int) col[1], (int) col[2], 0x80, 1);
            buf2[3].ul64[1] = SCE_GS_RGBAQ;

            if (kkfb->flg[lz][lx] & 1) {    // the texture is turned round from left to right, or from top to bottom
                if (kkfb->flg[lz][lx] & 2) {
                    kkFTOI4Vector2D(buf2[5].ivec, x0 + 1792.0f + 6.4f, z0 + 1936.0f + 3.2f);
                    kkFTOI4Vector2D(buf2[7].ivec, x0 + 1792.0f, z0 + 1936.0f);
                } else {
                    kkFTOI4Vector2D(buf2[5].ivec, x0 + 1792.0f + 6.4f, z0 + 1936.0f);
                    kkFTOI4Vector2D(buf2[7].ivec, x0 + 1792.0f, z0 + 1936.0f + 3.2f);
                }
            } else if (kkfb->flg[lz][lx] & 2) {
                kkFTOI4Vector2D(buf2[5].ivec, x0 + 1792.0f, z0 + 1936.0f + 3.2f);
                kkFTOI4Vector2D(buf2[7].ivec, x0 + 1792.0f + 6.4f, z0 + 1936.0f);
            } else {
                kkFTOI4Vector2D(buf2[5].ivec, x0 + 1792.0f, z0 + 1936.0f);
                kkFTOI4Vector2D(buf2[7].ivec, x0 + 1792.0f + 6.4f, z0 + 1936.0f + 3.2f);
            }
            SEND_GIF((u_int) buf2 | DMA_SPR, 8);
            sceGsSyncPath(0, 0);
        }
    }
}

/*
================
kkSetFont

Adds a letter of the kanji font to a picture. The two pixels in each byte change places.
================
*/
void kkSetFont(u_char *pDst, u_short euc)
{
    int x;
    int y;
    int i;
    int j;
    char *top;
    u_char pixels;                        // our name
    u_char swapped;                       // our name

    x = (euc & 0xFF) - 0xA1;
    y = (euc >> 8) - 0xA1;
    top = (char *) &font2424_tex[16];
    top += (y * (FONT_COLUMNS * FONT_SIZE * FONT_SIZE) + x * FONT_SIZE) / 2;

    for (i = 0; i < FONT_SIZE; i++) {
        for (j = 0; j < FONT_SIZE / 2; j++) {
            pixels = top[j];
            swapped = pixels >> 4;
            swapped |= (pixels << 4) & 0xF0;
            pDst[j] |= swapped;
        }
        top += FONT_COLUMNS * FONT_SIZE / 2;
        pDst += TEXT_TEX_ROW_BYTES;
    }
}

/*
================
kkGetStrLen

Returns the letters of the first row: spaces, and letters of two bytes.
================
*/
int kkGetStrLen(u_char *str)
{
    int len = 0;
    u_int d;

    while (*str != 0 && *str != '\n') {      // BUG: any other letter, such as %, makes it hang
        d = *str;
        if (d >= 0xA1 && d <= 0xFE) {
            str++;
            if (*str >= 0xA1 && *str <= 0xFE) {
                str++;
                len++;
            }
        } else if (d == ' ') {
            str++;
            len++;
        }
    }
    return len;
}

/*
================
kkGetRows
================
*/
int kkGetRows(u_char *str)
{
    int rows = 0;

    while (*str) {
        if (*str == '\n') {
            rows++;
        }
        str++;
    }
    return rows + 1;
}

/*
================
kkCreateText

Makes the pictures of six rows, which share one texture.
================
*/
void kkCreateText(KK_TEXT *pText)
{
    int i;

    pText->apd = apd_bbs;

    pText->pTex = debug_malloc(TEXT_TEX_SIZE);
    ASSERT(pText->pTex != NULL, 357);
    memset(pText->pTex, 0, TEXT_TEX_SIZE);

    for (i = 0; i < TEXT_ROWS; i++) {
        pText->anm[i] = create_anime(&pText->apd, 0);
        pText->anm[i]->bmp->addr = (u_int *) pText->pTex;
        kkSetAnime(pText->anm[i], i);
        pText->anm[i]->flg |= APD_NO_FOG | APD_NO_SHADOW | APD_LOOP;
    }
}

/*
================
kkDispText

Writes a text of up to six rows and shows it. A % stands for the player's name. Rows above the screen
are passed over, and those below it left out.
================
*/
void kkDispText(KK_TEXT *pText, u_char *str, float x, float y, float sx, float sy, float *col, float alpha)
{
    u_char *strOrg;                       // where the text goes on behind the name
    u_short sjis;                         // EUC-JP, in spite of its name
    int i;
    int flg;
    int name;

    i = name = pText->mode = pText->row = 0;
    pText->str = str;
    pText->pCursor = pText->pTex;
    strOrg = NULL;

    while (TRUE) {
        if (y + i * 12 > 224.0f) {
            return;
        }
        if (y + i * 12 < 0.0f) {
            flg = -1;
            do {
                if (*pText->str == 0) {
                    return;
                }
                if (*pText->str == '\n') {
                    pText->row++;
                    pText->pCursor = (u_char *) pText->anm[0]->bmp->addr + pText->row % TEXT_ROWS * TEXT_ROW_SIZE;
                    pText->str++;
                    pText->mode = 0;
                    flg = 0;
                    i++;
                } else {
                    if (*pText->str++ != ' ') {
                        pText->str++;
                    }
                }
            } while (flg);
            continue;
        }
        switch (*pText->str) {
        case 0:
            if (pText->mode == 0) {
                memset(pText->pCursor, 0, TEXT_ROW_SIZE);
            }
            if (name) {
                name = 0;
                pText->str = strOrg;
                continue;
            }
            pText->anm[i]->scale[0] = sx;
            pText->anm[i]->scale[1] = sy;
            pText->anm[i]->pos[0] = x;
            pText->anm[i]->pos[1] = y + i * 12;
            kkCopyVector(pText->anm[i]->rgba, col);
            pText->anm[i]->rgba[3] = alpha;
            FlushCache(WRITEBACK_DCACHE);
            kkDispShadowText(pText->anm[i]);
            return;

        case '\n':
            pText->row++;
            pText->pCursor = (u_char *) pText->anm[0]->bmp->addr + pText->row % TEXT_ROWS * TEXT_ROW_SIZE;
            pText->str++;
            pText->mode = 0;

            pText->anm[i]->scale[0] = sx;
            pText->anm[i]->scale[1] = sy;
            pText->anm[i]->pos[0] = x;
            pText->anm[i]->pos[1] = y + i * 12;
            kkCopyVector(pText->anm[i]->rgba, col);
            pText->anm[i]->rgba[3] = alpha;
            FlushCache(WRITEBACK_DCACHE);
            kkDispShadowText(pText->anm[i]);
            i++;
            continue;
        }
        if (pText->mode == 0) {
            memset(pText->pCursor, 0, TEXT_ROW_SIZE);
            pText->mode = 1;
        }
        sjis = *pText->str;
        pText->str++;
        if (sjis == ' ') {
            pText->pCursor += 5;
        } else if (sjis == '%') {
            pText->str++;
            strOrg = pText->str;
            pText->str = pGameWork->name;
            name = 1;
        } else {
            sjis <<= 8;
            sjis |= *pText->str;
            pText->str++;
            if (sjis == 0xA1A1) {
                pText->pCursor += 5;
            } else {
                kkSetFont(pText->pCursor, sjis);
                pText->pCursor += 10;
            }
        }
    }
}

/*
================
kkDeleteText
================
*/
void kkDeleteText(KK_TEXT *pText)
{
    int i;

    debug_free(pText->pTex);
    for (i = 0; i < TEXT_ROWS; i++) {
        kkDeleteAnime(&pText->anm[i]);
    }
    debug_free(pText->apd.texture_info.packet);
}

/*
================
kkExchgMenu

Opens the menu to choose what is given away for the item item_no. Returns whether it is open.
================
*/
BOOL kkExchgMenu(int item_no)
{
    ACTOR *pActor;
    ITEM *item;
    BOOL ret;

    if (item_no == ITEM_NONE) {
        return FALSE;
    }
    ret = kkInitMenu();
    kk_menu.flg |= MENU_EXCHANGE;
    kk_menu.exchg_no = item_no;
    kk_menu.mode = 2;
    kk_menu.py = 0;

    item = &item_table[item_no];
    pActor = search_actor(item->id);
    ASSERT(pActor != NULL, 501);
    kk_menu.exchg_item = kkCreateAnime2D(pActor->apd, item->anim, 0.0f, 0.0f, 1.0f, 1.0f);
    return ret;
}

/*
================
kkInitMenu

Opens the menu of the items, if nothing else has the camera. Returns whether it is open. The world
stands still, and the camera moves to the player.
================
*/
BOOL kkInitMenu(void)
{
    sceVu0FVECTOR pos;
    int i;
    ACTOR *pActor;
    ITEM *item;

    if (view.mode != VIEW_PLAYER) {
        return FALSE;
    }
    SD_Call(NULL, SD_SE_FIXON, SE_OK);

    pos[0] = pGameWork->cam.target->pos[0];
    pos[1] = pGameWork->cam.target->pos[1] + view.pos[1] - view.tpos[1];
    pos[2] = -pGameWork->cam.target->pos[2] + view.pos[2] - view.tpos[2];
    kkSetSplineCamStartEnd(view.cam_epos, view.pos, pos);

    pos[0] = pGameWork->cam.target->pos[0];
    pos[1] = pGameWork->cam.target->pos[1];
    pos[2] = -pGameWork->cam.target->pos[2];
    kkSetSplineCamStartEnd(view.tcam_epos, view.tpos, pos);

    view.cam_espan = view.tcam_espan = 30.0f;
    view.cam_etime = view.tcam_etime = 0.0f;

    kk_menu.mode = 0;
    kk_menu.flg = 0;
    kk_menu.num = kke.menu_cursor;
    kk_menu.px = 0;
    kk_menu.xrot = -30.0f * DEGREE;
    kk_menu.vx = 0;
    kkAllAnimeFreeze(FALSE);
    view.mode = VIEW_MENU_START;
    for (i = 0; i < ITEM_MAX; i++) {
        kk_menu.item[i] = NULL;
        if (pGameWork->item_slot[i].no != ITEM_NONE) {
            item = &item_table[pGameWork->item_slot[i].no];
            pActor = search_actor(item->id);
            ASSERT(pActor != NULL, 544);
            kk_menu.item[i] = kkCreateAnime2D(pActor->apd, item->anim, 0.0f, 0.0f, 1.0f, 1.0f);
        }
    }

    pActor = search_actor(33);
    ASSERT(pActor != NULL, 550);
    kk_menu.lamp_base = kkCreateAnime2D(pActor->apd, 18, 256.0f, 194.0f, 1.0f, 1.0f);
    kk_menu.lamp_left = kkCreateAnime2D(pActor->apd, 16, 142.0f, 190.0f, 1.0f, 1.0f);
    kk_menu.lamp_right = kkCreateAnime2D(pActor->apd, 17, 370.0f, 190.0f, 1.0f, 1.0f);

    kk_menu.pos[0] = kk_menu.pos[1] = 0.0f;
    kk_menu.pos[2] = -512.0f;
    kk_menu.pos[3] = 1.0f;
    return TRUE;
}

/*
================
kkCalcMenuCam
================
*/
void kkCalcMenuCam(void)
{
    kkSplineCam(view.epos, view.cam_epos, view.cam_espan, &view.cam_etime);
    kkSplineCam(view.etpos, view.tcam_epos, view.tcam_espan, &view.tcam_etime);
}

/*
================
kkEndMenu

Closes the menu and does what was chosen. Returns what UseItem or DropItem does.
================
*/
int kkEndMenu(void)
{
    int i;

    kke.menu_cursor = kk_menu.num;
    kkDeleteAnime(&kk_menu.lamp_base);
    kkDeleteAnime(&kk_menu.lamp_left);
    kkDeleteAnime(&kk_menu.lamp_right);

    for (i = 0; i < ITEM_MAX; i++) {
        if (kk_menu.item[i]) {
            kkDeleteAnime(&kk_menu.item[i]);
        }
    }
    kkAllAnimeDefrost();
    if (kk_menu.flg & MENU_EXCHANGE) {
        kk_menu.flg &= ~MENU_EXCHANGE;
        kkDeleteAnime(&kk_menu.exchg_item);
    } else if (kk_menu.flg & MENU_USE) {
        return UseItem();
    } else if (kk_menu.flg & MENU_DROP) {
        return DropItem();
    }
    return 0;
}

/*
================
kkExitMenu

The camera goes back to where it was.
================
*/
void kkExitMenu(void)
{
    kkSwapSplineCam(view.cam_epos);
    kkSwapSplineCam(view.tcam_epos);
    view.cam_espan = view.tcam_espan = 30.0f;
    view.cam_etime = view.tcam_etime = 0.0f;
    view.mode = VIEW_MENU_CLOSE;
}

/*
================
kkRebuildItem

Makes the pictures of the items anew.
================
*/
void kkRebuildItem(void)
{
    ACTOR *pActor;
    ITEM *item;
    int i;

    for (i = 0; i < ITEM_MAX; i++) {
        if (kk_menu.item[i]) {
            kkDeleteAnime(&kk_menu.item[i]);
        }
    }
    for (i = 0; i < ITEM_MAX; i++) {
        kk_menu.item[i] = NULL;
        if (pGameWork->item_slot[i].no != ITEM_NONE) {
            item = &item_table[pGameWork->item_slot[i].no];
            pActor = search_actor(item->id);
            ASSERT(pActor != NULL, 622);
            kk_menu.item[i] = kkCreateAnime2D(pActor->apd, item->anim, 0.0f, 0.0f, 1.0f, 1.0f);
        }
    }
    if (kk_menu.flg & MENU_EXCHANGE) {
        kkDeleteAnime(&kk_menu.exchg_item);
        item = &item_table[kk_menu.exchg_no];
        pActor = search_actor(item->id);
        ASSERT(pActor != NULL, 630);
        kk_menu.exchg_item = kkCreateAnime2D(pActor->apd, item->anim, 0.0f, 0.0f, 1.0f, 1.0f);
    }
}

/*
================
kkSortItemKind

Sorts the items by kind, and those of one kind by number.
================
*/
void kkSortItemKind(void)
{
    ITEM_SLOT item_slot[ITEM_MAX];
    int i;
    int j;
    int k;
    int kind;
    int num;
    int next;

    for (i = 0; i < ITEM_MAX; i++) {
        item_slot[i].no = pGameWork->item_slot[i].no;
        pGameWork->item_slot[i].no = ITEM_NONE;
    }
    next = num = 0;
    for (kind = 0; kind < 3; kind++, next = num) {
        for (i = 0; i < ITEM_MAX; i++) {
            if (item_slot[i].no != ITEM_NONE) {
                if (item_table[item_slot[i].no].kind == kind) {
                    for (j = next; j < num + 1; j++) {
                        if (pGameWork->item_slot[j].no == ITEM_NONE) {
                            pGameWork->item_slot[j].no = item_slot[i].no;
                            num++;
                            break;
                        }
                        if (item_slot[i].no < pGameWork->item_slot[j].no) {
                            for (k = ITEM_MAX - 2; k >= j; k--) {
                                pGameWork->item_slot[k + 1].no = pGameWork->item_slot[k].no;
                            }
                            pGameWork->item_slot[j].no = item_slot[i].no;
                            num++;
                            break;
                        }
                    }
                }
            }
        }
    }
    kkRebuildItem();
}

/*
================
kkSearchMenuItem

Looks from cursor in the direction dir, 1 or -1, for the next place with an item. Returns how far
away it is, or 0.
================
*/
int kkSearchMenuItem(int cursor, int dir)
{
    int count = 0;
    int i;

    i = cursor;
    do {
        i += dir;
        count++;
        if (i >= ITEM_MAX) {
            i = 0;
        } else if (i < 0) {
            i = ITEM_MAX - 1;
        }
        if (kk_menu.item[i]) {
            return count * dir;
        }
    } while (count < ITEM_MAX + 1);
    return 0;
}

/*
================
kkExecMenu

Three modes: 0 to choose an item from the ring, 1 the small menu for it (throw it away, sort all, use
it), 2 to choose what is given away for the item exchg_no. px and py count the steps of a movement.
================
*/
void kkExecMenu(void)
{
    kkApdTimer(kk_menu.lamp_base);
    kkApdTimer(kk_menu.lamp_left);
    kkApdTimer(kk_menu.lamp_right);

    switch (kk_menu.mode) {
    case 0:
        if (kk_menu.px == 0) {
            if (system_data.PadData & SCE_PADLleft) {
                SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
                kk_menu.vx = kkSearchMenuItem(kk_menu.num, -1);
                kk_menu.px = -2;
                kk_menu.next_num = kk_menu.num + kk_menu.vx;
                if (kk_menu.next_num < 0) {
                    kk_menu.next_num += ITEM_MAX;
                }
            } else if (system_data.PadData & SCE_PADLright) {
                SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
                kk_menu.vx = kkSearchMenuItem(kk_menu.num, 1);
                kk_menu.px = 2;
                kk_menu.next_num = kk_menu.num + kk_menu.vx;
                if (kk_menu.next_num >= ITEM_MAX) {
                    kk_menu.next_num -= ITEM_MAX;
                }
            } else if (system_data.PadTrig & SCE_PADRright) {
                if (pGameWork->item_slot[kk_menu.num].no != ITEM_NONE) {
                    SD_Call(NULL, SD_SE_FIXON, SE_OK);
                    kk_menu.flg |= MENU_USE;
                    kkExitMenu();
                }
            } else if (system_data.PadTrig & SCE_PADRup) {
                SD_Call(NULL, SD_SE_FIXON, SE_OK);
                kk_menu.mode = 1;
                kk_menu.cursor = 1;
                kk_menu.scroll_line = 0;
                kk_menu.scroll = 0;
            } else if (system_data.PadTrig & SCE_PADRdown) {
                SD_Call(NULL, SD_SE_FIXON, SE_CANCEL);
                kkExitMenu();
                return;
            }
        } else if (kk_menu.px < 0) {
            kk_menu.px -= 2;
            if (kk_menu.px <= -MENU_STEPS) {
                kk_menu.num += kk_menu.vx;
                if (kk_menu.num < 0) {
                    kk_menu.num += ITEM_MAX;
                }
                kk_menu.px = 0;
            }
        } else {
            kk_menu.px += 2;
            if (kk_menu.px >= MENU_STEPS) {
                kk_menu.num = kk_menu.next_num;
                kk_menu.px = 0;
            }
        }
        break;

    case 1:
        if (kk_menu.scroll == 0) {
            if (system_data.PadData & SCE_PADLup) {
                if (kk_menu.cursor > 0) {
                    kk_menu.scroll_line = -12;
                    kk_menu.scroll = -1;
                    SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
                }
            } else if (system_data.PadData & SCE_PADLdown) {
                if (kk_menu.cursor < 2) {
                    kk_menu.scroll_line = 12;
                    kk_menu.scroll = 1;
                    SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
                }
            } else if (system_data.PadTrig & SCE_PADRright) {
                switch (kk_menu.cursor) {
                case 0:
                    if (pGameWork->item_slot[kk_menu.num].no == ITEM_NONE || pGameWork->item_slot[kk_menu.num].no == ITEM_KEEP) {
                        SD_Call(NULL, SD_SE_FIXON, SE_CANCEL);
                        return;
                    }
                    SD_Call(NULL, SD_SE_FIXON, SE_OK);
                    kk_menu.flg |= MENU_DROP;
                    kkExitMenu();
                    break;
                case 1:
                    SD_Call(NULL, SD_SE_FIXON, SE_OK);
                    kkSortItemKind();
                    break;
                case 2:
                    if (pGameWork->item_slot[kk_menu.num].no == ITEM_NONE) {
                        SD_Call(NULL, SD_SE_FIXON, SE_CANCEL);
                        return;
                    }
                    SD_Call(NULL, SD_SE_FIXON, SE_OK);
                    kk_menu.flg |= MENU_USE;
                    kkExitMenu();
                    break;
                }
            } else if (system_data.PadTrig & SCE_PADRdown) {
                SD_Call(NULL, SD_SE_FIXON, SE_CANCEL);
                kk_menu.mode = 0;
            }
        } else if (kk_menu.scroll < 0) {
            kk_menu.scroll--;
            if (kk_menu.scroll <= kk_menu.scroll_line) {
                kk_menu.cursor--;
                kk_menu.scroll = 0;
            }
        } else {
            kk_menu.scroll++;
            if (kk_menu.scroll >= kk_menu.scroll_line) {
                kk_menu.cursor++;
                kk_menu.scroll = 0;
            }
        }
        break;

    case 2:
        if (kk_menu.px == 0 && kk_menu.py == 0) {
            if (system_data.PadData & SCE_PADLleft) {
                SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
                kk_menu.vx = kkSearchMenuItem(kk_menu.num, -1);
                kk_menu.px = -2;
                kk_menu.next_num = kk_menu.num + kk_menu.vx;
                if (kk_menu.next_num < 0) {
                    kk_menu.next_num += ITEM_MAX;
                }
            } else if (system_data.PadData & SCE_PADLright) {
                SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
                kk_menu.vx = kkSearchMenuItem(kk_menu.num, 1);
                kk_menu.px = 2;
                kk_menu.next_num = kk_menu.num + kk_menu.vx;
                if (kk_menu.next_num >= ITEM_MAX) {
                    kk_menu.next_num -= ITEM_MAX;
                }
            } else if (system_data.PadTrig & (SCE_PADLup | SCE_PADLdown)) {    // the two items change places
                SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
                kk_menu.py = 2;
            } else if (system_data.PadTrig & SCE_PADRright) {
                if (kk_menu.exchg_no == ITEM_KEEP) {
                    SD_Call(NULL, SD_SE_FIXON, SE_CANCEL);
                } else {
                    SD_Call(NULL, SD_SE_FIXON, SE_OK);
                    kkExitMenu();
                }
            } else if (system_data.PadTrig & SCE_PADRup) {
                SD_Call(NULL, SD_SE_FIXON, SE_OK);
                kkSortItemKind();
            }
        } else if (kk_menu.py > 0) {
            kk_menu.py += 2;
            if (kk_menu.py >= MENU_STEPS) {
                int item_no;

                item_no = pGameWork->item_slot[kk_menu.num].no;
                pGameWork->item_slot[kk_menu.num].no = kk_menu.exchg_no;
                kk_menu.exchg_no = item_no;
                kk_menu.py = 0;
                kkRebuildItem();
            }
        } else if (kk_menu.px < 0) {
            kk_menu.px -= 2;
            if (kk_menu.px <= -MENU_STEPS) {
                kk_menu.num += kk_menu.vx;
                if (kk_menu.num < 0) {
                    kk_menu.num += ITEM_MAX;
                }
                kk_menu.px = 0;
            }
        } else {
            kk_menu.px += 2;
            if (kk_menu.px >= MENU_STEPS) {
                kk_menu.num = kk_menu.next_num;
                kk_menu.px = 0;
            }
        }
        break;
    }
}

// The first packet writes a round spot with a soft edge into the alpha of the frame, and the second one draws the picture from before the
// items with it: the middle, where the player stands, covers the items at the back of the ring
static u_long menu_gif_list0[32] __attribute__((aligned(16))) = {
    SCE_GIF_SET_TAG(10, 1, 1, SCE_GS_SET_PRIM(6, 0, 0, 0, 0, 0, 0, 0, 0), 0, 1), SCE_GIF_PACKED_AD,
    SCE_GS_SET_ALPHA(0, 1, 0, 1, 0), SCE_GS_ALPHA_1,
    SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1), SCE_GS_TEST_1,
    0, SCE_GS_FBA_1,
    SCE_GS_SET_RGBAQ(0, 0, 0, 0, 1), SCE_GS_RGBAQ,
    SCE_GS_SET_XYZ(1792 << 4, 1936 << 4, 0), SCE_GS_XYZF2,
    SCE_GS_SET_XYZ(2304 << 4, 2160 << 4, 0), SCE_GS_XYZF2,
    SCE_GS_SET_TEX0(PARTICLE_TEX_ADRS, 2, SCE_GS_PSMT8, 7, 8, 1, 0, PARTICLE_TEX_ADRS, SCE_GS_PSMCT32, 0, 0, 1), SCE_GS_TEX0_1,
    SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0), SCE_GS_TEX1_1,
    SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0), SCE_GS_CLAMP_1,
    SCE_GS_SET_RGBAQ(0x80, 0x80, 0x80, 0x80, 1), SCE_GS_RGBAQ,
    SCE_GIF_SET_TAG(4, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 1), SCE_GIF_PACKED_AD,
    SCE_GS_SET_UV(65 << 4, 193 << 4), SCE_GS_UV,
    SCE_GS_SET_XYZ(1856 << 4, 1952 << 4, 0), SCE_GS_XYZF2,
    SCE_GS_SET_UV(127 << 4, 255 << 4), SCE_GS_UV,
    SCE_GS_SET_XYZ(2240 << 4, 2144 << 4, 0), SCE_GS_XYZF2
};
static u_long menu_gif_list1[24] __attribute__((aligned(16))) = {
    SCE_GIF_SET_TAG(11, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 1), SCE_GIF_PACKED_AD,
    SCE_GS_SET_XYOFFSET(1792 << 4, (1936 << 4) + 8), SCE_GS_XYOFFSET_1,
    0, SCE_GS_TEXFLUSH,
    SCE_GS_SET_ALPHA(0, 1, 1, 1, 0), SCE_GS_ALPHA_1,
    SCE_GS_SET_TEX0(0x1400, 8, SCE_GS_PSMCT32, 9, 8, 1, 0, 0, SCE_GS_PSMCT32, 0, 0, 0), SCE_GS_TEX0_1,
    SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0), SCE_GS_TEX1_1,
    SCE_GS_SET_RGBAQ(0x80, 0x80, 0x80, 0x80, 0), SCE_GS_RGBAQ,
    SCE_GS_SET_UV(0, 0), SCE_GS_UV,
    SCE_GS_SET_XYZ(1792 << 4, 1936 << 4, 0), SCE_GS_XYZF2,
    SCE_GS_SET_UV(512 << 4, 224 << 4), SCE_GS_UV,
    SCE_GS_SET_XYZ(2304 << 4, 2160 << 4, 0), SCE_GS_XYZF2,
    SCE_GS_SET_ALPHA(0, 1, 0, 1, 0), SCE_GS_ALPHA_1
};

/*
================
kkDispItemName

Shows the name of an item in the middle of a row, on a plate that is as wide as the name needs.
================
*/
void kkDispItemName(char *name, float y)
{
    sceVu0FVECTOR name_col = { 128.0f, 128.0f, 128.0f, 0.0f };
    float len;

    len = GetStrLen(name) * 20.0f * 1.2f;

    kk_menu.lamp_base->scale[0] = (len + 32.0f) / 208.0f;
    kk_menu.lamp_base->rgba[3] = view.fade;
    kk_menu.lamp_base->pos[1] = y + 14.0f;
    disp_2d_anime(kk_menu.lamp_base);

    kk_menu.lamp_left->pos[0] = 256.0f - len * 0.5f - 24.0f;
    kk_menu.lamp_left->pos[1] = y + 10.0f;
    kk_menu.lamp_left->rgba[3] = view.fade;
    disp_2d_anime(kk_menu.lamp_left);

    kk_menu.lamp_right->pos[0] = len * 0.5f + 256.0f + 24.0f;
    kk_menu.lamp_right->pos[1] = y + 10.0f;
    kk_menu.lamp_right->rgba[3] = view.fade;
    disp_2d_anime(kk_menu.lamp_right);

    kkDispText(&kk_menu.moji, name, 256.0f - len * 0.5f, y, 1.2f, 1.2f, name_col, view.fade);
}

/*
================
kkDispMenu

Draws the items in a ring around the player. The menu has a camera of its own for that.
================
*/
void kkDispMenu(void)
{
    sceVu0FVECTOR name_col = { 64.0f, 128.0f, 0.0f, 0.0f };
    sceVu0FVECTOR sub_col = { 128.0f, 96.0f, 0.0f, 0.0f };
    sceVu0FVECTOR red_col = { 128.0f, 0.0f, 0.0f, 0.0f };
    sceVu0FMATRIX m0;                     // turns the ring
    sceVu0FVECTOR tpos;
    int x;
    int max;                              // the items at the back, and those at the front
    int max2;
    APD_WORK *anm;
    APD_WORK *apd_buff[ITEM_MAX];
    APD_WORK *apd_buff2[ITEM_MAX];
    float ring0;                          // how large the ring is, and how large for an item that is taken out
    float ring1;
    float rot;
    float alpha;
    float scale;
    float rgb;
    float py;
    float div = 360.0f / ITEM_MAX;
    QWdata *buf = (QWdata *) 0x70000000;  // our name

    kkCreateText(&kk_menu.moji);
    kkInitVector(tpos);

    sceVu0ViewScreenMatrix(m0, 512.0f, 1.0f, 0.6f, 2048.0f, 2048.0f, 1.0f, 16777215.0f, 1.0f, 65536.0f);
    kkMakeLookAtMatrix(view.ws, tpos, kk_menu.pos);
    kkMulMatrix(view.ws, m0, view.ws);

    kkUnitMatrix(m0);
    max = max2 = 0;
    sceVu0RotMatrixX(m0, m0, kk_menu.xrot);

    ring0 = kkSpline(512.0f, 192.0f, 128.0f, view.fade);
    ring1 = kkSpline(80.0f, 192.0f, 128.0f, view.fade);
    scale = kkSpline(0.0f, 0.5f, MENU_STEPS, abs(kk_menu.px));
    rgb = kkSpline(0.0f, 64.0f, MENU_STEPS, abs(kk_menu.px));
    py = kkSpline(0.0f, 80.0f, MENU_STEPS, kk_menu.py);

    for (x = 0; x < ITEM_MAX; x++) {
        anm = kk_menu.item[x];
        if (anm) {
            anm->rgba[3] = view.fade;
            rot = ((x - kk_menu.num) * div - kkSpline(0.0f, kk_menu.vx * (360.0f / ITEM_MAX), MENU_STEPS, abs(kk_menu.px))) * DEGREE;

            if ((kk_menu.flg & (MENU_USE | MENU_DROP)) && x == kk_menu.num) {
                anm->pos[0] = sinf(rot) * ring1;
                anm->pos[1] = -64.0f;
                anm->pos[2] = cosf(rot) * ring1;
            } else if ((kk_menu.flg & MENU_EXCHANGE) && x == kk_menu.num) {
                anm->pos[0] = sinf(rot) * ring0;
                anm->pos[1] = -64.0f - py;
                anm->pos[2] = cosf(rot) * ring0;
            } else {
                anm->pos[0] = sinf(rot) * ring0;
                anm->pos[1] = -64.0f;
                anm->pos[2] = cosf(rot) * ring0;
            }
            sceVu0ApplyMatrix(anm->pos, m0, anm->pos);
            anm->flg = APD_NO_DEPTH | APD_NO_FOG | APD_IN_FRONT | APD_NO_SHADOW | APD_LOOP;
            anm->light_per = 1.0f;

            if (x == kk_menu.num) {
                anm->scale[0] = anm->scale[1] = 1.5f - scale;
                anm->rgba[0] = anm->rgba[1] = anm->rgba[2] = 128.0f - rgb;
            } else if (x == kk_menu.next_num) {
                anm->scale[0] = anm->scale[1] = scale + 1.0f;
                anm->rgba[0] = anm->rgba[1] = anm->rgba[2] = rgb + 64.0f;
            } else {
                anm->scale[0] = anm->scale[1] = 1.0f;
                anm->rgba[0] = anm->rgba[1] = anm->rgba[2] = 64.0f;
            }
            if (anm->pos[2] < 0.0f) {
                max = kkApdSortPacket(anm, apd_buff, ITEM_MAX, max);
            } else {
                max2 = kkApdSortPacket(anm, apd_buff2, ITEM_MAX, max2);
            }
        }
    }
    otkApdMakePacket(apd_buff, max);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(2, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul128 = view.frame_a.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    SEND_GIF((u_int) buf | DMA_SPR, 3);
    sceGsSyncPath(0, 0);
    SEND_GIF(menu_gif_list0, 16);
    sceGsSyncPath(0, 0);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(2, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    SEND_GIF((u_int) buf | DMA_SPR, 3);
    sceGsSyncPath(0, 0);
    SEND_GIF(menu_gif_list1, 12);
    sceGsSyncPath(0, 0);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_XYOFFSET((int) view.de->xyoffset1.OFX, (int) view.de->xyoffset1.OFY);
    buf[1].ul64[1] = SCE_GS_XYOFFSET_1;
    SEND_GIF((u_int) buf | DMA_SPR, 2);
    sceGsSyncPath(0, 0);

    if (kk_menu.mode == 2) {              // a light behind the item that is offered
        buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 8);
        buf[0].ul64[1] = 0x5353EEEE;

        buf[1].ul64[0] = 0;
        buf[1].ul64[1] = SCE_GS_TEXFLUSH;
        buf[2].ul64[0] = SCE_GS_SET_TEX0(PARTICLE_TEX_ADRS, 2, SCE_GS_PSMT8, 7, 8, 1, 0, PARTICLE_TEX_ADRS, SCE_GS_PSMCT32, 0, 0, 1);
        buf[2].ul64[1] = SCE_GS_TEX0_1;
        buf[3].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
        buf[3].ul64[1] = SCE_GS_TEX1_1;
        buf[4].ul64[0] = SCE_GS_SET_RGBAQ(0, 0, 0x80, (int) view.fade / 2, 0);
        buf[4].ul64[1] = SCE_GS_RGBAQ;
        kkFTOI4Vector2D(buf[5].ivec, 1.0f, 129.0f);
        kkFTOI4Vector2D(buf[6].ivec, 1920.0f, 1948.0f);
        kkFTOI4Vector2D(buf[7].ivec, 63.0f, 191.0f);
        kkFTOI4Vector2D(buf[8].ivec, 2176.0f, 2072.0f);
        SEND_GIF((u_int) buf | DMA_SPR, 9);
        sceGsSyncPath(0, 0);
    }

    otkApdMakePacket(apd_buff2, max2);

    if (pGameWork->item_slot[kk_menu.num].no != ITEM_NONE) {
        kkDispItemName(item_table[pGameWork->item_slot[kk_menu.num].no].name, 180.0f);
    }

    switch (kk_menu.mode) {
    case 0:
        // the triangle opens the small menu
        kkDispText(&kk_menu.moji, "△ボタンでサブメニュー", 146.0f, 16.0f, 1.0f, 1.0f, name_col, view.fade);
        if (pGameWork->item_slot[kk_menu.num].no != ITEM_NONE) {
            if (pGameWork->item_slot[kk_menu.num].no == ITEM_KEEP) {
                // it can never be thrown away!
                kkDispText(&kk_menu.moji, "絶対に捨てられないよ！", 146.0f, 200.0f, 1.0f, 1.0f, red_col, view.fade);
            } else {
                switch (item_table[pGameWork->item_slot[kk_menu.num].no].starting) {
                case 1:                   // it looks as if one could eat it ...
                    kkDispText(&kk_menu.moji, "食べられそう…", 186.0f, 200.0f, 1.0f, 1.0f, sub_col, view.fade);
                    break;
                case 2:                   // something important!
                    kkDispText(&kk_menu.moji, "大事な物だ！", 196.0f, 200.0f, 1.0f, 1.0f, sub_col, view.fade);
                    break;
                case 5:                   // what is it for?
                    kkDispText(&kk_menu.moji, "何に使うのかな？", 176.0f, 200.0f, 1.0f, 1.0f, sub_col, view.fade);
                    break;
                }
            }
        }
        break;

    case 1:
        kkDispText(&kk_menu.moji, "★", 156.0f, 100.0f, 1.0f, 1.0f, sub_col, view.fade);

        ring1 = kkSpline(0.0f, 1.0f, abs(kk_menu.scroll_line), abs(kk_menu.scroll));
        ring1 = -(float) kk_menu.scroll_line * ring1 - kk_menu.cursor * 12.0f;

        for (x = 0; x < 3; x++) {
            char *msg[3] = { "これ捨てよっと", "整理しよっと", "これ使っちゃえ" };    // throw this away, sort them, use this

            if (kk_menu.cursor == x) {
                alpha = view.fade;
            } else {
                alpha = view.fade * 0.3f;
            }
            kkDispText(&kk_menu.moji, msg[x], 180.0f, ring1 + 100.0f + x * 12.0f, 1.0f, 1.0f, sub_col, alpha);
        }
        break;

    case 2:
        kk_menu.exchg_item->rgba[3] = view.fade;
        kk_menu.exchg_item->pos[0] = 0.0f;
        kk_menu.exchg_item->pos[1] = py + -144.0f;
        kk_menu.exchg_item->pos[2] = ring0;
        sceVu0ApplyMatrix(kk_menu.exchg_item->pos, m0, kk_menu.exchg_item->pos);
        kk_menu.exchg_item->flg = APD_NO_DEPTH | APD_NO_FOG | APD_IN_FRONT | APD_NO_SHADOW | APD_LOOP;
        kk_menu.exchg_item->light_per = 1.0f;
        kk_menu.exchg_item->scale[0] = kk_menu.exchg_item->scale[1] = 1.5f;
        kk_menu.exchg_item->rgba[0] = kk_menu.exchg_item->rgba[1] = kk_menu.exchg_item->rgba[2] = 128.0f;

        kkApdSortPacket(kk_menu.exchg_item, apd_buff, 1, 0);
        otkApdMakePacket(apd_buff, 1);
        kkDispItemName(item_table[kk_menu.exchg_no].name, 24.0f);

        // the triangle sorts them
        kkDispText(&kk_menu.moji, "△ボタンで整理", 186.0f, 8.0f, 1.0f, 1.0f, name_col, view.fade);
        if (pGameWork->item_slot[kk_menu.num].no == ITEM_KEEP) {
            kkDispText(&kk_menu.moji, "絶対に捨てられないよ！", 146.0f, 200.0f, 1.0f, 1.0f, red_col, view.fade);
        } else if (item_table[pGameWork->item_slot[kk_menu.num].no].starting == 2) {
            // better not throw it away ...
            kkDispText(&kk_menu.moji, "捨てちゃヤバそう…", 166.0f, 200.0f, 1.0f, 1.0f, sub_col, view.fade);
        }
        if (kk_menu.exchg_no == ITEM_KEEP) {
            kkDispText(&kk_menu.moji, "絶対に捨てられないよ！", 146.0f, 44.0f, 1.0f, 1.0f, red_col, view.fade);
        } else if (item_table[kk_menu.exchg_no].starting == 2) {
            kkDispText(&kk_menu.moji, "捨てちゃヤバそう…", 166.0f, 44.0f, 1.0f, 1.0f, sub_col, view.fade);
        }
        break;
    }

    // and back to the camera of the field
    sceVu0ViewScreenMatrix(screen.vs, screen.scrz, screen.ax, screen.ay, 2048.0f, 2048.0f, 1.0f, 16777215.0f, 1.0f, 65536.0f);
    kkMakeLookAtMatrix(view.wv, view.tpos, view.pos);
    kkMulMatrix(view.ws, screen.vs, view.wv);

    kkDeleteText(&kk_menu.moji);
}

/*
================
kkDispGodIcon

Shows the picture of a god.
================
*/
void kkDispGodIcon(short god, float x, float y, float s)
{
    kkSetAnime(kk_bbs.icon, god);
    kkSetAnimeStat2D(kk_bbs.icon, x, y + 9.0f, s, s);
    kk_bbs.icon->rgba[3] = kk_bbs.icon_fade;
    disp_2d_anime(kk_bbs.icon);
}

/*
================
kkSearchGod

Returns the place in kkgod of the god whose actor has the number id, or -1.
================
*/
int kkSearchGod(int id)
{
    int i;

    for (i = 0; i < GOD_MAX; i++) {
        if (kkgod[i].id == id) {
            return i;
        }
    }
    return -1;
}

/*
================
kkDispCollectionIcon

Shows the place of a god in the collection, and the god if the player has it. The one that is just
coming in is left out.
================
*/
void kkDispCollectionIcon(int n, float x, float y)
{
    kkSetAnimeStat2D(kk_bbs.colle, x, y, 1.0f, 1.0f);
    kk_bbs.colle->rgba[3] = kk_bbs.icon_fade;
    disp_2d_anime(kk_bbs.colle);
    if (kk_bbs.get_god == n) {
        return;
    }
    if (kkgod[n].icon == -1) {
        return;
    }
    if (kkgod[n].id == -1) {
        return;
    }
    if (kkgod[n].flg == -1) {
        return;
    }
    if ((pGameWork->flg_array[kkgod[n].flg / 8] >> (kkgod[n].flg % 8)) & 1) {
        kkSetAnime(kk_bbs.icon, kkgod[n].icon);
        kkSetAnimeStat2D(kk_bbs.icon, x, y, 1.0f, 1.0f);
        kk_bbs.icon->rgba[0] = kk_bbs.icon->rgba[1] = kk_bbs.icon->rgba[2] = 128.0f;
        kk_bbs.icon->rgba[3] = kk_bbs.icon_fade;
        disp_2d_anime(kk_bbs.icon);
    }
}

/*
================
kkDispGetCollectionIcon

Shows the god that comes into the collection: it shrinks into its place, with rays around it.
================
*/
void kkDispGetCollectionIcon(int n, float x, float y)
{
    sceVu0FVECTOR col = { 255.0f, 192.0f, 128.0f, 128.0f };

    col[3] = kk_bbs.bri_fade * 0.2f;
    kkFillMask(col);
    kkDispBrilliant(x, y, col, kk_bbs.bri_fade, kk_bbs.bri_fade, 12);
    kkSetAnime(kk_bbs.icon, kkgod[n].icon);
    kk_bbs.icon->rgba[0] = kk_bbs.icon->rgba[1] = kk_bbs.icon->rgba[2] = 255.0f;
    kkSetAnimeStat2D(kk_bbs.icon, x, y, 1.0f, 1.0f);
    kk_bbs.icon->rgba[3] = kk_bbs.get_cnt * (128.0f / 240.0f);
    kk_bbs.icon->scale[0] = kk_bbs.icon->scale[1] = (128.0f - kk_bbs.icon->rgba[3]) * 0.1f + 1.0f;
    disp_2d_anime(kk_bbs.icon);
}

/*
================
kkDispCollection

Shows the collection: three rings of 10, 16 and 24 gods, which turn.
================
*/
void kkDispCollection(void)
{
    float x0;
    float r;
    int i;
    int god;
    float y0;                             // our name

    kk_bbs.crot0 += 0.1f * DEGREE;
    kk_bbs.crot1 += 0.0625f * DEGREE;
    kk_bbs.crot2 += 0.04166f * DEGREE;
    if (kk_bbs.crot0 > 360.0f * DEGREE) {
        kk_bbs.crot0 -= 360.0f * DEGREE;
    }
    if (kk_bbs.crot1 > 360.0f * DEGREE) {
        kk_bbs.crot1 -= 360.0f * DEGREE;
    }
    if (kk_bbs.crot2 > 360.0f * DEGREE) {
        kk_bbs.crot2 -= 360.0f * DEGREE;
    }

    for (i = 0, god = 0; i < 10; i++, god++) {
        r = i * (36.0f * DEGREE) + kk_bbs.crot0;
        x0 = cosf(r) * 78.0f + 256.0f;
        y0 = sinf(r) * 78.0f * 0.5f + 112.0f;
        kkDispCollectionIcon(god, x0, y0);
    }
    for (i = 0; i < 16; i++, god++) {
        r = i * (22.5f * DEGREE) - kk_bbs.crot1;
        x0 = cosf(r) * 130.0f + 256.0f;
        y0 = sinf(r) * 130.0f * 0.5f + 112.0f;
        kkDispCollectionIcon(god, x0, y0);
    }
    for (i = 0; i < 24; i++, god++) {
        r = i * (15.0f * DEGREE) + kk_bbs.crot2;
        x0 = cosf(r) * 182.0f + 256.0f;
        y0 = sinf(r) * 182.0f * 0.5f + 112.0f;
        kkDispCollectionIcon(god, x0, y0);
    }
}

/*
================
kkDispGetCollection
================
*/
void kkDispGetCollection(void)
{
    float x0;
    float y0;                             // our name

    if (kk_bbs.get_god < 10) {
        x0 = cosf(kk_bbs.get_god * (36.0f * DEGREE) + kk_bbs.crot0) * 78.0f + 256.0f;
        y0 = sinf(kk_bbs.get_god * (36.0f * DEGREE) + kk_bbs.crot0) * 78.0f * 0.5f + 112.0f;
        kkDispGetCollectionIcon(kk_bbs.get_god, x0, y0);
    } else if (kk_bbs.get_god < 26) {
        x0 = cosf((kk_bbs.get_god - 10) * (22.5f * DEGREE) - kk_bbs.crot1) * 130.0f + 256.0f;
        y0 = sinf((kk_bbs.get_god - 10) * (22.5f * DEGREE) - kk_bbs.crot1) * 130.0f * 0.5f + 112.0f;
        kkDispGetCollectionIcon(kk_bbs.get_god, x0, y0);
    } else {
        x0 = cosf((kk_bbs.get_god - 26) * (15.0f * DEGREE) + kk_bbs.crot2) * 182.0f + 256.0f;
        y0 = sinf((kk_bbs.get_god - 26) * (15.0f * DEGREE) + kk_bbs.crot2) * 182.0f * 0.5f + 112.0f;
        kkDispGetCollectionIcon(kk_bbs.get_god, x0, y0);
    }
}

// guess: a cloud for trying things out. Nothing uses it
static KK_BBS_CLOUD_PART cur_part[] = {
    { 0, 0, 16, 16 }, { 0, 0, 16, 16 }, { 0, 0, 16, 16 }, { 0, 0, 16, 16 }, { 0, 0, 16, 16 }, { 0, 0, 16, 16 },
    { 0, 0, 16, 16 }, { 0, 0, 16, 16 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD cur_cloud = { cur_part, 0 };
// The puffs of each cloud on the map: the middle, and half the width and height. A puff of zeros ends them
static KK_BBS_CLOUD_PART cloud_part00[] = {
    { -7, -111, 17, 7 }, { 25, -116, 18, 6 }, { 19, -107, 19, 7 }, { -4, -103, 17, 6 }, { 0, -116, 14, 6 }, { 6, -110, 21, 6 },
    { 32, -113, 21, 6 }, { -21, -107, 15, 6 }, { 14, -116, 13, 5 }, { 19, -101, 14, 5 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part01[] = {
    { -75, -90, 28, 12 }, { -69, -74, 23, 9 }, { -67, -82, 21, 9 }, { -92, -86, 20, 6 }, { -77, -75, 18, 6 }, { -74, -91, 16, 7 },
    { -66, -100, 15, 5 }, { -82, -67, 15, 5 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part02[] = {
    { -2, -90, 27, 11 }, { -38, -72, 23, 9 }, { -27, -82, 22, 7 }, { -8, -78, 20, 9 }, { -32, -77, 16, 7 }, { 12, -89, 14, 6 },
    { 6, -82, 14, 6 }, { -11, -86, 17, 6 }, { -26, -92, 15, 6 }, { 7, -76, 20, 5 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part03[] = {
    { 48, -91, 26, 10 }, { 51, -79, 21, 7 }, { 73, -84, 20, 8 }, { 84, -99, 22, 8 }, { 88, -89, 23, 6 }, { 59, -93, 20, 9 },
    { 83, -95, 20, 5 }, { 41, -87, 21, 8 }, { 37, -77, 18, 5 }, { 72, -75, 18, 6 }, { 88, -105, 12, 5 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part04[] = {
    { -26, -26, 20, 12 }, { -21, -43, 23, 11 }, { 0, -55, 22, 12 }, { -22, -56, 19, 11 }, { -13, -60, 20, 11 }, { -22, -35, 18, 8 },
    { -15, -48, 18, 9 }, { 9, -63, 22, 10 }, { 4, -46, 17, 6 }, { -38, -18, 17, 7 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part05[] = {
    { 41, -45, 27, 10 }, { 43, -60, 29, 9 }, { 57, -67, 23, 8 }, { 65, -44, 22, 9 }, { 52, -55, 23, 9 }, { 40, -40, 21, 7 },
    { 44, -67, 15, 9 }, { 37, -52, 18, 6 }, { 49, -48, 15, 5 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part06[] = {
    { -77, -18, 28, 12 }, { -60, -32, 23, 12 }, { -51, -41, 17, 10 }, { -46, -54, 18, 11 }, { -73, -22, 21, 11 }, { -64, -29, 17, 6 },
    { -66, -19, 20, 6 }, { -58, -32, 15, 7 }, { -51, -21, 12, 6 }, { -40, -47, 15, 6 }, { -54, -56, 17, 7 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part07[] = {
    { 8, -28, 18, 9 }, { 9, -13, 25, 11 }, { 4, -20, 21, 10 }, { 13, -35, 18, 7 }, { 9, -15, 15, 5 }, { 18, -27, 14, 5 },
    { -7, -8, 14, 6 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part08[] = {
    { -100, -6, 22, 11 }, { -105, 9, 19, 9 }, { -71, -3, 21, 8 }, { -97, 3, 20, 9 }, { -97, -8, 17, 5 }, { -82, 0, 20, 7 },
    { -65, 5, 18, 6 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part09[] = {
    { -34, -2, 23, 9 }, { -31, 11, 22, 10 }, { -18, -1, 15, 6 }, { -23, 7, 17, 9 }, { -19, -3, 16, 6 }, { -37, -4, 15, 9 },
    { -29, -13, 10, 5 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part10[] = {
    { 4, 1, 22, 9 }, { 11, 12, 23, 8 }, { 21, 0, 20, 7 }, { 4, 9, 21, 9 }, { -2, 16, 13, 6 }, { 3, -4, 13, 5 },
    { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part11[] = {
    { -95, 26, 22, 9 }, { -99, 38, 19, 8 }, { -75, 21, 16, 11 }, { -91, 23, 18, 8 }, { -97, 35, 13, 9 }, { -76, 23, 15, 6 },
    { -68, 32, 15, 7 }, { -88, 32, 13, 5 }, { -66, 14, 14, 6 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part12[] = {
    { -41, 25, 24, 12 }, { -21, 31, 15, 10 }, { -10, 23, 18, 7 }, { -25, 34, 24, 9 }, { -40, 27, 19, 7 }, { -10, 27, 15, 7 },
    { -50, 21, 15, 6 }, { -43, 38, 15, 8 }, { -26, 41, 14, 5 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part13[] = {
    { 42, 28, 23, 12 }, { 46, 39, 20, 10 }, { 44, 54, 22, 10 }, { 45, 30, 19, 6 }, { 45, 45, 24, 11 }, { 53, 53, 13, 5 },
    { 23, 41, 13, 6 }, { 48, 23, 12, 6 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part14[] = {
    { 82, 21, 30, 14 }, { 73, 34, 18, 10 }, { 91, 35, 24, 12 }, { 86, 38, 16, 7 }, { 71, 26, 18, 7 }, { 90, 21, 16, 6 },
    { 64, 41, 11, 5 }, { 103, 32, 17, 5 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part15[] = {
    { -84, 52, 22, 11 }, { -69, 42, 19, 9 }, { -82, 63, 23, 12 }, { -78, 36, 10, 5 }, { -80, 47, 13, 6 }, { -77, 61, 13, 6 },
    { -70, 55, 13, 5 }, { -67, 42, 8, 5 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part16[] = {
    { -47, 55, 25, 10 }, { -53, 64, 15, 9 }, { -35, 53, 20, 9 }, { -40, 61, 18, 8 }, { -29, 65, 11, 5 }, { -48, 49, 11, 5 },
    { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part17[] = {
    { -5, 50, 28, 11 }, { -8, 59, 18, 6 }, { -8, 48, 19, 8 }, { -12, 66, 14, 8 }, { -2, 50, 17, 6 }, { -17, 56, 11, 6 },
    { 14, 47, 16, 6 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part18[] = {
    { 80, 53, 25, 11 }, { 85, 64, 26, 9 }, { 80, 55, 18, 10 }, { 97, 54, 20, 8 }, { 71, 68, 17, 6 }, { 94, 72, 17, 6 },
    { 104, 46, 12, 6 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part19[] = {
    { -75, 80, 26, 9 }, { -73, 97, 19, 10 }, { -67, 88, 19, 10 }, { -75, 84, 13, 7 }, { -59, 97, 12, 6 }, { -64, 75, 12, 6 },
    { -77, 96, 12, 6 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part20[] = {
    { -42, 80, 21, 12 }, { -36, 92, 20, 10 }, { -37, 86, 14, 8 }, { -27, 79, 16, 6 }, { -47, 73, 12, 6 }, { -22, 88, 12, 6 },
    { -30, 102, 12, 5 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part21[] = {
    { 1, 86, 26, 17 }, { 18, 66, 18, 10 }, { 11, 73, 16, 6 }, { 10, 82, 22, 7 }, { -1, 90, 16, 6 }, { 14, 66, 18, 6 },
    { -5, 99, 19, 8 }, { 0, 69, 12, 5 }, { 18, 74, 14, 5 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part22[] = {
    { 38, 105, 30, 13 }, { 46, 72, 18, 11 }, { 39, 88, 21, 15 }, { 43, 78, 20, 8 }, { 33, 93, 18, 7 }, { 41, 106, 18, 10 },
    { 50, 87, 18, 6 }, { 55, 72, 17, 6 }, { 0, 0, 0, 0 }
};
static KK_BBS_CLOUD_PART cloud_part23[] = {
    { 75, 90, 26, 11 }, { 75, 100, 19, 10 }, { 90, 83, 21, 8 }, { 76, 89, 17, 6 }, { 89, 81, 15, 5 }, { 70, 104, 13, 5 },
    { 62, 94, 12, 6 }, { 77, 78, 12, 6 }, { 92, 95, 12, 6 }, { 0, 0, 0, 0 }
};
// The clouds, and the flags in GAME_WORK.flg_array that say that the player knows the place below
static KK_BBS_CLOUD cloud[CLOUD_MAX] = {
    { cloud_part00, 2122 },
    { cloud_part01, 2123 },
    { cloud_part02, 2124 },
    { cloud_part03, 2125 },
    { cloud_part04, 2126 },
    { cloud_part05, 2127 },
    { cloud_part06, 2128 },
    { cloud_part07, 2129 },
    { cloud_part08, 2130 },
    { cloud_part09, 2131 },
    { cloud_part10, 2132 },
    { cloud_part11, 2133 },
    { cloud_part12, 2134 },
    { cloud_part13, 2135 },
    { cloud_part14, 2136 },
    { cloud_part15, 2137 },
    { cloud_part16, 2138 },
    { cloud_part17, 2139 },
    { cloud_part18, 2140 },
    { cloud_part19, 2141 },
    { cloud_part20, 2142 },
    { cloud_part21, 2143 },
    { cloud_part22, 2144 },
    { cloud_part23, 2145 }
};

/*
================
kkDispMapCloud

Draws the cloud that hides a place of the map. Each of its puffs is drawn four times, and each of
these goes round a small circle, in a phase of its own. shift makes the circle larger: the cloud
comes apart.
================
*/
void kkDispMapCloud(KK_BBS_CLOUD *cloud, int alpha, float x, float y, float zoom, float shift)
{
    int i;
    int j;
    int rnd_s;
    float x0;
    float y0;
    float x1;
    float y1;
    float ax;
    float ay;
    float r;
    QWdata *buf = (QWdata *) 0x70000000;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(7, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul64[0] = 0;
    buf[2].ul64[1] = SCE_GS_TEXFLUSH;
    buf[3].ul64[0] = SCE_GS_SET_TEX0(PARTICLE_TEX_ADRS, 2, SCE_GS_PSMT8, 7, 8, 1, 0, PARTICLE_TEX_ADRS, SCE_GS_PSMCT32, 0, 0, 1);
    buf[3].ul64[1] = SCE_GS_TEX0_1;
    buf[4].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[4].ul64[1] = SCE_GS_TEX1_1;
    buf[5].ul64[0] = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
    buf[5].ul64[1] = SCE_GS_CLAMP_1;
    buf[6].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[6].ul64[1] = SCE_GS_ALPHA_1;
    buf[7].ul64[0] = SCE_GS_SET_RGBAQ(0xFF, 0xFF, 0xFF, alpha, 1);
    buf[7].ul64[1] = SCE_GS_RGBAQ;
    SEND_GIF((u_int) buf | DMA_SPR, 8);
    sceGsSyncPath(0, 0);

    for (i = 0; cloud->part[i].x0 || cloud->part[i].y0 || cloud->part[i].sx || cloud->part[i].sy; i++) {
        // the puff's place gives its phase, the same in each frame
        rnd_s = ((cloud->part[i].y0 << 8) + cloud->part[i].x0) * 1103515245 + 12345;
        rnd_s = (rnd_s / 65536) % 32768;
        r = kkRotation(256, rnd_s + kk_bbs.map_cnt);

        for (j = 0; j < 4; j++) {
            r += 90.0f * DEGREE;
            ax = cosf(r) * (shift + 2.0f);
            ay = sinf(r) * (shift + 2.0f);
            x0 = ((float) cloud->part[i].x0 - (float) cloud->part[i].sx + ax + x) * zoom + 256.0f;
            y0 = ((float) cloud->part[i].y0 - (float) cloud->part[i].sy + ay + y) * 0.5f * zoom + 112.0f;
            x1 = ((float) cloud->part[i].x0 + (float) cloud->part[i].sx + ax + x) * zoom + 256.0f;
            y1 = ((float) cloud->part[i].y0 + (float) cloud->part[i].sy + ay + y) * 0.5f * zoom + 112.0f;

            buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 5);
            buf[0].ul64[1] = 0x5353E;
            buf[1].ul64[0] = SCE_GS_SET_RGBAQ(0xC0, 0xC0, 0x80, alpha, 1);
            buf[1].ul64[1] = SCE_GS_RGBAQ;
            kkFTOI4Vector2D(buf[2].ivec, 65.0f, 161.0f);
            kkFTOI4Vector2D(buf[3].ivec, x0 + 1792.0f, y0 + 1936.0f);
            kkFTOI4Vector2D(buf[4].ivec, 127.0f, 191.0f);
            kkFTOI4Vector2D(buf[5].ivec, x1 + 1792.0f, y1 + 1936.0f);
            SEND_GIF((u_int) buf | DMA_SPR, 6);
            sceGsSyncPath(0, 0);
        }
    }
}

/*
================
kkDispMap

Draws the map with the clouds over the places that the player doesn't know, and eight lights that
go round the place where the camera looks.
================
*/
void kkDispMap(void)
{
    int i;
    float x;
    float y;
    float zoom;
    float r;
    QWdata *buf = (QWdata *) 0x70000000;
    sceVu0FVECTOR pos;
    sceVu0FVECTOR help_col = { 96.0f, 128.0f, 0.0f, 0.0f };

    zoom = kkSpline(kk_bbs.map_zoom, kk_bbs.map_zoom_next, MAP_STEPS, abs(kk_bbs.map_zoom_cnt));
    x = kkSpline(kk_bbs.map_x, kk_bbs.map_x_next, MAP_STEPS, abs(kk_bbs.map_x_cnt));
    y = kkSpline(kk_bbs.map_y, kk_bbs.map_y_next, MAP_STEPS, abs(kk_bbs.map_y_cnt));

    // the colours go behind the other textures, and the picture into the depth buffer, which nobody needs now
    FlushCache(0);
    sceGsSetDefLoadImage((sceGsLoadImage *) 0x70000000, 0x12E0, 1, SCE_GS_PSMCT32, 0, 0, 16, 16);
    sceGsExecLoadImage((sceGsLoadImage *) 0x70000000, (u_long128 *) map_work);
    sceGsSyncPath(0, 0);
    sceGsSetDefLoadImage((sceGsLoadImage *) 0x70000000, view.de->zbuf1.ZBP * 32, 4, SCE_GS_PSMT8, 0, 0, 256, 256);
    sceGsExecLoadImage((sceGsLoadImage *) 0x70000000, (u_long128 *) &map_work[1024]);
    sceGsSyncPath(0, 0);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 0, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 9);
    buf[0].ul64[1] = 0xEEEEEEEEE;
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    buf[3].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[3].ul64[1] = SCE_GS_ALPHA_1;
    buf[4].ul64[0] = SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 1);
    buf[4].ul64[1] = SCE_GS_TEST_1;
    buf[5].ul64[0] = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
    buf[5].ul64[1] = SCE_GS_CLAMP_1;
    buf[6].ul64[0] = 0;
    buf[6].ul64[1] = SCE_GS_TEXFLUSH;
    buf[7].ul64[0] = SCE_GS_SET_TEX0(view.de->zbuf1.ZBP * 32, 4, SCE_GS_PSMT8, 8, 8, 1, 0, 0x12E0, SCE_GS_PSMCT32, 0, 0, 1);
    buf[7].ul64[1] = SCE_GS_TEX0_1;
    buf[8].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[8].ul64[1] = SCE_GS_TEX1_1;
    buf[9].ul64[0] = SCE_GS_SET_RGBAQ(0x80, 0x80, 0x80, (int) kk_bbs.icon_fade, 1);
    buf[9].ul64[1] = SCE_GS_RGBAQ;
    buf[10].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 4);
    buf[10].ul64[1] = 0x5353;
    kkFTOI4Vector2D(buf[11].ivec, 1.0f, 1.0f);
    kkFTOI4Vector2D(buf[12].ivec, (x + -128.0f) * zoom + 2048.0f, (y + -128.0f) * zoom * 0.5f + 2048.0f);
    kkFTOI4Vector2D(buf[13].ivec, 255.0f, 255.0f);
    kkFTOI4Vector2D(buf[14].ivec, (x + 128.0f) * zoom + 2048.0f, (y + 128.0f) * zoom * 0.5f + 2048.0f);
    SEND_GIF((u_int) buf | DMA_SPR, 15);
    sceGsSyncPath(0, 0);

    for (i = 0; i < CLOUD_MAX; i++) {
        if ((pGameWork->flg_array[cloud[i].flg / 8] >> (cloud[i].flg % 8)) & 1) {
            if (kk_bbs.map_no == i) {
                // the player has just come to know this one: its cloud goes away
                kkDispMapCloud(&cloud[i], kk_bbs.cloud_fade * 0.3f, x, y, zoom, kk_bbs.cloud_shift);
            }
        } else if (kk_bbs.map_no == i) {
            kkDispMapCloud(&cloud[i], kk_bbs.cloud_fade * 0.3f, x, y, zoom, kk_bbs.cloud_shift);
        } else {
            kkDispMapCloud(&cloud[i], kk_bbs.icon_fade * 0.3f, x, y, zoom, 0.0f);
        }
    }

    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 0, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 5);
    buf[0].ul64[1] = 0xEEEEEE;
    buf[1].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[1].ul64[1] = SCE_GS_ALPHA_1;
    buf[2].ul64[0] = 0;
    buf[2].ul64[1] = SCE_GS_TEXFLUSH;
    buf[3].ul64[0] = SCE_GS_SET_TEX0(PARTICLE_TEX_ADRS, 2, SCE_GS_PSMT8, 7, 8, 1, 0, PARTICLE_TEX_ADRS, SCE_GS_PSMCT32, 0, 0, 1);
    buf[3].ul64[1] = SCE_GS_TEX0_1;
    buf[4].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[4].ul64[1] = SCE_GS_TEX1_1;
    buf[6].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 4);
    buf[6].ul64[1] = 0x5353;
    kkFTOI4Vector2D(buf[7].ivec, 1.0f, 65.0f);
    kkFTOI4Vector2D(buf[9].ivec, 31.0f, 95.0f);

    for (i = 0; i < 8; i++) {
        r = kkRotation(256, kk_bbs.map_cnt - i * 16);
        kkCopyVector(pos, view.tpos);
        pos[0] = pos[0] * 256.0f / 28672.0f - 128.0f + cosf(r) * 8.0f;    // the map is 7 x 9 blocks of 4096
        pos[1] = (-pos[2] - 4096.0f) * 256.0f / 36864.0f - 128.0f + sinf(r * 2.0f) * 4.0f;
        pos[2] = 0.0f;
        // each one is smaller than the one in front of it, and they flicker
        buf[5].ul64[0] = SCE_GS_SET_RGBAQ(0x80, kk_rand() % 65 + 64, kk_rand() % 33, (int) (kk_bbs.icon_fade * 0.2f), 1);
        buf[5].ul64[1] = SCE_GS_RGBAQ;
        kkFTOI4Vector2D(buf[8].ivec, (pos[0] + x - 16.0f + i) * zoom + 2048.0f, (pos[1] + y - 16.0f + i) * zoom * 0.5f + 2048.0f);
        kkFTOI4Vector2D(buf[10].ivec, (pos[0] + x + 16.0f - i) * zoom + 2048.0f, (pos[1] + y + 16.0f - i) * zoom * 0.5f + 2048.0f);
        SEND_GIF((u_int) buf | DMA_SPR, 11);
        sceGsSyncPath(0, 0);
    }

    kkCreateText(&kk_bbs.moji);
    if (kk_bbs.mode == BBS_MAP) {
        kkDispText(&kk_bbs.moji, "△ボタンで拡大．", 304.0f, 16.0f, 1.0f, 1.0f, help_col, 128.0f);    // the triangle makes it larger
        kkDispText(&kk_bbs.moji, "□ボタンで縮小．", 48.0f, 16.0f, 1.0f, 1.0f, help_col, 128.0f);    // the square makes it smaller
    }
    kkDeleteText(&kk_bbs.moji);
}

/*
================
kkDispTextBase

Shows the plate below the title of article i of the board, and the mark in front of a new one.
================
*/
void kkDispTextBase(APD_WORK *apdw, float x, float y, float alpha, int i)
{
    apdw->rgba[3] = alpha * 0.5f;
    apdw->pos[0] = x;
    apdw->pos[1] = y + 10.0f;
    disp_2d_anime(apdw);
    if (pGameWork->bbs_array[i] & BBS_NEW) {
        kk_bbs.new_mark->rgba[3] = alpha;
        kk_bbs.new_mark->pos[0] = x - 188.0f;
        kk_bbs.new_mark->pos[1] = y + 6.0f;
        disp_2d_anime(kk_bbs.new_mark);
    }
}

/*
================
kkDispBorder

Shows the line above an article that begins a new subject.
================
*/
void kkDispBorder(float x, float y)
{
    kk_bbs.border->rgba[3] = 128.0f - kk_bbs.icon_fade;
    kk_bbs.border->pos[0] = x;
    kk_bbs.border->pos[1] = y - 11.0f;
    disp_2d_anime(kk_bbs.border);
}

/*
================
kkInitBBS

Opens the message board, if nothing else has the camera. Returns whether it is open.
================
*/
BOOL kkInitBBS(void)
{
    int i;
    ACTOR *pActor;

    if (view.mode != VIEW_PLAYER) {
        return FALSE;
    }
    view.mode = VIEW_BBS_START;

    kkLHAPS2Init(map_tex);
    kkLHAPS2Decode(0, map_work);

    kk_bbs.flg = 0;
    kk_bbs.mode = BBS_LIST;
    kk_bbs.cursor = 0;
    kk_bbs.scroll = 0;
    kk_bbs.cnt = 0;
    kk_bbs.scale = 1.0f;
    kk_bbs.block_start = 0;
    kk_bbs.block_nums = 0;
    kk_bbs.icon_fade = 0.0f;
    kk_bbs.cloud_fade = 0.0f;
    kk_bbs.map_no = -1;
    kk_bbs.get_god = -1;
    kk_bbs.bri_fade = 0.0f;

    pActor = search_actor(150);
    ASSERT(pActor != NULL, 1612);
    kk_bbs.icon = kkCreateAnime2D(pActor->apd, 0, 0.0f, 0.0f, 1.0f, 1.0f);
    kk_bbs.colle = kkCreateAnime2D(pActor->apd, 53, 0.0f, 0.0f, 1.0f, 1.0f);

    pActor = search_actor(33);
    ASSERT(pActor != NULL, 1617);
    kk_bbs.lamp = kkCreateAnime2D(pActor->apd, 15, 40.0f, 80.0f, 1.0f, 1.0f);
    kk_bbs.lamp->timer_add = 0.5f;
    kk_bbs.new_mark = kkCreateAnime2D(pActor->apd, 19, 0.0f, 0.0f, 1.0f, 1.0f);
    kk_bbs.border = kkCreateAnime2D(pActor->apd, 20, 0.0f, 0.0f, 1.0f, 1.0f);
    kk_bbs.pea_base = kkCreateAnime2D(pActor->apd, 24, 0.0f, 0.0f, 1.0f, 1.0f);
    kk_bbs.chi_base = kkCreateAnime2D(pActor->apd, 23, 0.0f, 0.0f, 1.0f, 1.0f);
    kk_bbs.up_arrow = kkCreateAnime2D(pActor->apd, 21, 460.0f, 24.0f, 1.0f, 1.0f);
    kk_bbs.down_arrow = kkCreateAnime2D(pActor->apd, 22, 460.0f, 200.0f, 1.0f, 1.0f);

    for (i = 0; i < BBS_MAX; i++) {
        if (pGameWork->bbs_array[i] == -1) {
            break;
        }
    }
    kk_bbs.nums = i;

    // the cursor stands on the first new article
    for (i = 0; i < kk_bbs.nums; i++) {
        if (pGameWork->bbs_array[i] & BBS_NEW) {
            kk_bbs.cursor = i;
            break;
        }
    }

    kkAllAnimeFreeze(FALSE);
    return TRUE;
}

/*
================
kkStartCollection

Opens the board with the collection of gods, where the player gets a new one: the god of the actor
with the number in kke.god_id.
================
*/
void kkStartCollection(int god_no)
{
    kkInitBBS();
    pGameWork->flg |= GAME_SHOW;
    kk_bbs.lamp->rgba[3] = 0.0f;
    kk_bbs.icon_fade = 128.0f;
    god_no = kkSearchGod(kke.god_id);
    view.mode = VIEW_GODS_START;
    kk_bbs.get_god = god_no;
    if (god_no == -1 || kkgod[god_no].icon == -1) {
        // BUG: for -1 kkDispGetCollectionIcon looks in front of kkgod
        kk_bbs.mode = BBS_NEW_GOD_SHOW;
        kk_bbs.get_cnt = NEW_GOD_FRAMES;
    } else {
        kk_bbs.mode = BBS_NEW_GOD;
        kk_bbs.get_cnt = 0;
    }
}

/*
================
kkEndBBS
================
*/
void kkEndBBS(void)
{
    ACTOR *pActor;

    kkAllAnimeDefrost();
    pActor = search_actor(150);
    ASSERT(pActor != NULL, 1680);
    pActor->pos[0] = 0.0f;
    pActor->pos[2] = 0.0f;
    SD_Call(NULL, SD_BBS_OFF);
    kkDeleteAnime(&kk_bbs.down_arrow);
    kkDeleteAnime(&kk_bbs.up_arrow);
    kkDeleteAnime(&kk_bbs.chi_base);
    kkDeleteAnime(&kk_bbs.pea_base);
    kkDeleteAnime(&kk_bbs.border);
    kkDeleteAnime(&kk_bbs.new_mark);
    kkDeleteAnime(&kk_bbs.lamp);
    kkDeleteAnime(&kk_bbs.colle);
    kkDeleteAnime(&kk_bbs.icon);
    pGameWork->flg &= ~GAME_SHOW;
}

// Draws the saved picture over the articles: all of it at the upper and the lower edge, nothing of it in the middle. So they fade out there
static u_long bbs_gif_list0[36] __attribute__((aligned(16))) = {
    SCE_GIF_SET_TAG(6, 0, 1, SCE_GS_SET_PRIM(4, 1, 1, 0, 1, 0, 1, 0, 0), 0, 1), SCE_GIF_PACKED_AD,
    SCE_GS_SET_XYOFFSET(1792 << 4, (1936 << 4) + 8), SCE_GS_XYOFFSET_1,
    SCE_GS_SET_ALPHA(0, 1, 0, 1, 0), SCE_GS_ALPHA_1,
    SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1), SCE_GS_TEST_1,
    0, SCE_GS_TEXFLUSH,
    SCE_GS_SET_TEX0(0x1400, 8, SCE_GS_PSMCT32, 9, 8, 0, 0, 0, SCE_GS_PSMCT32, 0, 0, 0), SCE_GS_TEX0_1,
    SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0), SCE_GS_TEX1_1,
    SCE_GIF_SET_TAG(4, 1, 0, 0, 1, 5), 0x53531,
    SCE_GS_SET_RGBAQ(0x80, 0x80, 0x80, 0x80, 1),
    SCE_GS_SET_UV(0, 16 << 4), SCE_GS_SET_XYZ(1792 << 4, 1952 << 4, 0), SCE_GS_SET_UV(512 << 4, 16 << 4), SCE_GS_SET_XYZ(2304 << 4, 1952 << 4, 0),
    SCE_GS_SET_RGBAQ(0x80, 0x80, 0x80, 0, 1),
    SCE_GS_SET_UV(0, 64 << 4), SCE_GS_SET_XYZ(1792 << 4, 2000 << 4, 0), SCE_GS_SET_UV(512 << 4, 64 << 4), SCE_GS_SET_XYZ(2304 << 4, 2000 << 4, 0),
    SCE_GS_SET_RGBAQ(0x80, 0x80, 0x80, 0, 1),
    SCE_GS_SET_UV(0, 160 << 4), SCE_GS_SET_XYZ(1792 << 4, 2096 << 4, 0), SCE_GS_SET_UV(512 << 4, 160 << 4), SCE_GS_SET_XYZ(2304 << 4, 2096 << 4, 0),
    SCE_GS_SET_RGBAQ(0x80, 0x80, 0x80, 0x80, 1),
    SCE_GS_SET_UV(0, 208 << 4), SCE_GS_SET_XYZ(1792 << 4, 2144 << 4, 0), SCE_GS_SET_UV(512 << 4, 208 << 4), SCE_GS_SET_XYZ(2304 << 4, 2144 << 4, 0)
};

/*
================
kkDispBBS

Draws what is open of the board: the list of the articles, the collection of gods or the map. The row
of the cursor stays at the same height, and the list moves. An open article stands with its answers,
and the others leave.
================
*/
void kkDispBBS(void)
{
    QWdata *buf = (QWdata *) 0x70003000;
    sceVu0FVECTOR title_p_col = { 128.0f, 96.0f, 0.0f, 0.0f };    // an article that begins a subject, and an answer
    sceVu0FVECTOR title_c_col = { 96.0f, 64.0f, 0.0f, 0.0f };
    sceVu0FVECTOR text_col = { 128.0f, 128.0f, 96.0f, 0.0f };
    sceVu0FVECTOR help_col = { 96.0f, 128.0f, 0.0f, 0.0f };
    int i;
    int start;
    int end;
    float y0;                             // where the first row stands in the list, and where with the open articles
    float y1;
    float icon_s;
    float y;
    float alpha;
    BBS *bbs;

    kkBackupDrawFrame();
    kkSetAlphaDrawFrame(0, 0);
    kkCreateText(&kk_bbs.moji);

    start = kk_bbs.cursor - 3;
    if (start < 0) {
        start = 0;
    }
    end = start + 10;
    if (end > kk_bbs.nums) {
        end = kk_bbs.nums;
    }

    y0 = y1 = 68.0f;
    for (i = start; i < kk_bbs.cursor; i++) {
        if (bbs_db[pGameWork->bbs_array[i + 1] & BBS_NO].parent == -1) {
            y0 -= 36.0f;
        } else {
            y0 -= 24.0f;
        }
        if (i >= kk_bbs.block_start && i < kk_bbs.block_start + kk_bbs.block_nums) {
            y1 -= kkGetRows(bbs_db[pGameWork->bbs_array[i] & BBS_NO].text) * 12.0f + 16.0f + 12.0f;
        } else if (bbs_db[pGameWork->bbs_array[i + 1] & BBS_NO].parent == -1) {
            y1 -= 36.0f;
        } else {
            y1 -= 24.0f;
        }
    }
    y = kkSpline(0.0f, 1.0f, abs(kk_bbs.scroll_line), abs(kk_bbs.scroll));
    y0 -= kk_bbs.scroll_line * y;
    y1 -= kk_bbs.scroll_line * y;

    icon_s = sinf(kk_bbs.icon_fade * (180.0f / 128.0f) * DEGREE) + 1.5f;
    alpha = 128.0f - kk_bbs.icon_fade;

    switch (kk_bbs.mode) {
    case BBS_LIST:
        for (i = start; i < end; i++) {
            bbs = &bbs_db[pGameWork->bbs_array[i] & BBS_NO];
            if (bbs->parent == -1) {
                kkDispBorder(256.0f, y0);
                kkDispTextBase(kk_bbs.pea_base, 280.0f, y0, view.fade, i);
                kkDispText(&kk_bbs.moji, bbs->title, 120.0f, y0, 1.0f, 1.0f, title_p_col, view.fade);
            } else {
                kkDispTextBase(kk_bbs.chi_base, 280.0f, y0, view.fade, i);
                kkDispText(&kk_bbs.moji, bbs->title, 132.0f, y0, 1.0f, 1.0f, title_c_col, view.fade);
            }
            // BUG: behind the last article stands -1, so this looks at bbs_db[0x7FFF]. It is so everywhere in this function
            if (bbs_db[pGameWork->bbs_array[i + 1] & BBS_NO].parent == -1) {
                y0 += 36.0f;
            } else {
                y0 += 24.0f;
            }
            if (y0 >= 212.0f) {
                break;
            }
        }
        break;

    case BBS_OPEN:                        // the rows move apart, or together
    case BBS_CLOSE:
        for (i = start; i < end; i++) {
            bbs = &bbs_db[pGameWork->bbs_array[i] & BBS_NO];
            y = (y0 - y1) * kk_bbs.scale + y1;
            if (i >= kk_bbs.block_start && i < kk_bbs.block_start + kk_bbs.block_nums) {
                if (bbs->parent == -1) {
                    kkDispBorder(256.0f, y);
                    kkDispTextBase(kk_bbs.pea_base, 280.0f, y, view.fade, i);
                    kkDispText(&kk_bbs.moji, bbs->title, 120.0f, y, 1.0f, 1.0f, title_p_col, view.fade);
                } else {
                    kkDispTextBase(kk_bbs.chi_base, 280.0f, y, view.fade, i);
                    kkDispText(&kk_bbs.moji, bbs->title, 132.0f, y, 1.0f, 1.0f, title_c_col, view.fade);
                }
                kkDispGodIcon(bbs->god_no, 460.0f, y, icon_s);
                y1 += kkGetRows(bbs->text) * 12.0f + 16.0f + 12.0f;
            } else {
                if (bbs->parent == -1) {
                    kkDispBorder(256.0f, y);
                    kkDispTextBase(kk_bbs.pea_base, 280.0f, y, alpha, i);
                    kkDispText(&kk_bbs.moji, bbs->title, 120.0f, y, 1.0f, 1.0f, title_p_col, alpha);
                } else {
                    kkDispTextBase(kk_bbs.chi_base, 280.0f, y, alpha, i);
                    kkDispText(&kk_bbs.moji, bbs->title, 132.0f, y, 1.0f, 1.0f, title_c_col, alpha);
                }
                if (bbs_db[pGameWork->bbs_array[i + 1] & BBS_NO].parent == -1) {
                    y1 += 36.0f;
                } else {
                    y1 += 24.0f;
                }
            }
            if (bbs_db[pGameWork->bbs_array[i + 1] & BBS_NO].parent == -1) {
                y0 += 36.0f;
            } else {
                y0 += 24.0f;
            }
            if (y0 >= 212.0f) {
                break;
            }
        }
        break;

    case BBS_READ:
    case BBS_TEXT_IN:                     // the texts become wide, or narrow
    case BBS_TEXT_OUT:
        for (i = start; i < end; i++) {
            bbs = &bbs_db[pGameWork->bbs_array[i] & BBS_NO];
            if (i >= kk_bbs.block_start && i < kk_bbs.block_start + kk_bbs.block_nums) {
                if (bbs->parent == -1) {
                    kkDispBorder(256.0f, y1);
                    kkDispTextBase(kk_bbs.pea_base, 280.0f, y1, view.fade, i);
                    kkDispText(&kk_bbs.moji, bbs->title, 120.0f, y1, 1.0f, 1.0f, title_p_col, view.fade);
                } else {
                    kkDispTextBase(kk_bbs.chi_base, 280.0f, y1, view.fade, i);
                    kkDispText(&kk_bbs.moji, bbs->title, 132.0f, y1, 1.0f, 1.0f, title_c_col, view.fade);
                }
                kkDispGodIcon(bbs->god_no, 460.0f, y1, icon_s);
                y1 += 16.0f;
                kkDispText(&kk_bbs.moji, bbs->text, 132.0f, y1, kk_bbs.scale * 0.8f, 1.0f, text_col, view.fade);
                y1 += kkGetRows(bbs->text) * 12.0f + 12.0f;
            } else {
                if (bbs->parent == -1) {
                    kkDispBorder(256.0f, y1);
                    kkDispTextBase(kk_bbs.pea_base, 280.0f, y1, alpha, i);
                    kkDispText(&kk_bbs.moji, bbs->title, 120.0f, y1, 1.0f, 1.0f, title_p_col, alpha);
                } else {
                    kkDispTextBase(kk_bbs.chi_base, 280.0f, y1, alpha, i);
                    kkDispText(&kk_bbs.moji, bbs->title, 132.0f, y1, 1.0f, 1.0f, title_c_col, alpha);
                }
                if (bbs_db[pGameWork->bbs_array[i + 1] & BBS_NO].parent == -1) {
                    y1 += 36.0f;
                } else {
                    y1 += 24.0f;
                }
            }
            if (y1 >= 212.0f) {
                break;
            }
        }
        break;

    case BBS_TO_GODS:                     // the list goes out, or comes back
    case BBS_FROM_GODS:
    case BBS_TO_MAP:
    case BBS_FROM_MAP:
        for (i = start; i < end; i++) {
            bbs = &bbs_db[pGameWork->bbs_array[i] & BBS_NO];
            if (bbs->parent == -1) {
                kkDispBorder(256.0f, y0);
                kkDispTextBase(kk_bbs.pea_base, 280.0f, y0, 128.0f - kk_bbs.icon_fade, i);
                kkDispText(&kk_bbs.moji, bbs->title, 120.0f, y0, 1.0f, 1.0f, title_p_col, 128.0f - kk_bbs.icon_fade);
            } else {
                kkDispTextBase(kk_bbs.chi_base, 280.0f, y0, 128.0f - kk_bbs.icon_fade, i);
                kkDispText(&kk_bbs.moji, bbs->title, 132.0f, y0, 1.0f, 1.0f, title_c_col, 128.0f - kk_bbs.icon_fade);
            }
            if (bbs_db[pGameWork->bbs_array[i + 1] & BBS_NO].parent == -1) {
                y0 += 36.0f;
            } else {
                y0 += 24.0f;
            }
            if (y0 >= 212.0f) {
                break;
            }
        }
        break;
    }

    // the saved picture goes back over the first and the last 16 lines
    buf[0].ul64[0] = SCE_GIF_SET_TAG(6, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_BITBLTBUF(0x1400, 8, SCE_GS_PSMCT32, (1 - fr) * 1792, 8, SCE_GS_PSMCT32);
    buf[1].ul64[1] = SCE_GS_BITBLTBUF;
    buf[2].ul64[0] = SCE_GS_SET_TRXPOS(0, 0, 0, 0, 0);
    buf[2].ul64[1] = SCE_GS_TRXPOS;
    buf[3].ul64[0] = SCE_GS_SET_TRXREG(512, 16);
    buf[3].ul64[1] = SCE_GS_TRXREG;
    buf[4].ul64[0] = SCE_GS_SET_TRXDIR(2);
    buf[4].ul64[1] = SCE_GS_TRXDIR;
    buf[5].ul64[0] = SCE_GS_SET_TRXPOS(0, 208, 0, 208, 0);
    buf[5].ul64[1] = SCE_GS_TRXPOS;
    buf[6].ul64[0] = SCE_GS_SET_TRXDIR(2);
    buf[6].ul64[1] = SCE_GS_TRXDIR;
    SEND_GIF((u_int) buf | DMA_SPR, 7);
    sceGsSyncPath(0, 0);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(2, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    SEND_GIF((u_int) buf | DMA_SPR, 3);
    sceGsSyncPath(0, 0);
    SEND_GIF(bbs_gif_list0, 18);
    sceGsSyncPath(0, 0);
    buf[0].ul64[0] = SCE_GIF_SET_TAG(2, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[1].ul64[1] = SCE_GS_TEX1_1;
    buf[2].ul64[0] = SCE_GS_SET_XYOFFSET((int) view.de->xyoffset1.OFX, (int) view.de->xyoffset1.OFY);
    buf[2].ul64[1] = SCE_GS_XYOFFSET_1;
    SEND_GIF((u_int) buf | DMA_SPR, 3);
    sceGsSyncPath(0, 0);

    disp_2d_anime(kk_bbs.lamp);
    if (kk_bbs.flg & BBS_MORE_ABOVE) {
        kk_bbs.up_arrow->rgba[3] = view.fade;
        disp_2d_anime(kk_bbs.up_arrow);
    }
    if (kk_bbs.flg & BBS_MORE_BELOW) {
        kk_bbs.down_arrow->rgba[3] = view.fade;
        disp_2d_anime(kk_bbs.down_arrow);
    }
    // the triangle opens the collection, the square the map
    kkDispText(&kk_bbs.moji, "△ボタンでコレクション画面", 126.0f, 16.0f, 1.0f, 1.0f, help_col, 128.0f - kk_bbs.icon_fade);
    kkDispText(&kk_bbs.moji, "□ボタンでマップ画面", 156.0f, 198.0f, 1.0f, 1.0f, help_col, 128.0f - kk_bbs.icon_fade);
    kkDeleteText(&kk_bbs.moji);

    switch (kk_bbs.mode) {
    case BBS_GODS:
    case BBS_TO_GODS:
    case BBS_FROM_GODS:
        kkDispCollection();
        break;

    case BBS_NEW_GOD:
    case BBS_NEW_GOD_SHOW:
    case BBS_NEW_GOD_FLASH:
        kkDispCollection();
        kkDispGetCollection();
        break;

    case BBS_MAP:
    case BBS_TO_MAP:
    case BBS_FROM_MAP:
        kkDispMap();
        break;
    }
}

/*
================
kkCheckEpisodeBlock

Looks for the articles that open together with the one below the cursor: the one that begins the
subject, and the answers to it.
================
*/
void kkCheckEpisodeBlock(void)
{
    int i;

    for (i = kk_bbs.cursor; i >= 0; i--) {
        if (bbs_db[pGameWork->bbs_array[i] & BBS_NO].parent == -1) {
            break;
        }
    }
    if (i < 0) {
        i = 0;
    }
    kk_bbs.block_start = i;
    for (i++, kk_bbs.block_nums = 1; i < kk_bbs.nums; i++, kk_bbs.block_nums++) {
        if (bbs_db[pGameWork->bbs_array[i] & BBS_NO].parent != bbs_db[pGameWork->bbs_array[kk_bbs.block_start] & BBS_NO].id) {
            break;
        }
    }
}

/*
================
kkExecBBS

The buttons on the board, and what goes on between them.
================
*/
void kkExecBBS(void)
{
    kkApdTimer(kk_bbs.lamp);
    kkApdTimer(kk_bbs.new_mark);
    kkApdTimer(kk_bbs.border);
    kkApdTimer(kk_bbs.pea_base);
    kkApdTimer(kk_bbs.chi_base);
    kkApdTimer(kk_bbs.up_arrow);
    kkApdTimer(kk_bbs.down_arrow);
    kkApdTimer(kk_bbs.colle);

    kk_bbs.lamp->pos[0] = sinf(kkRotation(256, kke.bbs_cnt)) * 20.0f + 60.0f;

    switch (kk_bbs.mode) {
    case BBS_LIST:
        kk_bbs.lamp->rgba[3] = view.fade;
        kk_bbs.flg &= ~(BBS_MORE_ABOVE | BBS_MORE_BELOW);
        if (kk_bbs.scroll == 0) {
            if (system_data.PadData & SCE_PADLup) {
                if (kk_bbs.cursor > 0) {
                    if (bbs_db[pGameWork->bbs_array[kk_bbs.cursor] & BBS_NO].parent == -1) {
                        kk_bbs.scroll_line = -36;
                    } else {
                        kk_bbs.scroll_line = -24;
                    }
                    kk_bbs.scroll = -2;
                    SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
                }
            } else if (system_data.PadData & SCE_PADLdown) {
                if (kk_bbs.cursor < kk_bbs.nums - 1) {
                    if (bbs_db[pGameWork->bbs_array[kk_bbs.cursor + 1] & BBS_NO].parent == -1) {
                        kk_bbs.scroll_line = 36;
                    } else {
                        kk_bbs.scroll_line = 24;
                    }
                    kk_bbs.scroll = 2;
                    SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
                }
            } else if (system_data.PadTrig & SCE_PADRup) {
                kk_bbs.crot0 = kk_bbs.crot1 = kk_bbs.crot2 = 0.0f;
                kk_bbs.mode = BBS_TO_GODS;
                kk_bbs.cnt = 0;
                SD_Call(NULL, SD_SE_FIXON, SE_OK);
            } else if (system_data.PadTrig & SCE_PADRleft) {
                kk_bbs.mode = BBS_TO_MAP;
                kk_bbs.cnt = 0;
                kk_bbs.map_x = kk_bbs.map_y = kk_bbs.map_x_next = kk_bbs.map_y_next = 0.0f;
                kk_bbs.map_x_cnt = kk_bbs.map_y_cnt = 0;
                kk_bbs.map_zoom = kk_bbs.map_zoom_next = 1.5f;
                kk_bbs.map_zoom_cnt = 0;
                kk_bbs.map_cnt = 0;
                SD_Call(NULL, SD_SE_FIXON, SE_OK);
            } else if (system_data.PadTrig & SCE_PADRright) {
                kk_bbs.scale = 1.0f;
                kk_bbs.cnt = 0;
                kk_bbs.mode = BBS_OPEN;
                SD_Call(NULL, SD_SE_FIXON, SE_OK);
                kkCheckEpisodeBlock();
            } else if (system_data.PadTrig & SCE_PADRdown) {
                view.mode = VIEW_BBS_CLOSE;
                return;
            }
        } else if (kk_bbs.scroll < 0) {
            if ((kk_bbs.scroll -= 2) <= kk_bbs.scroll_line) {
                kk_bbs.cursor--;
                kk_bbs.scroll = 0;
            }
        } else if ((kk_bbs.scroll += 2) >= kk_bbs.scroll_line) {
            kk_bbs.cursor++;
            kk_bbs.scroll = 0;
        }
        if (kk_bbs.cursor > 0) {
            kk_bbs.flg |= BBS_MORE_ABOVE;
        }
        if (kk_bbs.cursor < kk_bbs.nums - 1) {
            kk_bbs.flg |= BBS_MORE_BELOW;
        }
        break;

    case BBS_READ:
        kk_bbs.flg &= ~(BBS_MORE_ABOVE | BBS_MORE_BELOW);
        if (kk_bbs.scroll == 0) {
            if (system_data.PadData & SCE_PADLup) {
                if (kk_bbs.cursor > kk_bbs.block_start) {
                    kk_bbs.scroll_line = -(kkGetRows(bbs_db[pGameWork->bbs_array[kk_bbs.cursor - 1] & BBS_NO].text) * 12 + 16 + 12);
                    kk_bbs.scroll = -4;
                    SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
                }
            } else if (system_data.PadData & SCE_PADLdown) {
                if (kk_bbs.cursor < kk_bbs.block_start + kk_bbs.block_nums - 1) {
                    kk_bbs.scroll_line = kkGetRows(bbs_db[pGameWork->bbs_array[kk_bbs.cursor] & BBS_NO].text) * 12 + 16 + 12;
                    kk_bbs.scroll = 4;
                    SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
                }
            } else if (system_data.PadTrig & (SCE_PADRright | SCE_PADRdown)) {
                kk_bbs.scale = 1.0f;
                kk_bbs.cnt = 0;
                kk_bbs.mode = BBS_TEXT_OUT;
                SD_Call(NULL, SD_SE_FIXON, SE_CANCEL);
            }
        } else if (kk_bbs.scroll < 0) {
            if ((kk_bbs.scroll -= 4) <= kk_bbs.scroll_line) {
                kk_bbs.cursor--;
                kk_bbs.scroll = 0;
            }
        } else if ((kk_bbs.scroll += 4) >= kk_bbs.scroll_line) {
            kk_bbs.cursor++;
            kk_bbs.scroll = 0;
        }
        if (kk_bbs.cursor > kk_bbs.block_start) {
            kk_bbs.flg |= BBS_MORE_ABOVE;
        }
        if (kk_bbs.cursor < kk_bbs.block_start + kk_bbs.block_nums - 1) {
            kk_bbs.flg |= BBS_MORE_BELOW;
        }
        break;

    case BBS_OPEN:
        kk_bbs.icon_fade = 0.0f;
        if (++kk_bbs.cnt >= 20) {
            kk_bbs.scale = 0.0f;
            kk_bbs.cnt = 0;
            kk_bbs.mode = BBS_TEXT_IN;
        } else {
            kk_bbs.scale = kkSpline(1.0f, 0.0f, 20.0f, kk_bbs.cnt);
        }
        break;

    case BBS_CLOSE:
        kk_bbs.icon_fade = 0.0f;
        if (++kk_bbs.cnt >= 20) {
            kk_bbs.scale = 1.0f;
            kk_bbs.mode = BBS_LIST;
        } else {
            kk_bbs.scale = kkSpline(0.0f, 1.0f, 20.0f, kk_bbs.cnt);
        }
        break;

    case BBS_TEXT_IN:
        if (++kk_bbs.cnt >= 20) {
            kk_bbs.icon_fade = 128.0f;
            kk_bbs.scale = 1.0f;
            kk_bbs.mode = BBS_READ;
        } else {
            kk_bbs.icon_fade = kk_bbs.cnt / 20.0f * 128.0f;
            kk_bbs.scale = kkSpline(0.0f, 1.0f, 20.0f, kk_bbs.cnt);
        }
        break;

    case BBS_TEXT_OUT:
        if (++kk_bbs.cnt >= 20) {
            kk_bbs.icon_fade = 0.0f;
            kk_bbs.scale = 0.0f;
            kk_bbs.cnt = 0;
            kk_bbs.mode = BBS_CLOSE;
        } else {
            kk_bbs.icon_fade = 128.0f - kk_bbs.cnt / 20.0f * 128.0f;
            kk_bbs.scale = kkSpline(1.0f, 0.0f, 20.0f, kk_bbs.cnt);
        }
        break;

    case BBS_TO_GODS:
        kk_bbs.flg &= ~(BBS_MORE_ABOVE | BBS_MORE_BELOW);
        if (++kk_bbs.cnt >= 20) {
            kk_bbs.icon_fade = 128.0f;
            kk_bbs.mode = BBS_GODS;
        } else {
            kk_bbs.icon_fade = kk_bbs.cnt / 20.0f * 128.0f;
        }
        kk_bbs.lamp->rgba[3] = 128.0f - kk_bbs.icon_fade;
        break;

    case BBS_GODS:
        if (system_data.PadTrig & (SCE_PADRup | SCE_PADRdown)) {
            kk_bbs.mode = BBS_FROM_GODS;
            kk_bbs.cnt = 0;
            SD_Call(NULL, SD_SE_FIXON, SE_OK);
        }
        break;

    case BBS_FROM_GODS:
        if (++kk_bbs.cnt >= 20) {
            kk_bbs.icon_fade = 0.0f;
            kk_bbs.mode = BBS_LIST;
        } else {
            kk_bbs.icon_fade = 128.0f - kk_bbs.cnt / 20.0f * 128.0f;
        }
        kk_bbs.lamp->rgba[3] = 128.0f - kk_bbs.icon_fade;
        break;

    case BBS_NEW_GOD:
        if (++kk_bbs.get_cnt >= NEW_GOD_FRAMES) {
            SD_Call(NULL, SD_SE_FIXON, SE_NEW_GOD);
            kk_bbs.get_cnt = NEW_GOD_FRAMES;
            kk_bbs.mode = BBS_NEW_GOD_FLASH;
        }
        break;

    case BBS_NEW_GOD_FLASH:
        kk_bbs.bri_fade += 32.0f;
        if (kk_bbs.bri_fade >= 128.0f) {
            kk_bbs.bri_fade = 128.0f;
            kk_bbs.mode = BBS_NEW_GOD_SHOW;
        }
        break;

    case BBS_NEW_GOD_SHOW:
        kk_bbs.bri_fade -= 2.0f;
        if (kk_bbs.bri_fade < 0.0f) {
            kk_bbs.bri_fade = 0.0f;
        }
        if (system_data.PadTrig & (SCE_PADRup | SCE_PADRright | SCE_PADRdown | SCE_PADRleft)) {
            SD_Call(NULL, SD_SE_FIXON, SE_NEW_GOD_END);
            view.mode = VIEW_BBS_CLOSE;
        }
        break;

    case BBS_TO_MAP:
        kk_bbs.flg &= ~(BBS_MORE_ABOVE | BBS_MORE_BELOW);
        if (++kk_bbs.cnt >= 20) {
            kk_bbs.icon_fade = 128.0f;
            kk_bbs.mode = BBS_MAP;
        } else {
            kk_bbs.icon_fade = kk_bbs.cnt / 20.0f * 128.0f;
        }
        kk_bbs.lamp->rgba[3] = 128.0f - kk_bbs.icon_fade;
        break;

    case BBS_MAP:
        kk_bbs.map_cnt++;
        if (kk_bbs.map_y_cnt > 0) {
            if (++kk_bbs.map_y_cnt > MAP_STEPS) {
                kk_bbs.map_y_cnt = 0;
                kk_bbs.map_y = kk_bbs.map_y_next;
            }
        } else if (kk_bbs.map_y_cnt < 0) {
            if (--kk_bbs.map_y_cnt < -MAP_STEPS) {
                kk_bbs.map_y_cnt = 0;
                kk_bbs.map_y = kk_bbs.map_y_next;
            }
        } else if (kk_bbs.map_x_cnt > 0) {
            if (++kk_bbs.map_x_cnt > MAP_STEPS) {
                kk_bbs.map_x_cnt = 0;
                kk_bbs.map_x = kk_bbs.map_x_next;
            }
        } else if (kk_bbs.map_x_cnt < 0) {
            if (--kk_bbs.map_x_cnt < -MAP_STEPS) {
                kk_bbs.map_x_cnt = 0;
                kk_bbs.map_x = kk_bbs.map_x_next;
            }
        } else if (kk_bbs.map_zoom_cnt > 0) {
            if (++kk_bbs.map_zoom_cnt > MAP_STEPS) {
                kk_bbs.map_zoom_cnt = 0;
                kk_bbs.map_zoom = kk_bbs.map_zoom_next;
            }
        } else if (kk_bbs.map_zoom_cnt < 0) {
            if (--kk_bbs.map_zoom_cnt < -MAP_STEPS) {
                kk_bbs.map_zoom_cnt = 0;
                kk_bbs.map_zoom = kk_bbs.map_zoom_next;
            }
        } else if (system_data.PadData & SCE_PADLdown) {
            if (kk_bbs.map_y > -128.0f) {
                kk_bbs.map_y_cnt = -1;
                kk_bbs.map_y_next = kk_bbs.map_y - 32.0f;
                SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
            }
        } else if (system_data.PadData & SCE_PADLup) {
            if (kk_bbs.map_y < 128.0f) {
                kk_bbs.map_y_cnt = 1;
                kk_bbs.map_y_next = kk_bbs.map_y + 32.0f;
                SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
            }
        } else if (system_data.PadData & SCE_PADLright) {
            if (kk_bbs.map_x > -128.0f) {
                kk_bbs.map_x_cnt = -1;
                kk_bbs.map_x_next = kk_bbs.map_x - 32.0f;
                SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
            }
        } else if (system_data.PadData & SCE_PADLleft) {
            if (kk_bbs.map_x < 128.0f) {
                kk_bbs.map_x_cnt = 1;
                kk_bbs.map_x_next = kk_bbs.map_x + 32.0f;
                SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
            }
        } else if (system_data.PadData & SCE_PADRup) {
            if (kk_bbs.map_zoom < 4.0f) {
                kk_bbs.map_zoom_cnt = 1;
                kk_bbs.map_zoom_next = kk_bbs.map_zoom + 0.5f;
                SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
            }
        } else if (system_data.PadData & SCE_PADRleft) {
            if (kk_bbs.map_zoom > 1.5f) {
                kk_bbs.map_zoom_cnt = -1;
                kk_bbs.map_zoom_next = kk_bbs.map_zoom - 0.5f;
                SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
            }
        } else if (system_data.PadTrig & SCE_PADRdown) {
            kk_bbs.cnt = 0;
            kk_bbs.mode = BBS_FROM_MAP;
            SD_Call(NULL, SD_SE_FIXON, SE_OK);
        }
        break;

    case BBS_FROM_MAP:
        if (++kk_bbs.cnt >= 20) {
            kk_bbs.icon_fade = 0.0f;
            kk_bbs.mode = BBS_LIST;
        } else {
            kk_bbs.icon_fade = 128.0f - kk_bbs.cnt / 20.0f * 128.0f;
        }
        kk_bbs.lamp->rgba[3] = 128.0f - kk_bbs.icon_fade;
        break;
    }
}

/*
================
kkStartMap

Opens the map to show how the cloud over a place goes away.
================
*/
void kkStartMap(int map_no)
{
    int i;

    if (map_no >= 0 && map_no < CLOUD_MAX) {
        kkLHAPS2Init(map_tex);
        kkLHAPS2Decode(0, map_work);

        kk_bbs.map_no = map_no;
        kk_bbs.icon_fade = 0.0f;
        kk_bbs.cloud_fade = 0.0f;
        kk_bbs.cloud_shift = 0.0f;
        pGameWork->flg |= GAME_SHOW;
        view.mode = VIEW_MAP_START;
        kk_bbs.mode = BBS_TO_MAP;
        kk_bbs.cnt = 0;
        kk_bbs.map_x_next = kk_bbs.map_x = 0.0f;
        kk_bbs.map_y_next = kk_bbs.map_y = 0.0f;
        kk_bbs.map_tx = kk_bbs.map_ty = 0.0f;
        kk_bbs.map_x_cnt = kk_bbs.map_y_cnt = 0;
        kk_bbs.map_zoom_cnt = 0;
        kk_bbs.map_cnt = 0;

        for (i = 0; i < 16; i++) {
            if (cloud[map_no].part[i].x0 == 0 && cloud[map_no].part[i].y0 == 0 && cloud[map_no].part[i].sx == 0
                && cloud[map_no].part[i].sy == 0) {
                break;
            }
            kk_bbs.map_tx = (kk_bbs.map_tx - cloud[map_no].part[i].x0) * 0.5f;
            kk_bbs.map_ty = (kk_bbs.map_ty - cloud[map_no].part[i].y0) * 0.5f;
        }
        kk_bbs.map_zoom = kk_bbs.map_zoom_next = 1.5f;
        kkAllAnimeFreeze(FALSE);
    }
}

/*
================
kkExecMap

The map comes, moves to the place, the cloud goes away, and then the player can look at it larger or
smaller. The cross closes it.
================
*/
void kkExecMap(void)
{
    kk_bbs.map_cnt++;
    switch (kk_bbs.mode) {
    case BBS_TO_MAP:
        if (++kk_bbs.cnt >= 30) {
            kk_bbs.icon_fade = kk_bbs.cloud_fade = 128.0f;
            kk_bbs.mode_next = BBS_MAP_MOVE;
            kk_bbs.mode = BBS_MAP_WAIT;
            kk_bbs.cnt = 30;
        } else {
            kk_bbs.icon_fade = kk_bbs.cloud_fade = kk_bbs.cnt / 30.0f * 128.0f;
        }
        break;

    case BBS_MAP_MOVE:
        if (++kk_bbs.cnt >= 90) {
            kk_bbs.mode_next = BBS_MAP_CLOUD;
            kk_bbs.mode = BBS_MAP_WAIT;
            kk_bbs.cnt = 60;
        } else {
            kk_bbs.map_x_next = kk_bbs.map_x = kkSpline(0.0f, kk_bbs.map_tx, 90.0f, kk_bbs.cnt);
            kk_bbs.map_y_next = kk_bbs.map_y = kkSpline(0.0f, kk_bbs.map_ty, 90.0f, kk_bbs.cnt);
            kk_bbs.map_zoom = kk_bbs.map_zoom_next = kkSpline(1.5f, 4.0f, 90.0f, kk_bbs.cnt);
        }
        break;

    case BBS_MAP_CLOUD:
        if (++kk_bbs.cnt >= 240) {
            kk_bbs.mode = BBS_MAP;
        } else {
            kk_bbs.cloud_fade = 128.0f - kk_bbs.cnt / 240.0f * 128.0f;
            kk_bbs.cloud_shift = kkSpline(0.0f, 64.0f, 240.0f, kk_bbs.cnt);
        }
        break;

    case BBS_MAP:
        if (kk_bbs.map_zoom_cnt > 0) {
            if (++kk_bbs.map_zoom_cnt > MAP_STEPS) {
                kk_bbs.map_zoom_cnt = 0;
                kk_bbs.map_zoom = kk_bbs.map_zoom_next;
            }
        } else if (kk_bbs.map_zoom_cnt < 0) {
            if (--kk_bbs.map_zoom_cnt < -MAP_STEPS) {
                kk_bbs.map_zoom_cnt = 0;
                kk_bbs.map_zoom = kk_bbs.map_zoom_next;
            }
        } else if (system_data.PadData & SCE_PADRup) {
            if (kk_bbs.map_zoom < 4.0f) {
                kk_bbs.map_zoom_cnt = 1;
                kk_bbs.map_zoom_next = kk_bbs.map_zoom + 0.5f;
                SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
            }
        } else if (system_data.PadData & SCE_PADRleft) {
            if (kk_bbs.map_zoom > 1.5f) {
                kk_bbs.map_zoom_cnt = -1;
                kk_bbs.map_zoom_next = kk_bbs.map_zoom - 0.5f;
                SD_Call(NULL, SD_SE_FIXON, SE_CURSOR);
            }
        } else if (system_data.PadTrig & SCE_PADRdown) {
            kk_bbs.cnt = 0;
            kk_bbs.mode = BBS_FROM_MAP;
            SD_Call(NULL, SD_SE_FIXON, SE_OK);
        }
        break;

    case BBS_FROM_MAP:
        if (++kk_bbs.cnt >= 30) {
            kk_bbs.icon_fade = 0.0f;
            view.mode = VIEW_MAP_CLOSE;
        } else {
            kk_bbs.icon_fade = 128.0f - kk_bbs.cnt / 30.0f * 128.0f;
        }
        break;

    case BBS_MAP_WAIT:
        if (--kk_bbs.cnt <= 0) {
            kk_bbs.cnt = 0;
            kk_bbs.mode = kk_bbs.mode_next;
        }
        break;
    }
}

/*
================
kkEndMap
================
*/
void kkEndMap(void)
{
    kkAllAnimeDefrost();
    pGameWork->flg &= ~GAME_SHOW;
}
