/*
====================================================================================================

    gauge.c -- the display at the top of the screen, the signs of what the player can do to an actor,
    the notice of an item that was found, and the board on which a name is written

    The display has a clock with the date, a bar for the life and one for hunger. It is above the
    screen for most of the time and comes down when it is called.

====================================================================================================
*/
#include "common.h"
#include "../disp/inline.h"

#define GAUGE_HIDDEN -48.0f               // KK_GAUGE.base_y: the display is above the screen
#define RANGE_SIGN 0x10000                // KK_GAUGE.flg: the first of three signs is on. See ACTOR_ICONS

#define LM_COLUMNS 13                     // letters in a row of the board, and rows
#define LM_ROWS 5
#define LM_BUTTONS 6                      // the buttons below them
#define LM_NAME_LETTERS 6                 // a name has at most so many letters, of two bytes each

#define SE_GET_ITEM 0x101C001C            // a sound for SD_SE_FIXON, and two for SD_SE_FIXON_EX
#define SE_LM_BUTTON 0x1800
#define SE_LM_BEETLE 0x41804

static u_int r_next = 1;
KK_GAUGE kkg;
KK_LETTER_MENU kk_lm;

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
kkInitGauge
================
*/
void kkInitGauge(void)
{
    ACTOR *pActor;
    int i;
    int j;

    pActor = search_actor(23);

    kkg.base_y = GAUGE_HIDDEN;
    kkg.base_cnt = 0;

    kkg.old_hour = -1;
    kkg.old_day = -1;
    kkg.awBase = kkCreateAnime2D(pActor->apd, 66, 0.0f, kkg.base_y, 1.0f, 1.0f);
    kkg.awHeart = kkCreateAnime2D(pActor->apd, 73, 95.0f, kkg.base_y + 19.5f, 1.0f, 1.0f);
    kkg.awRice = kkCreateAnime2D(pActor->apd, 75, 113.0f, kkg.base_y + 30.5f, 1.0f, 1.0f);
    kkg.awHeart_p = kkCreateAnime2D(pActor->apd, 76, 0.0f, kkg.base_y + 15.5f, 1.0f, 1.0f);
    kkg.awRice_p = kkCreateAnime2D(pActor->apd, 80, 0.0f, kkg.base_y + 28.5f, 1.0f, 1.0f);
    kkg.awHeart_e = kkCreateAnime2D(pActor->apd, 84, 0.0f, kkg.base_y, 1.0f, 1.0f);
    kkg.awRice_e = kkCreateAnime2D(pActor->apd, 85, 0.0f, kkg.base_y, 1.0f, 1.0f);
    kkg.awMark = kkCreateAnime2D(pActor->apd, 69, -1.0f, kkg.base_y + 0.25f, 1.0f, 1.0f);
    kkg.awHour = kkCreateAnime2D(pActor->apd, 68, 53.0f, kkg.base_y + 27.25f, 1.0f, 1.0f);
    kkg.awMinute = kkCreateAnime2D(pActor->apd, 67, 53.0f, kkg.base_y + 27.25f, 1.0f, 1.0f);
    kkg.awTimer[0] = kkCreateAnime2D(pActor->apd, 70, 53.0f, kkg.base_y + 27.25f, 1.0f, 1.0f);
    kkg.awTimer[1] = kkCreateAnime2D(pActor->apd, 71, 53.0f, kkg.base_y + 27.25f, 1.0f, 1.0f);
    kkg.awLight = kkCreateAnime2D(pActor->apd, 70, 53.0f, kkg.base_y + 27.25f, 1.2f, 1.2f);
    kkg.awLight->flg |= APD_LIGHT;
    kkg.awLine = kkCreateAnime2D(pActor->apd, 14, 0.0f, kkg.base_y, 1.0f, 1.0f);

    kkg.awDate = kkCreateAnime2D(pActor->apd, 97, 0.0f, kkg.base_y, 1.0f, 1.0f);
    kkg.awLock = kkCreateAnime2D(pActor->apd, 108, 320.0f, kkg.base_y + 21.0f, 1.0f, 1.0f);

    for (i = 0; i < 3; i++) {
        for (j = 0; j < 4; j++) {
            kkg.awThink[i][j] = create_anime(pActor->apd, 0);
        }
        kkSetAnime(kkg.awThink[i][0], 64);
        kkSetAnime(kkg.awThink[i][1], 64);
        kkSetAnime(kkg.awThink[i][2], 63);
        kkSetAnime(kkg.awThink[i][3], i + 60);
        kkg.awThink[i][1]->scale[0] = kkg.awThink[i][1]->scale[1] = 1.6f;
        for (j = 0; j < 4; j++) {
            kkg.awThink[i][j]->flg |= APD_NO_DEPTH | APD_NO_FOG | APD_IN_FRONT | APD_NO_SHADOW | APD_LOOP;
            kkg.awThink[i][j]->light_per = 1.0f;
        }
    }

    pActor = search_actor(33);

    for (i = 0; i < 2; i++) {
        kkg.awItemBase[i] = kkCreateAnime2D(pActor->apd, i + 5, 464.0f, i * 8 + 200.0f, 1.0f, 1.0f);
    }
    kkg.item_cnt = 0;
    kkg.item_no = ITEM_NONE;

    kkg.alpha = 128.0f;
}

