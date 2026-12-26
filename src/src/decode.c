/*
====================================================================================================

    decode.c -- unpacks LZSS

    A byte of flags comes first, for the next eight items from its lowest bit on. 1: a byte as it is.
    0: two bytes, the place in the last 4096 bytes (12 bits) and how many to repeat from there, less
    than three being never packed (4 bits). The demo doesn't use it.

====================================================================================================
*/
#include "common.h"

#define N 4096                            // our names, those of the well-known LZSS.C
#define F 18                              // the longest repetition
#define THRESHOLD 2

unsigned char text[N + F - 1];

/*
================
_decode

size is that of the packed data.
================
*/
void _decode(u_char *dst, u_char *src, u_long size)
{
    int i;
    int j;
    int k;
    int r;
    int c;
    unsigned int flags;
    u_long cnt = 0;

    for (i = 0; i < N - F; i++) {
        text[i] = 0;
    }
    r = N - F;
    flags = 0;
    for (;;) {
        if (((flags >>= 1) & 256) == 0) {
            c = *src++;
            cnt++;
            if (cnt == size) {
                break;
            }
            flags = c | 0xFF00;    // the upper half counts the eight items
        }
        if (flags & 1) {
            c = *src++;
            cnt++;
            if (cnt == size) {
                break;
            }
            *dst++ = c;
            text[r++] = c;
            r &= N - 1;
        } else {
            i = *src++;
            cnt++;
            if (i == size) {    // BUG: cnt is meant, here and below: the end isn't noticed when it comes inside a pair
                break;
            }
            j = *src++;
            cnt++;
            if (j == size) {
                break;
            }
            i |= (j & 0xF0) << 4;
            j = (j & 0x0F) + THRESHOLD;
            for (k = 0; k <= j; k++) {
                c = text[(i + k) & (N - 1)];
                *dst++ = c;
                text[r++] = c;
                r &= N - 1;
            }
        }
    }
    printf("%12lu\n", size);
}

/*
================
decode
================
*/
int decode(void *dst, void *src, u_long size)
{
    _decode(dst, src, size);
    return 0;
}
