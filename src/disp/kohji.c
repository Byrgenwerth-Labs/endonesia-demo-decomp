// kohji.c -- the camera, the light, the fog, the sky, and the animated pictures (APD_WORK) before they are drawn
//
// In the places of the camera and the light z has the other sign than in those of the actors: view.pos is (x, y, -z).

#include "common.h"
#include "../disp/inline.h"

#define FADE_STEP (128.0f / 60.0f)        // from nothing to 128 in a second
#define OBJ_MIRROR 0x1                    // PATTERN_OBJ.flg: left and right change places
#define OBJ_UPSIDE_DOWN 0x2

static u_int r_next = 1;

/*
================
kkSetVector
================
*/
void kkSetVector(float *vec, float x, float y, float z, float w)
{
    vec[0] = x;
    vec[1] = y;
    vec[2] = z;
    vec[3] = w;
}

/*
================
kkSetFogColor
================
*/
void kkSetFogColor(KK_FOG_ALPHA *kkfa, int r, int g, int b)
{
    kkfa->r = r;
    kkfa->g = g;
    kkfa->b = b;
}

/*
================
kkSetFog

The fog has the value max at the distance near and min at the distance far. The GS takes 255 for no fog.
================
*/
void kkSetFog(KK_FOG_ALPHA *kkfa, float min, float max, float near, float far)
{
    kkfa->f_min = min;
    kkfa->f_max = max;
    kkfa->f_near = near;
    kkfa->f_far = far;
}

/*
================
kkSetAlpha

The same as kkSetFog for how much can be seen through things: 128 is solid
================
*/
void kkSetAlpha(KK_FOG_ALPHA *kkfa, float min, float max, float near, float far)
{
    kkfa->a_min = min;
    kkfa->a_max = max;
    kkfa->a_near = near;
    kkfa->a_far = far;
}

/*
================
kkCalcFogAlpha

Tells the GS the colour of the fog, and works out the factors with which vector unit 1 gets the fog and the alpha from a distance: a + b / distance
================
*/
void kkCalcFogAlpha(KK_FOG_ALPHA *kkfa)
{
    QWdata *buf = (QWdata *) 0x70000000;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_FOGCOL(kkfa->r, kkfa->g, kkfa->b);
    buf[1].ul64[1] = SCE_GS_FOGCOL;
    sceDmaSendN(dmaGif, (void *) ((u_int) buf | DMA_SPR), 2);

    kkfa->k[0][3] = ((kkfa->f_min - kkfa->f_max) * (kkfa->f_far + kkfa->f_near) / (kkfa->f_far - kkfa->f_near) + (kkfa->f_min + kkfa->f_max)) * 0.5f;
    kkfa->k[1][3] = kkfa->f_far * kkfa->f_near * (kkfa->f_max - kkfa->f_min) / (kkfa->f_far - kkfa->f_near);
    kkfa->k[2][3] = ((kkfa->a_min - kkfa->a_max) * (kkfa->a_far + kkfa->a_near) / (kkfa->a_far - kkfa->a_near) + (kkfa->a_min + kkfa->a_max)) * 0.5f;
    kkfa->k[3][3] = kkfa->a_far * kkfa->a_near * (kkfa->a_max - kkfa->a_min) / (kkfa->a_far - kkfa->a_near);

    sceGsSyncPath(0, 0);
}

/*
================
kkSetShadow

Prepares the picture in which the shadows of the actors are drawn. addr is its place in the GS's memory. The shadows are seen from straight in front.
================
*/
void kkSetShadow(KK_SHADOW *kks, int w, int h, int addr)
{
    kks->wh[0] = w;
    kks->wh[1] = h;

    kks->col[0][0] = 128.0f;
    kks->col[0][1] = 128.0f;
    kks->col[0][2] = 128.0f;
    kks->col[0][3] = 0.0f;
    kks->col[1][0] = 128.0f;
    kks->col[1][1] = 128.0f;
    kks->col[1][2] = 128.0f;
    kks->col[1][3] = 0.0f;
    kks->col[2][0] = 128.0f;
    kks->col[2][1] = 128.0f;
    kks->col[2][2] = 128.0f;
    kks->col[2][3] = 0.0f;
    kks->col[3][0] = 128.0f;
    kks->col[3][1] = 128.0f;
    kks->col[3][2] = 128.0f;
    kks->col[3][3] = 0.0f;

    kks->nor[0][0] = 0.0f;
    kks->nor[0][1] = 0.0f;
    kks->nor[0][2] = -1.0f;
    kks->nor[0][3] = 1.0f;
    kks->nor[1][0] = 0.0f;
    kks->nor[1][1] = 0.0f;
    kks->nor[1][2] = -1.0f;
    kks->nor[1][3] = 1.0f;
    kks->nor[2][0] = 0.0f;
    kks->nor[2][1] = 0.0f;
    kks->nor[2][2] = -1.0f;
    kks->nor[2][3] = 1.0f;
    kks->nor[3][0] = 0.0f;
    kks->nor[3][1] = 0.0f;
    kks->nor[3][2] = -1.0f;
    kks->nor[3][3] = 1.0f;

    kks->size = sceGsSetDefDrawEnv2(&kks->de, SCE_GS_PSMCT16S, w, h, 0, 0);
    kks->de.frame2.FBP = addr;

    *(u_long128 *) &kks->giftag = 0;
    kks->giftag.NLOOP = kks->size;
    kks->giftag.EOP = 1;
    kks->giftag.NREG = 1;
    kks->giftag.REGS0 = SCE_GIF_PACKED_AD;

    kks->screen.scrz = 2048.0f;
    kks->screen.ax = 1.0f;
    kks->screen.ay = 1.0f;
    kks->view.pos[0] = 0.0f;
    kks->view.pos[1] = 0.0f;
    kks->view.pos[2] = -4096.0f;
    kks->view.pos[3] = 0.0f;
    kks->view.tpos[0] = kks->view.tpos[1] = kks->view.tpos[2] = 0.0f;
    kks->view.tpos[3] = 1.0f;

    sceVu0ViewScreenMatrix(kks->screen.vs, kks->screen.scrz, kks->screen.ax, kks->screen.ay, 2048.0f, 2048.0f, 1.0f, 16777215.0f, 1.0f, 65536.0f);
    kkMakeLookAtMatrix(kks->view.wv, kks->view.tpos, kks->view.pos);
    kkMulMatrix(kks->view.ws, kks->screen.vs, kks->view.wv);
}

/*
================
kkInitView
================
*/
void kkInitView(void)
{
    int i;

    view.flg = 0;
    view.mode = VIEW_PLAYER;
    view.lo_mode = 0;
    view.cnt = 0;
    kkInitVector(view.apos);
    view.rot = view.fade = 0.0f;
    view.room_alpha = 0.0f;
    view.room_no = 0;
    view.room_rgb[0] = 32;
    view.room_rgb[1] = 32;
    view.room_rgb[2] = 32;
    view.old_cam = NULL;
    view.old_tar = NULL;
    view.old_player = NULL;
    view.depth = 512.0f;
    kkInitVector(screen.offs);
    for (i = 0; i < 2; i++) {
        kkInitVector(view.cam_pos[i]);
        kkInitVector(view.tcam_pos[i]);
        kkInitVector(view.cam_epos[i]);
        kkInitVector(view.tcam_epos[i]);
    }
    view.cam_span = 120.0f;
    view.cam_time = 0.0f;
    view.tcam_span = 120.0f;
    view.tcam_time = 0.0f;
    view.cam_espan = 120.0f;
    view.cam_etime = 0.0f;
    view.tcam_espan = 120.0f;
    view.tcam_etime = 0.0f;
}

