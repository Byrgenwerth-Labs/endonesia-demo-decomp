/*
====================================================================================================

    text.c -- lines of text as animated pictures

    A line is a picture of its own (TEXT2), 512 x 24 pixels of 4 bits. The letters are two bytes in
    EUC-JP, or a space.

====================================================================================================
*/
#include "common.h"

#define FONT_ROW_BYTES 16                 // GetFont makes 32 pixels of a letter's 24
#define TEXT_TEX_SIZE 8192
#define TEXT_TEX_ROW_BYTES 256
#define LETTER_BUFFER 0x70000000          // the scratchpad

static GSTEXINFO gsFontTex;

/*
================
GetFont

Copies a letter out of the font. The two pixels in each byte change places.
================
*/
void GetFont(char *buf, u_short euc)
{
    int x;
    int y;
    int i;
    int j;
    char *top;
    u_char pixels;     // our name
    u_char swapped;    // our name

    memset(buf, 0, 512);

    x = (euc & 0xFF) - 0xA1;
    y = (euc >> 8) - 0xA1;
    top = (char *) &font2424_tex[16];
    top += (y * (FONT_COLUMNS * FONT_SIZE * FONT_SIZE) + x * FONT_SIZE) / 2;
    for (i = 0; i < FONT_SIZE; i++) {
        for (j = 0; j < FONT_SIZE / 2; j++) {
            pixels = top[j];
            swapped = pixels >> 4;
            swapped |= (pixels << 4) & 0xF0;
            buf[j] = swapped;
        }
        top += FONT_COLUMNS * FONT_SIZE / 2;
        buf += FONT_ROW_BYTES;
    }
}

/*
================
PutFont

Adds a letter to the picture of a line.
================
*/
void PutFont(u_char *pDst, u_char *pSrc)
{
    int i;
    int j;

    for (i = 0; i < FONT_SIZE; i++) {
        for (j = 0; j < FONT_SIZE / 2; j++) {
            pDst[j] |= pSrc[j];
        }
        pDst += TEXT_TEX_ROW_BYTES;
        pSrc += FONT_ROW_BYTES;
    }
}

/*
================
SetFontTexture2

Draws a text into its picture. Returns its width in pixels.
================
*/
int SetFontTexture2(TEXT2 *pText)
{
    u_char *buf;
    u_char *str;
    u_short sjis;
    int len = 0;

    str = pText->str;
    buf = pText->pTex;
    while (*str) {
        sjis = *str++;
        if (sjis == ' ') {
            buf += 5;
            len += 10;
        } else {
            sjis = (sjis << 8) & 0xFF00;
            sjis |= *str++;
            if (sjis == 0xA1A1) {    // a space, too: it takes 30 pixels, and a letter 20
                buf += 5;
                len += 10;
            } else {
                GetFont((char *) LETTER_BUFFER, sjis);
                PutFont(buf, (u_char *) LETTER_BUFFER);
            }
            buf += 10;
            len += 20;
        }
    }
    return len;
}

/*
================
SetTextPos

A picture's place is its middle.
================
*/
void SetTextPos(TEXT2 *text, int x, int y)
{
    text->anm->pos[0] = x + 256.0f;
    text->anm->pos[1] = y + 16.0f;
}

/*
================
InitText2

Makes the picture for a line, still without the letters.
================
*/
void InitText2(TEXT2 *pText, u_char *str)
{
    pText->str = str;
    pText->apd = apd_kanji;

    SendImage(&gsFontTex, &pText->apd.texture_info, 0);
    pText->apd.texture_info.packet = make_apd_packet(&pText->apd.texture_info, &gsFontTex);

    pText->pTex = debug_malloc(TEXT_TEX_SIZE);
    ASSERT(pText->pTex != NULL, 103);
    memset(pText->pTex, 0, TEXT_TEX_SIZE);

    pText->anm = create_anime(&pText->apd, 0);
    pText->anm->bmp->addr = (u_int *) pText->pTex;
    set_anime(pText->anm, 0);
    pText->anm->flg |= APD_NO_FOG | APD_NO_SHADOW | APD_LOOP;
}

/*
================
DeleteText2
================
*/
void DeleteText2(TEXT2 *pText)
{
    debug_free(pText->pTex);
    delete_anime(pText->anm);
    debug_free(pText->apd.texture_info.packet);
}

/*
================
GetRows

The number of texts in a table that ends with NULL.
================
*/
static int GetRows(char **str)
{
    int i;

    i = 0;
    while (*str) {
        i++;
        str++;
    }
    return i;
}

/*
================
CreateTextMessage

A text of several lines, one below the other, each in the middle of the screen. The numbers for that are fixed: x and scale aren't used.
================
*/
TEXT_MESSAGE *CreateTextMessage(char **str, int x, int y, float scale)
{
    TEXT_MESSAGE *msg;
    int i;
    int rows;
    int len;

    msg = debug_malloc(sizeof(TEXT_MESSAGE));
    ASSERT(msg!=NULL, 138);
    rows = GetRows(str);
    msg->rows = debug_malloc(sizeof(TEXT2) * rows);
    ASSERT(msg->rows!=NULL, 141);

    for (i = 0; i < rows; i++) {
        InitText2(&msg->rows[i], (u_char *) str[i]);
        len = SetFontTexture2(&msg->rows[i]);
        len = len * 0.75f;
        SetTextPos(&msg->rows[i], 192 - len / 2, y + i * 10);
        msg->rows[i].anm->scale[0] = 0.75f;
        msg->rows[i].anm->scale[1] = 0.75f;
    }
    msg->num_rows = rows;
    return msg;
}

/*
================
DeleteTextMessage
================
*/
void DeleteTextMessage(TEXT_MESSAGE *msg)
{
    int i;

    for (i = 0; i < msg->num_rows; i++) {
        DeleteText2(&msg->rows[i]);
    }
    debug_free(msg->rows);
    debug_free(msg);
}

/*
================
DispTextMessage

Draws it at once.
================
*/
void DispTextMessage(TEXT_MESSAGE *msg)
{
    int i;

    for (i = 0; i < msg->num_rows; i++) {
        disp_2d_anime(msg->rows[i].anm);
    }
}

/*
================
DispTextMessage2

Puts it among the pictures that kkMain draws.
================
*/
void DispTextMessage2(TEXT_MESSAGE *msg)
{
    int i;

    for (i = 0; i < msg->num_rows; i++) {
        otkSetScreenAnm(msg->rows[i].anm);
    }
}
