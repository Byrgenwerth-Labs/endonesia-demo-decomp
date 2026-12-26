// anime.c -- animated pictures (APD_WORK), for src/: a thin layer over the functions of disp/

#include "common.h"

/*
================
disp_anime

Puts a picture into its place among those to draw, which are sorted by depth. Returns their number, which apdw_max was before.
================
*/
int disp_anime(APD_WORK *pAnime, int apdw_max)
{
    return kkApdSortPacket(pAnime, apdw_buff, 2048, apdw_max);
}

/*
================
set_anime
================
*/
void set_anime(APD_WORK *pAnime, int nAnimeNo)
{
    kkChangeApdAnim(pAnime, nAnimeNo);
    kkChangeApdPattern(pAnime, pAnime->timer_table->pattern_no);
    pAnime->timer = 0.0f;
    pAnime->timer_add = 1.0f;
}

/*
================
set_anime_timer

Turns the picture's animation to a timer's pattern: guess
================
*/
void set_anime_timer(APD_WORK *p_anime, int n_timer_no)
{
    if (p_anime->flg & APD_MIRROR) {
        kkApdAnimPattern(p_anime, -p_anime->anim, n_timer_no);
    } else {
        kkApdAnimPattern(p_anime, p_anime->anim, n_timer_no);
    }
    p_anime->timer = 0.0f;
}

/*
================
create_anime

The animation is always number 0: n_anime_no isn't used.
================
*/
APD_WORK *create_anime(APD_DATA *pApdData, int n_anime_no)
{
    APD_WORK *pAnime;

    pAnime = debug_malloc(sizeof(APD_WORK));
    kkInitApd(pAnime, pApdData, (KKBMP_INFO *) &pApdData->texture_info, 1.0f);
    return pAnime;
}

/*
================
delete_anime
================
*/
void delete_anime(APD_WORK *anime)
{
    if (anime) {
        if (anime->part) {
            debug_free(anime->part);
        }
        debug_free(anime);
    }
}

/*
================
SetAnmAlpha

How the picture is mixed with what is behind it: (a - b) * c + d, in the numbers of the graphics chip's register ALPHA.
================
*/
void SetAnmAlpha(APD_WORK *anm, int a, int b, int c, int d, int alpha)
{
    ((KKTEXENV *) anm->bmp->packet)->gs_alpha.alpha1.A = a;
    ((KKTEXENV *) anm->bmp->packet)->gs_alpha.alpha1.B = b;
    ((KKTEXENV *) anm->bmp->packet)->gs_alpha.alpha1.C = c;
    ((KKTEXENV *) anm->bmp->packet)->gs_alpha.alpha1.D = d;
    anm->rgba[3] = alpha;
}
