// emotion.c -- what is seen when the player gets a feeling, uses it or suffers from it, the weather, and the demo with the leaves behind the title
//
// Each feeling has a thing and a sign (kk_emo). When the player gets the feeling, the camera comes near and the thing appears (kkSetEmoDemo). When
// the player uses the thing, it dissolves into sparks, and something happens at a place that the script gives (kkSetEmoUse). kkSetCam (kohji.c) goes
// through the steps of both.

#include "common.h"
#include "../disp/inline.h"

#define EMO_FLAVORS 0xF                   // KK_EMOTION.flg: a bit for each of the four tastes that has been shown
#define ANM_FLAVOR 80                     // the player's animations: four for the tastes
#define ANM_USE 404                       // ... and one for the use of a thing
#define ACTOR_NO_PLAYER 0
#define ACTOR_NO_ICONS 23                 // its animations are the signs of the feelings
#define LEAF_CLUT_ADRS 0x12E0             // palettes of kkMegaDemo
#define FIGURE_CLUT_ADRS 0x12F0

static u_int r_next = 1;
KK_EMOTION kkemo;
KK_DEMO_LEAF demo_leaf[195];
KK_DEMO_SCORE demo_score[32];

/*
================
kk_rand

A random number from 0 to 32767
================
*/
static inline int kk_rand(void)           // our name
{
    r_next = r_next * 1103515245 + 12345;
    return (r_next >> 16) & 0x7FFF;
}

/*
================
kkAllAnimeFreeze

Stops the pictures of all actors, but for the player's if bPlayer is TRUE
================
*/
void kkAllAnimeFreeze(BOOL bPlayer)
{
    ACTOR *pa;

    for (pa = pGameWork->actor_list; pa; pa = pa->next) {
        if (pa->anm) {
            pa->anm->flg |= APD_FROZEN;
        }
    }
    if (bPlayer) {
        pGameWork->pactPlayer->anm->flg &= ~APD_FROZEN;
        pGameWork->pactPlayer->anm->timer_add = 1.0f;
    }
}

/*
================
kkAllAnimeDefrost
================
*/
void kkAllAnimeDefrost(void)
{
    ACTOR *pa;

    for (pa = pGameWork->actor_list; pa; pa = pa->next) {
        if (pa->anm) {
            pa->anm->flg &= ~APD_FROZEN;
        }
    }
}

/*
================
kkInitEmotion
================
*/
void kkInitEmotion(void)
{
    ACTOR *pActor;                        // our name

    kkemo.flg = 0;
    kkemo.emo_no = -1;
    kkemo.disp_life = kkemo.disp_hungry = 0.0f;
    kkemo.death_cnt = kkemo.guruguru_cnt = kkemo.zoomzoom_cnt = 0;

    pActor = search_actor(ACTOR_NO_PLAYER);
    kkemo.emo_anm = create_anime(pActor->apd, 0);
    kkemo.item_anm = NULL;
    kkemo.use_anm = NULL;
}

/*
================
kkRemoveEmotion
================
*/
void kkRemoveEmotion(void)
{
    kkDeleteAnime(&kkemo.emo_anm);
    kkDeleteAnime(&kkemo.item_anm);
    kkDeleteAnime(&kkemo.use_anm);
}

/*
================
kkSetEmoDemo

Shows that the player gets a feeling. The camera goes to a place above the player (mode 0), or it keeps its angle and its distance (1). Nothing
happens while the player swims, or while something else is shown.
================
*/
void kkSetEmoDemo(int e_no, int mode)
{
    sceVu0FVECTOR pos;

    if (kkemo.emo_no == e_no) {
        return;
    }
    if (view.mode != VIEW_PLAYER) {
        return;
    }
    if (pGameWork->p_condition.health == HEALTH_SWIMS) {
        return;
    }

    kkemo.emo_no = e_no;
    kkemo.item_fade = 0.0f;
    InitText(&kkemo.emo_tex, kk_emo[e_no].str);
    while (SetFontTexture(&kkemo.emo_tex, 1, 0)) {
    }
    kkemo.emo_tex.anm[0]->flg |= APD_NO_FOG | APD_IN_FRONT | APD_NO_SHADOW;
    kkemo.emo_tex.anm[0]->light_per = 1.0f;

    if (mode == 0) {
        pos[0] = pGameWork->cam.target->pos[0];
        pos[1] = pGameWork->cam.target->pos[1] + -1760.0f;
        pos[2] = -pGameWork->cam.target->pos[2] - 3200.0f;
        kkSetSplineCamStartEnd(view.cam_epos, view.pos, pos);
        pos[0] = pGameWork->cam.target->pos[0];
        pos[1] = pGameWork->cam.target->pos[1];
        pos[2] = -pGameWork->cam.target->pos[2];
        kkSetSplineCamStartEnd(view.tcam_epos, view.tpos, pos);
    } else if (mode == 1) {
        pos[0] = pGameWork->cam.target->pos[0];
        pos[1] = pGameWork->cam.target->pos[1] + view.pos[1] - view.tpos[1];
        pos[2] = -pGameWork->cam.target->pos[2] + view.pos[2] - view.tpos[2];
        kkSetSplineCamStartEnd(view.cam_epos, view.pos, pos);
        pos[0] = pGameWork->cam.target->pos[0];
        pos[1] = pGameWork->cam.target->pos[1];
        pos[2] = -pGameWork->cam.target->pos[2];
        kkSetSplineCamStartEnd(view.tcam_epos, view.tpos, pos);
    }

    view.cam_espan = view.tcam_espan = 60.0f;
    view.cam_etime = view.tcam_etime = 0.0f;
    view.cnt = 0;
    view.fade = 0.0f;
    view.mode = VIEW_DEMO_START;
    pGameWork->flg |= GAME_SHOW;
    SD_JinglePlay(e_no);
}

/*
================
kkSetEmoDemoAnime

The player's gesture for the feeling, once more as a bright picture in front of everything (emo_anm), and the thing (item_anm)
================
*/
void kkSetEmoDemoAnime(void)
{
    ACTOR *pActor;                        // our name

    kkSetAnime(kkemo.emo_anm, kk_emo[kkemo.emo_no].anm);
    kkemo.emo_anm->flg &= ~APD_LOOP;
    kkemo.emo_anm->flg |= APD_NO_FOG | APD_IN_FRONT | APD_NO_SHADOW;

    kkSetAnime(pGameWork->pactPlayer->anm, kk_emo[kkemo.emo_no].anm);
    pGameWork->pactPlayer->anm->flg &= ~APD_LOOP;
    pGameWork->pactPlayer->anm->timer_add = 1.0f;

    pActor = search_actor(item_table[kk_emo[kkemo.emo_no].item].id);
    kkemo.item_anm = create_anime(pActor->apd, 0);
    kkInitVector(kkemo.item_pos);
    kkSetAnime(kkemo.item_anm, item_table[kk_emo[kkemo.emo_no].item].anim);
    kkemo.item_anm->flg |= APD_NO_FOG | APD_IN_FRONT | APD_NO_SHADOW;
    kkemo.item_anm->light_per = 1.0f;
    kkAllAnimeFreeze(TRUE);
}

/*
================
kkCalcEmoDemo

A light in the feeling's colour falls on the player, and the camera goes on
================
*/
void kkCalcEmoDemo(void)
{
    sceVu0FVECTOR col;
    sceVu0FVECTOR pos;

    sceVu0CopyVector(pos, pGameWork->pactPlayer->pos);
    pos[1] = kkGetY(pos) + 64.0f;
    pos[2] = -pos[2];
    kkCopyVector(col, kk_emo[kkemo.emo_no].col);
    col[0] += 127.0f;
    col[1] += 127.0f;
    col[2] += 127.0f;
    col[3] = view.fade;
    kkSetSpotLight(pos, col, kkSpline(256.0f, 128.0f, 128.0f, view.fade), 99);

    kkSplineCam(view.epos, view.cam_epos, view.cam_espan, &view.cam_etime);
    kkSplineCam(view.etpos, view.tcam_epos, view.tcam_espan, &view.tcam_etime);
}

/*
================
kkCalcEmoGet

A star beside the thing, which rises above the player
================
*/
void kkCalcEmoGet(void)
{
    sceVu0FVECTOR col;
    sceVu0FVECTOR pos;

    kkCopyVector(col, kk_emo[kkemo.emo_no].col);
    col[0] += kk_rand() % 64 + 64.0f;
    col[1] += kk_rand() % 64 + 64.0f;
    col[2] += kk_rand() % 64 + 64.0f;
    kkCopyVector(pos, pGameWork->pactPlayer->pos);
    pos[1] -= kkemo.item_fade * 96.0f + 64.0f;
    pos[2] = -pos[2];
    pos[0] += kk_rand() % 49 - 24;
    pos[1] += kk_rand() % 49 - 24;
    kkSetStar(pos, col, 30, 12.0f);
}

/*
================
kkDispEmoDemo
================
*/
void kkDispEmoDemo(void)
{
    APD_WORK *apd_buff[8];

    kkemo.emo_anm->rgba[0] = kkemo.emo_anm->rgba[1] = kkemo.emo_anm->rgba[2] = view.fade + 64.0f;
    kkemo.emo_anm->rgba[3] = view.fade;
    kkCopyVector(kkemo.emo_anm->pos, pGameWork->pactPlayer->anm->pos);
    kkApdTimer(kkemo.emo_anm);
    kkApdSortPacket(kkemo.emo_anm, apd_buff, 3, 0);
    kkemo.emo_anm->timer = pGameWork->pactPlayer->anm->timer;

    // the feeling's name
    kkCopyVector(kkemo.emo_tex.anm[0]->pos, pGameWork->pactPlayer->pos);
    kkemo.emo_tex.anm[0]->pos[1] += 16.0f;
    kkemo.emo_tex.anm[0]->pos[2] += 32.0f;
    kkemo.emo_tex.anm[0]->rgba[3] = view.fade;
    kkApdSortPacket(kkemo.emo_tex.anm[0], apd_buff, 3, 1);

    kkemo.item_anm->rgba[3] = kkemo.item_fade * 128.0f;
    kkCopyVector(kkemo.item_anm->pos, kkemo.emo_anm->pos);
    kkemo.item_anm->pos[1] -= kkemo.item_fade * 96.0f + 64.0f;
    kkemo.item_anm->scale[0] = (kkemo.item_fade + 1.0f) * 1.2f;
    kkemo.item_anm->scale[1] = (2.0f - kkemo.item_fade) * 1.2f;
    kkApdTimer(kkemo.item_anm);
    kkApdSortPacket(kkemo.item_anm, apd_buff, 3, 2);
    otkApdMakePacket(apd_buff, 3);

    kkDrawWorldParticle(8);
}