/*
================
kkUpdateView

Works out the matrix from the world to the screen, brings the field around the camera, and prepares what the packets of this picture need from the
frame that is drawn into: writing only colours, only alpha, both or nothing, and with or without depths.
================
*/
void kkUpdateView(KK_SCREEN *screen, KK_VIEW *view)
{
    sceVu0FVECTOR pos;

    switch (view->mode) {
    case VIEW_DEMO_START:
    case VIEW_DEMO_OPEN:
    case VIEW_DEMO:
    case VIEW_DEMO_GET:
    case VIEW_DEMO_CLOSE:
    case VIEW_MENU_START:
    case VIEW_MENU_OPEN:
    case VIEW_MENU:
    case VIEW_MENU_CLOSE:
    case VIEW_ZOOM_OPEN:
    case VIEW_ZOOM_DAWN:
    case VIEW_ZOOM_DUSK:
    case VIEW_ZOOM_CLOSE:
        sceVu0ViewScreenMatrix(screen->vs, screen->scrz, screen->ax, screen->ay, 2048.0f, 2048.0f, 1.0f, 16777215.0f, 1.0f, 65536.0f);
        sceVu0CopyVector(pos, view->epos);
        kkMakeLookAtMatrix(view->wv, view->etpos, pos);
        sceVu0MulMatrix(view->ws, screen->vs, view->wv);
        kkSetField(view->etpos[0], -view->etpos[2] - 128.0f);
        sceVu0CopyVector(view->camera_pos, view->epos);
        sceVu0CopyVector(view->target_pos, view->etpos);
        break;
    default:
        sceVu0ViewScreenMatrix(screen->vs, screen->scrz, screen->ax, screen->ay, 2048.0f, 2048.0f, 1.0f, 16777215.0f, 1.0f, 65536.0f);
        sceVu0CopyVector(pos, view->pos);
        kkMakeLookAtMatrix(view->wv, view->tpos, pos);
        sceVu0MulMatrix(view->ws, screen->vs, view->wv);
        kkSetField(view->tpos[0], -view->tpos[2] - 128.0f);
        sceVu0CopyVector(view->camera_pos, view->pos);
        sceVu0CopyVector(view->target_pos, view->tpos);
        break;
    }
    view->target_pos[2] = -view->target_pos[2];
    view->camera_pos[2] = -view->camera_pos[2];

    if (pGameWork->room_no) {
        view->room_no = pGameWork->room_no;
        view->room_alpha += 2.0f;
        if (view->room_alpha > 128.0f) {
            view->room_alpha = 128.0f;
        }
    } else if (view->room_alpha >= 0.0f) {
        view->room_alpha -= 2.0f;
        if (view->room_alpha < 0.0f) {
            view->room_no = 0;
            view->room_alpha = 0.0f;
        }
    }

    view->de = fr ? &db.draw1 : &db.draw0;
    view->frame_rgb.ul64[0] = view->de->frame1.FBP | view->de->frame1.FBW << 16 | view->de->frame1.PSM << 24 | 0xFF000000L << 32;
    view->frame_rgb.ul64[1] = SCE_GS_FRAME_1;
    view->frame_a.ul64[0] = view->de->frame1.FBP | view->de->frame1.FBW << 16 | view->de->frame1.PSM << 24 | 0x00FFFFFFL << 32;
    view->frame_a.ul64[1] = SCE_GS_FRAME_1;
    view->frame_rgba.ul64[0] = view->de->frame1.FBP | view->de->frame1.FBW << 16 | view->de->frame1.PSM << 24;
    view->frame_rgba.ul64[1] = SCE_GS_FRAME_1;
    view->frame_non.ul64[0] = view->de->frame1.FBP | view->de->frame1.FBW << 16 | view->de->frame1.PSM << 24 | 0xFFFFFFFFL << 32;
    view->frame_non.ul64[1] = SCE_GS_FRAME_1;
    view->zbuf_w.ul64[0] = view->de->zbuf1.ZBP | view->de->zbuf1.PSM << 24;
    view->zbuf_w.ul64[1] = SCE_GS_ZBUF_1;
    view->zbuf_nw.ul64[0] = view->de->zbuf1.ZBP | view->de->zbuf1.PSM << 24 | 1L << 32;
    view->zbuf_nw.ul64[1] = SCE_GS_ZBUF_1;
}

/*
================
kkSpline3

The place at a time on a way from pos0 to pos1 and back: the first third of the span goes there, the second stays, the last returns
================
*/
float kkSpline3(float pos0, float pos1, float span, float time)
{
    float a;
    float b;
    float r2;
    float r3;
    float t1;
    float pos[4];

    if (span <= 0.0f) {
        span = 1.0f;
    }
    if (time > span) {
        time = span;
    }
    span /= 3.0f;
    if (time > span) {
        time -= span;
        if (time > span) {
            time -= span;
            pos[2] = pos0;
            pos[0] = pos[1] = pos[3] = pos1;
        } else {
            pos[0] = pos[3] = pos0;
            pos[1] = pos[2] = pos1;
        }
    } else {
        pos[0] = pos[2] = pos[3] = pos1;
        pos[1] = pos0;
    }

    r2 = (pos[2] - pos[0]) * span / (2.0f * span);
    r3 = (pos[3] - pos[1]) * span / (2.0f * span);

    a = 2.0f * pos[1] - 2.0f * pos[2] + r2 + r3;
    b = -3.0f * pos[1] + 3.0f * pos[2] - 2.0f * r2 - r3;

    t1 = time / span;

    return a * t1 * t1 * t1 + b * t1 * t1 + r2 * t1 + pos[1];
}

/*
================
kkSpline2

The place at a time on a way from pos0 to pos1 and back, slow at its ends
================
*/
float kkSpline2(float pos0, float pos1, float span, float time)
{
    float t1;
    float pos_1;
    float pos_2;

    if (span <= 0.0f) {
        span = 1.0f;
    }
    if (time > span) {
        time = span;
    }
    span /= 2.0f;
    if (time > span) {
        time -= span;
        pos_2 = pos0;
        pos_1 = pos1;
    } else {
        pos_2 = pos1;
        pos_1 = pos0;
    }
    t1 = time / span;

    return (2.0f * pos_1 - 2.0f * pos_2) * t1 * t1 * t1 + (-3.0f * pos_1 + 3.0f * pos_2) * t1 * t1 + pos_1;
}

/*
================
kkSpline

The place at a time on a way from pos0 to pos1, slow at its ends
================
*/
float kkSpline(float pos0, float pos1, float span, float time)
{
    float t1;

    if (span <= 0.0f) {
        span = 1.0f;
    }
    if (time > span) {
        time = span;
    }
    t1 = time / span;

    return (2.0f * pos0 - 2.0f * pos1) * t1 * t1 * t1 + (-3.0f * pos0 + 3.0f * pos1) * t1 * t1 + pos0;
}

/*
================
kkRotation

The angle, from -pi to pi, of something that turns once in span pictures
================
*/
float kkRotation(int span, int cnt)
{
    return (float) (cnt % span) / (float) span * 2.0f * KK_PI - KK_PI;
}

/*
================
kkSetSplineCamStart

cam_pos is a way for kkSplineCam: its start and its end
================
*/
void kkSetSplineCamStart(sceVu0FVECTOR *cam_pos, float *pos)
{
    sceVu0CopyVector(cam_pos[0], pos);
}

/*
================
kkSetSplineCamEnd
================
*/
void kkSetSplineCamEnd(sceVu0FVECTOR *cam_pos, float *pos)
{
    sceVu0CopyVector(cam_pos[1], pos);
}

/*
================
kkSetSplineCamStartEnd
================
*/
void kkSetSplineCamStartEnd(sceVu0FVECTOR *cam_pos, float *pos0, float *pos1)
{
    sceVu0CopyVector(cam_pos[0], pos0);
    sceVu0CopyVector(cam_pos[1], pos1);
}

/*
================
kkSwapSplineCam
================
*/
void kkSwapSplineCam(sceVu0FVECTOR *cam_pos)
{
    sceVu0FVECTOR pos;

    sceVu0CopyVector(pos, cam_pos[0]);
    sceVu0CopyVector(cam_pos[0], cam_pos[1]);
    sceVu0CopyVector(cam_pos[1], pos);
}