/*
================
kkRemoveGauge
================
*/
void kkRemoveGauge(void)
{
    int i;
    int j;

    kkDeleteAnime(&kkg.awBase);
    kkDeleteAnime(&kkg.awHeart);
    kkDeleteAnime(&kkg.awRice);
    kkDeleteAnime(&kkg.awHeart_p);
    kkDeleteAnime(&kkg.awRice_p);
    kkDeleteAnime(&kkg.awHeart_e);
    kkDeleteAnime(&kkg.awRice_e);
    kkDeleteAnime(&kkg.awMark);
    kkDeleteAnime(&kkg.awHour);
    kkDeleteAnime(&kkg.awMinute);
    for (i = 0; i < 2; i++) {
        kkDeleteAnime(&kkg.awTimer[i]);
    }
    kkDeleteAnime(&kkg.awLine);
    kkDeleteAnime(&kkg.awLight);
    kkDeleteAnime(&kkg.awDate);
    kkDeleteAnime(&kkg.awLock);

    for (i = 0; i < 3; i++) {
        for (j = 0; j < 4; j++) {
            kkDeleteAnime(&kkg.awThink[i][j]);
        }
    }
    for (i = 0; i < 2; i++) {
        kkDeleteAnime(&kkg.awItemBase[i]);
    }
    if (kkg.item_cnt > 0) {
        kkDeleteAnime(&kkg.awItem);
        DeleteText(&kkg.txItem);
    }
    kkg.ar_cnt[0] = kkg.ar_cnt[1] = kkg.ar_cnt[2] = 0;
}

/*
================
kkExecGauge

Sets the hands of the clock, lets the two bars follow the player's feelings, and moves the display.
================
*/
void kkExecGauge(void)
{
    int hour;
    float add;
    int clock;                            // our name: the time of the day
    int minute;                           // our name: what is left of the hour
    int day;                              // our name

    clock = pGameWork->clock % CLOCK_DAY;
    hour = clock / CLOCK_HOUR;
    minute = clock % CLOCK_HOUR;

    day = pGameWork->clock / CLOCK_DAY;

    if (day >= 0 && day < 10) {
        if (kkg.old_day != day) {
            kkg.old_day = day;
            kkSetAnime(kkg.awDate, day + 97);
        }
    }

    kkg.awHour->rot[2] = hour % 12 * (30.0f * DEGREE);
    if (kkg.awHour->rot[2] > 180.0f * DEGREE) {
        kkg.awHour->rot[2] -= 360.0f * DEGREE;
    }
    kkg.awMinute->rot[2] = minute * (0.2f * DEGREE);
    if (kkg.awMinute->rot[2] > 180.0f * DEGREE) {
        kkg.awMinute->rot[2] -= 360.0f * DEGREE;
    }

    // a picture runs faster, or backwards, while its bar follows
    if (view.mode == VIEW_PLAYER) {
        add = (pGameWork->emotion[EMO_DYING] - kkemo.disp_life) * 2.0f;
        add = add < -2.0f ? -2.0f : add > 2.0f ? 2.0f : add;
        kkg.awHeart->timer_add = add;
        kkApdTimer(kkg.awHeart);
        kkemo.disp_life += (pGameWork->emotion[EMO_DYING] - kkemo.disp_life) * 0.2f;
    }
    add = (pGameWork->emotion[EMO_HUNGRY] - kkemo.disp_hungry) * 2.0f;
    add = add < -2.0f ? -2.0f : add > 2.0f ? 2.0f : add;
    kkg.awRice->timer_add = add;
    kkApdTimer(kkg.awRice);
    kkemo.disp_hungry += (pGameWork->emotion[EMO_HUNGRY] - kkemo.disp_hungry) * 0.2f;

    if (kkg.item_cnt > 0) {
        if (--kkg.item_cnt <= 0) {
            kkDeleteAnime(&kkg.awItem);
            DeleteText(&kkg.txItem);
        }
    }

    if (pGameWork->effect_flg & EFFECT_NO_GAUGE) {
        kkg.base_cnt = 0;
        kkg.base_y -= 8.0f;
        if (kkg.base_y < GAUGE_HIDDEN) {
            kkg.base_y = GAUGE_HIDDEN;
        }
    } else if (kkg.base_cnt < 100) {      // it comes down and jumps up twice more, by 12 points and by 3
        if (++kkg.base_cnt < 20) {
            kkg.base_y = -cosf(kkg.base_cnt * (4.5f * DEGREE)) * 48.0f;
        } else if (kkg.base_cnt < 60) {
            kkg.base_y = -cosf((kkg.base_cnt - 40) * (4.5f * DEGREE)) * 12.0f;
        } else {
            kkg.base_y = -cosf((kkg.base_cnt - 80) * (4.5f * DEGREE)) * 3.0f;
        }
    }
    kkApdTimer(kkg.awLock);
}