/*
================
kkExitEmoDemo
================
*/
void kkExitEmoDemo(void)
{
    pGameWork->flg &= ~GAME_SHOW;
    UpdatePlayerAnime();
    pGameWork->pactPlayer->anm->flg |= APD_END;
    kkAllAnimeDefrost();
    kkemo.emo_no = -1;
    kkDeleteAnime(&kkemo.item_anm);
    DeleteText(&kkemo.emo_tex);
    kkEndSpotLight(99);
}

/*
================
kkGetEmoItem

The player gets the feeling's thing, if there is a place for it
================
*/
void kkGetEmoItem(void)
{
    if (!SetItem(kk_emo[kkemo.emo_no].item)) {
        pGameWork->flg |= GAME_ITEMS_FULL;
        SetGV(GV_ITEM_NO_ROOM, kk_emo[kkemo.emo_no].item);
    } else {
        kkemo.flg |= EMO_ITEM_QUIET;
        kkDispGetItem2(kk_emo[kkemo.emo_no].item);
    }
}

/*
================
kkStartFlavorDemo

guess: the player shows how something tastes. Nothing in the demo calls it.
================
*/
void kkStartFlavorDemo(int flavor)
{
    kkemo.flg &= ~EMO_FLAVORS;
    switch (flavor) {
    case 0x1:
        kkSetFlavorDemo(ANM_FLAVOR + 3, 0x1);
        break;
    case 0x2:
        kkSetFlavorDemo(ANM_FLAVOR + 2, 0x2);
        break;
    case 0x4:
        kkSetFlavorDemo(ANM_FLAVOR, 0x4);
        break;
    case 0x8:
        kkSetFlavorDemo(ANM_FLAVOR + 1, 0x8);
        break;
    }
}

/*
================
kkSetFlavorDemo
================
*/
void kkSetFlavorDemo(int anm, u_int flg)
{
    if ((kkemo.flg & flg) == 0) {
        if (view.mode == VIEW_PLAYER) {
            kkemo.flg |= flg;
            kkemo.flavor_anm = anm;
            view.mode = VIEW_FLAVOR_START;
            pGameWork->flg |= GAME_SHOW;
        }
    }
}

/*
================
kkSetFlavorDemoAnm
================
*/
void kkSetFlavorDemoAnm(void)
{
    kkSetAnime(pGameWork->pactPlayer->anm, kkemo.flavor_anm);
    pGameWork->pactPlayer->anm->flg &= ~APD_LOOP;
    kkAllAnimeFreeze(TRUE);
}

/*
================
kkDispEmotion

The picture shows the strongest of three things that the player feels: it gets dark when life ends (kkDeath), turns with hunger (kkGuruGuru) and
shakes with sleepiness (kkZoomZoom). Each comes slowly, 128 is all of it, and goes away four times as fast before another one comes.
================
*/
void kkDispEmotion(void)
{
    if (pGameWork->effect_flg & EFFECT_NO_GAUGE) {
        return;
    }

    if (pGameWork->emo_flg[EMO_DYING] & 0x1) {
        if (kkemo.guruguru_cnt > 0) {
            kkemo.guruguru_cnt -= 4;
            if (kkemo.guruguru_cnt < 0) {
                kkemo.guruguru_cnt = 0;
            }
        } else if (kkemo.zoomzoom_cnt > 0) {
            kkemo.zoomzoom_cnt -= 4;
            if (kkemo.zoomzoom_cnt < 0) {
                kkemo.zoomzoom_cnt = 0;
            }
        } else {
            if (++kkemo.death_cnt > 128) {
                kkemo.death_cnt = 128;
            }
        }
    } else if (pGameWork->emo_flg[EMO_HUNGRY] & 0x1) {
        if (kkemo.death_cnt > 0) {
            kkemo.death_cnt -= 4;
            if (kkemo.death_cnt < 0) {
                kkemo.death_cnt = 0;
            }
        } else if (kkemo.zoomzoom_cnt > 0) {
            kkemo.zoomzoom_cnt -= 4;
            if (kkemo.zoomzoom_cnt < 0) {
                kkemo.zoomzoom_cnt = 0;
            }
        } else {
            if (++kkemo.guruguru_cnt > 128) {
                kkemo.guruguru_cnt = 128;
            }
        }
    } else if (pGameWork->emo_flg[EMO_SLEEPY] & 0x1) {
        if (kkemo.death_cnt > 0) {
            kkemo.death_cnt -= 4;
            if (kkemo.death_cnt < 0) {
                kkemo.death_cnt = 0;
            }
        } else if (kkemo.guruguru_cnt > 0) {
            kkemo.guruguru_cnt -= 4;
            if (kkemo.guruguru_cnt < 0) {
                kkemo.guruguru_cnt = 0;
            }
        } else {
            if (++kkemo.zoomzoom_cnt > 128) {
                kkemo.zoomzoom_cnt = 128;
            }
        }
    } else {
        if (kkemo.death_cnt > 0) {
            kkemo.death_cnt -= 4;
            if (kkemo.death_cnt < 0) {
                kkemo.death_cnt = 0;
            }
        }
        if (kkemo.guruguru_cnt > 0) {
            kkemo.guruguru_cnt -= 4;
            if (kkemo.guruguru_cnt < 0) {
                kkemo.guruguru_cnt = 0;
            }
        }
        if (kkemo.zoomzoom_cnt > 0) {
            kkemo.zoomzoom_cnt -= 4;
            if (kkemo.zoomzoom_cnt < 0) {
                kkemo.zoomzoom_cnt = 0;
            }
        }
    }

    if (kkemo.death_cnt > 0) {
        kkDeath();
    } else if (kkemo.guruguru_cnt > 0) {
        kkGuruGuru();
    } else if (kkemo.zoomzoom_cnt > 0) {
        kkZoomZoom();
    }
}

/*
================
kkTrnsImage8

Sends the textures of all parts of a picture with 256 colours to the GS, one after the other, and notes their places in APD_PART.tex0. While one
packet is on its way, the next one is made in the other half of the scratchpad.
================
*/
void kkTrnsImage8(APD_WORK *apdw)
{
    u_int tex_adrs;
    int i;
    int j;
    int sw;
    int cnt;
    int idx;
    APD_PART *part;
    u_char *addr;
    QWdata *trx_pkt_buf[2];
    QWdata *active_buffer;

    tex_adrs = TEX_ADRS;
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
        active_buffer[0].ui32[0] = 0x10000006;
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
        active_buffer[idx].ui32[0] = 0x70000000;
        active_buffer[idx].ui32[1] = 0;

        part->tex0 = SCE_GS_SET_TEX0(tex_adrs, part->tbw, SCE_GS_PSMT8, part->tw, part->th, 1, 0, TEX_CLUT_ADRS, SCE_GS_PSMCT32, 0, 0, 1);
        tex_adrs += (1 << part->tw << part->th) / 256;
    }
    sceGsSyncPath(0, 0);
}

/*
================
kkSetEmoUse

The player uses the thing of a feeling: it dissolves above the player, and then its colour and its signs cover the picture, but for a hole around the
place kkemo.item_pos, where sparks fly. With mode 0 it only dissolves.
================
*/
void kkSetEmoUse(int emo, int mode)
{
    ACTOR *pActor;                        // our name

    kkemo.item_cnt = 0;
    kkemo.item_emo = emo;
    kkemo.icon_scroll = 0;
    kkemo.bound_cnt = 0;
    if (mode == 0) {
        kkemo.flg |= EMO_SPOUT_ONLY;
    }

    pActor = search_actor(item_table[kk_emo[emo].item].id);
    kkemo.use_anm = create_anime(pActor->apd, 0);
    kkSetAnime(kkemo.use_anm, item_table[kk_emo[emo].item].anim);
    kkSetApdPart(kkemo.use_anm);
    kkApdPartTimer(kkemo.use_anm);

    pActor = search_actor(ACTOR_NO_ICONS);
    kkemo.icon_anm = kkCreateAnime2D(pActor->apd, kk_emo[emo].icon, 0.0f, 0.0f, 1.0f, 1.0f);
    kkSetApdPart(kkemo.icon_anm);
    kkApdPartTimer(kkemo.icon_anm);

    view.mode = VIEW_USE_START;
    pGameWork->flg |= GAME_SHOW;
}

/*
================
kkSetEmoUseAnm
================
*/
void kkSetEmoUseAnm(void)
{
    kkSetAnime(pGameWork->pactPlayer->anm, ANM_USE);
    pGameWork->pactPlayer->anm->flg &= ~APD_LOOP;
    kkAllAnimeFreeze(TRUE);
}

/*
================
kkExitEmoUse
================
*/
void kkExitEmoUse(void)
{
    kkemo.item_cnt = 0;
    kkDeleteAnime(&kkemo.use_anm);
    kkDeleteAnime(&kkemo.icon_anm);
    pGameWork->flg &= ~GAME_SHOW;
}