/*
================
kkSplineCam

pos = the place at *time on the way from cam_pos[0] to cam_pos[1], as in kkSpline. *time goes on by one picture, up to span.
================
*/
void kkSplineCam(float *pos, sceVu0FVECTOR *cam_pos, float span, float *time)
{
    if (span <= 0.0f) {
        span = 1.0f;
    }
    if (*time > span) {
        *time = span;
    }
    // pos = (2 * p0 - 2 * p1) * t^3 + (3 * p1 - 3 * p0) * t^2 + p0, with t = time / span: all three numbers at once, in vector unit 0
    __asm__(
            "mfc1 $2, %2\n"
            "qmtc2 $2, $vf1\n"
            "mfc1 $2, %3\n"
            "qmtc2 $2, $vf2\n"
            "vaddx.y $vf1, $vf0, $vf1x\n"
            "lqc2 $vf3, 0(%1)\n"
            "lqc2 $vf4, 0x10(%1)\n"
            "vdiv Q, $vf0w, $vf1x\n"
            "vaddw.w $vf7, $vf0, $vf0w\n"              // vf7y = 2, vf7w = 3
            "vaddw.y $vf7, $vf0, $vf7w\n"
            "vaddw.w $vf7, $vf7, $vf0w\n"
            "vmuly.xyz $vf10, $vf3, $vf7y\n"
            "vmuly.xyz $vf11, $vf4, $vf7y\n"
            "vsub.xyz $vf10, $vf10, $vf11\n"
            "vwaitq\n"
            "vmulq.x $vf15, $vf2, Q\n"
            "vmulw.xyz $vf12, $vf3, $vf7w\n"
            "vmulw.xyz $vf13, $vf4, $vf7w\n"
            "vsub.xyz $vf12, $vf13, $vf12\n"
            "vmulx.x $vf16, $vf15, $vf15x\n"
            "vmulx.x $vf17, $vf16, $vf15x\n"
            "vmulax.xyz ACC, $vf10, $vf17x\n"
            "vmaddx.xyz $vf18, $vf12, $vf16x\n"
            "vadd.xyz $vf18, $vf18, $vf3\n"
            "sqc2 $vf18, 0(%0)\n"
            : : "r"(pos), "r"(cam_pos), "f"(span), "f"(*time) : "$2");
    *time += 1.0f;
    if (*time > span) {
        *time = span;
    }
}

/*
================
kkCamera

Moves the camera behind the player, or along a way that a script has set. Both the camera and what it looks at are actors (GAME_WORK.cam), and view
follows them slowly. Around a place with a camera of its own (VIEW_CAM_OFFS) it goes there, the nearer the player comes.
================
*/
void kkCamera(void)
{
    sceVu0FVECTOR pos;
    sceVu0FVECTOR opos;
    ACTOR *pCam;
    ACTOR *pTar;
    float len;
    float r;                              // our name: how far the player is from that place

    pCam = pGameWork->cam.body;
    pTar = pGameWork->cam.target;

    pos[0] = pTar->pos[0];
    pos[2] = -pTar->pos[2];
    sceVu0SubVector(pos, view.cam_offs_pos, pos);
    r = sqrtf(pos[0] * pos[0] + pos[2] * pos[2]);
    len = r - view.cam_offs_in;
    if (len < 0.0f) {
        len = 0.0f;
    }
    len = kkSpline(0.0f, view.cam_offs_out - view.cam_offs_in, view.cam_offs_out - view.cam_offs_in, len);

    if (pGameWork->effect_flg & EFFECT_TCAM_EPOS) {
        kkSplineCam(view.tpos, view.tcam_epos, view.tcam_espan, &view.tcam_etime);
    } else if (pGameWork->effect_flg & EFFECT_TCAM_POS) {
        kkSplineCam(view.tpos, view.tcam_pos, view.tcam_span, &view.tcam_time);
    } else {
        opos[0] = pTar->pos[0];
        opos[1] = pTar->pos[1];
        opos[2] = -pTar->pos[2];
        opos[3] = 1.0f;
        sceVu0SubVector(pos, view.tpos, opos);
        if (pos[0] * pos[0] + pos[2] * pos[2] > 2048.0f * 2048.0f) {
            // too far away: no way there, but at once
            sceVu0CopyVector(view.tpos, opos);
            kkSetSplineCamStartEnd(view.tcam_pos, opos, opos);
            view.tcam_span = 120.0f;
            view.tcam_time = 0.0f;
        }
        if (view.flg & VIEW_TCAM_OFFS) {
            if (r < view.cam_offs_out) {
                if (view.flg & VIEW_TCAM_OFFS_Y) {
                    sceVu0SubVector(pos, opos, view.tcam_offs);
                    sceVu0ScaleVector(pos, pos, len / (view.cam_offs_out - view.cam_offs_in));
                    opos[1] = view.tcam_offs[1] + pos[1];
                } else {
                    sceVu0SubVector(pos, opos, view.tcam_offs);
                    sceVu0ScaleVector(pos, pos, len / (view.cam_offs_out - view.cam_offs_in));
                    sceVu0AddVector(opos, view.tcam_offs, pos);
                }
            }
        }
        kkSetSplineCamEnd(view.tcam_pos, opos);
        kkSplineCam(view.tpos, view.tcam_pos, view.tcam_span, &view.tcam_time);
    }

    if (pGameWork->effect_flg & EFFECT_CAM_EPOS) {
        kkSplineCam(view.pos, view.cam_epos, view.cam_espan, &view.cam_etime);
    } else if (pGameWork->effect_flg & EFFECT_CAM_POS) {
        kkSplineCam(view.pos, view.cam_pos, view.cam_span, &view.cam_time);
    } else {
        opos[0] = pCam->pos[0];
        opos[1] = pCam->pos[1];
        opos[2] = -pCam->pos[2];
        opos[3] = 1.0f;
        sceVu0SubVector(pos, view.pos, opos);
        if (pos[0] * pos[0] + pos[2] * pos[2] > 4096.0f * 4096.0f) {
            sceVu0CopyVector(view.pos, opos);
            kkSetSplineCamStartEnd(view.cam_pos, opos, opos);
            view.cam_span = 120.0f;
            view.cam_time = 0.0f;
        }
        if (view.flg & VIEW_CAM_OFFS) {
            if (r < view.cam_offs_out) {
                if (view.flg & VIEW_CAM_OFFS_Y) {
                    sceVu0SubVector(pos, opos, view.cam_offs);
                    sceVu0ScaleVector(pos, pos, len / (view.cam_offs_out - view.cam_offs_in));
                    opos[1] = view.cam_offs[1] + pos[1];
                } else {
                    sceVu0SubVector(pos, opos, view.cam_offs);
                    sceVu0ScaleVector(pos, pos, len / (view.cam_offs_out - view.cam_offs_in));
                    sceVu0AddVector(opos, view.cam_offs, pos);
                }
            }
        }
        kkSetSplineCamEnd(view.cam_pos, opos);
        kkSplineCam(view.pos, view.cam_pos, view.cam_span, &view.cam_time);
    }
}