/*
================
kkDispGauge
================
*/
void kkDispGauge(void)
{
    int i;
    int count;
    float u;
    float rot;

    kkg.alpha = 128.0f - view.fade;

    kkg.awBase->pos[1] = kkg.base_y;
    kkg.awHeart->pos[1] = kkg.base_y + 19.5f;
    kkg.awRice->pos[1] = kkg.base_y + 30.5f;
    kkg.awHeart_p->pos[1] = kkg.base_y + 15.5f;
    kkg.awRice_p->pos[1] = kkg.base_y + 28.5f;
    kkg.awHeart_e->pos[1] = kkg.base_y;
    kkg.awRice_e->pos[1] = kkg.base_y;
    kkg.awMark->pos[1] = kkg.base_y + 0.25f;
    kkg.awHour->pos[1] = kkg.base_y + 27.25f;
    kkg.awMinute->pos[1] = kkg.base_y + 27.25f;
    kkg.awLine->pos[1] = kkg.base_y + 27.25f;
    kkg.awTimer[0]->pos[1] = kkg.base_y + 27.25f;
    kkg.awTimer[1]->pos[1] = kkg.base_y + 27.25f;
    kkg.awLight->pos[1] = kkg.base_y + 27.25f;
    kkg.awDate->pos[1] = kkg.base_y;
    kkg.awLock->pos[1] = kkg.base_y + 21.0f;

    kkg.awBase->rgba[3] = kkg.awHeart->rgba[3] = kkg.awRice->rgba[3] = kkg.awHeart_p->rgba[3] = kkg.awRice_p->rgba[3]
            = kkg.awHeart_e->rgba[3] = kkg.awRice_e->rgba[3] = kkg.awMark->rgba[3] = kkg.awHour->rgba[3]
            = kkg.awMinute->rgba[3] = kkg.awLine->rgba[3] = kkg.awDate->rgba[3] = kkg.awTimer[0]->rgba[3]
            = kkg.awTimer[1]->rgba[3] = kkg.awLock->rgba[3] = kkg.alpha;
    kkg.awLight->rgba[3] = kkg.alpha * 0.7f;

    disp_2d_anime(kkg.awBase);

    if (!(pGameWork->effect_flg & EFFECT_NO_CLOCK)) {
        disp_2d_anime(kkg.awDate);
        disp_2d_anime(kkg.awHour);
        disp_2d_anime(kkg.awMinute);
        disp_2d_anime(kkg.awMark);
        if (pGameWork->p_condition.lock == TRUE) {
            disp_2d_anime(kkg.awLock);
        }

        // twelve lamps around the clock show how sleepy the player is
        count = pGameWork->emotion[EMO_SLEEPY] / 0.4703f / 30.0f;
        for (i = 0; i < 12; i++) {
            rot = i * (30.0f * DEGREE);
            if (rot > 180.0f * DEGREE) {
                rot -= 360.0f * DEGREE;
            }
            rot += 30.0f * DEGREE;
            if (rot > 180.0f * DEGREE) {
                rot -= 360.0f * DEGREE;
            }
            if (i > count - 7) {
                kkg.awTimer[0]->rot[2] = rot;
                disp_2d_anime(kkg.awTimer[0]);

                kkg.awLight->rot[2] = rot;
                kkg.awLight->rgba[0] = kk_rand() % 33 + 96;
                kkg.awLight->rgba[1] = kk_rand() % 33 + 64;
                kkg.awLight->rgba[2] = kk_rand() % 33;
                kkg.awLight->scale[0] = kkg.awLight->scale[1] = kk_rand() % 6 * 0.01f + 1.0f;
                disp_2d_anime(kkg.awLight);
            } else {
                kkg.awTimer[1]->rot[2] = rot;
                disp_2d_anime(kkg.awTimer[1]);
            }
        }
    }
    if (!(pGameWork->effect_flg & EFFECT_NO_LIFE)) {
        disp_2d_anime(kkg.awHeart);
        u = -kkemo.disp_life * 8.0f;
        while (u < 0.0f) {
            u += 128.0f;
        }
        kkRepLine(kkg.awLine, 118.0f, kkg.base_y + 12.5f, kkemo.disp_life * 142.0f / 256.0f, 12.0f, u, 0.0f, 7, 15);
        kkg.awHeart_p->pos[0] = kkemo.disp_life * 142.0f / 256.0f + 124.0f;
        if (pGameWork->p_condition.health == HEALTH_SWIMS) {
            kkSetAnime(kkg.awHeart_p, 79);
        } else if (pGameWork->emo_flg[EMO_HUNGRY] == 1 || pGameWork->emo_flg[EMO_SLEEPY] == 1) {
            if (pGameWork->emo_flg[EMO_HUNGRY] == 1 && pGameWork->emo_flg[EMO_SLEEPY] == 1) {
                kkSetAnime(kkg.awHeart_p, 78);
            } else {
                kkSetAnime(kkg.awHeart_p, 77);
            }
        } else {
            kkSetAnime(kkg.awHeart_p, 76);
        }
        disp_2d_anime(kkg.awHeart_e);
        disp_2d_anime(kkg.awHeart_p);
    }
    if (!(pGameWork->effect_flg & EFFECT_NO_HUNGER)) {
        disp_2d_anime(kkg.awRice);
        u = -kkemo.disp_hungry * 8.0f;
        while (u < 0.0f) {
            u += 128.0f;
        }
        kkRepLine(kkg.awLine, 137.0f, kkg.base_y + 25.5f, kkemo.disp_hungry * 123.0f / 256.0f, 12.0f, u, 0.0f, 7, 15);
        kkg.awRice_p->pos[0] = kkemo.disp_hungry * 123.0f / 256.0f + 143.0f;
        if (pGameWork->p_condition.pad) {
            if (pGameWork->p_condition.move) {
                kkSetAnime(kkg.awRice_p, 82);
            } else {
                kkSetAnime(kkg.awRice_p, 81);
            }
        } else {
            kkSetAnime(kkg.awRice_p, 80);
        }
        disp_2d_anime(kkg.awRice_e);
        disp_2d_anime(kkg.awRice_p);
    }
    if (kkg.item_cnt > 0) {
        float alpha;                      // our name

        alpha = kkSpline(0.0f, 128.0f, 120.0f, kkg.item_cnt);
        kkg.awItemBase[0]->rgba[3] = kkg.awItemBase[1]->rgba[3] = kkg.awItem->rgba[3] = kkg.txItem.anm[0]->rgba[3]
                = alpha * (128.0f - view.fade) / 128.0f;

        disp_2d_anime(kkg.awItemBase[0]);
        kkRClampBar(kkg.awItemBase[1], kkg.awItemBase[1]->pos[0], kkg.awItemBase[1]->pos[1],
                kkg.awItemBase[0]->pos[0] - 39.0f - kkg.awItemBase[1]->pos[0], 20.0f, 0.0f, 0.0f, 20, 20);
        disp_2d_anime(kkg.awItem);
        disp_2d_anime(kkg.txItem.anm[0]);
    }
}

/*
================
kkGetScreenPosX

Returns the place of the end of a bar: 0 is the one for the life, 1 that for hunger.
================
*/
int kkGetScreenPosX(int n)
{
    switch (n) {
    case 0:
        return kkg.awHeart_p->pos[0];
    case 1:
        return kkg.awRice_p->pos[0];
    }
    return 0;
}

/*
================
kkGetScreenPosY
================
*/
int kkGetScreenPosY(int n)
{
    switch (n) {
    case 0:
        return kkg.awHeart_p->pos[1];
    case 1:
        return kkg.awRice_p->pos[1];
    }
    return 0;
}