/*
================
kkExecEmoUseSpout

Sparks fly from the thing above the player, further down with each picture, where it dissolves just then (kkDispEmoUseSpout). item_cnt counts the
pictures.
================
*/
void kkExecEmoUseSpout(void)
{
    APD_PART *part;
    sceVu0FVECTOR pos;

    if (pGameWork->pactPlayer->anm->flg & APD_END) {
        part = kkemo.use_anm->part;
        kkemo.item_cnt++;
        if (kkemo.item_cnt < 120) {
            kkCopyVector(pos, pGameWork->pactPlayer->pos);
            pos[0] -= 32.0f;
            pos[1] -= part->h - kkemo.item_cnt / 2 + 60.0f;
            pos[2] = -pos[2];
            kkSetSpout(pos, kk_emo[kkemo.item_emo].col, 16.0f, 60, -4.0f, view.cnt * 0.04f);
        }
    }
}

/*
================
kkExecEmoUse

Sparks around the place where the thing has its effect
================
*/
void kkExecEmoUse(void)
{
    kkSetDirectHit(kkemo.item_pos, kk_emo[kkemo.item_emo].col, 32.0f, 60, -4.0f, kkemo.item_rad * 1.5f);
}

/*
================
kkDispEmoUseSpout

The thing above the player, which dissolves from the top down: it is drawn as a strip with nine rows of corners, and one row after the other begins to
swing and fades
================
*/
void kkDispEmoUseSpout(void)
{
    QWdata *buf = (QWdata *) 0x70000000;    // our name
    int i;
    sceVu0FVECTOR scale;
    sceVu0FMATRIX m0;
    APD_PART *part;
    float r;
    float k;
    sceVu0FVECTOR vtx[18];
    sceVu0FVECTOR st[18];
    sceVu0FVECTOR col[18];

    if (kkemo.item_cnt == 0) {
        return;
    }

    sceGsSetDefLoadImage((sceGsLoadImage *) buf, TEX_CLUT_ADRS, 0, SCE_GS_PSMCT32, 0, 0, 16, 16);
    sceGsExecLoadImage((sceGsLoadImage *) buf, (u_long128 *) kkemo.use_anm->bmp->addr);
    sceGsSyncPath(0, 0);
    kkTrnsImage8(kkemo.use_anm);

    part = kkemo.use_anm->part;
    for (i = 0; i < 18; i += 2) {
        r = kkRotation(45, i * 4 + kkemo.item_cnt);
        k = kkemo.item_cnt * (4.0f / 45.0f) - (i >> 1);
        k = k < 0.0f ? 0.0f : k > 4.0f ? 4.0f : k;
        vtx[i][0] = part->ver[0][0] + sinf(r) * k * 8.0f;
        vtx[i + 1][0] = part->ver[2][0] + sinf(r) * k * 8.0f;
        vtx[i][1] = vtx[i + 1][1] = part->ver[0][1] + (part->ver[1][1] - part->ver[0][1]) / 8.0f * (i >> 1) - part->ver[1][1];
        vtx[i][2] = vtx[i + 1][2] = 0.0f;
        vtx[i][3] = vtx[i + 1][3] = 1.0f;

        st[i][0] = part->tex2[0][0];
        st[i + 1][0] = part->tex2[2][0];
        st[i][1] = st[i + 1][1] = part->tex2[0][1] + (part->tex2[1][1] - part->tex2[0][1]) / 8.0f * (i >> 1);
        st[i][2] = st[i + 1][2] = 1.0f;
        st[i][3] = st[i + 1][3] = 1.0f;

        col[i][0] = col[i][1] = col[i][2] = col[i + 1][0] = col[i + 1][1] = col[i + 1][2] = 128.0f;
        col[i][3] = col[i + 1][3] = 128.0f - k * 32.0f;
    }

    buf[0].ul64[0] = SCE_GIF_SET_TAG(9, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    buf[3].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
    buf[3].ul64[1] = SCE_GS_TEST_1;
    buf[4].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[4].ul64[1] = SCE_GS_ALPHA_1;
    buf[5].ul64[0] = 0;
    buf[5].ul64[1] = SCE_GS_FBA_1;
    buf[6].ul64[0] = 0;
    buf[6].ul64[1] = SCE_GS_TEXFLUSH;
    buf[7].ul64[0] = part->tex0;
    buf[7].ul64[1] = SCE_GS_TEX0_1;
    buf[8].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[8].ul64[1] = SCE_GS_TEX1_1;
    buf[9].ul64[0] = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
    buf[9].ul64[1] = SCE_GS_CLAMP_1;
    SEND_GIF((u_int) buf | DMA_SPR, 10);
    sceGsSyncPath(0, 0);

    scale[0] = scale[1] = scale[2] = 1.0f;
    kkScaleMatrixVector(m0, scale);
    m0[3][0] += pGameWork->pactPlayer->pos[0] - 32.0f;
    m0[3][1] += pGameWork->pactPlayer->pos[1] - 60.0f;
    m0[3][2] -= pGameWork->pactPlayer->pos[2];
    kkMulMatrix(m0, view.ws, m0);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(18, 1, 1, SCE_GS_SET_PRIM(4, 1, 1, 0, 1, 0, 0, 0, 0), 0, 3);
    buf[0].ul64[1] = 0x412;
    kkVu0PolyTexFanUnLit(&buf[1].ul128, m0, vtx, st, col, 18);
    SEND_GIF((u_int) buf | DMA_SPR, 55);
    sceGsSyncPath(0, 0);
}

/*
================
kkScreenBound

Draws the picture once more through a net of 17 x 15 points, in which waves run around the place kkemo.item_pos, as in water. The points at the edges
stay where they are. The strips go from the top and from the bottom to the middle.
================
*/
void kkScreenBound(void)
{
    sceVu0FVECTOR ver[15][17];
    QWdata *buf = (QWdata *) 0x70000000;
    int x;
    int y;
    sceVu0FVECTOR vec;
    sceVu0FVECTOR pos;
    float r;
    float fx;
    float fy;

    kkApplyMatrix(pos, view.ws, kkemo.item_pos);
    pos[0] = pos[0] / pos[3] - 2048.0f + 256.0f;
    pos[1] = pos[1] / pos[3] - 2048.0f + 112.0f;
    kkemo.bound_cnt++;

    kkBackupDrawFrame();
    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_XYOFFSET(1792 << 4, (1936 << 4) + 8);
    buf[1].ul64[1] = SCE_GS_XYOFFSET_1;
    SEND_GIF((u_int) buf | DMA_SPR, 2);
    sceGsSyncPath(0, 0);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(11, 0, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = 0;
    buf[1].ul64[1] = SCE_GS_TEXFLUSH;
    buf[2].ul64[0] = SCE_GS_SET_TEX0(BACKUP_ADRS, 8, SCE_GS_PSMCT32, 9, 8, 0, 0, 0, 0, 0, 0, 0);
    buf[2].ul64[1] = SCE_GS_TEX0_1;
    buf[3].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[3].ul64[1] = SCE_GS_TEX1_1;
    buf[4].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
    buf[4].ul64[1] = SCE_GS_TEST_1;
    buf[5].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[5].ul64[1] = SCE_GS_ALPHA_1;
    buf[6].ul128 = view.zbuf_nw.ul128;
    buf[7].ul64[0] = SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 0, 0, 0);
    buf[7].ul64[1] = SCE_GS_PRIM;
    // grey behind the net
    buf[8].ul64[0] = SCE_GS_SET_RGBAQ(0xC0, 0xC0, 0xC0, 0x80, 0);
    buf[8].ul64[1] = SCE_GS_RGBAQ;
    buf[9].ul64[0] = SCE_GS_SET_XYZ(1792 << 4, 1936 << 4, 0);
    buf[9].ul64[1] = SCE_GS_XYZ2;
    buf[10].ul64[0] = SCE_GS_SET_XYZ((2304 << 4) - 1, (2160 << 4) - 1, 0);
    buf[10].ul64[1] = SCE_GS_XYZ2;
    buf[11].ul64[0] = SCE_GS_SET_RGBAQ(0x80, 0x80, 0x80, 0x80, 1);
    buf[11].ul64[1] = SCE_GS_RGBAQ;

    for (y = 0; y < 15; y++) {
        for (x = 0; x < 17; x++) {
            vec[0] = x * 32.0f - pos[0];
            vec[1] = (y * 16.0f - pos[1]) * 2.0f;
            vec[2] = vec[3] = 0.0f;
            fx = sqrtf(vec[0] * vec[0] + vec[1] * vec[1]);
            kkNormalize(vec);
            r = kkRotation(128, (int) fx + kkemo.bound_cnt);
            vec[0] = vec[0] * (sinf(r) + 1.0f) * kkSpline(0.0f, 1.0f, 128.0f, view.fade) * 16.0f;
            vec[1] = vec[1] * (sinf(r) + 1.0f) * kkSpline(0.0f, 1.0f, 128.0f, view.fade) * 8.0f;
            fx = x * 32.0f + vec[0];
            fy = y * 16.0f + vec[1];
            ver[y][x][0] = fx + 1792.0f;
            ver[y][x][1] = fy + 1936.0f;
        }
    }
    for (y = 0; y < 15; y++) {
        ver[y][0][0] = 1792.0f;
        ver[y][0][1] = y * 16.0f + 1936.0f;
        ver[y][16][0] = 2304.0f;
        ver[y][16][1] = y * 16.0f + 1936.0f;
    }
    for (x = 0; x < 17; x++) {
        ver[0][x][0] = x * 32.0f + 1792.0f;
        ver[0][x][1] = 1936.0f;
        ver[14][x][0] = x * 32.0f + 1792.0f;
        ver[14][x][1] = 2160.0f;
    }

    // each strip is a tag, and 17 times two points with their places in the copy
    for (y = 0; y < 7; y++) {
        buf[y * 69 + 12].ul64[0] = SCE_GIF_SET_TAG(17, 0, 1, SCE_GS_SET_PRIM(4, 1, 1, 0, 1, 0, 1, 0, 0), 0, 4);
        buf[y * 69 + 12].ul64[1] = 0x5353;
        for (x = 0; x < 17; x++) {
            kkFTOI4Vector2D(buf[y * 69 + 13 + x * 4].ivec, x * 32.0f, y * 16.0f);
            kkFTOI4Vector2D(buf[y * 69 + 14 + x * 4].ivec, ver[y][x][0], ver[y][x][1]);
            kkFTOI4Vector2D(buf[y * 69 + 15 + x * 4].ivec, x * 32.0f, y * 16.0f + 16.0f);
            kkFTOI4Vector2D(buf[y * 69 + 16 + x * 4].ivec, ver[y + 1][x][0], ver[y + 1][x][1]);
        }
    }
    for (y = 0; y < 7; y++) {
        buf[y * 69 + 495].ul64[0] = SCE_GIF_SET_TAG(17, 0, 1, SCE_GS_SET_PRIM(4, 1, 1, 0, 1, 0, 1, 0, 0), 0, 4);
        buf[y * 69 + 495].ul64[1] = 0x5353;
        for (x = 0; x < 17; x++) {
            kkFTOI4Vector2D(buf[y * 69 + 496 + x * 4].ivec, x * 32.0f, 224.0f - y * 16.0f - 16.0f);
            kkFTOI4Vector2D(buf[y * 69 + 497 + x * 4].ivec, ver[13 - y][x][0], ver[13 - y][x][1]);
            kkFTOI4Vector2D(buf[y * 69 + 498 + x * 4].ivec, x * 32.0f, 224.0f - y * 16.0f);
            kkFTOI4Vector2D(buf[y * 69 + 499 + x * 4].ivec, ver[14 - y][x][0], ver[14 - y][x][1]);
        }
    }

    buf[978].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    buf[978].ul64[1] = SCE_GIF_PACKED_AD;
    buf[979].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[979].ul64[1] = SCE_GS_ALPHA_1;
    SEND_GIF((u_int) buf | DMA_SPR, 980);
    sceGsSyncPath(0, 0);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_XYOFFSET((int) view.de->xyoffset1.OFX, (int) view.de->xyoffset1.OFY);
    buf[1].ul64[1] = SCE_GS_XYOFFSET_1;
    SEND_GIF((u_int) buf | DMA_SPR, 2);
    sceGsSyncPath(0, 0);
}

/*
================
kkDispEmoUse

Covers the picture with the feeling's colour, but for a hole around the place kkemo.item_pos, and with rows of its sign, which go to the left and
to the right in turns
================
*/
void kkDispEmoUse(void)
{
    QWdata *buf = (QWdata *) 0x70000000;    // our name
    int i;
    int j;
    APD_PART *part;
    float x;
    float y;
    sceVu0FVECTOR vec;
    sceVu0FVECTOR pos;
    sceVu0IVECTOR ivec;

    kkApplyMatrix(pos, view.ws, kkemo.item_pos);
    pos[0] = pos[0] / pos[3];
    pos[1] = pos[1] / pos[3];

    // the alpha of the picture says how much of what follows is seen: none within item_rad, and more and more up to view.fade at 512
    kkSetAlphaDrawFrame(0, 0);
    buf[0].ul64[0] = SCE_GIF_SET_TAG(3, 0, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul128 = view.frame_a.ul128;
    buf[2].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[2].ul64[1] = SCE_GS_ALPHA_1;
    buf[3].ul64[0] = 0;
    buf[3].ul64[1] = SCE_GS_FBA_1;
    buf[4].ul64[0] = SCE_GIF_SET_TAG(25, 1, 1, SCE_GS_SET_PRIM(4, 1, 0, 0, 1, 0, 0, 0, 0), 0, 4);
    buf[4].ul64[1] = 0xEEEE;
    for (i = 0; i < 25; i++) {
        x = i * 15.0f * DEGREE;
        y = cosf(x);
        x = sinf(x);
        vec[0] = pos[0] + x * 512.0f;
        vec[1] = pos[1] + y * 256.0f;
        vec[2] = pos[0] + x * kkemo.item_rad;
        vec[3] = pos[1] + y * kkemo.item_rad * 0.5f;
        kkFTOI4Vector(ivec, vec);
        buf[i * 4 + 5].ul64[0] = SCE_GS_SET_RGBAQ(0, 0, 0, (int) view.fade, 1);
        buf[i * 4 + 5].ul64[1] = SCE_GS_RGBAQ;
        buf[i * 4 + 6].ul64[0] = SCE_GS_SET_XYZ(ivec[0], ivec[1], 0);
        buf[i * 4 + 6].ul64[1] = SCE_GS_XYZ2;
        buf[i * 4 + 7].ul64[0] = SCE_GS_SET_RGBAQ(0, 0, 0, 0, 1);
        buf[i * 4 + 7].ul64[1] = SCE_GS_RGBAQ;
        buf[i * 4 + 8].ul64[0] = SCE_GS_SET_XYZ(ivec[2], ivec[3], 0);
        buf[i * 4 + 8].ul64[1] = SCE_GS_XYZ2;
    }
    SEND_GIF((u_int) buf | DMA_SPR, 105);
    sceGsSyncPath(0, 0);

    // the colour
    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 0, 0, 0), 0, 6);
    buf[0].ul64[1] = 0xE55EEE;
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul64[0] = SCE_GS_SET_RGBAQ((int) kk_emo[kkemo.item_emo].col[0], (int) kk_emo[kkemo.item_emo].col[1],
            (int) kk_emo[kkemo.item_emo].col[2], (int) view.fade, 1);
    buf[2].ul64[1] = SCE_GS_RGBAQ;
    buf[3].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 1, 1, 0);
    buf[3].ul64[1] = SCE_GS_ALPHA_1;
    kkFTOI4Vector2D(buf[4].ivec, 1792.0f, 1936.0f);
    kkFTOI4Vector2D(buf[5].ivec, 2304.0f, 2160.0f);
    buf[6].ul64[0] = SCE_GS_SET_RGBAQ(0x80, 0x80, 0x80, (int) view.fade, 1);
    buf[6].ul64[1] = SCE_GS_RGBAQ;
    SEND_GIF((u_int) buf | DMA_SPR, 7);
    sceGsSyncPath(0, 0);

    // the signs
    sceGsSetDefLoadImage((sceGsLoadImage *) buf, TEX_CLUT_ADRS, 0, SCE_GS_PSMCT32, 0, 0, 16, 16);
    sceGsExecLoadImage((sceGsLoadImage *) buf, (u_long128 *) kkemo.icon_anm->bmp->addr);
    sceGsSyncPath(0, 0);
    kkTrnsImage8(kkemo.icon_anm);
    part = kkemo.icon_anm->part;
    buf[0].ul64[0] = SCE_GIF_SET_TAG(6, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 1);
    buf[1].ul64[1] = SCE_GS_TEST_1;
    buf[2].ul64[0] = SCE_GS_SET_ALPHA(0, 2, 1, 1, 0);
    buf[2].ul64[1] = SCE_GS_ALPHA_1;
    buf[3].ul64[0] = 0;
    buf[3].ul64[1] = SCE_GS_TEXFLUSH;
    buf[4].ul64[0] = part->tex0;
    buf[4].ul64[1] = SCE_GS_TEX0_1;
    buf[5].ul64[0] = SCE_GS_SET_TEX1(1, 1, 1, 1, 0, 0, 0);
    buf[5].ul64[1] = SCE_GS_TEX1_1;
    buf[6].ul64[0] = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
    buf[6].ul64[1] = SCE_GS_CLAMP_1;
    SEND_GIF((u_int) buf | DMA_SPR, 7);
    sceGsSyncPath(0, 0);

    kkemo.icon_scroll++;
    for (i = 0; i < 11; i++) {
        for (j = 0; j < 11; j++) {
            buf[j * 5].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 4);
            buf[j * 5].ul64[1] = 0x5353;
            if (i & 1) {
                x = j * 56.0f + kkemo.icon_scroll % 56 - 56.0f;
            } else {
                x = j * 56.0f - kkemo.icon_scroll % 56 - 56.0f;
            }
            kkFTOI4Vector2D(buf[j * 5 + 1].ivec, 0.0f, 0.0f);
            kkFTOI4Vector2D(buf[j * 5 + 2].ivec, x + 1792.0f, i * 24.0f + 1936.0f);
            kkFTOI4Vector2D(buf[j * 5 + 3].ivec, 56.0f, 48.0f);
            kkFTOI4Vector2D(buf[j * 5 + 4].ivec, x + 1792.0f + 56.0f, i * 24.0f + 24.0f + 1936.0f);
        }
        SEND_GIF((u_int) buf | DMA_SPR, 55);
        sceGsSyncPath(0, 0);
    }
}