/*
================
kkSetCam

One step of what is on the screen: the world with the camera behind the player, or something in front of it, such as the menu, the message board or
the map. view.mode is the step, view.cnt counts its pictures, and view.fade (0 to 128) says how far what lies in front has come.
================
*/
void kkSetCam(void)
{
    if ((pGameWork->flg & GAME_DIALOG) && view.mode == VIEW_PLAYER) {
        view.mode = VIEW_DIALOG_START;
    }

    switch (view.mode) {
    case VIEW_PLAYER:
        kkCamera();
        break;

    // a feeling
    case VIEW_DEMO_START:
        kkSetEmoDemoAnime();
        view.mode = VIEW_DEMO_OPEN;
    case VIEW_DEMO_OPEN:
        view.fade = view.cnt * FADE_STEP;
        kkCalcEmoDemo();
        if (++view.cnt >= 60) {
            view.mode = VIEW_DEMO;
            view.fade = 128.0f;
            view.cnt = 0;
        }
        break;
    case VIEW_DEMO:
        if (++view.cnt > 30) {
            view.mode = VIEW_DEMO_GET;
            view.fade = 128.0f;
            view.cnt = 0;
        }
        break;
    case VIEW_DEMO_GET:
        kkemo.item_fade = sinf(view.cnt * (DEGREE * 3.0f));
        kkCalcEmoGet();
        if (++view.cnt >= 60) {
            view.mode = VIEW_DEMO_CLOSE;
            view.cnt = 0;
            kkemo.item_fade = 0.0f;
            kkSetSplineCamStart(view.cam_epos, view.cam_epos[1]);
            kkSetSplineCamEnd(view.cam_epos, view.pos);
            kkSetSplineCamStart(view.tcam_epos, view.tcam_epos[1]);
            kkSetSplineCamEnd(view.tcam_epos, view.tpos);
            view.cam_etime = view.tcam_etime = 0.0f;
            kkGetEmoItem();
        }
        break;
    case VIEW_DEMO_CLOSE:
        view.fade = 128.0f - view.cnt * FADE_STEP;
        kkCalcEmoDemo();
        if (++view.cnt >= 60) {
            view.mode = VIEW_PLAYER;
            view.fade = 0.0f;
            view.cnt = 0;
            kkExitEmoDemo();
        }
        break;

    // how something tastes
    case VIEW_FLAVOR_START:
        view.mode = VIEW_FLAVOR;
        kkSetFlavorDemoAnm();
    case VIEW_FLAVOR:
        pGameWork->pactPlayer->anm->timer_add = 1.0f;
        if (pGameWork->pactPlayer->anm->flg & APD_END) {
            view.mode = VIEW_FLAVOR_CLOSE;
        }
        break;
    case VIEW_FLAVOR_CLOSE:
        view.mode = VIEW_PLAYER;
        pGameWork->flg &= ~GAME_SHOW;
        kkAllAnimeDefrost();
        UpdatePlayerAnime();
        break;

    // the player uses the thing that belongs to a feeling
    case VIEW_USE_START:
        kkSetEmoUseAnm();
        view.mode = VIEW_USE_SPOUT;
        view.cnt = 0;
        view.fade = 0.0f;
        SD_Call(NULL, SD_SE_FIXON, 0x10040004);
    case VIEW_USE_SPOUT:
        kkExecEmoUseSpout();
        if (++view.cnt >= 140) {
            if (kkemo.flg & EMO_SPOUT_ONLY) {
                view.mode = VIEW_USE_END;
                view.cnt = 0;
            } else {
                view.mode = VIEW_USE_OPEN;
                view.cnt = 0;
            }
        }
        break;
    case VIEW_USE_OPEN:
        view.fade = view.cnt * FADE_STEP;
        if (++view.cnt >= 60) {
            view.mode = VIEW_USE;
            view.fade = 128.0f;
            view.cnt = 0;
            SD_Call(NULL, SD_SE_FIXON, 0x10040004);
        }
        break;
    case VIEW_USE:
        kkExecEmoUse();
        if (++view.cnt > 120) {
            view.mode = VIEW_USE_CLOSE;
            view.fade = 128.0f;
            view.cnt = 0;
        }
        break;
    case VIEW_USE_CLOSE:
        view.fade = 128.0f - view.cnt * FADE_STEP;
        if (++view.cnt >= 60) {
            view.mode = VIEW_PLAYER;
            view.fade = 0.0f;
            view.cnt = 0;
            kkExitEmoUse();
            kkAllAnimeDefrost();
            UpdatePlayerAnime();
        }
        break;
    case VIEW_USE_END:
        if (++view.cnt >= 60) {
            view.mode = VIEW_PLAYER;
            view.cnt = 0;
            kkExitEmoUse();
            kkAllAnimeDefrost();
            UpdatePlayerAnime();
        }
        break;

    // the menu
    case VIEW_MENU_START:
        view.mode = VIEW_MENU_OPEN;
        view.cnt = 0;
        kke.bbs_cnt = 0;
    case VIEW_MENU_OPEN:
        kkCalcMenuCam();
        if (++view.cnt >= 30) {
            view.mode = VIEW_MENU;
            view.cnt = 30;
        }
        view.fade = view.cnt * 128.0f / 30.0f;
        break;
    case VIEW_MENU:
        kkExecMenu();
        break;
    case VIEW_MENU_CLOSE:
        kkCalcMenuCam();
        if (--view.cnt <= 0) {
            view.cnt = 0;
            view.fade = 0.0f;
            view.cnt = kkEndMenu();
            view.mode = VIEW_MENU_WAIT;
            break;
        }
        view.fade = view.cnt * 128.0f / 30.0f;
        break;

    // the message board and the collection of gods
    case VIEW_BBS_START:
        SD_Call(NULL, SD_BBS_ON);
    case VIEW_GODS_START:
        kke.bbs_cnt = 0;
        view.flg |= VIEW_COVERED;
        view.mode = VIEW_BBS;
        view.cnt = 30;
        view.fade = 128.0f;
        break;
    case VIEW_BBS:
        if (kke.flg & KKE_FADE) {
            kke.fade_col[3] -= kke.fade_add;
            if (kke.fade_col[3] < 0.0f) {
                kke.flg &= ~KKE_FADE;
                kke.fade_col[3] = 0.0f;
            }
        }
        kkExecBBS();
        break;
    case VIEW_BBS_CLOSE:
        view.flg &= ~VIEW_COVERED;
        kke.flg |= KKE_FADE;
        kke.fade_col[3] += kke.fade_add;
        if (kke.fade_col[3] > 128.0f) {
            kke.fade_col[3] = 128.0f;
            view.cnt = 0;
            view.fade = 0.0f;
            view.mode = VIEW_PLAYER;
            kkEndBBS();
            break;
        }
        view.fade = view.cnt * 128.0f / 30.0f;
        break;

    // the map
    case VIEW_MAP_START:
        view.mode = VIEW_MAP_OPEN;
        view.cnt = 0;
        kke.bbs_cnt = 0;
    case VIEW_MAP_OPEN:
        kke.bbs_cnt = 0;
        if (++view.cnt >= 30) {
            view.mode = VIEW_MAP;
            view.cnt = 30;
            view.flg |= VIEW_COVERED;
        }
        view.fade = view.cnt * 128.0f / 30.0f;
        break;
    case VIEW_MAP:
        kkExecMap();
        break;
    case VIEW_MAP_CLOSE:
        view.flg &= ~VIEW_COVERED;
        if (--view.cnt <= 0) {
            view.cnt = 0;
            view.fade = 0.0f;
            kkEndMap();
            view.mode = VIEW_PLAYER;
            break;
        }
        view.fade = view.cnt * 128.0f / 30.0f;
        break;

    // the player chooses a text
    case VIEW_DIALOG_START:
        view.mode = VIEW_DIALOG;
        view.cnt = 0;
    case VIEW_DIALOG:
        if (pGameWork->flg & GAME_DIALOG) {
            if (++view.cnt >= 30) {
                view.cnt = 30;
            }
        } else {
            if (--view.cnt <= 0) {
                view.mode = VIEW_PLAYER;
            }
        }
        view.fade = view.cnt * 128.0f / 30.0f;
        break;

    // a colour in front of the world
    case VIEW_MASK_OPEN:
        kkCamera();
        view.fade += kke.mask_fade;
        if (view.fade >= 128.0f) {
            view.fade = 128.0f;
        }
        if ((pGameWork->effect_flg & EFFECT_MASK) == 0) {
            view.mode = VIEW_MASK_CLOSE;
        }
        break;
    case VIEW_MASK_CLOSE:
        kkCamera();
        view.fade -= kke.mask_fade;
        if (view.fade <= 0.0f) {
            view.fade = 0.0f;
            view.mode = VIEW_PLAYER;
        }
        break;

    // the camera goes to another place while the picture disappears, comes back there, and returns
    case VIEW_ZOOM_OPEN:
        if (++kke.zoom_cnt >= kke.zoom_time) {
            kke.zoom_cnt = kke.zoom_time;
            view.fade = 128.0f;
            if (pGameWork->effect_flg & EFFECT_ZOOM_DAWN) {
                view.mode = VIEW_ZOOM_DAWN;
                view.cnt = kke.zoom_dawn_time;
            }
        } else {
            kkSplineCam(view.epos, view.cam_epos, view.cam_espan, &view.cam_etime);
            kkSplineCam(view.etpos, view.tcam_epos, view.tcam_espan, &view.tcam_etime);
            view.fade = kke.zoom_cnt * 128.0f / kke.zoom_time;
        }
        break;
    case VIEW_ZOOM_DAWN:
        if (--view.cnt <= 0) {
            view.cnt = 0;
        }
        view.fade = view.cnt * 128.0f / kke.zoom_dawn_time;
        if ((pGameWork->effect_flg & EFFECT_ZOOM_DAWN) == 0) {
            view.mode = VIEW_ZOOM_DUSK;
        }
        break;
    case VIEW_ZOOM_DUSK:
        if (++view.cnt >= kke.zoom_dawn_time) {
            view.cnt = kke.zoom_dawn_time;
            view.fade = 128.0f;
            if ((pGameWork->effect_flg & EFFECT_ZOOM) == 0) {
                view.mode = VIEW_ZOOM_CLOSE;
                view.cnt = kke.zoom_time;
            }
        } else {
            view.fade = view.cnt * 128.0f / kke.zoom_dawn_time;
        }
        break;
    case VIEW_ZOOM_CLOSE:
        if (--kke.zoom_cnt <= 0) {
            kke.zoom_cnt = 0;
            view.mode = VIEW_PLAYER;
        } else {
            kkSplineCam(view.epos, view.cam_epos, view.cam_espan, &view.cam_etime);
            kkSplineCam(view.etpos, view.tcam_epos, view.tcam_espan, &view.tcam_etime);
        }
        view.fade = kke.zoom_cnt * 128.0f / kke.zoom_time;
        break;

    // the player does what was chosen in the menu
    case VIEW_MENU_WAIT:
        if (--view.cnt <= 0) {
            view.cnt = 0;
            ResetPlayerAction();
            view.mode = VIEW_PLAYER;
        }
        break;
    }
    kkUpdateView(&screen, &view);
}