/*
================
kkExecActRange

Moves the signs above the player's head for what can be done to an actor nearby. There are three
kinds (ACTOR_ICONS), each in a balloon of its own, with three bubbles that lead to it.
================
*/
void kkExecActRange(void)
{
    sceVu0FVECTOR v0;
    sceVu0FVECTOR pos;
    ACTOR *pActor;
    ACTOR *pa[3];
    float dist;
    float r;
    int i;
    int j;
    int n;
    int k;

    pa[0] = pa[1] = pa[2] = NULL;
    for (pActor = pGameWork->actor_list; pActor; pActor = pActor->next) {
        if (pGameWork->pactPlayer != pActor && pActor->range) {
            pos[0] = pActor->pos[0] + pActor->rx;
            pos[2] = pActor->pos[2] + pActor->rz;
            sceVu0SubVector(v0, pGameWork->pactPlayer->pos, pos);
            dist = v0[0] * v0[0] + v0[2] * v0[2];
            if (dist < (float) pActor->range * pActor->range) {
                if (pActor->flg & 0x10000) {
                    pa[0] = pActor;
                }
                if (pActor->flg & 0x20000) {
                    pa[1] = pActor;
                }
                if (pActor->flg & 0x40000) {
                    pa[2] = pActor;
                }
            }
        }
    }
    for (i = 0, n = 0; i < 3; i++) {
        if (pa[i]) {
            kkg.flg |= RANGE_SIGN << i;
            if ((kkg.ar_cnt[i] += 2) >= 30) {
                kkg.ar_cnt[i] = 30;
            }
            n++;
        } else if (--kkg.ar_cnt[i] <= 0) {
            kkg.ar_cnt[i] = 0;
            kkg.flg &= ~(RANGE_SIGN << i);
        } else {
            n++;
        }
    }
    for (i = 0, k = 0; i < 3; i++) {
        if (kkg.flg & (RANGE_SIGN << i)) {
            for (j = 0; j < 3; j++) {
                kkInitVector(kkg.awThink[i][j]->pos);
            }
            kkg.awThink[i][0]->pos[1] -= 60.0f;
            kkg.awThink[i][1]->pos[1] -= 70.0f;
            kkg.awThink[i][2]->pos[1] -= 92.0f;
            for (j = 0; j < 3; j++) {
                r = kkRotation(256, pGameWork->clock + j * 32 + i * 16);
                kkg.awThink[i][j]->pos[0] += sinf(r * 2.0f) * (j + 1) * 1.5f;
                kkg.awThink[i][j]->pos[1] += cosf(r) * (j + 1) * 1.5f;
                kkApdTimer(kkg.awThink[i][j]);

                r = ((float) (k * 60) / n + 30.0f / n - 30.0f) * DEGREE;
                kkg.awThink[i][j]->pos[0] = kkg.awThink[i][j]->pos[0] * cosf(r) - kkg.awThink[i][j]->pos[1] * sinf(r);
                // BUG: this is the new pos[0] already
                kkg.awThink[i][j]->pos[1] = kkg.awThink[i][j]->pos[0] * sinf(r) + kkg.awThink[i][j]->pos[1] * cosf(r);

                kkg.awThink[i][j]->pos[1] -= 20.0f;
                kkAddVector(kkg.awThink[i][j]->pos, pGameWork->pactPlayer->pos);
            }
            kkCopyVector(kkg.awThink[i][3]->pos, kkg.awThink[i][2]->pos);
            kkApdTimer(kkg.awThink[i][3]);

            // one after the other, from below
            kkg.awThink[i][0]->rgba[3] = kkg.ar_cnt[i] < 0 ? 0.0f : (kkg.ar_cnt[i] > 10 ? 10 : kkg.ar_cnt[i]) * 64.0f * 0.1f;
            kkg.awThink[i][1]->rgba[3] = kkg.ar_cnt[i] - 10 < 0 ? 0.0f : (kkg.ar_cnt[i] - 10 > 10 ? 10 : kkg.ar_cnt[i] - 10) * 64.0f * 0.1f;
            kkg.awThink[i][2]->rgba[3] = kkg.ar_cnt[i] - 20 < 0 ? 0.0f : (kkg.ar_cnt[i] - 20 > 10 ? 10 : kkg.ar_cnt[i] - 20) * 64.0f * 0.1f;
            kkg.awThink[i][3]->rgba[3] = kkg.ar_cnt[i] - 20 < 0 ? 0.0f : (kkg.ar_cnt[i] - 20 > 10 ? 10 : kkg.ar_cnt[i] - 20) * 128.0f * 0.1f;
            k++;
        }
    }
}

/*
================
kkDispActRange
================
*/
void kkDispActRange(void)
{
    APD_WORK *apd_buff[8];
    int i;
    int j;
    int max;

    for (i = 0; i < 3; i++) {
        if (kkg.flg & (RANGE_SIGN << i)) {
            for (j = 0, max = 0; j < 4; j++) {
                max = kkApdSortPacket(kkg.awThink[i][j], apd_buff, 8, max);
                otkApdMakePacket(apd_buff, max);
            }
        }
    }
}

/*
================
kkDispGetItem2

Shows the notice for an item without an actor.
================
*/
void kkDispGetItem2(int item)
{
    ACTOR actor;

    actor.item_no = item;
    kkDispGetItem(&actor);
}

/*
================
kkDispGetItem

Shows for two seconds what the player has picked up. pActor is the ACTOR of the item.
================
*/
void kkDispGetItem(void *pActor)
{
    ITEM *item_info;
    float len;
    ACTOR *owner;                         // our name: the actor whose pictures have the item's

    if (kkg.item_cnt) {
        DeleteText(&kkg.txItem);
        kkDeleteAnime(&kkg.awItem);
    }

    kkg.item_cnt = 120;
    kkg.item_no = ((ACTOR *) pActor)->item_no;
    item_info = &item_table[kkg.item_no];
    owner = search_actor(item_info->id);
    kkg.awItem = kkCreateAnime2D(owner->apd, 0, 464.0f, 199.0f, 1.5f, 1.5f);
    kkSetAnime(kkg.awItem, item_info->anim);

    InitText(&kkg.txItem, item_info->name);
    while (SetFontTexture(&kkg.txItem, 1, 0)) {
    }
    len = GetStrLen(item_info->name) * 20.0f * 0.8f;
    kkg.txItem.anm[0]->flg = APD_SCREEN;
    kkg.txItem.anm[0]->scale[0] = kkg.txItem.anm[0]->scale[1] = 0.8f;
    kkg.txItem.anm[0]->pos[0] = 420.0f - len * 0.5f;
    kkg.txItem.anm[0]->pos[1] = 215.0f;
    kkg.awItemBase[1]->pos[0] = 418.0f - len;
    if (!(kkemo.flg & EMO_ITEM_QUIET)) {
        SD_Call(NULL, SD_SE_FIXON, SE_GET_ITEM);
    } else {
        kkemo.flg &= ~EMO_ITEM_QUIET;
    }
}