/*
================
kkBackupDrawFrame

Copies the picture that is being drawn to another place in the GS's memory, as a texture
================
*/
void kkBackupDrawFrame(void)
{
    QWdata *buf = (QWdata *) 0x70003000;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(4, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_BITBLTBUF((1 - fr) * 0x700, 8, SCE_GS_PSMCT32, BACKUP_ADRS, 8, SCE_GS_PSMCT32);
    buf[1].ul64[1] = SCE_GS_BITBLTBUF;
    buf[2].ul64[0] = SCE_GS_SET_TRXPOS(0, 0, 0, 0, 0);
    buf[2].ul64[1] = SCE_GS_TRXPOS;
    buf[3].ul64[0] = SCE_GS_SET_TRXREG(512, 224);
    buf[3].ul64[1] = SCE_GS_TRXREG;
    buf[4].ul64[0] = SCE_GS_SET_TRXDIR(2);
    buf[4].ul64[1] = SCE_GS_TRXDIR;
    SEND_GIF((u_int) buf | DMA_SPR, 5);
    sceGsSyncPath(0, 0);
}

/*
================
kkSetAlphaDrawFrame

Gives the whole picture one alpha. With fba 1 all that is drawn later sets its upper bit.
================
*/
void kkSetAlphaDrawFrame(int alpha, int fba)
{
    QWdata *buf = (QWdata *) 0x70003000;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 0, 0, 0, 0, 0, 0, 0), 0, 8);
    buf[0].ul64[1] = 0x55EEEEEE;
    buf[1].ul128 = view.frame_a.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    buf[3].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[3].ul64[1] = SCE_GS_ALPHA_1;
    buf[4].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
    buf[4].ul64[1] = SCE_GS_TEST_1;
    buf[5].ul64[0] = fba;
    buf[5].ul64[1] = SCE_GS_FBA_1;
    buf[6].ul64[0] = SCE_GS_SET_RGBAQ(0, 0, 0, alpha, 1);
    buf[6].ul64[1] = SCE_GS_RGBAQ;
    kkFTOI4Vector2D(buf[7].ivec, 1792.0f, 1936.0f);
    kkFTOI4Vector2D(buf[8].ivec, 2304.0f, 2160.0f);
    SEND_GIF((u_int) buf | DMA_SPR, 9);
    sceGsSyncPath(0, 0);
}