/*
================
kkInitPtLight

This function and the next six are empty: lights at a point of the world that were never made, or taken out again
================
*/
void kkInitPtLight(void)
{
}

/*
================
kkAddPtLight
================
*/
int kkAddPtLight(int x, int y, int z, int r, int g, int b, int len)
{
    return -1;
}

/*
================
kkDeletePtLight
================
*/
void kkDeletePtLight(int n)
{
}

/*
================
kkSetPtLightPos
================
*/
void kkSetPtLightPos(int n, int x, int y, int z)
{
}

/*
================
kkSetPtLightRGB
================
*/
void kkSetPtLightRGB(int n, int r, int g, int b)
{
}

/*
================
kkSetPtLightLen
================
*/
void kkSetPtLightLen(int n, int len)
{
}

/*
================
kkSetPtLightDest
================
*/
void kkSetPtLightDest(float *pos)
{
}

/*
================
kkInitLight

The directions and colours of the light of the world and of that in rooms. kkRisingSun sets the rest with each picture, by the time of day.
================
*/
void kkInitLight(void)
{
    kkInitVector(light.ld0);
    kkInitVector(light.ld1);
    kkInitVector(light.ld2);
    kkInitVector(light.c0);
    kkInitVector(light.c1);
    kkInitVector(light.c2);
    kkInitVector(light.a);
    light.ld1[0] = 0.0f;
    light.ld1[1] = 0.0f;
    light.ld1[2] = -60.0f;
    light.c1[0] = 0.0f;
    light.c1[1] = 0.0f;
    light.c1[2] = 1.0f;
    light.ld2[0] = 0.0f;
    light.ld2[1] = 0.0f;
    light.ld2[2] = 10.0f;

    kkInitVector(room_light.ld0);
    kkInitVector(room_light.ld1);
    kkInitVector(room_light.ld2);
    kkInitVector(room_light.c0);
    kkInitVector(room_light.c1);
    kkInitVector(room_light.c2);
    kkInitVector(room_light.a);
    room_light.ld2[0] = 0.0f;
    room_light.ld2[1] = 0.0f;
    room_light.ld2[2] = 10.0f;
    room_light.c2[0] = 1.0f;
    room_light.c2[1] = 1.0f;
    room_light.c2[2] = 1.0f;
}

/*
================
kkUpdateLight
================
*/
void kkUpdateLight(void)
{
    sceVu0NormalLightMatrix(light.nl, light.ld0, light.ld1, light.ld2);
    sceVu0LightColorMatrix(light.lc, light.c0, light.c1, light.c2, light.a);

    sceVu0NormalLightMatrix(room_light.nl, room_light.ld0, room_light.ld1, room_light.ld2);
    sceVu0LightColorMatrix(room_light.lc, room_light.c0, room_light.c1, room_light.c2, room_light.a);
}

/*
================
kkApdSortPacket

Puts a picture into the list of what is drawn, behind those that are farther away. buff_len is the length of the list, buff_max how many are in it;
the result is how many there are now.
================
*/
int kkApdSortPacket(APD_WORK *apdw, APD_WORK **apdw_buff, int buff_len, int buff_max)
{
    int i;
    int j;
    sceVu0FVECTOR pos;

    kkCopyVector(pos, apdw->pos);
    pos[1] = 0.0f;
    apdw->z = -pos[2] - apdw->z_offset;

    if (apdw->flg & APD_NOT_SORTED) {
        return buff_max;
    }
    if (view.room_no) {
        if (view.room_no == apdw->room_no) {
            if (apdw->flg & APD_WINDOW) {
                apdw->z += 4096.0f;
            }
        }
    }

    if (buff_max >= buff_len) {
        return buff_max;
    }
    if (buff_max == 0) {
        apdw_buff[0] = apdw;
        return 1;
    }
    for (i = 0; i < buff_max; i++) {
        if (apdw_buff[i]->z < apdw->z) {
            for (j = buff_max; j > i; j--) {
                apdw_buff[j] = apdw_buff[j - 1];
            }
            apdw_buff[i] = apdw;
            return buff_max + 1;
        }
    }
    apdw_buff[buff_max] = apdw;
    return buff_max + 1;
}