/*
================
SetLetter

Puts the letter at column x and row y of a page into buf.
================
*/
static void SetLetter(char *buf, int page, int x, int y)
{
    char *str;

    x *= 2;
    str = (char *) letter_menu[page][y];
    buf[0] = str[x];
    buf[1] = str[x + 1];
}

/*
================
ChangeMenu

Writes another page on the board.
================
*/
static void ChangeMenu(TEXT **letter, int page)
{
    int i;

    for (i = 0; i < LM_ROWS; i++) {
        DeleteText(letter[i]);
        debug_free(letter[i]);
    }
    for (i = 0; i < LM_ROWS; i++) {
        letter[i] = debug_malloc(sizeof(TEXT));

        InitText(letter[i], letter_menu[page][i]);
        kkSetAnimeStat2D(letter[i]->anm[0], 460.0f, i * 24.0f + 64.0f, 1.5f, 1.5f);
        kkSetVector(letter[i]->anm[0]->rgba, 75.0f, 57.0f, 36.0f, 96.0f);
        while (SetFontTextureEx(letter[i], 1, 1)) {
        }
    }
}

/*
================
kkCheckNearBtn

Returns for mode 0 the button below the letter that is chosen, for mode 1 the column of the letters
above the button.
================
*/
int kkCheckNearBtn(int mode)
{
    int tbl0[LM_COLUMNS] = { 0, 1, 1, 2, 2, 2, 3, 3, 4, 4, 5, 5, 5 };
    int tbl1[LM_BUTTONS] = { 0, 1, 3, 6, 8, 10 };

    switch (mode) {
    case 0:
        return tbl0[kk_lm.tbl_x];
    case 1:
        return tbl1[kk_lm.btn_no];
    }
}

/*
================
kkMoveMenuCursor0

Sends the beetle, which is the cursor, to the letter that is chosen, in span pictures. Returns the
task's next mode.
================
*/
int kkMoveMenuCursor0(TASK *pTask, int span)
{
    SD_Call(pTask->work, SD_SE_FIXON_EX, SE_LM_BEETLE, 72, 0, 0);
    sceVu0CopyVector(kk_lm.s_pos, kk_lm.panmBeatle->pos);
    kk_lm.e_pos[0] = kk_lm.tbl_x * 30.0f + 94.0f;
    kk_lm.e_pos[1] = kk_lm.tbl_y * 24.0f + 63.0f;
    kk_lm.e_pos[2] = 0.0f;
    kk_lm.e_pos[3] = 1.0f;
    kk_lm.span = span;
    kk_lm.time = 0;
    kk_lm.next = 2;
    return 3;
}

/*
================
kkMoveMenuCursor1

Sends it to the button that is chosen, and takes the letter back that it stood on.
================
*/
int kkMoveMenuCursor1(TASK *pTask, int span)
{
    *kk_lm.pszName = 0;
    SD_Call(pTask->work, SD_SE_FIXON_EX, SE_LM_BEETLE, 72, 0, 0);
    sceVu0CopyVector(kk_lm.s_pos, kk_lm.panmBeatle->pos);
    sceVu0CopyVector(kk_lm.e_pos, kk_lm.btn_pos[kk_lm.btn_no]);
    if (!kk_lm.btn_sw[kk_lm.btn_no]) {
        kk_lm.e_pos[1] += 4.0f;
    }
    kk_lm.span = span;
    kk_lm.time = 0;
    kk_lm.next = 9;
    return 3;
}