/*
================
kkSetCircleDrawFrameAlpha

Keeps a copy of the picture (kkBackupDrawFrame), and gives the picture an alpha that rises from 0 in its middle to alpha at its edges, for what is
drawn over it next
================
*/
void kkSetCircleDrawFrameAlpha(int alpha)
{
    QWdata *buf = (QWdata *) 0x70000000;
    int i;

    kkBackupDrawFrame();
    kkSetAlphaDrawFrame(alpha, 0);
    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(5, 1, 0, 0, 1, 0, 0, 0, 0), 0, 12);
    buf[0].ul64[1] = 0x555555555E5E;
    buf[1].ul64[0] = SCE_GS_SET_RGBAQ(0, 0, 0, 0, 1);
    buf[1].ul64[1] = SCE_GS_RGBAQ;
    kkFTOI4Vector2D(buf[2].ivec, 2048.0f, 2048.0f);
    buf[3].ul64[0] = SCE_GS_SET_RGBAQ(0, 0, 0, alpha, 1);
    buf[3].ul64[1] = SCE_GS_RGBAQ;
    for (i = 1; i < 10; i++) {
        kkFTOI4Vector2D(buf[i + 3].ivec, sinf(i * 45.0f * DEGREE) * 256.0f + 2048.0f, cosf(i * 45.0f * DEGREE) * 256.0f * 0.4f + 2048.0f);
    }
    SEND_GIF((u_int) buf | DMA_SPR, 13);
    sceGsSyncPath(0, 0);
}

/*
================
kkDeath

The edges of the picture are dark, now more and now less, in turns of four seconds. What makes them dark is the texture of the particles, which moves
over them.
================
*/
void kkDeath(void)
{
    QWdata *buf = (QWdata *) 0x70000000;
    float r;
    float dist;

    r = kkRotation(240, kke.timer);
    kkSetCircleDrawFrameAlpha((int) ((sinf(r) * 32.0f + 40.0f) * kkemo.death_cnt / 128.0f));
    kkSetGsDrawEnv(1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1), SCE_GS_SET_ALPHA(2, 0, 1, 1, 0));

    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 6);
    buf[0].ul64[1] = 0x5353EE;
    buf[1].ul64[0] = SCE_GS_SET_CLAMP(3, 3, 31, 96, 31, 0);
    buf[1].ul64[1] = SCE_GS_CLAMP_1;
    buf[2].ul64[0] = SCE_GS_SET_RGBAQ(0x80, 0x80, 0x80, 0x80, 1);
    buf[2].ul64[1] = SCE_GS_RGBAQ;
    dist = sinf(r) * 32.0f + 32.0f;
    kkFTOI4Vector2D(buf[3].ivec, dist, dist);
    kkFTOI4Vector2D(buf[4].ivec, 1792.0f, 1936.0f);
    kkFTOI4Vector2D(buf[5].ivec, 256.0f - dist, 256.0f - dist);
    kkFTOI4Vector2D(buf[6].ivec, 2304.0f, 2160.0f);
    SEND_GIF((u_int) buf | DMA_SPR, 7);
    sceGsSyncPath(0, 0);
}

/*
================
kkZoomZoom

Draws the picture over itself a little larger and smaller again, more so at its edges
================
*/
void kkZoomZoom(void)
{
    QWdata *buf = (QWdata *) 0x70000000;
    float dist;

    dist = (sinf(kkRotation(120, kke.timer)) * 2.0f + 2.0f) * 2.0f;
    kkSetCircleDrawFrameAlpha(kkemo.zoomzoom_cnt);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(8, 0, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_XYOFFSET(1792 << 4, (1936 << 4) + 8);
    buf[1].ul64[1] = SCE_GS_XYOFFSET_1;
    buf[2].ul128 = view.frame_rgb.ul128;
    buf[3].ul128 = view.zbuf_nw.ul128;
    buf[4].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 1, 1, 0);
    buf[4].ul64[1] = SCE_GS_ALPHA_1;
    buf[5].ul64[0] = 0;
    buf[5].ul64[1] = SCE_GS_TEXFLUSH;
    buf[6].ul64[0] = SCE_GS_SET_TEX0(BACKUP_ADRS, 8, SCE_GS_PSMCT32, 9, 8, 0, 0, 0, 0, 0, 0, 0);
    buf[6].ul64[1] = SCE_GS_TEX0_1;
    buf[7].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[7].ul64[1] = SCE_GS_TEX1_1;
    buf[8].ul64[0] = SCE_GS_SET_RGBAQ(0x80, 0x80, 0x80, kkemo.zoomzoom_cnt, 1);
    buf[8].ul64[1] = SCE_GS_RGBAQ;
    buf[9].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 5);
    buf[9].ul64[1] = 0xE5353;
    kkFTOI4Vector2D(buf[10].ivec, dist, dist * 0.5f);
    kkFTOI4Vector2D(buf[11].ivec, 1792.0f, 1936.0f);
    kkFTOI4Vector2D(buf[12].ivec, 512.0f - dist, 224.0f - dist * 0.5f);
    kkFTOI4Vector2D(buf[13].ivec, 2304.0f, 2160.0f);
    buf[14].ul64[0] = SCE_GS_SET_XYOFFSET((int) view.de->xyoffset1.OFX, (int) view.de->xyoffset1.OFY);
    buf[14].ul64[1] = SCE_GS_XYOFFSET_1;
    SEND_GIF((u_int) buf | DMA_SPR, 15);
    sceGsSyncPath(0, 0);
}

/*
================
kkGuruGuru

Draws the picture over itself, moved in a circle, more so at its edges
================
*/
void kkGuruGuru(void)
{
    QWdata *buf = (QWdata *) 0x70000000;
    float r;

    r = kkRotation(120, kke.timer);
    kkSetCircleDrawFrameAlpha(kkemo.guruguru_cnt);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(8, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_XYOFFSET(1792 << 4, (1936 << 4) + 8);
    buf[1].ul64[1] = SCE_GS_XYOFFSET_1;
    buf[2].ul128 = view.frame_rgb.ul128;
    buf[3].ul128 = view.zbuf_nw.ul128;
    buf[4].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 1, 1, 0);
    buf[4].ul64[1] = SCE_GS_ALPHA_1;
    buf[5].ul64[0] = 0;
    buf[5].ul64[1] = SCE_GS_TEXFLUSH;
    buf[6].ul64[0] = SCE_GS_SET_TEX0(BACKUP_ADRS, 8, SCE_GS_PSMCT32, 9, 8, 0, 0, 0, 0, 0, 0, 0);
    buf[6].ul64[1] = SCE_GS_TEX0_1;
    buf[7].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 0, 0, 0, 0);
    buf[7].ul64[1] = SCE_GS_TEX1_1;
    buf[8].ul64[0] = SCE_GS_SET_RGBAQ(0x80, 0x80, 0x80, kkemo.guruguru_cnt, 1);
    buf[8].ul64[1] = SCE_GS_RGBAQ;
    buf[9].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 5);
    buf[9].ul64[1] = 0xE5353;
    kkFTOI4Vector2D(buf[10].ivec, sinf(r) * 4.0f + 4.0f, cosf(r) * 2.0f + 2.0f);
    kkFTOI4Vector2D(buf[11].ivec, 1792.0f, 1936.0f);
    kkFTOI4Vector2D(buf[12].ivec, sinf(r) * 4.0f + 512.0f - 4.0f, cosf(r) * 2.0f + 224.0f - 2.0f);
    kkFTOI4Vector2D(buf[13].ivec, 2304.0f, 2160.0f);
    buf[14].ul64[0] = SCE_GS_SET_XYOFFSET((int) view.de->xyoffset1.OFX, (int) view.de->xyoffset1.OFY);
    buf[14].ul64[1] = SCE_GS_XYOFFSET_1;
    SEND_GIF((u_int) buf | DMA_SPR, 15);
    sceGsSyncPath(0, 0);
}