/*
================
kkBackgroundMakePacet

Draws what is behind the field: the colour of the fog, half as bright further down, and the clouds as eight strips above its far end, with their
picture upside down below them.
================
*/
void kkBackgroundMakePacet(void)
{
    QWdata *buf = (QWdata *) 0x70000000;    // our name
    int i;
    float d;
    float t0;
    float t1;
    sceVu0FVECTOR vtx[4];
    sceVu0FVECTOR tex[4];
    sceVu0FVECTOR col[4];

    kkFillMask2(kkfog.r, kkfog.g, kkfog.b, 128, kkfog.r / 2, kkfog.g / 2, kkfog.b / 2, 128);

    if (kke.cloud_cnt) {
        buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 5);
        buf[0].ul64[1] = 0xEEEEE;
        buf[1].ul64[0] = SCE_GS_SET_CLAMP(3, 3, 63, 0, 63, 192);
        buf[1].ul64[1] = SCE_GS_CLAMP_1;
        buf[2].ul64[0] = SCE_GS_SET_ALPHA(0, 2, 0, 1, 0);
        buf[2].ul64[1] = SCE_GS_ALPHA_1;
        buf[3].ul64[0] = 0;
        buf[3].ul64[1] = SCE_GS_TEXFLUSH;
        buf[4].ul64[0] = SCE_GS_SET_TEX0(PARTICLE_TEX_ADRS, 2, SCE_GS_PSMT8, 7, 8, 1, 0, PARTICLE_TEX_ADRS, SCE_GS_PSMCT32, 0, 0, 1);
        buf[4].ul64[1] = SCE_GS_TEX0_1;
        buf[5].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
        buf[5].ul64[1] = SCE_GS_TEX1_1;
        buf[6].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 1, 1, 0, 1, 0, 0, 0, 0), 0, 12);
        buf[6].ul64[1] = 0x412412412412;

        d = (kkf->poly[1][14].ver[2][0] - kkf->poly[1][1].ver[0][0]) / 8.0f;
        t0 = -(float) ((int) kkf->poly[1][1].ver[0][0] / 64 % 14) / 14.0f;
        t1 = (float) ((int) kkf->poly[1][1].ver[0][0] / 64 % 14) / 14.0f + kke.cloud_scroll;
        for (i = 0; i < 8; i++) {
            kkCopyVector(vtx[0], kkf->poly[1][1].ver[0]);
            kkCopyVector(vtx[1], kkf->poly[30][1].ver[1]);
            kkCopyVector(vtx[2], kkf->poly[1][14].ver[2]);
            kkCopyVector(vtx[3], kkf->poly[30][14].ver[3]);
            if (kke.cloud_y == 0.0f) {
                vtx[0][1] = vtx[2][1] = view.tpos[1] + 64.0f;
                vtx[1][1] = vtx[3][1] = view.tpos[1] - 384.0f;
            } else {
                vtx[0][1] = vtx[2][1] = kke.cloud_y - 128.0f;
                vtx[1][1] = vtx[3][1] = kke.cloud_y - 384.0f;
            }
            vtx[0][0] = vtx[1][0] = vtx[0][0] + d * i;
            vtx[2][0] = vtx[3][0] = vtx[0][0] + d;
            vtx[0][2] = vtx[2][2] = view.tpos[2] + 1024.0f;
            vtx[1][2] = vtx[3][2] = view.tpos[2] - 256.0f;

            tex[0][0] = tex[1][0] = t0 - i * 0.125f;
            tex[0][1] = tex[2][1] = 0.0f;
            tex[2][0] = tex[3][0] = tex[0][0] - 0.125f;
            tex[1][1] = tex[3][1] = -1.0f;
            tex[0][2] = tex[1][2] = tex[2][2] = tex[3][2] = tex[0][3] = tex[1][3] = tex[2][3] = tex[3][3] = 1.0f;

            col[0][0] = col[0][1] = col[0][2] = col[1][0] = col[1][1] = col[1][2] = col[2][0] = col[2][1] = col[2][2] = col[3][0] = col[3][1]
                    = col[3][2] = 128.0f;
            col[0][3] = col[2][3] = 0.0f;
            col[1][3] = col[3][3] = 128.0f;
            light.k[0][0] = light.k[0][1] = light.k[0][2] = 0.0f;
            kkVu0PolyTex4(&buf[7].ul128, view.ws, vtx, tex, col, &light);

            tex[0][0] = tex[1][0] = t1 + i * 0.125f;
            tex[0][1] = tex[2][1] = kke.cloud_scroll;
            tex[2][0] = tex[3][0] = tex[0][0] + 0.125f;
            tex[1][1] = tex[3][1] = kke.cloud_scroll + 1.0f;
            tex[0][2] = tex[1][2] = tex[2][2] = tex[3][2] = tex[0][3] = tex[1][3] = tex[2][3] = tex[3][3] = 1.0f;

            buf[19].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 1, 1, 0, 1, 0, 0, 0, 0), 0, 12);
            buf[19].ul64[1] = 0x412412412412;
            kkVu0PolyTex4(&buf[20].ul128, view.ws, vtx, tex, col, &light);
            SEND_GIF((u_int) buf | DMA_SPR, 32);
            sceGsSyncPath(0, 0);
        }
    }
}

/*
================
kkInitApd

Fills an animated picture that belongs to the data apdd: its first animation, at (0, 0, 0). div isn't used.
================
*/
BOOL kkInitApd(APD_WORK *apdw, APD_DATA *apdd, KKBMP_INFO *bmp, float div)
{
    apdw->apd = apdd;
    apdw->bmp = bmp;
    apdw->pat_h = apdd->pattern_table;
    apdw->anim_h = apdd->anime_table;

    apdw->flg = apdw->anim = apdw->room_no = 0;
    apdw->light_per = apdw->timer = apdw->timer_k = apdw->z_offset = apdw->pos[0] = apdw->pos[1] = apdw->pos[2] = apdw->rot[0] = apdw->rot[1]
            = apdw->rot[2] = apdw->rot[3] = 0.0f;
    apdw->pos[3] = apdw->timer_add = apdw->scale[0] = apdw->scale[2] = apdw->scale[3] = 1.0f;
    apdw->timer_index = -1;

    apdw->timer_nums = apdw->anim_h[0].timer_nums;
    apdw->timer_table = apdw->anim_h[0].timer_table;
    apdw->timer_total = apdw->anim_h[0].timer_total;
    apdw->pat = apdw->timer_table[0].pattern_no;
    apdw->part_nums = apdw->pat_h[apdw->pat].obj_nums;
    apdw->part = NULL;

    apdw->scale[1] = 1.1f;
    apdw->rgba[0] = apdw->rgba[1] = apdw->rgba[2] = apdw->rgba[3] = 128.0f;
    apdw->a_offset[0] = apdw->a_offset[1] = apdw->t_offset[0] = apdw->t_offset[1] = 0;

    return TRUE;
}

/*
================
kkCreateAnime2D

A new animated picture with a place on the screen. kkDeleteAnime frees it.
================
*/
APD_WORK *kkCreateAnime2D(APD_DATA *adp, int anm, float x, float y, float sx, float sy)
{
    APD_WORK *apdw;

    apdw = debug_malloc(sizeof(APD_WORK));
    kkInitApd(apdw, adp, (KKBMP_INFO *) &adp->texture_info, 1.0f);
    kkChangeApdAnim(apdw, anm);
    kkChangeApdPattern(apdw, apdw->timer_table[0].pattern_no);
    apdw->flg = APD_SCREEN | APD_LOOP;
    apdw->pos[0] = x;
    apdw->pos[1] = y;
    apdw->scale[0] = sx;
    apdw->scale[1] = sy;
    return apdw;
}

/*
================
kkDeleteAnime
================
*/
void kkDeleteAnime(APD_WORK **apdw)
{
    if (*apdw) {
        if ((*apdw)->part) {
            debug_free((*apdw)->part);
        }
        debug_free(*apdw);
        *apdw = NULL;
    }
}

/*
================
kkSetAnimeStat2D
================
*/
void kkSetAnimeStat2D(APD_WORK *apdw, float x, float y, float sx, float sy)
{
    apdw->pos[0] = x;
    apdw->pos[1] = y;
    apdw->scale[0] = sx;
    apdw->scale[1] = sy;
}

/*
================
kkSetAnime

Begins the animation anm, which repeats
================
*/
void kkSetAnime(APD_WORK *apdw, int anm)
{
    kkChangeApdAnim(apdw, anm);
    kkChangeApdPattern(apdw, apdw->timer_table[0].pattern_no);
    apdw->flg |= APD_LOOP;
    apdw->timer = 0.0f;
}

/*
================
kkApdAnimPattern

Shows the pattern pat of the animation anm, and stops there. It is declared with a result, but gives none.
================
*/
int kkApdAnimPattern(APD_WORK *apdw, int anm, int pat)
{
    int i;

    apdw->flg &= ~APD_LOOP;
    kkChangeApdAnim(apdw, anm);
    kkChangeApdPattern(apdw, apdw->timer_table[pat].pattern_no);
    for (apdw->timer = 0.0f, i = 0; i < pat; i++) {
        if (apdw->timer_table[i].pattern_no != -1) {
            apdw->timer += apdw->timer_table[i].timer;
        }
    }
    apdw->timer_add = 0.0f;
}

/*
================
kkChangeApdAnim

Takes another animation: -n is n with left and right exchanged. It begins with its first pattern and is played once.
================
*/
void kkChangeApdAnim(APD_WORK *apdw, int anim)
{
    if (anim < 0) {
        anim = -anim;
        apdw->flg |= APD_MIRROR;
    } else {
        apdw->flg &= ~APD_MIRROR;
    }
    apdw->anim = anim;
    apdw->timer_index = -1;
    apdw->timer_nums = apdw->anim_h[anim].timer_nums;
    apdw->timer_table = apdw->anim_h[anim].timer_table;
    apdw->timer_total = apdw->anim_h[anim].timer_total;
    apdw->pat = apdw->timer_table[0].pattern_no;
    apdw->flg &= ~(APD_PARTS_SET | APD_END | APD_LOOP);
    apdw->timer_k = 0.0f;
}