/*
================
kkExecLetterMenu

The task of the board on which the player writes a name, GAME_WORK.name. Four of its buttons change
the page: the two voicing marks, small letters, and katakana. The other two take a letter back and
end the board.
================
*/
void kkExecLetterMenu(TASK *pTask)
{
    int i;
    ACTOR *pActor;

    pActor = pTask->work;

    switch (pTask->mode) {
    case 0:
        pGameWork->flg_array[0] &= ~0x40;
        kk_lm.pszName = pGameWork->name;
        kk_lm.num_letter = strlen(kk_lm.pszName);
        if (kk_lm.num_letter > LM_NAME_LETTERS * 2) {
            kk_lm.num_letter = LM_NAME_LETTERS * 2;
        }
        kk_lm.pszName = &pGameWork->name[kk_lm.num_letter];
        kk_lm.pszName[1] = 0;

        kk_lm.menu_page = kk_lm.mp_offset = 0;
        kk_lm.tbl_x = kk_lm.tbl_y = 0;
        kk_lm.btn_no = 0;
        for (i = 0; i < LM_BUTTONS; i++) {
            kk_lm.btn_sw[i] = FALSE;
        }
        kk_lm.pactBoard = search_actor(221);

        kk_lm.panmBase = kkCreateAnime2D(kk_lm.pactBoard->apd, 1, 256.0f, 112.0f, 1.6f, 1.93f);
        kk_lm.panmBeatle = kkCreateAnime2D(kk_lm.pactBoard->apd, 10, 94.0f, 63.0f, 1.0f, 1.0f);
        kk_lm.panmTenTen = kkCreateAnime2D(kk_lm.pactBoard->apd, 23, 75.0f, 192.0f, 1.5f, 1.8f);
        kk_lm.panmMaru = kkCreateAnime2D(kk_lm.pactBoard->apd, 25, 144.5f, 192.0f, 1.5f, 1.8f);
        kk_lm.panmMini = kkCreateAnime2D(kk_lm.pactBoard->apd, 27, 214.0f, 192.0f, 1.5f, 1.8f);
        kk_lm.panmKana = kkCreateAnime2D(kk_lm.pactBoard->apd, 29, 283.5f, 192.0f, 1.5f, 1.8f);
        kk_lm.panmModori = kkCreateAnime2D(kk_lm.pactBoard->apd, 31, 353.0f, 192.0f, 1.5f, 1.8f);
        kk_lm.panmKettei = kkCreateAnime2D(kk_lm.pactBoard->apd, 33, 422.5f, 192.0f, 1.5f, 1.8f);
        kk_lm.panmCursor = kkCreateAnime2D(kk_lm.pactBoard->apd, 22, kk_lm.num_letter / 2 * 30.0f + 143.0f, 36.0f, 1.5f, 1.8f);
        kkSetVector(kk_lm.panmCursor->rgba, 0.0f, 128.0f, 0.0f, 64.0f);

        kkSetVector(kk_lm.btn_pos[0], 75.0f, 192.0f, 0.0f, 1.0f);
        kkSetVector(kk_lm.btn_pos[1], 144.5f, 192.0f, 0.0f, 1.0f);
        kkSetVector(kk_lm.btn_pos[2], 214.0f, 192.0f, 0.0f, 1.0f);
        kkSetVector(kk_lm.btn_pos[3], 283.5f, 192.0f, 0.0f, 1.0f);
        kkSetVector(kk_lm.btn_pos[4], 353.0f, 192.0f, 0.0f, 1.0f);
        kkSetVector(kk_lm.btn_pos[5], 422.5f, 192.0f, 0.0f, 1.0f);

        pTask->mode++;
        // no break

    case 1:
        for (i = 0; i < LM_ROWS; i++) {
            kk_lm.letter[i] = debug_malloc(sizeof(TEXT));

            InitText(kk_lm.letter[i], letter_menu[0][i]);
            kkSetAnimeStat2D(kk_lm.letter[i]->anm[0], 460.0f, i * 24.0f + 64.0f, 1.5f, 1.5f);
            kkSetVector(kk_lm.letter[i]->anm[0]->rgba, 75.0f, 57.0f, 36.0f, 96.0f);
            while (SetFontTextureEx(kk_lm.letter[i], 1, 1)) {
            }
        }
        InitText(&kk_lm.textName, pGameWork->name);
        kkSetAnimeStat2D(kk_lm.textName.anm[0], 512.0f, 40.0f, 1.5f, 1.5f);
        kkSetVector(kk_lm.textName.anm[0]->rgba, 75.0f, 57.0f, 36.0f, 96.0f);
        while (SetFontTextureEx(&kk_lm.textName, 1, 1)) {
        }
        kke.flg |= KKE_LETTER_MENU;
        view.flg |= VIEW_COVERED;

        pTask->mode++;
        break;

    case 2:                               // the player chooses a letter
        if (system_data.PadTrig & SCE_PADRright) {
            kk_lm.pszName += 2;
            kk_lm.panmCursor->pos[0] += 30.0f;
            if (kk_lm.pszName >= &pGameWork->name[LM_NAME_LETTERS * 2]) {
                kkSetAnime(kk_lm.panmBeatle, 2);
                kk_lm.btn_no = 5;
                pTask->mode = kkMoveMenuCursor1(pTask, 30);
                break;
            }
        } else if (system_data.PadTrig & SCE_PADRdown) {
            if (kk_lm.pszName != pGameWork->name) {
                *kk_lm.pszName = 0;
                kk_lm.pszName -= 2;
                kk_lm.panmCursor->pos[0] -= 30.0f;
            }
            SD_Call(pActor, SD_SE_FIXON_EX, SE_LM_BUTTON, 72, 0, 0);
            set_anime(kk_lm.panmModori, 32);
            pTask->timer = 15;
            pTask->mode = 4;
            break;
        }
        SetLetter(kk_lm.pszName, kk_lm.menu_page + kk_lm.mp_offset, kk_lm.tbl_x, kk_lm.tbl_y);
        if (system_data.PadData & SCE_PADLup) {
            if (--kk_lm.tbl_y < 0) {
                kkSetAnime(kk_lm.panmBeatle, 2);
                kk_lm.btn_no = kkCheckNearBtn(0);
                pTask->mode = kkMoveMenuCursor1(pTask, 60);
            } else {
                kkSetAnime(kk_lm.panmBeatle, 6);
                pTask->mode = kkMoveMenuCursor0(pTask, 20);
            }
        } else if (system_data.PadData & SCE_PADLdown) {
            if (++kk_lm.tbl_y >= LM_ROWS) {
                kkSetAnime(kk_lm.panmBeatle, 2);
                kk_lm.btn_no = kkCheckNearBtn(0);
                pTask->mode = kkMoveMenuCursor1(pTask, 20);
            } else {
                kkSetAnime(kk_lm.panmBeatle, 2);
                pTask->mode = kkMoveMenuCursor0(pTask, 20);
            }
        } else if (system_data.PadData & SCE_PADLleft) {
            if (--kk_lm.tbl_x < 0) {
                kk_lm.tbl_x = LM_COLUMNS - 1;
                kkSetAnime(kk_lm.panmBeatle, 8);
                pTask->mode = kkMoveMenuCursor0(pTask, 60);
            } else {
                if (kk_lm.tbl_x == 5 || kk_lm.tbl_x == 11) {    // the spaces between the groups
                    kk_lm.tbl_x--;
                }
                kkSetAnime(kk_lm.panmBeatle, 4);
                pTask->mode = kkMoveMenuCursor0(pTask, 20);
            }
        } else if (system_data.PadData & SCE_PADLright) {
            if (++kk_lm.tbl_x >= LM_COLUMNS) {
                kk_lm.tbl_x = 0;
                kkSetAnime(kk_lm.panmBeatle, 4);
                pTask->mode = kkMoveMenuCursor0(pTask, 60);
            } else {
                if (kk_lm.tbl_x == 5 || kk_lm.tbl_x == 11) {
                    kk_lm.tbl_x++;
                }
                kkSetAnime(kk_lm.panmBeatle, 8);
                pTask->mode = kkMoveMenuCursor0(pTask, 20);
            }
        }
        break;

    case 3:                               // the beetle is on its way
        if (++kk_lm.time >= kk_lm.span) {
            kk_lm.time = kk_lm.span;
            pTask->mode = kk_lm.next;
            SD_Call(pActor, SD_SE_OFF, SE_LM_BEETLE);
        }
        kk_lm.panmBeatle->pos[0] = kkSpline(kk_lm.s_pos[0], kk_lm.e_pos[0], kk_lm.span, kk_lm.time);
        kk_lm.panmBeatle->pos[1] = kkSpline(kk_lm.s_pos[1], kk_lm.e_pos[1], kk_lm.span, kk_lm.time);
        kk_lm.panmBeatle->timer_add = kkSpline2(1.0f, 2.0f, kk_lm.span, kk_lm.time);
        break;

    case 4:                               // a letter was taken back
        SetLetter(kk_lm.pszName, kk_lm.menu_page + kk_lm.mp_offset, kk_lm.tbl_x, kk_lm.tbl_y);
        if (pTask->timer-- <= 0) {
            set_anime(kk_lm.panmModori, 31);
            pTask->mode = 2;
        }
        break;

    case 9:                               // the player chooses a button
        if (system_data.PadTrig & SCE_PADRright) {
            switch (kk_lm.btn_no) {
            case 0:
                pTask->mode = 14;
                break;
            case 1:
                pTask->mode = 15;
                break;
            case 2:
                pTask->mode = 16;
                break;
            case 3:
                pTask->mode = 17;
                break;
            case 4:
                pTask->mode = 18;
                break;
            case 5:
                pTask->mode = 20;
                break;
            }
            break;
        }
        if (kk_lm.pszName < &pGameWork->name[LM_NAME_LETTERS * 2]) {    // otherwise there is no room for a letter
            if (system_data.PadData & SCE_PADLup) {
                kk_lm.tbl_x = kkCheckNearBtn(1);
                kk_lm.tbl_y = LM_ROWS - 1;
                kkSetAnime(kk_lm.panmBeatle, 6);
                pTask->mode = kkMoveMenuCursor0(pTask, 20);
                break;
            } else if (system_data.PadData & SCE_PADLdown) {
                kk_lm.tbl_x = kkCheckNearBtn(1);
                kk_lm.tbl_y = 0;
                kkSetAnime(kk_lm.panmBeatle, 6);
                pTask->mode = kkMoveMenuCursor0(pTask, 60);
                break;
            }
        }
        if (system_data.PadData & SCE_PADLleft) {
            if (--kk_lm.btn_no < 0) {
                kk_lm.btn_no = LM_BUTTONS - 1;
                kkSetAnime(kk_lm.panmBeatle, 8);
                pTask->mode = kkMoveMenuCursor1(pTask, 60);
            } else {
                kkSetAnime(kk_lm.panmBeatle, 4);
                pTask->mode = kkMoveMenuCursor1(pTask, 30);
            }
        } else if (system_data.PadData & SCE_PADLright) {
            if (++kk_lm.btn_no >= LM_BUTTONS) {
                kk_lm.btn_no = 0;
                kkSetAnime(kk_lm.panmBeatle, 4);
                pTask->mode = kkMoveMenuCursor1(pTask, 60);
            } else {
                kkSetAnime(kk_lm.panmBeatle, 8);
                pTask->mode = kkMoveMenuCursor1(pTask, 30);
            }
        }
        break;

    case 14:                              // the button with the two strokes: ga for ka
        if (!kk_lm.btn_sw[0]) {
            kk_lm.panmBeatle->pos[1] -= 4.0f;
            kk_lm.btn_sw[0] = TRUE;
            SD_Call(pActor, SD_SE_FIXON_EX, SE_LM_BUTTON, 72, 0, 0);
            set_anime(kk_lm.panmTenTen, 24);
            kk_lm.mp_offset = 1;
            ChangeMenu(kk_lm.letter, kk_lm.menu_page + kk_lm.mp_offset);
            if (kk_lm.btn_sw[1]) {
                kk_lm.btn_sw[1] = FALSE;
                SD_Call(pActor, SD_SE_FIXON_EX, SE_LM_BUTTON, 72, 0, 0);
                set_anime(kk_lm.panmMaru, 25);
            }
        } else {
            kk_lm.panmBeatle->pos[1] += 4.0f;
            kk_lm.btn_sw[0] = FALSE;
            SD_Call(pActor, SD_SE_FIXON_EX, SE_LM_BUTTON, 72, 0, 0);
            set_anime(kk_lm.panmTenTen, 23);
            kk_lm.mp_offset = 0;
            ChangeMenu(kk_lm.letter, kk_lm.menu_page + kk_lm.mp_offset);
        }
        pTask->mode = 9;
        break;

    case 15:                              // the one with the circle: pa for ha
        if (!kk_lm.btn_sw[1]) {
            kk_lm.panmBeatle->pos[1] -= 4.0f;
            kk_lm.btn_sw[1] = TRUE;
            SD_Call(pActor, SD_SE_FIXON_EX, SE_LM_BUTTON, 72, 0, 0);
            set_anime(kk_lm.panmMaru, 26);
            kk_lm.mp_offset = 2;
            ChangeMenu(kk_lm.letter, kk_lm.menu_page + kk_lm.mp_offset);
            if (kk_lm.btn_sw[0]) {
                kk_lm.btn_sw[0] = FALSE;
                SD_Call(pActor, SD_SE_FIXON_EX, SE_LM_BUTTON, 72, 0, 0);
                set_anime(kk_lm.panmTenTen, 23);
            }
        } else {
            kk_lm.panmBeatle->pos[1] += 4.0f;
            kk_lm.btn_sw[1] = FALSE;
            SD_Call(pActor, SD_SE_FIXON_EX, SE_LM_BUTTON, 72, 0, 0);
            set_anime(kk_lm.panmMaru, 25);
            kk_lm.mp_offset = 0;
            ChangeMenu(kk_lm.letter, kk_lm.menu_page + kk_lm.mp_offset);
        }
        pTask->mode = 9;
        break;

    case 16:                              // small letters
        if (!kk_lm.btn_sw[2]) {
            kk_lm.panmBeatle->pos[1] -= 4.0f;
            kk_lm.btn_sw[2] = TRUE;
            SD_Call(pActor, SD_SE_FIXON_EX, SE_LM_BUTTON, 72, 0, 0);
            set_anime(kk_lm.panmMini, 28);
            kk_lm.menu_page += 3;
        } else {
            kk_lm.panmBeatle->pos[1] += 4.0f;
            kk_lm.btn_sw[2] = FALSE;
            SD_Call(pActor, SD_SE_FIXON_EX, SE_LM_BUTTON, 72, 0, 0);
            set_anime(kk_lm.panmMini, 27);
            kk_lm.menu_page -= 3;
        }
        ChangeMenu(kk_lm.letter, kk_lm.menu_page + kk_lm.mp_offset);
        pTask->mode = 9;
        break;

    case 17:                              // katakana
        if (!kk_lm.btn_sw[3]) {
            kk_lm.panmBeatle->pos[1] -= 4.0f;
            kk_lm.btn_sw[3] = TRUE;
            SD_Call(pActor, SD_SE_FIXON_EX, SE_LM_BUTTON, 72, 0, 0);
            set_anime(kk_lm.panmKana, 30);
            kk_lm.menu_page += 6;
        } else {
            kk_lm.panmBeatle->pos[1] += 4.0f;
            kk_lm.btn_sw[3] = FALSE;
            SD_Call(pActor, SD_SE_FIXON_EX, SE_LM_BUTTON, 72, 0, 0);
            set_anime(kk_lm.panmKana, 29);
            kk_lm.menu_page -= 6;
        }
        ChangeMenu(kk_lm.letter, kk_lm.menu_page + kk_lm.mp_offset);
        pTask->mode = 9;
        break;

    case 18:                              // takes a letter back
        if (kk_lm.pszName != pGameWork->name) {
            kk_lm.pszName -= 2;
            *kk_lm.pszName = 0;
            kk_lm.panmCursor->pos[0] -= 30.0f;
        }
        kk_lm.panmBeatle->pos[1] -= 4.0f;
        SD_Call(pActor, SD_SE_FIXON_EX, SE_LM_BUTTON, 72, 0, 0);
        set_anime(kk_lm.panmModori, 32);
        pTask->timer = 15;
        pTask->mode++;
        break;

    case 19:
        if (pTask->timer-- <= 0) {
            kk_lm.panmBeatle->pos[1] += 4.0f;
            set_anime(kk_lm.panmModori, 31);
            pTask->mode = 9;
        }
        break;

    case 20:                              // the name is ready
        kk_lm.panmBeatle->pos[1] -= 4.0f;
        SD_Call(pActor, SD_SE_FIXON_EX, SE_LM_BUTTON, 72, 0, 0);
        set_anime(kk_lm.panmKettei, 34);
        pTask->timer = kke.zoom_dawn_time;
        pTask->mode++;
        kkEffectOff(19);
        break;

    case 21:
        if (pTask->timer-- <= 0) {
            set_anime(kk_lm.panmKettei, 33);
            pTask->mode = 22;
        }
        break;

    case 22:
        KillTask(pTask);
        return;

    case TASK_MODE_KILL:
        kke.flg &= ~KKE_LETTER_MENU;
        view.flg &= ~VIEW_COVERED;
        for (i = 0; i < LM_ROWS; i++) {
            DeleteText(kk_lm.letter[i]);
            debug_free(kk_lm.letter[i]);
        }
        delete_anime(kk_lm.panmBase);
        delete_anime(kk_lm.panmBeatle);
        delete_anime(kk_lm.panmTenTen);
        delete_anime(kk_lm.panmMaru);
        delete_anime(kk_lm.panmMini);
        delete_anime(kk_lm.panmKana);
        delete_anime(kk_lm.panmModori);
        delete_anime(kk_lm.panmKettei);
        delete_anime(kk_lm.panmCursor);

        pGameWork->flg_array[0] |= 0x40;
        break;
    }
}