/*
================
kkExecWaterWorld

What the player does to the water and to the ground: splashes, when a step meets the water and when the player falls into it, bubbles and spray, and
the traces that the player leaves at the beach, on sand and on snow
================
*/
void kkExecWaterWorld(void)
{
    int i;
    int n;
    sceVu0FVECTOR pos;
    sceVu0FVECTOR pos2;
    float h;
    float rot;
    float rad;

    // below 0: the player stands in the water. y grows downwards
    h = kkGetWaterY(pGameWork->pactPlayer->pos) - kkGetY(pGameWork->pactPlayer->pos);
    if (h < 0.0f) {
        if (pGameWork->pactPlayer->anm->trig_code != -1 && pGameWork->p_condition.health != HEALTH_SWIMS) {
            kkCopyVector(pos, pGameWork->pactPlayer->pos);
            pos[1] = kkGetWaterY(pGameWork->pactPlayer->pos);
            pos[2] = -pos[2];
            n = (int) (-h / 10.0f);
            n = 4 - (n < 0 ? 0 : n > 4 ? 4 : n);
            for (i = 0; i < n; i++) {
                rot = pGameWork->p_direction + KK_PI / 2.0f + (kk_rand() % 91 - 45) * DEGREE;
                rad = -(float) (kk_rand() % 129 + 64) * 0.01f;
                kkSetSplash(pos, sinf(rot) * rad, (kk_rand() % 129 + 384) * -0.01f, cosf(rot) * rad, 0.3f);
            }
        }
        if (pGameWork->p_condition.health == HEALTH_SWIMS && kke.health != HEALTH_SWIMS) {
            kkCopyVector(pos, pGameWork->pactPlayer->pos);
            pos[1] = kkGetWaterY(pos) + 8.0f;
            for (i = 0; i < 16; i++) {
                sceVu0CopyVector(pos2, pos);
                pos2[0] += kk_rand() % 17 - 8;
                pos2[2] = -pos2[2] + (kk_rand() % 17 - 8);
                kkSetSplash(pos2, (kk_rand() % 385 - 192) * 0.01f, (kk_rand() % 385 + 384) * -0.01f, (kk_rand() % 385 - 192) * 0.01f, 0.3f);
            }
        }
        if ((kke.timer & 0xF) == 0) {
            if (pGameWork->p_condition.health == HEALTH_SWIMS) {
                kkCopyVector(pos, pGameWork->pactPlayer->pos);
                pos[1] -= 16.0f;
                pos[2] = -pos[2];
                kkSetBubble(pos, (kk_rand() % 129 + 64) * 0.01f);
                kkSetBubble(pos, (kk_rand() % 129 + 64) * 0.01f);
                kkCopyVector(pos, pGameWork->pactPlayer->pos);
                pos[1] = kkGetWaterY(pos);
                pos[2] = -pos[2] - 8.0f;
                kkSetSpray(pos, 16.0f);
            } else {
                kkCopyVector(pos, pGameWork->pactPlayer->pos);
                pos[1] = kkGetWaterY(pos);
                pos[2] = -pos[2] - 8.0f;
                kkSetSpray(pos, 16.0f);
            }
        }
    }

    if (pGameWork->pactPlayer->anm->trig_code != -1) {
        if ((!kkGetWaterType(pGameWork->pactPlayer->pos) && h - kke.wave < kke.wave_height) || h < 0.0f) {
            kkSetTrack(pGameWork->pactPlayer->pos, pGameWork->p_direction);
        } else {
            int bank;                     // our name

            bank = kkGetFieldTexBank(pGameWork->pactPlayer->pos[0], pGameWork->pactPlayer->pos[2]);
            switch (bank) {
            case 156:    // sand
            case 157:
            case 169:
            case 167:    // snow
            case 168:
            case 190:
            case 191:
            case 192:
                kkSetTrack(pGameWork->pactPlayer->pos, pGameWork->p_direction);
                break;
            }
        }
    }
}

/*
================
kkEcexHaze

Fog comes from outside the picture as long as EFFECT_HAZE is on. haze_fade goes up to 64 meanwhile, and then down to 0.
================
*/
void kkEcexHaze(void)
{
    sceVu0FVECTOR col = { 128.0f, 128.0f, 128.0f, 128.0f };
    sceVu0FVECTOR pos;
    float r;

    if (pGameWork->effect_flg & EFFECT_HAZE) {
        if (kke.timer & 1) {
            pos[2] = 0.0f;
            r = kk_rand() % 361 - 180;
            r *= DEGREE;
            pos[0] = sinf(r) * 374.0f + 256.0f;
            pos[1] = cosf(r) * 374.0f * 0.4f + 112.0f;
            kkSetHaze(pos, col, kke.haze_life, kke.haze_size, kke.haze_add);
        }
        kke.haze_fade += 0.5f;
        if (kke.haze_fade > 64.0f) {
            kke.haze_fade = 64.0f;
        }
    } else {
        kke.haze_fade -= 0.5f;
        if (kke.haze_fade < 0.0f) {
            kke.haze_fade = 0.0f;
        }
    }
}

/*
================
kkExecUmbrella

Below the umbrella, and behind it, the rain ends at the umbrella: KK_FIELD_POLY.rain is the height where the drops over a square of the field stop
================
*/
void kkExecUmbrella(void)
{
    int lx;
    int lz;
    KK_FIELD_POLY *poly;

    for (lx = 1; lx < 31; lx++) {
        for (lz = 1; lz < 15; lz++) {
            poly = &kkf->poly[lx][lz];
            if (kke.umbrella_pos[0] - kke.umbrella_scale < poly->ver[0][0] && poly->ver[0][0] < kke.umbrella_pos[0] + kke.umbrella_scale) {
                if (poly->ver[0][2] < kke.umbrella_pos[2] + kke.umbrella_scale &&
                        kke.umbrella_pos[2] - kke.umbrella_scale * 8.0f < poly->ver[0][2]) {
                    poly->rain = kke.umbrella_pos[1] + (poly->ver[0][2] - kke.umbrella_pos[2]) * 0.5f;
                }
            }
        }
    }
}

/*
================
kkExecTexBankEffect

The weather that belongs to the ground where the camera looks: sandstorms over sand, snow over snow, and on all other ground rain, if EFFECT_RAIN is
on. Sandstorms come one after the other, each from two to six seconds long.
================
*/
void kkExecTexBankEffect(void)
{
    int bank;                             // our name

    bank = kkGetFieldTexBank(view.tpos[0], view.tpos[2]);
    switch (bank) {
    case 156:    // sand
    case 157:
    case 169:
        kke.flg |= KKE_ON_SAND;
        if ((kke.flg & KKE_SANDSTORM) == 0) {
            kke.flg |= KKE_SANDSTORM;
            kke.sand_span = kk_rand() % 241 + 120;
            kke.sand_time = 0;
            kke.sand_max = kk_rand() % 97 + 32;
        }
        if (kke.flg & KKE_RAIN) {
            kke.rain_fade -= 1.0f;
            if (kke.rain_fade < 0.0f) {
                kke.flg &= ~KKE_RAIN;
                kke.rain_fade = 0.0f;
            }
            rain_vu1.envhead.col[1][3] = kke.rain_fade;
        }
        break;
    case 167:    // snow
    case 168:
    case 190:
    case 191:
    case 192:
        kke.flg &= ~KKE_ON_SAND;
        if ((kke.timer & 3) == 0) {
            kkSetSnow(view.tpos);
        }
        if (kke.flg & KKE_RAIN) {
            kke.rain_fade -= 1.0f;
            if (kke.rain_fade < 0.0f) {
                kke.flg &= ~KKE_RAIN;
                kke.rain_fade = 0.0f;
            }
            rain_vu1.envhead.col[1][3] = kke.rain_fade;
        }
        break;
    default:
        kke.flg &= ~KKE_ON_SAND;
        if (pGameWork->effect_flg & EFFECT_RAIN) {
            kke.flg |= KKE_RAIN;
            if (kke.rain_fade > rain_level) {
                kke.rain_fade -= 0.5f;
            } else {
                kke.rain_fade += 0.5f;
            }
            kke.rain_fade = kke.rain_fade < 0.0f ? 0.0f : kke.rain_fade > 32.0f ? 32.0f : kke.rain_fade;
            rain_vu1.envhead.col[1][3] = kke.rain_fade;
        } else if (kke.flg & KKE_RAIN) {
            kke.rain_fade -= 1.0f;
            if (kke.rain_fade < 0.0f) {
                kke.flg &= ~KKE_RAIN;
                kke.rain_fade = 0.0f;
            }
            rain_vu1.envhead.col[1][3] = kke.rain_fade;
        }
        break;
    }

    if (kke.flg & KKE_SANDSTORM) {
        kke.sand_fade = kkSpline3(0.0f, kke.sand_max, kke.sand_span, kke.sand_time);
        if (++kke.sand_time >= kke.sand_span) {
            if (kke.flg & KKE_ON_SAND) {
                kke.sand_span = kk_rand() % 241 + 120;
                kke.sand_time = 0;
                kke.sand_max = kk_rand() % 97 + 32;
            } else {
                kke.flg &= ~KKE_SANDSTORM;
            }
        }
    }
}

/*
================
kkExecThunderFade

Lightning: the light comes as long as EFFECT_THUNDER is on, which ends by itself, and goes away. The picture becomes dark with EFFECT_FADE, and bright
again without it.
================
*/
void kkExecThunderFade(void)
{
    if (pGameWork->effect_flg & EFFECT_THUNDER) {
        kke.flg |= KKE_THUNDER;
        kke.thunder_fade += kke.thunder_add;
        if (kke.thunder_fade > 1.0f) {
            pGameWork->effect_flg &= ~EFFECT_THUNDER;
            kke.thunder_fade = 1.0f;
        }
    } else if (kke.flg & KKE_THUNDER) {
        kke.thunder_fade -= kke.thunder_sub;
        if (kke.thunder_fade < 0.0f) {
            kke.flg &= ~KKE_THUNDER;
            kke.thunder_fade = 0.0f;
        }
    }

    if (pGameWork->effect_flg & EFFECT_FADE) {
        kke.flg |= KKE_FADE;
        kke.fade_col[3] += kke.fade_add;
        if (kke.fade_col[3] > 128.0f) {
            kke.fade_col[3] = 128.0f;
        }
    } else if (kke.flg & KKE_FADE) {
        kke.fade_col[3] -= kke.fade_add;
        if (kke.fade_col[3] < 0.0f) {
            kke.flg &= ~KKE_FADE;
            kke.fade_col[3] = 0.0f;
        }
    }
}