/*
================
kkChangeApdPattern

Takes another pattern: a picture that consists of parts. FALSE if there is no such pattern.
================
*/
BOOL kkChangeApdPattern(APD_WORK *apdw, int num)
{
    if (num >= apdw->apd->pattern_nums) {
        return FALSE;
    }
    if (apdw->pat_h[num].obj_nums != apdw->part_nums) {
        if (apdw->part) {
            debug_free(apdw->part);
        }
        apdw->part = NULL;
        apdw->part_nums = apdw->pat_h[num].obj_nums;
    }
    apdw->pat = num;
    apdw->flg &= ~APD_PARTS_SET;
    return TRUE;
}

/*
================
kkApdTimer

Goes on with an animation by one picture of the screen. Its table has patterns with their times, and codes with the pattern -1 between them, which
stand for something that happens then, such as a step. The result is the code in front of a pattern that begins now, or else -1.
================
*/
int kkApdTimer(APD_WORK *apdw)
{
    int i;
    int s;
    int snd;
    float wait;
    float n;
    float timer;

    if (apdw->flg & APD_FROZEN) {
        return -1;
    }
    if (apdw->flg & APD_END) {
        return -1;
    }
    wait = 8.0f;
    timer = n = 0.0f;
    snd = s = -1;
    for (i = 0; i < apdw->timer_nums; i++) {
        if (apdw->timer_table[i].pattern_no == -1) {
            s = apdw->timer_table[i].timer;
        } else {
            wait = apdw->timer_table[i].timer;
            if (timer <= apdw->timer && apdw->timer < timer + wait) {
                n = apdw->timer - timer;
                if (apdw->timer_index != i) {
                    snd = s;
                }
                if (apdw->pat != apdw->timer_table[i].pattern_no) {
                    kkChangeApdPattern(apdw, apdw->timer_table[i].pattern_no);
                }
                apdw->timer_index = i;
                break;
            }
            timer += wait;
            s = -1;
        }
    }

    apdw->timer_k = n / wait;
    apdw->timer += apdw->timer_add;
    if (apdw->timer < 0.0f) {
        if (apdw->flg & APD_LOOP) {
            apdw->timer += apdw->timer_total;
        } else {
            apdw->flg |= APD_END;
        }
    } else if (apdw->timer >= apdw->timer_total) {
        if (apdw->flg & APD_LOOP) {
            apdw->timer -= apdw->timer_total;
        } else {
            apdw->flg |= APD_END;
        }
    }
    return snd;
}

/*
================
kkApdPartTimer

Works out each part's size, angle and place in the picture, between those at the start and those at the end of the pattern (timer_k). FALSE if
kkSetApdPart hasn't been called.
================
*/
BOOL kkApdPartTimer(APD_WORK *apdw)
{
    APD_PART *part;
    int i;
    float rot;
    float scale;

    part = apdw->part;
    if ((apdw->flg & APD_PARTS_SET) == 0) {
        return FALSE;
    }
    if ((apdw->flg & APD_LIGHT) && (apdw->flg & APD_SCREEN) == 0) {
        scale = 100.0f;
    } else {
        scale = 1.0f;
    }
    for (i = 0; i < apdw->part_nums; i++) {
        kkUnitMatrix(part->mat);
        part->mat[0][0] = (part->s_scale[0] + part->e_scale[0] * apdw->timer_k) * scale;
        part->mat[1][1] = (part->s_scale[1] + part->e_scale[1] * apdw->timer_k) * scale;
        rot = part->s_rot + part->e_rot * apdw->timer_k;
        while (rot < -KK_PI) {
            rot += 2.0f * KK_PI;
        }
        while (rot > KK_PI) {
            rot -= 2.0f * KK_PI;
        }
        sceVu0RotMatrixZ(part->mat, part->mat, rot);
        part->mat[3][0] += part->s_pos[0] + part->e_pos[0] * apdw->timer_k;
        part->mat[3][1] += part->s_pos[1] + part->e_pos[1] * apdw->timer_k;
        part++;
    }
    return TRUE;
}

// The exponent of the power of two that holds n pixels, from 16 to 1024, as the GS wants the size of a texture. Our name: the original has this
// expression at four places, each on one line, and an inline function gives other code
#define TEX_LOG2(n) ((n) <= 16 ? 4 : (n) <= 32 ? 5 : (n) <= 64 ? 6 : (n) <= 128 ? 7 : (n) <= 256 ? 8 : (n) <= 512 ? 9 : 10)