/*
================
kkDispLetterMenu
================
*/
void kkDispLetterMenu(void)
{
    int i;

    disp_2d_anime(kk_lm.panmBase);
    for (i = 0; i < LM_ROWS; i++) {
        disp_2d_anime(kk_lm.letter[i]->anm[0]);
    }

    kk_lm.panmCursor->rot[2] += 5.0f * DEGREE;
    if (kk_lm.panmCursor->rot[2] > 180.0f * DEGREE) {
        kk_lm.panmCursor->rot[2] -= 360.0f * DEGREE;
    }
    disp_2d_anime(kk_lm.panmCursor);

    // the name is written anew for each picture
    kk_lm.textName.mode = TEXT_NEW_ROW;
    kk_lm.textName.str = pGameWork->name;
    kk_lm.textName.pCursor = kk_lm.textName.pTex;
    while (SetFontTextureEx(&kk_lm.textName, 1, 1)) {
    }
    FlushCache(WRITEBACK_DCACHE);
    disp_2d_anime(kk_lm.textName.anm[0]);

    kkApdTimer(kk_lm.panmBeatle);

    disp_2d_anime(kk_lm.panmTenTen);
    disp_2d_anime(kk_lm.panmMaru);
    disp_2d_anime(kk_lm.panmMini);
    disp_2d_anime(kk_lm.panmKana);
    disp_2d_anime(kk_lm.panmModori);
    disp_2d_anime(kk_lm.panmKettei);
    kkEmbossOff(-2.0f, -1.0f, 96.0f);

    disp_2d_anime(kk_lm.panmBeatle);
}