/*
================
kkDrawCloud

Clouds over the whole picture: 8 rows of 9 squares with the same texture, which turn and sway. The rows further down are larger and brighter. While a
row is on its way to vector unit 1, the next one is made in the other half of the scratchpad.
================
*/
void kkDrawCloud(float alpha)
{
    kkVu1TexObj *objhead[2] = { (kkVu1TexObj *) 0x70000000, (kkVu1TexObj *) 0x70002000 };
    kkVu1TexObj *current;
    int lx;
    int ly;
    int ab;
    float shake;
    float x;
    QWdata *buf = (QWdata *) 0x70002000;
    sceVu0FVECTOR pos;
    sceVu0FMATRIX m0;
    sceVu0FMATRIX m1;
    kkVu1TexObj cloud_obj;
    sceGsDrawEnv1 *de;
    static float shake_cnt = 0.0f;
    static float rot = -KK_PI;

    de = fr ? &db.draw1 : &db.draw0;
    pos[2] = 0.0f;
    pos[3] = 1.0f;

    kkSetVu1Env();
    SEND_VIF1((u_int) &tex_env);
    sceGsSyncPath(0, 0);

    kkSetTexObj(&cloud_obj, 0, SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 1), SCE_GS_SET_ALPHA(0, 1, 0, 1, 0));
    kkSetTexObjST(&cloud_obj, 97.0f, 33.0f, 30.0f, 30.0f);
    kkSetTexObjRGBL(&cloud_obj, 128.0f, 128.0f, 128.0f, 0.0f);

    shake_cnt += 0.2f;
    if (shake_cnt > 360.0f) {
        shake_cnt -= 360.0f;
    }
    rot += 0.002f;
    if (rot > KK_PI) {
        rot -= KK_PI * 2.0f;
    }
    kkUnitMatrix(m0);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(6, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = de->frame1.FBP | de->frame1.FBW << 16 | de->frame1.PSM << 24 | 0xFF000000L << 32;
    buf[1].ul64[1] = SCE_GS_FRAME_1;
    buf[2].ul64[0] = de->zbuf1.ZBP | de->zbuf1.PSM << 24 | 1L << 32;
    buf[2].ul64[1] = SCE_GS_ZBUF_1;
    buf[3].ul64[0] = 0;
    buf[3].ul64[1] = SCE_GS_FBA_1;
    buf[4].ul64[0] = 0;
    buf[4].ul64[1] = SCE_GS_TEXFLUSH;
    buf[5].ul64[0] = SCE_GS_SET_TEX0(PARTICLE_TEX_ADRS, 2, SCE_GS_PSMT8, 7, 8, 1, 0, PARTICLE_TEX_ADRS, SCE_GS_PSMCT32, 0, 0, 1);
    buf[5].ul64[1] = SCE_GS_TEX0_1;
    buf[6].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[6].ul64[1] = SCE_GS_TEX1_1;
    SEND_GIF((u_int) buf | DMA_SPR, 7);

    for (ly = 0, ab = 0, current = objhead[ab]; ly < 8; ly++) {
        for (lx = 0; lx < 9; lx++) {
            *current = cloud_obj;
            current->col[3] = alpha / kkSpline(4.0f, 1.0f, 7.0f, ly);
            current->Vifend.ui32[0] = SCE_VIF1_SET_MSCALF((u_int) VU1_SCR_PARTICLE_MAIN >> 3, 0);
            x = kkSpline(64.0f, 128.0f, 7.0f, ly);
            pos[0] = 256.0f - x * 4.0f + lx * x;
            pos[1] = ly * kkSpline(16.0f, 32.0f, 7.0f, ly);
            shake = ((int) (pos[0] * 1.5f + pos[1] + shake_cnt) % 360 - 180) * DEGREE;
            pos[0] += sinf(sinf(shake) * KK_PI) * kkSpline(8.0f, 16.0f, 7.0f, ly);
            pos[1] += cosf(cosf(shake) * KK_PI) * kkSpline(4.0f, 8.0f, 7.0f, ly);
            kkScaleMatrix(current->mat, x);
            current->mat[1][1] *= 0.5f;
            sceVu0RotMatrixZ(m1, m0, rot);
            kkMulMatrix(current->mat, current->mat, m1);
            kkTransMatrix(current->mat, pos);
            current++;
        }
        current->dmatag.ul128 = 0;
        current->dmatag.ui32[0] = 0x70000000;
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
kkSplineDemoPos

A step on the curve from pos_tbl[1] to pos_tbl[2], with the points in front of them and behind them (a Catmull-Rom spline). time counts the pictures,
up to span.
================
*/
void kkSplineDemoPos(float *pos, float (*pos_tbl)[2], float span, float *time)
{
    float a;
    float b;
    float r0;
    float r1;
    float r2;
    float r3;
    float t1;
    float t2;
    float t3;
    int i;

    if (span <= 0.0f) {
        span = 1.0f;
    }
    if (*time > span) {
        *time = span;
    }
    for (i = 0; i < 2; i++) {
        r0 = pos_tbl[1][i];
        r1 = pos_tbl[2][i];
        r2 = ((r1 - r0) * span + (r0 - pos_tbl[0][i]) * span) / (span * 2.0f);
        r3 = ((pos_tbl[3][i] - r1) * span + (r1 - r0) * span) / (span * 2.0f);
        a = r0 * 2.0f - r1 * 2.0f + r2 + r3;
        b = r0 * -3.0f + r1 * 3.0f - r2 * 2.0f - r3;
        t1 = *time / span;
        t2 = t1 * t1;
        t3 = t2 * t1;
        pos[i] = a * t3 + b * t2 + r2 * t1 + r0;
    }
    *time += 1.0f;
    if (*time > span) {
        *time = span;
    }
}

/*
================
kkInitMegaDemo
================
*/
void kkInitMegaDemo(void)
{
    int j;
    int i;
    int dx;
    int dy;
    sceVu0FVECTOR tmp;

    kk_md.pc_pos[0] = 256.0f;
    kk_md.pc_pos[1] = 112.0f;

    for (dy = 0, i = 0; dy < 13; dy++) {
        for (dx = 0; dx < 15; dx++, i++) {
            demo_leaf[i].pos[0] = dx * 40.0f;
            demo_leaf[i].pos[1] = dy * 20.0f;
            demo_leaf[i].pos[2] = kk_rand() % 129;
            demo_leaf[i].pos[3] = 1.0f;
            demo_leaf[i].rot = (kk_rand() % 361 - 180) * DEGREE;
            demo_leaf[i].type = kk_rand() % 4;
        }
    }
    // the darkest places first
    for (dy = 0; dy < 195; dy++) {
        for (dx = 0; dx < 194 - dy; dx++) {
            if (demo_leaf[dx].pos[2] > demo_leaf[dx + 1].pos[2]) {
                kkCopyVector(tmp, demo_leaf[dx].pos);
                kkCopyVector(demo_leaf[dx].pos, demo_leaf[dx + 1].pos);
                kkCopyVector(demo_leaf[dx + 1].pos, tmp);
            }
        }
    }

    for (i = 0; i < 32; i++) {
        demo_score[i].cnt = demo_score[i].score = 0;
    }

    for (j = 0; j < 4; j++) {
        for (i = 0; i < 3; i++) {
            kk_md.npc_root[i][0] = kk_md.npc_root[i + 1][0];
            kk_md.npc_root[i][1] = kk_md.npc_root[i + 1][1];
        }
        kk_md.npc_root[3][0] = kk_rand() % 513;
        kk_md.npc_root[3][1] = kk_rand() % 225;
    }
    kk_md.npc_span = kk_rand() % 61 + 60;
    kk_md.npc_time = 0.0f;
    kkSplineDemoPos(kk_md.npc_pos, kk_md.npc_root, kk_md.npc_span, &kk_md.npc_time);

    kk_md.total_score.score = 0;
    kk_md.score_wait = 0;
}

/*
================
kkSetDemoScore

Points for the player, which stay at their place for two seconds
================
*/
void kkSetDemoScore(int score, float x, float y)
{
    int i;

    for (i = 0; i < 32; i++) {
        if (demo_score[i].cnt == 0) {
            kk_md.total_score.score += score;
            demo_score[i].score = score;
            demo_score[i].cnt = 120;
            demo_score[i].x = x;
            demo_score[i].y = y;
            return;
        }
    }
}

/*
================
kkDispDemoFont

A figure, or another letter from the row of moji_tex. x, y is its middle.
================
*/
void kkDispDemoFont(float x, float y, int num, float alpha)
{
    QWdata *buf = (QWdata *) 0x70000000;
    float u;
    float v;

    u = num % 8 * 16.0f + 1.0f;
    v = num / 8 * 16.0f + 1.0f;
    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 5);
    buf[0].ul64[1] = 0x53531;
    buf[1].ui32[0] = buf[1].ui32[1] = buf[1].ui32[2] = 128;
    buf[1].ui32[3] = (int) alpha;
    kkFTOI4Vector2D(buf[2].ivec, u, v);
    kkFTOI4Vector2D(buf[3].ivec, x + 1792.0f - 16.0f, y + 1936.0f - 8.0f);
    kkFTOI4Vector2D(buf[4].ivec, u + 14.0f, v + 14.0f);
    kkFTOI4Vector2D(buf[5].ivec, x + 1792.0f + 16.0f, y + 1936.0f + 8.0f);
    SEND_GIF((u_int) buf | DMA_SPR, 6);
    sceGsSyncPath(0, 0);
}

/*
================
kkDispDemoScore

A number of points, which sways, and a sign behind it
================
*/
void kkDispDemoScore(KK_DEMO_SCORE *score, float alpha)
{
    char buff[16];
    char *str;
    float x;
    float y;

    sprintf(buff, "%d", score->score);
    x = score->x;
    y = score->y + sinf(kkRotation(60, score->cnt)) * 12.0f;
    str = buff;
    while (*str) {
        if (*str >= '0' && *str <= '9') {
            kkDispDemoFont(x, y, *str - '0', alpha);
            x += 30.0f;
        }
        str++;
    }
    kkDispDemoFont(x + 8.0f, y + 4.0f, 15, alpha);
}

/*
================
kkMegaDemo

The field of leaves behind the title. The player moves an invisible point with the left stick, and another one wanders about by itself: leaves near
one of them turn, and when the two meet there are points. alpha is 0 to 128: so many of the leaves are there, and from 96 on the game runs.
================
*/
void kkMegaDemo(float alpha)
{
    QWdata *buf = (QWdata *) 0x70000000;    // our name
    float px;
    float py;
    float vx;
    float vy;
    float rot;
    sceVu0FVECTOR scale;
    sceVu0FMATRIX m0;
    sceVu0FMATRIX m1;
    int i;
    int n;
    int dx;
    int dy;
    sceGsDrawEnv1 *de;

    de = fr ? &db.draw1 : &db.draw0;

    // palettes, and behind each its picture. The pictures lie where the depths are at other times
    sceGsSetDefLoadImage((sceGsLoadImage *) buf, LEAF_CLUT_ADRS, 1, SCE_GS_PSMCT32, 0, 0, 16, 16);
    sceGsExecLoadImage((sceGsLoadImage *) buf, (u_long128 *) loadleaf_tex);
    sceGsSyncPath(0, 0);
    sceGsSetDefLoadImage((sceGsLoadImage *) buf, de->zbuf1.ZBP * 32, 2, SCE_GS_PSMT8, 0, 0, 128, 128);
    sceGsExecLoadImage((sceGsLoadImage *) buf, (u_long128 *) &loadleaf_tex[256]);
    sceGsSyncPath(0, 0);
    sceGsSetDefLoadImage((sceGsLoadImage *) buf, FIGURE_CLUT_ADRS, 1, SCE_GS_PSMCT32, 0, 0, 16, 16);
    sceGsExecLoadImage((sceGsLoadImage *) buf, (u_long128 *) moji_tex);
    sceGsSyncPath(0, 0);
    sceGsSetDefLoadImage((sceGsLoadImage *) buf, de->zbuf1.ZBP * 32 + 512, 2, SCE_GS_PSMT8, 0, 0, 128, 32);
    sceGsExecLoadImage((sceGsLoadImage *) buf, (u_long128 *) &moji_tex[256]);
    sceGsSyncPath(0, 0);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(8, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = de->frame1.FBP | de->frame1.FBW << 16 | de->frame1.PSM << 24;
    buf[1].ul64[1] = SCE_GS_FRAME_1;
    buf[2].ul64[0] = de->zbuf1.ZBP | de->zbuf1.PSM << 24 | 1L << 32;
    buf[2].ul64[1] = SCE_GS_ZBUF_1;
    buf[3].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
    buf[3].ul64[1] = SCE_GS_TEST_1;
    buf[4].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[4].ul64[1] = SCE_GS_ALPHA_1;
    buf[5].ul64[0] = SCE_GS_SET_XYOFFSET(1792 << 4, (1936 << 4) + 8);
    buf[5].ul64[1] = SCE_GS_XYOFFSET_1;
    buf[6].ul64[0] = 0;
    buf[6].ul64[1] = SCE_GS_TEXFLUSH;
    buf[7].ul64[0] = SCE_GS_SET_TEX0(de->zbuf1.ZBP * 32, 2, SCE_GS_PSMT8, 7, 7, 1, 0, LEAF_CLUT_ADRS, SCE_GS_PSMCT32, 0, 0, 1);
    buf[7].ul64[1] = SCE_GS_TEX0_1;
    buf[8].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[8].ul64[1] = SCE_GS_TEX1_1;
    SEND_GIF((u_int) buf | DMA_SPR, 9);

    if (demo_leaf_flg) {
        demo_leaf_flg = 0;
        kkInitMegaDemo();
    }

    if (alpha >= 96.0f) {
        if (kk_md.npc_time == kk_md.npc_span) {
            for (i = 0; i < 3; i++) {
                kk_md.npc_root[i][0] = kk_md.npc_root[i + 1][0];
                kk_md.npc_root[i][1] = kk_md.npc_root[i + 1][1];
            }
            kk_md.npc_root[3][0] = kk_rand() % 513;
            kk_md.npc_root[3][1] = kk_rand() % 225;
            kk_md.npc_span = kk_rand() % 61 + 60;
            kk_md.npc_time = 0.0f;
        }
        kkSplineDemoPos(kk_md.npc_pos, kk_md.npc_root, kk_md.npc_span, &kk_md.npc_time);

        dx = system_data.PadStickLX;
        dy = system_data.PadStickLY;
        vx = dx;
        vy = dy;
        if (abs(dx) > 16) {
            kk_md.pc_pos[0] += vx / 32.0f;
            if (kk_md.pc_pos[0] < 0.0f) {
                kk_md.pc_pos[0] = 0.0f;
            } else if (kk_md.pc_pos[0] > 512.0f) {
                kk_md.pc_pos[0] = 512.0f;
            }
        }
        if (abs(dy) > 16) {
            kk_md.pc_pos[1] += vy / 64.0f;
            if (kk_md.pc_pos[1] < 0.0f) {
                kk_md.pc_pos[1] = 0.0f;
            } else if (kk_md.pc_pos[1] > 224.0f) {
                kk_md.pc_pos[1] = 224.0f;
            }
        }

        if (kk_md.score_wait == 0) {
            px = kk_md.npc_pos[0] - kk_md.pc_pos[0];
            py = (kk_md.npc_pos[1] - kk_md.pc_pos[1]) * 2.0f;
            if (px * px + py * py < 64.0f * 64.0f) {
                kkSetDemoScore((int) (65.0f - sqrtf(px * px + py * py)), (kk_md.pc_pos[0] + kk_md.npc_pos[0]) / 2.0f,
                        (kk_md.pc_pos[1] + kk_md.npc_pos[1]) / 2.0f);
                kk_md.score_wait = 10;
            }
        } else {
            kk_md.score_wait--;
            if (kk_md.score_wait < 0) {
                kk_md.score_wait = 0;
            }
        }
    }

    n = (int) (alpha * (195.0f / 128.0f));
    for (dy = 0, i = 0; dy < 13 && i < n; dy++) {
        for (dx = 0; dx < 15 && i < n; dx++, i++) {
            px = demo_leaf[i].pos[0] - kk_md.pc_pos[0];
            py = (demo_leaf[i].pos[1] - kk_md.pc_pos[1]) * 2.0f;
            if (px * px + py * py < 64.0f * 64.0f) {
                rot = demo_leaf[i].rot + (64.0f - sqrtf(px * px + py * py)) * DEGREE;
                if (rot > KK_PI) {
                    rot -= KK_PI * 2.0f;
                }
            } else {
                rot = demo_leaf[i].rot;
            }
            px = demo_leaf[i].pos[0] - kk_md.npc_pos[0];
            py = (demo_leaf[i].pos[1] - kk_md.npc_pos[1]) * 2.0f;
            if (px * px + py * py < 64.0f * 64.0f) {
                rot -= (64.0f - sqrtf(px * px + py * py)) * DEGREE;
                if (rot < -KK_PI) {
                    rot += KK_PI * 2.0f;
                }
            }

            kkUnitMatrix(m1);
            scale[0] = scale[1] = scale[2] = 1.5f;
            kkScaleMatrixVector(m0, scale);
            m0[1][1] *= 0.5f;
            sceVu0RotMatrixZ(m1, m1, rot);
            kkMulMatrix(m1, m0, m1);
            m1[3][0] += demo_leaf[i].pos[0];
            m1[3][1] += demo_leaf[i].pos[1];

            buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 0, 1, 0, 1, 0, 1, 0, 0), 0, 9);
            buf[0].ul64[1] = 0x535353531;
            buf[1].ui32[0] = buf[1].ui32[1] = buf[1].ui32[2] = (int) (demo_leaf[i].pos[2] * 0.5f + 63.0f);
            buf[1].ui32[3] = 128;
            // For each of the four corners: its place in the texture, and m1 * ver + (1792, 1936, 0, 0), both as numbers with four bits behind
            // the point. In vector unit 0, as kkApplyMatrix and kkFTOI4Vector do it, but without storing anything in between. The text doesn't
            // use $5, but it stands in the list of changed registers: the original keeps clear of that register, too
            __asm__(
                    "lqc2 $vf1, 0(%5)\n"
                    "lqc2 $vf2, 0x10(%5)\n"
                    "lqc2 $vf3, 0x20(%5)\n"
                    "lqc2 $vf4, 0x30(%5)\n"
                    "mfc1 $4, %3\n"
                    "qmtc2 $4, $vf5\n"
                    "mfc1 $4, %4\n"
                    "qmtc2 $4, $vf6\n"
                    "li $4, 4\n"
                    "1:\n"
                    "lqc2 $vf7, 0(%1)\n"
                    "lqc2 $vf10, 0(%2)\n"
                    "addi %1, %1, 0x10\n"
                    "addi %2, %2, 0x10\n"
                    "vmulax.xyzw ACC, $vf1, $vf7x\n"
                    "vmadday.xyzw ACC, $vf2, $vf7y\n"
                    "vmaddaz.xyzw ACC, $vf3, $vf7z\n"
                    "vmaddw.xyzw $vf8, $vf4, $vf7w\n"
                    "vaddx.x $vf8, $vf8, $vf5x\n"
                    "vaddx.y $vf8, $vf8, $vf6x\n"
                    "vftoi4.xyzw $vf9, $vf8\n"
                    "vftoi4.xyzw $vf10, $vf10\n"
                    "sqc2 $vf10, 0(%0)\n"
                    "sqc2 $vf9, 0x10(%0)\n"
                    "addi %0, %0, 0x20\n"
                    "addi $4, $4, -1\n"
                    "bne $0, $4, 1b\n"
                    : : "r"(&buf[2]), "r"(demo_leaf_dat[demo_leaf[i].type].ver), "r"(demo_leaf_dat[demo_leaf[i].type].tex),
                    "f"(1792.0f), "f"(1936.0f), "r"(m1) : "$4", "$5");
            SEND_GIF((u_int) buf | DMA_SPR, 10);
            sceGsSyncPath(0, 0);
        }
    }

    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_XYOFFSET((int) de->xyoffset1.OFX, (int) de->xyoffset1.OFY);
    buf[1].ul64[1] = SCE_GS_XYOFFSET_1;
    SEND_GIF((u_int) buf | DMA_SPR, 2);
    sceGsSyncPath(0, 0);
}