/*
================
kkSetApdPart

Works out what the parts of a pattern need for drawing: the corners, their places in the whole texture (tex) and in a texture of the part's own
(tex2), and where size, angle and place begin (s_) and by how much they change (e_). A texture with 256 colours has each part at multiples of 16
pixels.
================
*/
void kkSetApdPart(APD_WORK *apdw)
{
    int i;
    PATTERN_OBJ *pobj;
    APD_PART *part;
    float bw;
    float bh;
    float rw;
    float rh;

    if (apdw->flg & APD_PARTS_SET) {
        return;
    }
    if (!apdw->part) {
        apdw->part = debug_malloc(apdw->part_nums * sizeof(APD_PART));
    }
    pobj = apdw->pat_h[apdw->pat].obj_table;
    part = apdw->part;
    bw = 1.0f / apdw->bmp->width;
    bh = 1.0f / apdw->bmp->height;
    if (apdw->bmp->bitcount == 8) {
        for (i = 0; i < apdw->part_nums; i++) {
            // all ver = (0, 0, 0, 1), all tex and tex2 = (0, 0, 1, 1): vector unit 0 stores four numbers at once
            __asm__(
                    "vmove.xyzw $vf1, $vf0\n"
                    "vaddw.z $vf1, $vf1, $vf0w\n"
                    "sqc2 $vf0, 0(%0)\n"
                    "sqc2 $vf0, 0x10(%0)\n"
                    "sqc2 $vf0, 0x20(%0)\n"
                    "sqc2 $vf0, 0x30(%0)\n"
                    "sqc2 $vf1, 0x40(%0)\n"
                    "sqc2 $vf1, 0x50(%0)\n"
                    "sqc2 $vf1, 0x60(%0)\n"
                    "sqc2 $vf1, 0x70(%0)\n"
                    "sqc2 $vf1, 0x80(%0)\n"
                    "sqc2 $vf1, 0x90(%0)\n"
                    "sqc2 $vf1, 0xa0(%0)\n"
                    "sqc2 $vf1, 0xb0(%0)\n"
                    : : "r"(part));
            part->s_pos[0] = pobj->x;
            part->s_pos[1] = pobj->y;
            part->s_rot = -(float) pobj->rot * DEGREE;
            part->s_scale[0] = pobj->scale_x * 0.01f;
            part->s_scale[1] = pobj->scale_y * 0.01f;

            part->e_pos[0] = pobj->x2 - part->s_pos[0];
            part->e_pos[1] = pobj->y2 - part->s_pos[1];
            part->e_rot = -(float) pobj->rot2 * DEGREE - part->s_rot;
            part->e_scale[0] = pobj->scale_x2 * 0.01f - part->s_scale[0];
            part->e_scale[1] = pobj->scale_y2 * 0.01f - part->s_scale[1];

            part->u = (u_short) pobj->u0 & ~15;
            part->v = pobj->v0;
            part->w = ((pobj->u1 + 15) & ~15) - part->u;
            part->h = pobj->v1 - pobj->v0;

            part->tw = TEX_LOG2(part->w);
            part->th = TEX_LOG2(part->h);
            if (part->th < 7 || part->tw < 7) {
                if (part->tw < part->th) {
                    part->tw = part->th;
                } else {
                    part->th = part->tw;
                }
            }
            part->tbw = (1 << part->tw) >> 6;
            if (part->tbw == 0) {
                part->tbw = 1;
            }
            rw = 1.0f / (1 << part->tw);
            rh = 1.0f / (1 << part->th);

            part->ver[0][0] = part->ver[1][0] = -pobj->mx + 1;
            part->ver[2][0] = part->ver[3][0] = pobj->u1 - pobj->u0 - pobj->mx - 1;
            part->ver[0][1] = part->ver[2][1] = pobj->my + 1;
            part->ver[1][1] = part->ver[3][1] = part->h + pobj->my - 1;

            if (pobj->flg & OBJ_MIRROR) {
                part->tex[0][0] = part->tex[1][0] = (pobj->u1 - 1) * bw;
                part->tex[2][0] = part->tex[3][0] = (pobj->u0 + 1) * bw;
                part->tex2[0][0] = part->tex2[1][0] = (part->w - (16 - pobj->u1 % 16) % 16 - 1) * rw;
                part->tex2[2][0] = part->tex2[3][0] = (pobj->u0 % 16 + 1) * rw;
            } else {
                part->tex[0][0] = part->tex[1][0] = (pobj->u0 + 1) * bw;
                part->tex[2][0] = part->tex[3][0] = (pobj->u1 - 1) * bw;
                part->tex2[0][0] = part->tex2[1][0] = (pobj->u0 % 16 + 1) * rw;
                part->tex2[2][0] = part->tex2[3][0] = (part->w - (16 - pobj->u1 % 16) % 16 - 1) * rw;
            }
            if (pobj->flg & OBJ_UPSIDE_DOWN) {
                part->tex[0][1] = part->tex[2][1] = (pobj->v1 - 1) * bh;
                part->tex[1][1] = part->tex[3][1] = (pobj->v0 + 1) * bh;
                part->tex2[0][1] = part->tex2[2][1] = (part->h - 1) * rh;
                part->tex2[1][1] = part->tex2[3][1] = rh;
            } else {
                part->tex[0][1] = part->tex[2][1] = (pobj->v0 + 1) * bh;
                part->tex[1][1] = part->tex[3][1] = (pobj->v1 - 1) * bh;
                part->tex2[0][1] = part->tex2[2][1] = rh;
                part->tex2[1][1] = part->tex2[3][1] = (part->h - 1) * rh;
            }
            part++;
            pobj++;
        }
    } else {
        for (i = 0; i < apdw->part_nums; i++) {
            // the same again: the original has it written out twice
            __asm__(
                    "vmove.xyzw $vf1, $vf0\n"
                    "vaddw.z $vf1, $vf1, $vf0w\n"
                    "sqc2 $vf0, 0(%0)\n"
                    "sqc2 $vf0, 0x10(%0)\n"
                    "sqc2 $vf0, 0x20(%0)\n"
                    "sqc2 $vf0, 0x30(%0)\n"
                    "sqc2 $vf1, 0x40(%0)\n"
                    "sqc2 $vf1, 0x50(%0)\n"
                    "sqc2 $vf1, 0x60(%0)\n"
                    "sqc2 $vf1, 0x70(%0)\n"
                    "sqc2 $vf1, 0x80(%0)\n"
                    "sqc2 $vf1, 0x90(%0)\n"
                    "sqc2 $vf1, 0xa0(%0)\n"
                    "sqc2 $vf1, 0xb0(%0)\n"
                    : : "r"(part));
            part->s_pos[0] = pobj->x;
            part->s_pos[1] = pobj->y;
            part->s_rot = -(float) pobj->rot * DEGREE;
            part->s_scale[0] = pobj->scale_x * 0.01f;
            part->s_scale[1] = pobj->scale_y * 0.01f;

            part->e_pos[0] = pobj->x2 - part->s_pos[0];
            part->e_pos[1] = pobj->y2 - part->s_pos[1];
            part->e_rot = -(float) pobj->rot2 * DEGREE - part->s_rot;
            part->e_scale[0] = pobj->scale_x2 * 0.01f - part->s_scale[0];
            part->e_scale[1] = pobj->scale_y2 * 0.01f - part->s_scale[1];

            part->u = pobj->u0;
            part->v = pobj->v0;
            part->w = pobj->u1 - pobj->u0;
            part->h = pobj->v1 - pobj->v0;

            part->tw = TEX_LOG2(part->w);
            part->th = TEX_LOG2(part->h);
            part->tbw = (1 << part->tw) >> 6;
            if (part->tbw == 0) {
                part->tbw = 1;
            }
            rw = 1.0f / (1 << part->tw);
            rh = 1.0f / (1 << part->th);

            part->ver[0][0] = part->ver[1][0] = -pobj->mx + 1;
            part->ver[2][0] = part->ver[3][0] = part->w - pobj->mx - 1;
            part->ver[0][1] = part->ver[2][1] = pobj->my + 1;
            part->ver[1][1] = part->ver[3][1] = part->h + pobj->my - 1;

            if (pobj->flg & OBJ_MIRROR) {
                part->tex[0][0] = part->tex[1][0] = (pobj->u1 - 1) * bw;
                part->tex[2][0] = part->tex[3][0] = (pobj->u0 + 1) * bw;
                part->tex2[0][0] = part->tex2[1][0] = (part->w - 1) * rw;
                part->tex2[2][0] = part->tex2[3][0] = rw;
            } else {
                part->tex[0][0] = part->tex[1][0] = (pobj->u0 + 1) * bw;
                part->tex[2][0] = part->tex[3][0] = (pobj->u1 - 1) * bw;
                part->tex2[0][0] = part->tex2[1][0] = rw;
                part->tex2[2][0] = part->tex2[3][0] = (part->w - 1) * rw;
            }
            if (pobj->flg & OBJ_UPSIDE_DOWN) {
                part->tex[0][1] = part->tex[2][1] = (pobj->v1 - 1) * bh;
                part->tex[1][1] = part->tex[3][1] = (pobj->v0 + 1) * bh;
                part->tex2[0][1] = part->tex2[2][1] = (part->h - 1) * rh;
                part->tex2[1][1] = part->tex2[3][1] = rh;
            } else {
                part->tex[0][1] = part->tex[2][1] = (pobj->v0 + 1) * bh;
                part->tex[1][1] = part->tex[3][1] = (pobj->v1 - 1) * bh;
                part->tex2[0][1] = part->tex2[2][1] = rh;
                part->tex2[1][1] = part->tex2[3][1] = (part->h - 1) * rh;
            }
            part++;
            pobj++;
        }
    }
    apdw->flg |= APD_PARTS_SET;
}

/*
================
kkSetApdLight

per: 0 is the light of the world, 100 none of it. Always bright if it is negative.
================
*/
void kkSetApdLight(APD_WORK *apdw, int per)
{
    if (per >= 0) {
        apdw->light_per = (100 - (per > 100 ? 100 : per)) * 0.01f;
    } else {
        apdw->light_per = 1.0f;
    }
}

/*
================
kkSetVu1Env

Loads the programs of both vector units, and sends vector unit 1 what they need for all of this picture: the matrix to the screen, the light and the
fog
================
*/
void kkSetVu1Env(void)
{
    kkVu1EnvPacket *kkenv = (kkVu1EnvPacket *) 0x70002000;

    SEND_VIF1((u_int) vu1_main_code & 0x0FFFFFFF);
    kkCopyMatrix(kkenv->World_screen, view.ws);
    kkCopyMatrix(kkenv->Normal_light, light.nl);
    kkCopyMatrix(kkenv->Light_color, light.lc);
    kkCopyMatrix(kkenv->Fog_param, light.k);
    kkenv->dmatag.ul128 = 0;
    kkenv->dmatag.ui32[0] = 0x70000011;
    kkenv->dmatag.ui32[2] = 0x10000000;
    kkenv->dmatag.ui32[3] = 0x6C100000;
    kkenv->Vifend.ui32[0] = 0;
    kkenv->Vifend.ui32[1] = 0x3000080;
    kkenv->Vifend.ui32[2] = 0x20001C0;
    kkenv->Vifend.ui32[3] = SCE_VIF1_SET_MSCALF((u_int) VU1_SET_REG_MAIN >> 3, 0);
    sceGsSyncPath(0, 0);
    SEND_VIF1((u_int) kkenv | DMA_SPR);
    sceGsSyncPath(0, 0);
    SEND_VIF0((u_int) vu0_sub_code & 0x0FFFFFFF);
    sceGsSyncPath(0, 0);
}
