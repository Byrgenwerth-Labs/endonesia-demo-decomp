/*
====================================================================================================

    effect.c -- the light of the day, and the effects that change the whole picture: masks of a
    colour, sandstorm, the view through binoculars, the picture that is shown again larger, darker
    or turned

    The scripts call for effects by number, kkEffectOn and kkEffectOff. Some of them only set a value
    or a flag here, in KK_EFFECT.flg or GAME_WORK.effect_flg, and other files do the rest.
    kkExecEffect works out the next picture of all that runs, kkDispEffect draws what lies above the
    world.

    Many effects take the picture itself as a texture: the one before (it stands in the other of the
    two frame buffers) or a copy of the one that is just being drawn (kkBackupDrawFrame).

====================================================================================================
*/
#include "common.h"
#include "../disp/inline.h"

#define FADE_ALL 0                        // KK_EFFECT.fade_mode: fade_col covers everything
#define FADE_MID 1                        // ... the world and the display at the top
#define FADE_LOW 2                        // ... only the world

#define FRAME_ADRS(n) ((n) * 0x700)       // in the GS's memory: the two frame buffers, 0 and 1

#define SCREEN_X0 1792.0f                 // the picture's corners in the GS's drawing area, whose middle is 2048, 2048
#define SCREEN_Y0 1936.0f
#define SCREEN_X1 2304.0f
#define SCREEN_Y1 2160.0f
#define MIX_EMBOSS SCE_GS_SET_ALPHA(1, 0, 0, 1, 0)       // as MIX_ALPHA: what is there comes out as far as it differs
#define MIX_FRAME SCE_GS_SET_ALPHA(0, 1, 1, 1, 0)        // as far as the alpha of what is there says
#define CLAMP_BOTH SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0)    // a texture doesn't go on behind its edge

static u_int r_next = 1;
// The weather for each hour of the day, and the first two again: kkRisingSun reads two entries further. Sunlight, alpha of the shadows,
// near and far end of the fog, its colour
static KK_WEATHER env_table[] = {
    { { 0.3f, 0.3f, 0.5f }, 0.0f, { 6000.0f, 10000.0f }, { 16.0f, 16.0f, 64.0f } },
    { { 0.3f, 0.3f, 0.5f }, 0.0f, { 6000.0f, 10000.0f }, { 16.0f, 16.0f, 64.0f } },
    { { 0.2f, 0.2f, 0.4f }, 0.0f, { 6000.0f, 10000.0f }, { 0.0f, 0.0f, 32.0f } },
    { { 0.3f, 0.3f, 0.5f }, 0.0f, { 6000.0f, 10000.0f }, { 32.0f, 32.0f, 96.0f } },
    { { 0.4f, 0.4f, 0.5f }, 0.0f, { 6000.0f, 10000.0f }, { 64.0f, 64.0f, 128.0f } },
    { { 0.4f, 0.4f, 0.5f }, 0.0f, { 4000.0f, 8000.0f }, { 128.0f, 128.0f, 128.0f } },
    { { 0.5f, 0.5f, 0.5f }, 0.0f, { 4000.0f, 8000.0f }, { 128.0f, 128.0f, 128.0f } },
    { { 0.6f, 0.6f, 0.6f }, 128.0f, { 6000.0f, 10000.0f }, { 64.0f, 128.0f, 128.0f } },
    { { 0.7f, 0.7f, 0.7f }, 128.0f, { 6000.0f, 10000.0f }, { 96.0f, 128.0f, 192.0f } },
    { { 0.8f, 0.8f, 0.8f }, 128.0f, { 6000.0f, 10000.0f }, { 96.0f, 128.0f, 192.0f } },
    { { 0.9f, 0.9f, 0.9f }, 128.0f, { 6000.0f, 10000.0f }, { 96.0f, 128.0f, 192.0f } },
    { { 0.9f, 0.9f, 0.9f }, 128.0f, { 6000.0f, 10000.0f }, { 128.0f, 192.0f, 255.0f } },
    { { 1.0f, 1.0f, 1.0f }, 128.0f, { 6000.0f, 10000.0f }, { 128.0f, 192.0f, 255.0f } },
    { { 1.0f, 1.0f, 1.0f }, 128.0f, { 6000.0f, 10000.0f }, { 128.0f, 192.0f, 255.0f } },
    { { 1.0f, 1.0f, 1.0f }, 128.0f, { 6000.0f, 10000.0f }, { 128.0f, 192.0f, 255.0f } },
    { { 1.0f, 1.0f, 1.0f }, 128.0f, { 6000.0f, 10000.0f }, { 128.0f, 192.0f, 255.0f } },
    { { 1.0f, 1.0f, 1.0f }, 128.0f, { 6000.0f, 10000.0f }, { 128.0f, 192.0f, 255.0f } },
    { { 1.0f, 0.8f, 0.7f }, 128.0f, { 6000.0f, 10000.0f }, { 255.0f, 128.0f, 64.0f } },
    { { 1.0f, 0.6f, 0.6f }, 128.0f, { 6000.0f, 10000.0f }, { 255.0f, 128.0f, 64.0f } },
    { { 0.4f, 0.4f, 0.6f }, 0.0f, { 6000.0f, 10000.0f }, { 64.0f, 64.0f, 128.0f } },
    { { 0.3f, 0.3f, 0.5f }, 0.0f, { 6000.0f, 10000.0f }, { 32.0f, 32.0f, 96.0f } },
    { { 0.3f, 0.3f, 0.5f }, 0.0f, { 6000.0f, 10000.0f }, { 16.0f, 16.0f, 64.0f } },
    { { 0.3f, 0.3f, 0.5f }, 0.0f, { 6000.0f, 10000.0f }, { 16.0f, 16.0f, 64.0f } },
    { { 0.3f, 0.3f, 0.5f }, 0.0f, { 6000.0f, 10000.0f }, { 16.0f, 16.0f, 64.0f } },
    { { 0.3f, 0.3f, 0.5f }, 0.0f, { 6000.0f, 10000.0f }, { 16.0f, 16.0f, 64.0f } },
    { { 0.3f, 0.3f, 0.5f }, 0.0f, { 6000.0f, 10000.0f }, { 16.0f, 16.0f, 64.0f } }
};
static KK_WEATHER dungeon_env = { { 0.0f }, 0.0f, { 6000.0f, 8000.0f }, { 0.0f } };
static KK_WEATHER rain_env = { { 0.1f, 0.1f, 0.3f }, 0.0f, { 4000.0f, 6000.0f }, { 64.0f, 96.0f, 128.0f } };
static KK_WEATHER thunder_env = { { 1.0f, 1.0f, 1.0f }, 128.0f, { 2800.0f, 8000.0f }, { 255.0f, 255.0f, 192.0f } };
KK_WEATHER forest_env = { { 0.0f }, 128.0f, { 4500.0f, 5300.0f }, { 0.0f } };
KK_EFFECT kke;
int rain_level;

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
kkRisingSun

Light, shadow and fog for the time of the day, between the entries of two hours in env_table, with rain and lightning mixed in. In a dungeon they are
always the same
================
*/
void kkRisingSun(void)
{
    sceVu0FMATRIX mSun;
    sceVu0FVECTOR vSun = { 0.0f, 30.0f, 0.0f, 0.0f };
    float mul;
    float near;
    float far;
    float col[3];
    int i;
    KK_WEATHER *he0;
    KK_WEATHER *he1;
    KK_WEATHER *he2;
    int time;    // our name
    int hour;    // our name

    time = pGameWork->clock % CLOCK_DAY;
    hour = time / CLOCK_HOUR;
    mul = (time - hour * CLOCK_HOUR) / (float) CLOCK_HOUR;
    he0 = &env_table[hour];
    he1 = &env_table[hour + 1];
    he2 = &env_table[hour + 2];

    if (pGameWork->effect_flg & EFFECT_DUNGEON) {
        for (i = 0; i < 3; i++) {
            light.c0[i] = dungeon_env.sun_col[i];
            light.c2[i] = dungeon_env.sun_col[i] * 0.7f + 0.1f;
            light.c1[i] = 0.2f;
            col[i] = dungeon_env.fog_col[i];
        }
        kks.col[1][3] = kks.col[3][3] = dungeon_env.shadow_alpha;
        near = dungeon_env.fog[0];
        far = dungeon_env.fog[1];
    } else {
        for (i = 0; i < 3; i++) {
            light.c0[i] = he0->sun_col[i] + (he1->sun_col[i] - he0->sun_col[i]) * mul;
            light.c2[i] = light.c0[i] * 0.7f + 0.1f;
            light.c1[i] = he1->sun_col[i] + (he2->sun_col[i] - he1->sun_col[i]) * mul;
            col[i] = he0->fog_col[i] + (he1->fog_col[i] - he0->fog_col[i]) * mul;
        }
        kks.col[1][3] = kks.col[3][3] = he0->shadow_alpha + (he1->shadow_alpha - he0->shadow_alpha) * mul;
        near = he0->fog[0] + (he1->fog[0] - he0->fog[0]) * mul;
        far = he0->fog[1] + (he1->fog[1] - he0->fog[1]) * mul;
        kks.sun_rot = 0.0f;

        if (kke.flg & KKE_RAIN) {
            for (i = 0; i < 3; i++) {
                light.c0[i] = light.c0[i] * (128.0f - kke.rain_fade) / 128.0f + rain_env.sun_col[i] * kke.rain_fade / 128.0f;
                light.c2[i] = light.c0[i] * 0.7f + 0.1f;
                col[i] = col[i] * (128.0f - kke.rain_fade) / 128.0f + rain_env.fog_col[i] * kke.rain_fade / 128.0f;
            }
            kks.col[1][3] = kks.col[3][3] = kks.col[1][3] * (128.0f - kke.rain_fade) / 128.0f + rain_env.shadow_alpha * kke.rain_fade / 128.0f;
            near = near * (128.0f - kke.rain_fade) / 128.0f + rain_env.fog[0] * kke.rain_fade / 128.0f;
            far = far * (128.0f - kke.rain_fade) / 128.0f + rain_env.fog[1] * kke.rain_fade / 128.0f;
        }
        if (kke.flg & KKE_THUNDER) {
            for (i = 0; i < 3; i++) {
                light.c0[i] = light.c0[i] * (1.0f - kke.thunder_fade) + thunder_env.sun_col[i] * kke.thunder_fade;
                light.c2[i] = light.c0[i] * 0.7f + 0.1f;
                col[i] = col[i] * (1.0f - kke.thunder_fade) + thunder_env.fog_col[i] * kke.thunder_fade;
            }
            kks.col[1][3] = kks.col[3][3] = kks.col[1][3] * (1.0f - kke.thunder_fade) + thunder_env.shadow_alpha * kke.thunder_fade;
            near = near * (1.0f - kke.thunder_fade) + thunder_env.fog[0] * kke.thunder_fade;
            far = far * (1.0f - kke.thunder_fade) + thunder_env.fog[1] * kke.thunder_fade;
        }
        kks.sun_rot = -((float) time * 360.0f / (float) CLOCK_DAY - 180.0f) * KK_PI / 180.0f;
    }

    kkSetFog(&kkfog, 0.0f, 255.0f, near, far);
    kkSetFogColor(&kkfog, col[0], col[1], col[2]);

    kkUnitMatrix(mSun);
    sceVu0RotMatrixZ(mSun, mSun, kks.sun_rot);
    sceVu0ApplyMatrix(vSun, mSun, vSun);
    vSun[1] += 80.0f;
    kks.ld0[0] = light.ld0[0] = vSun[0];
    kks.ld0[1] = light.ld0[1] = vSun[1];
    kks.ld0[2] = light.ld0[2] = 30.0f;
    kks.ld0[3] = light.ld0[3] = 1.0f;
    sceVu0DropShadowMatrix(kks.sm, kks.ld0, 0.0f, 1.0f, 0.0f, 0);
}

/*
================
kkSetScreenDrawEnv

Gets the graphics unit ready to draw over the whole picture with efe_tex. mask: the bits of a pixel that stay as they are, 0xFF000000 for the alpha
================
*/
void kkSetScreenDrawEnv(u_int mask, u_long alpha, u_long clamp)
{
    QWdata *buf = (QWdata *) 0x70000000;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(9, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = view.de->frame1.FBP | view.de->frame1.FBW << 16 | view.de->frame1.PSM << 24 | (u_long) mask << 32;
    buf[1].ul64[1] = SCE_GS_FRAME_1;
    buf[2].ul128 = view.zbuf_nw.ul128;
    buf[3].ul64[0] = TEST_NONE;
    buf[3].ul64[1] = SCE_GS_TEST_1;
    buf[4].ul64[0] = alpha;
    buf[4].ul64[1] = SCE_GS_ALPHA_1;
    buf[5].ul64[0] = 0;
    buf[5].ul64[1] = SCE_GS_FBA_1;
    buf[6].ul64[0] = 0;
    buf[6].ul64[1] = SCE_GS_TEXFLUSH;
    buf[7].ul64[0] = SCE_GS_SET_TEX0(PARTICLE_TEX_ADRS, 2, SCE_GS_PSMT8, 7, 8, 1, 0, PARTICLE_TEX_ADRS, SCE_GS_PSMCT32, 0, 0, 1);
    buf[7].ul64[1] = SCE_GS_TEX0_1;
    buf[8].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[8].ul64[1] = SCE_GS_TEX1_1;
    buf[9].ul64[0] = clamp;
    buf[9].ul64[1] = SCE_GS_CLAMP_1;
    SEND_GIF((u_int) buf | DMA_SPR, 10);
    sceGsSyncPath(0, 0);
}

/*
================
kkFinalFantasy

Mixes the picture with itself, turned by rot degrees and a little larger. From one picture to the next it becomes a whirl. ox and oy aren't used
================
*/
void kkFinalFantasy(float rot, float ox, float oy, float alpha)
{
    QWdata *buf = (QWdata *) 0x70000000;
    float sin_x;
    float sin_y;
    float cos_x;
    float cos_y;

    // A copy of the picture, and the copy back over the whole screen
    buf[0].ul64[0] = SCE_GIF_SET_TAG(4, 0, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_BITBLTBUF(FRAME_ADRS(fr), 8, SCE_GS_PSMCT32, BACKUP_ADRS, 8, SCE_GS_PSMCT32);
    buf[1].ul64[1] = SCE_GS_BITBLTBUF;
    buf[2].ul64[0] = SCE_GS_SET_TRXPOS(0, 0, 0, 0, 0);
    buf[2].ul64[1] = SCE_GS_TRXPOS;
    buf[3].ul64[0] = SCE_GS_SET_TRXREG(512, 224);
    buf[3].ul64[1] = SCE_GS_TRXREG;
    buf[4].ul64[0] = SCE_GS_SET_TRXDIR(2);
    buf[4].ul64[1] = SCE_GS_TRXDIR;
    buf[5].ul64[0] = SCE_GIF_SET_TAG(7, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 0, 0, 1, 0, 0), 0, 1);
    buf[5].ul64[1] = SCE_GIF_PACKED_AD;
    buf[6].ul64[0] = SCE_GS_SET_TEX0(BACKUP_ADRS, 8, SCE_GS_PSMCT32, 9, 8, 0, 0, 0, 0, 0, 0, 0);
    buf[6].ul64[1] = SCE_GS_TEX0_1;
    buf[7].ul64[0] = SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0);
    buf[7].ul64[1] = SCE_GS_TEX1_1;
    buf[8].ul64[0] = SCE_GS_SET_RGBAQ(128, 128, 128, 128, 0);
    buf[8].ul64[1] = SCE_GS_RGBAQ;
    buf[9].ul64[0] = SCE_GS_SET_UV(0, 0);
    buf[9].ul64[1] = SCE_GS_UV;
    buf[10].ul64[0] = SCE_GS_SET_XYZ(1792 << 4, 1936 << 4, 0);
    buf[10].ul64[1] = SCE_GS_XYZ2;
    buf[11].ul64[0] = SCE_GS_SET_UV(512 << 4, 224 << 4);
    buf[11].ul64[1] = SCE_GS_UV;
    buf[12].ul64[0] = SCE_GS_SET_XYZ(2304 << 4, 2160 << 4, 0);
    buf[12].ul64[1] = SCE_GS_XYZ2;
    SEND_GIF((u_int) buf | DMA_SPR, 13);
    sceGsSyncPath(0, 0);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(5, 0, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_TEX0(BACKUP_ADRS, 8, SCE_GS_PSMCT32, 9, 8, 0, 0, 0, 0, 0, 0, 0);
    buf[1].ul64[1] = SCE_GS_TEX0_1;
    buf[2].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[2].ul64[1] = SCE_GS_TEX1_1;
    buf[3].ul64[0] = MIX_ALPHA;
    buf[3].ul64[1] = SCE_GS_ALPHA_1;
    buf[4].ul64[0] = SCE_GS_SET_RGBAQ(128, 128, 128, (int) alpha, 0);
    buf[4].ul64[1] = SCE_GS_RGBAQ;
    buf[5].ul64[0] = SCE_GS_SET_XYOFFSET(1792 << 4, (1936 << 4) + 8);
    buf[5].ul64[1] = SCE_GS_XYOFFSET_1;
    buf[6].ul64[0] = SCE_GIF_SET_TAG(1, 0, 1, SCE_GS_SET_PRIM(4, 0, 1, 0, 1, 0, 1, 0, 0), 0, 8);
    buf[6].ul64[1] = 0x53535353;    // four times UV and XYZ2

    sin_x = sinf(rot * DEGREE) * 260.0f;
    sin_y = sinf(rot * DEGREE) * 228.0f;
    cos_x = cosf(rot * DEGREE) * 260.0f;
    cos_y = cosf(rot * DEGREE) * 228.0f;
    kkFTOI4Vector2D(buf[7].ivec, 0.0f, 0.0f);
    kkFTOI4Vector2D(buf[9].ivec, 0.0f, 224.0f);
    kkFTOI4Vector2D(buf[11].ivec, 512.0f, 0.0f);
    kkFTOI4Vector2D(buf[13].ivec, 512.0f, 224.0f);
    kkFTOI4Vector2D(buf[8].ivec, 2048.0f - cos_x + sin_y, (-sin_x - cos_y) * 0.5f + 2048.0f);
    kkFTOI4Vector2D(buf[10].ivec, 2048.0f - cos_x - sin_y, (-sin_x + cos_y) * 0.5f + 2048.0f);
    kkFTOI4Vector2D(buf[12].ivec, 2048.0f + cos_x + sin_y, (sin_x - cos_y) * 0.5f + 2048.0f);
    kkFTOI4Vector2D(buf[14].ivec, 2048.0f + cos_x - sin_y, (sin_x + cos_y) * 0.5f + 2048.0f);

    // guess: a very weak white over everything, so that the picture doesn't become darker each time
    buf[15].ul64[0] = SCE_GIF_SET_TAG(6, 1, 1, SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 0, 0, 0), 0, 1);
    buf[15].ul64[1] = SCE_GIF_PACKED_AD;
    buf[16].ul64[0] = MIX_LIGHT;
    buf[16].ul64[1] = SCE_GS_ALPHA_1;
    buf[17].ul64[0] = SCE_GS_SET_RGBAQ(128, 128, 128, 1, 0);
    buf[17].ul64[1] = SCE_GS_RGBAQ;
    buf[18].ul64[0] = SCE_GS_SET_XYZ(1792 << 4, 1936 << 4, 0);
    buf[18].ul64[1] = SCE_GS_XYZ2;
    buf[19].ul64[0] = SCE_GS_SET_XYZ(2304 << 4, 2160 << 4, 0);
    buf[19].ul64[1] = SCE_GS_XYZ2;
    buf[20].ul64[0] = MIX_ALPHA;
    buf[20].ul64[1] = SCE_GS_ALPHA_1;
    buf[21].ul64[0] = SCE_GS_SET_XYOFFSET((int) view.de->xyoffset1.OFX, (int) view.de->xyoffset1.OFY);
    buf[21].ul64[1] = SCE_GS_XYOFFSET_1;
    SEND_GIF((u_int) buf | DMA_SPR, 22);
    sceGsSyncPath(0, 0);
}

/*
================
kkEmbossOff

Takes the picture before, moved by x and y, off this one: edges come out as in a relief, and a menu's background gets a structure
================
*/
void kkEmbossOff(float x, float y, float alpha)
{
    QWdata *buf = (QWdata *) 0x70000000;

    kkSetScreenDrawEnv(0xFF000000, MIX_EMBOSS, CLAMP_BOTH);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 9);
    buf[0].ul64[1] = 0xE5353EEEE;    // four registers with their numbers, twice UV and XYZ2, and one more
    buf[1].ul64[0] = 0;
    buf[1].ul64[1] = SCE_GS_TEXFLUSH;
    buf[2].ul64[0] = SCE_GS_SET_TEX0(FRAME_ADRS(1 - fr), 8, SCE_GS_PSMCT32, 9, 8, 0, 0, 0, 0, 0, 0, 0);
    buf[2].ul64[1] = SCE_GS_TEX0_1;
    buf[3].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[3].ul64[1] = SCE_GS_TEX1_1;
    buf[4].ul64[0] = SCE_GS_SET_RGBAQ(128, 128, 128, (int) alpha, 1);
    buf[4].ul64[1] = SCE_GS_RGBAQ;
    kkFTOI4Vector2D(buf[5].ivec, 0.0f, 0.0f);
    kkFTOI4Vector2D(buf[6].ivec, SCREEN_X0 + x, SCREEN_Y0 + y);
    kkFTOI4Vector2D(buf[7].ivec, 512.0f, 224.0f);
    kkFTOI4Vector2D(buf[8].ivec, SCREEN_X1 + x, SCREEN_Y1 + y);
    buf[9].ul64[0] = MIX_ALPHA;
    buf[9].ul64[1] = SCE_GS_ALPHA_1;
    SEND_GIF((u_int) buf | DMA_SPR, 10);
    sceGsSyncPath(0, 0);
}

/*
================
kkDrawHalo

The light around a god: 256 rays from the middle of the screen, half of which turn the other way, and a bright spot. It comes with view.fade, and
kke.gzoom makes it larger or smaller
================
*/
void kkDrawHalo(vois)    // sic: `void` was meant, and the compiler took it for a parameter's name
{
    sceVu0FVECTOR vec;
    sceVu0IVECTOR ivec;
    int i;
    float rad;
    float fade;
    QWdata *buf = (QWdata *) 0x70000000;    // our name
    static float rot = -KK_PI;

    rot += DEGREE * 4.0f;
    if (rot > KK_PI) {
        rot -= KK_PI * 2.0f;
    }

    buf[0].ul64[0] = SCE_GIF_SET_TAG(5, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    buf[3].ul64[0] = MIX_ALPHA;
    buf[3].ul64[1] = SCE_GS_ALPHA_1;
    buf[4].ul64[0] = TEST_NONE;
    buf[4].ul64[1] = SCE_GS_TEST_1;
    buf[5].ul64[0] = 0;
    buf[5].ul64[1] = SCE_GS_FBA_1;
    SEND_GIF((u_int) buf | DMA_SPR, 6);
    sceGsSyncPath(0, 0);

    fade = view.fade < 64.0f ? 0.0f : (view.fade - 64.0f) * 2.0f / 128.0f;
    for (i = 0; i < 128; i++) {
        buf[0].ul64[0] = SCE_GIF_SET_TAG(5, 1, 0, 0, 0, 1);
        buf[0].ul64[1] = SCE_GIF_PACKED_AD;
        buf[1].ul64[0] = SCE_GS_SET_RGBAQ(255, 255, 255, 128, 1);
        buf[1].ul64[1] = SCE_GS_RGBAQ;
        buf[2].ul64[0] = SCE_GS_SET_PRIM(1, 1, 0, 0, 1, 1, 0, 0, 0);
        buf[2].ul64[1] = SCE_GS_PRIM;
        vec[0] = 2048.0f;
        vec[1] = 2048.0f;
        kkFTOI4Vector(ivec, vec);
        buf[3].ul64[0] = SCE_GS_SET_XYZ(ivec[0], ivec[1], 0);
        buf[3].ul64[1] = SCE_GS_XYZ2;
        buf[4].ul64[0] = SCE_GS_SET_RGBAQ(0, 0, 0, 128, 1);
        buf[4].ul64[1] = SCE_GS_RGBAQ;
        rad = sinf(rot + i * (KK_PI * 14.0f) / 128.0f);
        vec[0] = 2048.0f + sinf(i * (KK_PI / 64.0f)) * fade * (rad * 32.0f + 224.0f) * kke.gzoom;
        vec[1] = 2048.0f + cosf(i * (KK_PI / 64.0f)) * fade * (rad * 16.0f + 112.0f) * kke.gzoom;
        kkFTOI4Vector(ivec, vec);
        buf[5].ul64[0] = SCE_GS_SET_XYZ(ivec[0], ivec[1], 0);
        buf[5].ul64[1] = SCE_GS_XYZ2;
        SEND_GIF((u_int) buf | DMA_SPR, 6);
        sceGsSyncPath(0, 0);
    }
    for (i = 0; i < 128; i++) {
        buf[0].ul64[0] = SCE_GIF_SET_TAG(5, 1, 0, 0, 0, 1);
        buf[0].ul64[1] = SCE_GIF_PACKED_AD;
        buf[1].ul64[0] = SCE_GS_SET_RGBAQ(255, 255, 255, 128, 1);
        buf[1].ul64[1] = SCE_GS_RGBAQ;
        buf[2].ul64[0] = SCE_GS_SET_PRIM(1, 1, 0, 0, 1, 1, 0, 0, 0);
        buf[2].ul64[1] = SCE_GS_PRIM;
        vec[0] = 2048.0f;
        vec[1] = 2048.0f;
        kkFTOI4Vector(ivec, vec);
        buf[3].ul64[0] = SCE_GS_SET_XYZ(ivec[0], ivec[1], 0);
        buf[3].ul64[1] = SCE_GS_XYZ2;
        buf[4].ul64[0] = SCE_GS_SET_RGBAQ(0, 0, 0, 128, 1);
        buf[4].ul64[1] = SCE_GS_RGBAQ;
        rad = sinf(-rot + i * (KK_PI * 14.0f) / 128.0f);
        vec[0] = 2048.0f + sinf(i * (KK_PI / 64.0f) + KK_PI / 128.0f) * fade * (rad * 32.0f + 224.0f) * kke.gzoom;
        vec[1] = 2048.0f + cosf(i * (KK_PI / 64.0f) + KK_PI / 128.0f) * fade * (rad * 16.0f + 112.0f) * kke.gzoom;
        kkFTOI4Vector(ivec, vec);
        buf[5].ul64[0] = SCE_GS_SET_XYZ(ivec[0], ivec[1], 0);
        buf[5].ul64[1] = SCE_GS_XYZ2;
        SEND_GIF((u_int) buf | DMA_SPR, 6);
        sceGsSyncPath(0, 0);
    }

    buf[0].ul64[0] = SCE_GIF_SET_TAG(53, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_RGBAQ(255, 255, 255, 128, 1);
    buf[1].ul64[1] = SCE_GS_RGBAQ;
    buf[2].ul64[0] = SCE_GS_SET_PRIM(5, 1, 0, 0, 1, 1, 0, 0, 0);
    buf[2].ul64[1] = SCE_GS_PRIM;
    vec[0] = 2048.0f;
    vec[1] = 2048.0f;
    kkFTOI4Vector(ivec, vec);
    buf[3].ul64[0] = SCE_GS_SET_XYZ(ivec[0], ivec[1], 0);
    buf[3].ul64[1] = SCE_GS_XYZ2;
    buf[4].ul64[0] = SCE_GS_SET_RGBAQ(0, 0, 0, 128, 1);
    buf[4].ul64[1] = SCE_GS_RGBAQ;
    for (i = 1; i < 50; i++) {
        vec[0] = 2048.0f + sinf(i * 7.5f * DEGREE) * 128.0f * fade * kke.gzoom;
        vec[1] = 2048.0f + cosf(i * 7.5f * DEGREE) * 64.0f * fade * kke.gzoom;
        kkFTOI4Vector(ivec, vec);
        buf[i + 4].ul64[0] = SCE_GS_SET_XYZ(ivec[0], ivec[1], 0);
        buf[i + 4].ul64[1] = SCE_GS_XYZ2;
    }
    SEND_GIF((u_int) buf | DMA_SPR, 54);
    sceGsSyncPath(0, 0);
}

/*
================
kkSandStorm

Two layers of sand that fly over the picture. They stay with the ground when the camera moves, and each has a speed of its own. Their colour is that
of the day's light, a little paler
================
*/
void kkSandStorm(void)
{
    QWdata *buf = (QWdata *) 0x70000000;
    float dx;
    float dz;
    int r;
    int g;
    int b;

    // A piece of 32 x 32 pixels of efe_tex again and again: that at 32, 32, and for the second layer that at 0, 32
    kkSetScreenDrawEnv(0xFF000000, MIX_ALPHA, SCE_GS_SET_CLAMP(3, 3, 31, 32, 31, 32));

    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 12);
    buf[0].ul64[1] = 0xE5353EE5353E;    // for each layer a register with its number, then twice UV and XYZ2, and one more

    r = (light.c0[0] + (1.0f - light.c0[0]) * 0.3f) * 128.0f;
    g = (light.c0[1] + (1.0f - light.c0[1]) * 0.3f) * 128.0f;
    b = (light.c0[2] + (1.0f - light.c0[2]) * 0.3f) * 64.0f;
    buf[1].ul64[0] = SCE_GS_SET_RGBAQ(r, g, b, (int) (kke.sand_fade * 0.25f), 1);
    buf[1].ul64[1] = SCE_GS_RGBAQ;
    dx = ((int) (view.tpos[0] * 8.0f) + kke.timer * 24) % 512 / 16.0f;
    dz = ((int) (-view.tpos[2] * 6.0f) + kke.timer * 12) % 512 / 16.0f;
    kkFTOI4Vector2D(buf[2].ivec, dx, dz);
    kkFTOI4Vector2D(buf[3].ivec, SCREEN_X0, SCREEN_Y0);
    kkFTOI4Vector2D(buf[4].ivec, dx + 256.0f, dz + 256.0f);
    kkFTOI4Vector2D(buf[5].ivec, SCREEN_X1, SCREEN_Y1);

    r = (light.c0[0] + (1.0f - light.c0[0]) * 0.3f) * 128.0f;
    g = (light.c0[1] + (1.0f - light.c0[1]) * 0.3f) * 128.0f;
    b = (light.c0[2] + (1.0f - light.c0[2]) * 0.3f) * 64.0f;
    buf[6].ul64[0] = SCE_GS_SET_CLAMP(3, 3, 31, 0, 31, 32);
    buf[6].ul64[1] = SCE_GS_CLAMP_1;
    buf[7].ul64[0] = SCE_GS_SET_RGBAQ(r, g, b, (int) (kke.sand_fade * 0.5f), 1);
    buf[7].ul64[1] = SCE_GS_RGBAQ;
    dx = ((int) (view.tpos[0] * 8.0f) + kke.timer * 32) % 512 / 16.0f;
    dz = ((int) (-view.tpos[2] * 6.0f) + kke.timer * 8) % 512 / 16.0f;
    kkFTOI4Vector2D(buf[8].ivec, dx, dz);
    kkFTOI4Vector2D(buf[9].ivec, SCREEN_X0, SCREEN_Y0);
    kkFTOI4Vector2D(buf[10].ivec, dx + 256.0f, dz + 256.0f);
    kkFTOI4Vector2D(buf[11].ivec, SCREEN_X1, SCREEN_Y1);

    buf[12].ul64[0] = CLAMP_BOTH;
    buf[12].ul64[1] = SCE_GS_CLAMP_1;
    SEND_GIF((u_int) buf | DMA_SPR, 13);
    sceGsSyncPath(0, 0);
}

/*
================
kkZoomEffect

Draws the picture over itself four times, each time larger, so that it seems to burst out of the middle. alpha: how much of it is seen
================
*/
void kkZoomEffect(int alpha)
{
    QWdata *buf = (QWdata *) 0x70000000;
    int i;

    kkSetCircleDrawFrameAlpha(alpha);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(8, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_XYOFFSET(1792 << 4, (1936 << 4) + 8);
    buf[1].ul64[1] = SCE_GS_XYOFFSET_1;
    buf[2].ul128 = view.frame_rgb.ul128;
    buf[3].ul128 = view.zbuf_nw.ul128;
    buf[4].ul64[0] = MIX_FRAME;
    buf[4].ul64[1] = SCE_GS_ALPHA_1;
    buf[5].ul64[0] = 0;
    buf[5].ul64[1] = SCE_GS_TEXFLUSH;
    buf[6].ul64[0] = SCE_GS_SET_TEX0(BACKUP_ADRS, 8, SCE_GS_PSMCT32, 9, 8, 0, 0, 0, 0, 0, 0, 0);
    buf[6].ul64[1] = SCE_GS_TEX0_1;
    buf[7].ul64[0] = SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0);
    buf[7].ul64[1] = SCE_GS_TEX1_1;
    buf[8].ul64[0] = SCE_GS_SET_RGBAQ(128, 128, 128, 128, 1);
    buf[8].ul64[1] = SCE_GS_RGBAQ;
    SEND_GIF((u_int) buf | DMA_SPR, 9);
    sceGsSyncPath(0, 0);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(4, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 4);
    buf[0].ul64[1] = 0x5353;    // twice UV and XYZ2
    for (i = 0; i < 4; i++) {
        kkFTOI4Vector2D(buf[i * 4 + 1].ivec, (i + 1) * 8.0f, (i + 1) * 4.0f);
        kkFTOI4Vector2D(buf[i * 4 + 2].ivec, SCREEN_X0, SCREEN_Y0);
        kkFTOI4Vector2D(buf[i * 4 + 3].ivec, 512.0f - (i + 1) * 8.0f, 224.0f - (i + 1) * 4.0f);
        kkFTOI4Vector2D(buf[i * 4 + 4].ivec, SCREEN_X1, SCREEN_Y1);
    }
    buf[17].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    buf[17].ul64[1] = SCE_GIF_PACKED_AD;
    buf[18].ul64[0] = SCE_GS_SET_XYOFFSET((int) view.de->xyoffset1.OFX, (int) view.de->xyoffset1.OFY);
    buf[18].ul64[1] = SCE_GS_XYOFFSET_1;
    SEND_GIF((u_int) buf | DMA_SPR, 19);
    sceGsSyncPath(0, 0);
}

/*
================
kkNegaPosi

Mixes the picture with its negative: white, less the picture before. Nothing in the demo calls it
================
*/
void kkNegaPosi(int alpha)
{
    QWdata *buf = (QWdata *) 0x70000000;

    // The place of the copy becomes white
    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 0, 0, 0), 0, 7);
    buf[0].ul64[1] = 0x55EEEEE;    // five registers with their numbers, and twice XYZ2
    buf[1].ul64[0] = BACKUP_ADRS / 32 | 8 << 16 | SCE_GS_PSMCT32 << 24;
    buf[1].ul64[1] = SCE_GS_FRAME_1;
    buf[2].ul64[0] = SCE_GS_SET_ZBUF(0, 0, 1);
    buf[2].ul64[1] = SCE_GS_ZBUF_1;
    buf[3].ul64[0] = MIX_ALPHA;
    buf[3].ul64[1] = SCE_GS_ALPHA_1;
    buf[4].ul64[0] = TEST_NONE;
    buf[4].ul64[1] = SCE_GS_TEST_1;
    buf[5].ul64[0] = SCE_GS_SET_RGBAQ(255, 255, 255, 128, 0);
    buf[5].ul64[1] = SCE_GS_RGBAQ;
    kkFTOI4Vector2D(buf[6].ivec, SCREEN_X0, SCREEN_Y0);
    kkFTOI4Vector2D(buf[7].ivec, SCREEN_X1, SCREEN_Y1);
    SEND_GIF((u_int) buf | DMA_SPR, 8);
    sceGsSyncPath(0, 0);

    // ... less the picture before
    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 11);
    buf[0].ul64[1] = 0x5353EEEEEEE;    // seven registers, and twice UV and XYZ2
    buf[1].ul64[0] = SCE_GS_SET_XYOFFSET(1792 << 4, (1936 << 4) + 8);
    buf[1].ul64[1] = SCE_GS_XYOFFSET_1;
    buf[2].ul64[0] = CLAMP_BOTH;
    buf[2].ul64[1] = SCE_GS_CLAMP_1;
    buf[3].ul64[0] = 0;
    buf[3].ul64[1] = SCE_GS_TEXFLUSH;
    buf[4].ul64[0] = SCE_GS_SET_TEX0(FRAME_ADRS(1 - fr), 8, SCE_GS_PSMCT32, 9, 8, 0, 0, 0, 0, 0, 0, 0);
    buf[4].ul64[1] = SCE_GS_TEX0_1;
    buf[5].ul64[0] = SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0);
    buf[5].ul64[1] = SCE_GS_TEX1_1;
    buf[6].ul64[0] = SCE_GS_SET_ALPHA(1, 0, 0, 2, 0);
    buf[6].ul64[1] = SCE_GS_ALPHA_1;
    buf[7].ul64[0] = SCE_GS_SET_RGBAQ(128, 128, 128, 128, 0);
    buf[7].ul64[1] = SCE_GS_RGBAQ;
    kkFTOI4Vector2D(buf[8].ivec, 0.0f, 0.0f);
    kkFTOI4Vector2D(buf[9].ivec, SCREEN_X0, SCREEN_Y0);
    kkFTOI4Vector2D(buf[10].ivec, 512.0f, 224.0f);
    kkFTOI4Vector2D(buf[11].ivec, SCREEN_X1, SCREEN_Y1);
    SEND_GIF((u_int) buf | DMA_SPR, 12);
    sceGsSyncPath(0, 0);

    // The negative over the picture
    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 10);
    buf[0].ul64[1] = 0xE5353EEEEE;    // five registers, twice UV and XYZ2, and one more
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul64[0] = 0;
    buf[2].ul64[1] = SCE_GS_TEXFLUSH;
    buf[3].ul64[0] = SCE_GS_SET_TEX0(BACKUP_ADRS, 8, SCE_GS_PSMCT32, 9, 8, 0, 0, 0, 0, 0, 0, 0);
    buf[3].ul64[1] = SCE_GS_TEX0_1;
    buf[4].ul64[0] = MIX_ALPHA;
    buf[4].ul64[1] = SCE_GS_ALPHA_1;
    buf[5].ul64[0] = SCE_GS_SET_RGBAQ(128, 128, 128, alpha, 0);
    buf[5].ul64[1] = SCE_GS_RGBAQ;
    kkFTOI4Vector2D(buf[6].ivec, 0.0f, 0.0f);
    kkFTOI4Vector2D(buf[7].ivec, SCREEN_X0, SCREEN_Y0);
    kkFTOI4Vector2D(buf[8].ivec, 512.0f, 224.0f);
    kkFTOI4Vector2D(buf[9].ivec, SCREEN_X1, SCREEN_Y1);
    buf[10].ul64[0] = SCE_GS_SET_XYOFFSET((int) view.de->xyoffset1.OFX, (int) view.de->xyoffset1.OFY);
    buf[10].ul64[1] = SCE_GS_XYOFFSET_1;
    SEND_GIF((u_int) buf | DMA_SPR, 11);
    sceGsSyncPath(0, 0);
}

/*
================
kkCloudMask

Clouds behind the menu, the message board and the map: the same piece of efe_tex (64 x 64 pixels at 0, 192) four times, in different sizes and
directions
================
*/
void kkCloudMask(u_long alpha)
{
    QWdata *buf = (QWdata *) 0x70000000;
    float x0;

    kkSetScreenDrawEnv(0xFF000000, alpha, SCE_GS_SET_CLAMP(3, 3, 63, 0, 63, 192));

    kke.bbs_cnt++;
    x0 = kke.bbs_cnt % 1024 / 16.0f;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(2, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 9);
    buf[0].ul64[1] = 0x53535353E;    // a register with its number, and four times UV and XYZ2
    buf[1].ul64[0] = SCE_GS_SET_RGBAQ(128, 128, 128, (int) (view.fade * 0.5f), 1);
    buf[1].ul64[1] = SCE_GS_RGBAQ;
    kkFTOI4Vector2D(buf[2].ivec, x0, 0.0f);
    kkFTOI4Vector2D(buf[3].ivec, SCREEN_X0, SCREEN_Y0);
    kkFTOI4Vector2D(buf[4].ivec, x0 + 128.0f, 128.0f);
    kkFTOI4Vector2D(buf[5].ivec, SCREEN_X1, SCREEN_Y1);
    kkFTOI4Vector2D(buf[6].ivec, x0, 32.0f);
    kkFTOI4Vector2D(buf[7].ivec, SCREEN_X1, SCREEN_Y0);
    kkFTOI4Vector2D(buf[8].ivec, x0 + 192.0f, 224.0f);
    kkFTOI4Vector2D(buf[9].ivec, SCREEN_X0, SCREEN_Y1);

    buf[10].ul128 = buf[1].ul128;
    kkFTOI4Vector2D(buf[11].ivec, 0.0f, x0);
    kkFTOI4Vector2D(buf[12].ivec, SCREEN_X0, SCREEN_Y0);
    kkFTOI4Vector2D(buf[13].ivec, 192.0f, x0 + 192.0f);
    kkFTOI4Vector2D(buf[14].ivec, SCREEN_X1, SCREEN_Y1);
    kkFTOI4Vector2D(buf[15].ivec, 0.0f, x0);
    kkFTOI4Vector2D(buf[16].ivec, SCREEN_X0, SCREEN_Y1);
    kkFTOI4Vector2D(buf[17].ivec, 128.0f, x0 + 128.0f);
    kkFTOI4Vector2D(buf[18].ivec, SCREEN_X1, SCREEN_Y0);
    SEND_GIF((u_int) buf | DMA_SPR, 19);
    sceGsSyncPath(0, 0);
}

/*
================
kkMaskBinoculars

A view through binoculars: first the shape of the two glasses goes into the alpha of the picture alone, then the colour kke.bino_col covers what lies
outside of them
================
*/
void kkMaskBinoculars(void)
{
    QWdata *buf = (QWdata *) 0x70000000;

    kkSetScreenDrawEnv(0x00FFFFFF, MIX_ALPHA, CLAMP_BOTH);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(3, 1, 1, SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 0, 0, 0), 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_RGBAQ(0, 0, 0, 128, 0);
    buf[1].ul64[1] = SCE_GS_RGBAQ;
    buf[2].ul64[0] = SCE_GS_SET_XYZ(1792 << 4, 1936 << 4, 0);
    buf[2].ul64[1] = SCE_GS_XYZ2;
    buf[3].ul64[0] = SCE_GS_SET_XYZ(2304 << 4, 2160 << 4, 0);
    buf[3].ul64[1] = SCE_GS_XYZ2;

    buf[4].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 5);
    buf[4].ul64[1] = 0x5353E;    // a register with its number, and twice UV and XYZ2
    buf[5].ul64[0] = SCE_GS_SET_RGBAQ(128, 128, 128, 128, 1);
    buf[5].ul64[1] = SCE_GS_RGBAQ;
    kkFTOI4Vector2D(buf[6].ivec, 66.0f, 130.0f);
    kkFTOI4Vector2D(buf[7].ivec, 2048.0f - kke.bino_size, 2048.0f - kke.bino_size * 0.25f);
    kkFTOI4Vector2D(buf[8].ivec, 126.0f, 158.0f);
    kkFTOI4Vector2D(buf[9].ivec, 2048.0f + kke.bino_size, 2048.0f + kke.bino_size * 0.25f);
    SEND_GIF((u_int) buf | DMA_SPR, 10);
    sceGsSyncPath(0, 0);

    kkSetScreenDrawEnv(0xFF000000, MIX_FRAME, CLAMP_BOTH);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(3, 1, 1, SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 0, 0, 0), 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_RGBAQ((int) kke.bino_col[0], (int) kke.bino_col[1], (int) kke.bino_col[2], 128, 0);
    buf[1].ul64[1] = SCE_GS_RGBAQ;
    buf[2].ul64[0] = SCE_GS_SET_XYZ(1792 << 4, 1936 << 4, 0);
    buf[2].ul64[1] = SCE_GS_XYZ2;
    buf[3].ul64[0] = SCE_GS_SET_XYZ(2304 << 4, 2160 << 4, 0);
    buf[3].ul64[1] = SCE_GS_XYZ2;
    SEND_GIF((u_int) buf | DMA_SPR, 4);
    sceGsSyncPath(0, 0);
}

/*
================
kkEndMask

Leaves only a window of the picture, with a wavy edge. Around it the picture's negative is seen, very dark. The window shrinks from more than the
whole screen to kke.rect_x0 to rect_y1, and the picture moves with it by kke.shift_x and shift_y
================
*/
void kkEndMask(void)
{
    float x0;
    float y0;
    float x1;
    float y1;
    float sx;
    float sy;
    float k;
    QWdata *buf = (QWdata *) 0x70000000;    // our name

    k = kkSpline(0.0f, 1.0f, kke.rect_time, kke.rect_cnt);
    x0 = -128.0f + (kke.rect_x0 + 128.0f) * k;
    y0 = -64.0f + (kke.rect_y0 + 64.0f) * k;
    x1 = 640.0f - (640.0f - kke.rect_x1) * k;
    y1 = 288.0f - (288.0f - kke.rect_y1) * k;

    if (kke.flg & KKE_SHIFT) {
        k = kkSpline(0.0f, 1.0f, kke.shift_time, kke.shift_cnt);
    } else {
        k = 0.0f;
    }
    sx = kke.shift_x * k;
    sy = kke.shift_y * k;

    kkBackupDrawFrame();

    // The window goes into the alpha of the copy
    kkSetScreenDrawEnv(0xFF000000, MIX_ALPHA, CLAMP_BOTH);

    // BUG: two registers follow, not one. The graphics unit takes the second for an empty tag, and the texture stays smoothed
    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = BACKUP_ADRS / 32 | view.de->frame1.FBW << 16 | view.de->frame1.PSM << 24 | (u_long) 0x00FFFFFF << 32;
    buf[1].ul64[1] = SCE_GS_FRAME_1;
    buf[2].ul64[0] = SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0);
    buf[2].ul64[1] = SCE_GS_TEX1_1;

    buf[3].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 0, 0, 0), 0, 3);
    buf[3].ul64[1] = 0x55E;    // a register with its number, and twice XYZ2
    buf[4].ul64[0] = SCE_GS_SET_RGBAQ(0, 0, 0, 0, 1);
    buf[4].ul64[1] = SCE_GS_RGBAQ;
    kkFTOI4Vector2D(buf[5].ivec, SCREEN_X0, SCREEN_Y0);
    kkFTOI4Vector2D(buf[6].ivec, SCREEN_X1, SCREEN_Y1);

    buf[7].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 5);
    buf[7].ul64[1] = 0x5353E;    // a register, and twice UV and XYZ2
    buf[8].ul64[0] = SCE_GS_SET_RGBAQ(128, 128, 128, 128, 1);
    buf[8].ul64[1] = SCE_GS_RGBAQ;
    kkFTOI4Vector2D(buf[9].ivec, 1.0f, 129.0f);
    kkFTOI4Vector2D(buf[10].ivec, SCREEN_X0 + x0, SCREEN_Y0 + y0);
    kkFTOI4Vector2D(buf[11].ivec, 63.0f, 191.0f);
    kkFTOI4Vector2D(buf[12].ivec, SCREEN_X0 + x1, SCREEN_Y0 + y1);
    SEND_GIF((u_int) buf | DMA_SPR, 13);
    sceGsSyncPath(0, 0);

    // White less the picture, black over that, and the copy as far as its alpha says
    buf[0].ul64[0] = SCE_GIF_SET_TAG(7, 0, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_XYOFFSET(1792 << 4, (1936 << 4) + 8);
    buf[1].ul64[1] = SCE_GS_XYOFFSET_1;
    buf[2].ul128 = view.frame_rgb.ul128;
    buf[3].ul128 = view.zbuf_nw.ul128;
    buf[4].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 2, 0);
    buf[4].ul64[1] = SCE_GS_ALPHA_1;
    buf[5].ul64[0] = 0;
    buf[5].ul64[1] = SCE_GS_TEXFLUSH;
    buf[6].ul64[0] = SCE_GS_SET_TEX0(BACKUP_ADRS, 8, SCE_GS_PSMCT32, 9, 8, 1, 0, 0, 0, 0, 0, 0);
    buf[6].ul64[1] = SCE_GS_TEX0_1;
    buf[7].ul64[0] = SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0);
    buf[7].ul64[1] = SCE_GS_TEX1_1;

    buf[8].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 0, 0, 0), 0, 8);
    buf[8].ul64[1] = 0xE55EE55E;    // a register, twice XYZ2, two registers, twice XYZ2 and one more
    buf[9].ul64[0] = SCE_GS_SET_RGBAQ(255, 255, 255, 128, 1);
    buf[9].ul64[1] = SCE_GS_RGBAQ;
    kkFTOI4Vector2D(buf[10].ivec, SCREEN_X0, SCREEN_Y0);
    kkFTOI4Vector2D(buf[11].ivec, SCREEN_X1, SCREEN_Y1);
    buf[12].ul64[0] = MIX_ALPHA;
    buf[12].ul64[1] = SCE_GS_ALPHA_1;
    buf[13].ul64[0] = SCE_GS_SET_RGBAQ(0, 0, 0, 112, 1);
    buf[13].ul64[1] = SCE_GS_RGBAQ;
    kkFTOI4Vector2D(buf[14].ivec, SCREEN_X0, SCREEN_Y0);
    kkFTOI4Vector2D(buf[15].ivec, SCREEN_X1, SCREEN_Y1);
    buf[16].ul64[0] = MIX_ALPHA;
    buf[16].ul64[1] = SCE_GS_ALPHA_1;

    buf[17].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 6);
    buf[17].ul64[1] = 0xE5353E;    // a register, twice UV and XYZ2, and one more
    buf[18].ul64[0] = SCE_GS_SET_RGBAQ(128, 128, 128, 128, 1);
    buf[18].ul64[1] = SCE_GS_RGBAQ;
    kkFTOI4Vector2D(buf[19].ivec, 0.0f, 0.0f);
    kkFTOI4Vector2D(buf[20].ivec, SCREEN_X0 + sx, SCREEN_Y0 + sy);
    kkFTOI4Vector2D(buf[21].ivec, 512.0f, 224.0f);
    kkFTOI4Vector2D(buf[22].ivec, SCREEN_X1 + sx, SCREEN_Y1 + sy);
    buf[23].ul64[0] = SCE_GS_SET_XYOFFSET((int) view.de->xyoffset1.OFX, (int) view.de->xyoffset1.OFY);
    buf[23].ul64[1] = SCE_GS_XYOFFSET_1;
    SEND_GIF((u_int) buf | DMA_SPR, 24);
    sceGsSyncPath(0, 0);
}

/*
================
kkMaskDarkness

Makes the corners of the picture a little darker: a ring around the middle that takes away more light towards its outer edge
================
*/
void kkMaskDarkness(void)
{
    QWdata *buf = (QWdata *) 0x70000000;
    int i;
    float x;
    float y;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 4);
    buf[0].ul64[1] = 0xEEEE;    // four registers with their numbers
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    buf[3].ul64[0] = MIX_DARK;
    buf[3].ul64[1] = SCE_GS_ALPHA_1;
    buf[4].ul64[0] = TEST_NONE;
    buf[4].ul64[1] = SCE_GS_TEST_1;
    SEND_GIF((u_int) buf | DMA_SPR, 5);
    sceGsSyncPath(0, 0);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(25, 1, 1, SCE_GS_SET_PRIM(4, 1, 0, 0, 1, 0, 0, 0, 0), 0, 4);
    buf[0].ul64[1] = 0x5E5E;    // twice a register and XYZ2
    for (i = 0; i < 25; i++) {
        x = i * 15.0f * DEGREE;
        y = cosf(x);
        x = sinf(x);
        buf[i * 4 + 1].ul64[0] = SCE_GS_SET_RGBAQ(255, 255, 255, 32, 1);
        buf[i * 4 + 1].ul64[1] = SCE_GS_RGBAQ;
        buf[i * 4 + 3].ul64[0] = SCE_GS_SET_RGBAQ(255, 255, 255, 0, 1);
        buf[i * 4 + 3].ul64[1] = SCE_GS_RGBAQ;
        kkFTOI4Vector2D(buf[i * 4 + 2].ivec, 2048.0f + x * 448.0f, 2048.0f + y * 179.2f);
        kkFTOI4Vector2D(buf[i * 4 + 4].ivec, 2048.0f + x * 128.0f, 2048.0f + y * 64.0f);
    }
    SEND_GIF((u_int) buf | DMA_SPR, 101);
    sceGsSyncPath(0, 0);
}

/*
================
kkDispSpecialAnim

Draws the actors that a script has marked with APD_SPECIAL above the colour that covers the picture, kke.gzoom times as large
================
*/
void kkDispSpecialAnim(void)
{
    APD_WORK *apd_buff[32];
    sceVu0FVECTOR scale[32];
    ACTOR *pActor;
    int max;
    int n;

    for (max = 0, n = 0, pActor = pGameWork->actor_list; pActor != NULL; pActor = pActor->next) {
        if (pActor->anm != NULL) {
            if (pActor->anm->flg & APD_SPECIAL) {
                max = kkApdSortPacket(pActor->anm, apd_buff, 32, max);
                kkCopyVector(scale[n], pActor->anm->scale);
                kkScaleVector(pActor->anm->scale, kke.gzoom);
                n++;
            }
        }
    }
    view.flg |= VIEW_SPECIAL_ANIM;
    otkApdMakePacket(apd_buff, max);
    view.flg &= ~VIEW_SPECIAL_ANIM;

    for (n = 0, pActor = pGameWork->actor_list; pActor != NULL; pActor = pActor->next) {
        if (pActor->anm != NULL) {
            if (pActor->anm->flg & APD_SPECIAL) {
                kkCopyVector(pActor->anm->scale, scale[n]);
                n++;
            }
        }
    }
}

/*
================
kkDispBrilliant

A star of n points around x, y on the screen. alpha: that of the middle, the points are clear. scale: how far they reach
================
*/
void kkDispBrilliant(float x, float y, float *col, float alpha, float scale, int n)
{
    sceVu0FVECTOR col0;
    sceVu0FVECTOR col1;
    QWdata *buf = (QWdata *) 0x70000000;
    int i;
    int dr;

    dr = 360.0f / n;

    sceVu0CopyVector(col0, col);
    sceVu0CopyVector(col1, col);
    col0[3] = 0.0f;
    col1[3] = alpha;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 4);
    buf[0].ul64[1] = 0xEEEE;    // four registers with their numbers
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    buf[3].ul64[0] = MIX_LIGHT;
    buf[3].ul64[1] = SCE_GS_ALPHA_1;
    buf[4].ul64[0] = TEST_NONE;
    buf[4].ul64[1] = SCE_GS_TEST_1;
    SEND_GIF((u_int) buf | DMA_SPR, 5);
    sceGsSyncPath(0, 0);

    for (i = 0; i < n; i++) {
        buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 1, 0, 0, 1, 0, 0, 0, 0), 0, 8);
        buf[0].ul64[1] = 0x51515151;    // four times RGBAQ and XYZ2
        sceVu0FTOI0Vector(buf[1].ivec, col0);
        sceVu0FTOI0Vector(buf[3].ivec, col1);
        sceVu0FTOI0Vector(buf[5].ivec, col0);
        sceVu0FTOI0Vector(buf[7].ivec, col0);
        kkFTOI4Vector2D(buf[2].ivec, SCREEN_X0 + x + sinf((float) dr * i * DEGREE) * scale * 0.3f,
                SCREEN_Y0 + y + cosf((float) dr * i * DEGREE) * scale * 0.5f * 0.3f);
        kkFTOI4Vector2D(buf[4].ivec, SCREEN_X0 + x, SCREEN_Y0 + y);
        kkFTOI4Vector2D(buf[6].ivec, SCREEN_X0 + x + sinf(((float) dr * 0.5f + (float) dr * i) * DEGREE) * scale,
                SCREEN_Y0 + y + cosf(((float) dr * 0.5f + (float) dr * i) * DEGREE) * scale * 0.5f);
        kkFTOI4Vector2D(buf[8].ivec, SCREEN_X0 + x + sinf(((float) dr + (float) dr * i) * DEGREE) * scale * 0.3f,
                SCREEN_Y0 + y + cosf(((float) dr + (float) dr * i) * DEGREE) * scale * 0.5f * 0.3f);
        SEND_GIF((u_int) buf | DMA_SPR, 9);
        sceGsSyncPath(0, 0);
    }
}

/*
================
kkFillMask

Covers the picture with a colour. col[3]: how much, 128 is all
================
*/
void kkFillMask(float *col)
{
    QWdata *buf = (QWdata *) 0x70000000;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 0, 0, 0), 0, 7);
    buf[0].ul64[1] = 0x551EEEE;    // four registers with their numbers, RGBAQ and twice XYZ2
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    buf[3].ul64[0] = MIX_ALPHA;
    buf[3].ul64[1] = SCE_GS_ALPHA_1;
    buf[4].ul64[0] = TEST_NONE;
    buf[4].ul64[1] = SCE_GS_TEST_1;
    sceVu0FTOI0Vector(buf[5].ivec, col);
    kkFTOI4Vector2D(buf[6].ivec, SCREEN_X0, SCREEN_Y0);
    kkFTOI4Vector2D(buf[7].ivec, SCREEN_X1, SCREEN_Y1);
    SEND_GIF((u_int) buf | DMA_SPR, 8);
    sceGsSyncPath(0, 0);
}

/*
================
kkFillMask2

The same with a colour that changes from the top, r0, g0, b0, to the bottom
================
*/
void kkFillMask2(int r0, int g0, int b0, int alpha0, int r1, int g1, int b1, int alpha1)
{
    QWdata *buf = (QWdata *) 0x70000000;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(13, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul128 = view.zbuf_nw.ul128;
    buf[3].ul64[0] = MIX_ALPHA;
    buf[3].ul64[1] = SCE_GS_ALPHA_1;
    buf[4].ul64[0] = TEST_NONE;
    buf[4].ul64[1] = SCE_GS_TEST_1;
    buf[5].ul64[0] = SCE_GS_SET_PRIM(4, 1, 0, 0, 1, 0, 0, 0, 0);
    buf[5].ul64[1] = SCE_GS_PRIM;
    buf[6].ul64[0] = SCE_GS_SET_RGBAQ(r0, g0, b0, alpha0, 0);
    buf[6].ul64[1] = SCE_GS_RGBAQ;
    buf[7].ul64[0] = SCE_GS_SET_XYZ(1792 << 4, 1936 << 4, 0);
    buf[7].ul64[1] = SCE_GS_XYZ2;
    buf[8].ul64[0] = SCE_GS_SET_RGBAQ(r1, g1, b1, alpha1, 0);
    buf[8].ul64[1] = SCE_GS_RGBAQ;
    buf[9].ul64[0] = SCE_GS_SET_XYZ(1792 << 4, 2160 << 4, 0);
    buf[9].ul64[1] = SCE_GS_XYZ2;
    buf[10].ul64[0] = SCE_GS_SET_RGBAQ(r0, g0, b0, alpha0, 0);
    buf[10].ul64[1] = SCE_GS_RGBAQ;
    buf[11].ul64[0] = SCE_GS_SET_XYZ(2304 << 4, 1936 << 4, 0);
    buf[11].ul64[1] = SCE_GS_XYZ2;
    buf[12].ul64[0] = SCE_GS_SET_RGBAQ(r1, g1, b1, alpha1, 0);
    buf[12].ul64[1] = SCE_GS_RGBAQ;
    buf[13].ul64[0] = SCE_GS_SET_XYZ(2304 << 4, 2160 << 4, 0);
    buf[13].ul64[1] = SCE_GS_XYZ2;
    SEND_GIF((u_int) buf | DMA_SPR, 14);
    sceGsSyncPath(0, 0);
}

/*
================
kkViewMaskLow

What covers the world, but not the display at the top: the menu, the message board, the map, what the player feels, and colours. view.fade says how
much of it is seen
================
*/
void kkViewMaskLow(void)
{
    sceVu0FVECTOR col = { 0.0f, 0.0f, 0.0f, view.fade };

    switch (view.mode) {
    case VIEW_PLAYER:
        break;
    case VIEW_DEMO_OPEN:
    case VIEW_DEMO:
    case VIEW_DEMO_GET:
    case VIEW_DEMO_CLOSE:
        kkFillMask2(0, 0, 0, (int) (view.fade * 0.5f), 0, 0, 0, 0);
        kkDispEmoDemo();
        break;
    case VIEW_BBS_START:
    case VIEW_GODS_START:
    case VIEW_BBS:
    case VIEW_BBS_CLOSE:
        kkFillMask2(255, 255, 255, (int) view.fade, 160, 192, 255, (int) view.fade);
        kkCloudMask(MIX_DARK);
        kkEmbossOff(-4.0f, -2.0f, view.fade);
        kkDispBBS();
        break;
    case VIEW_MAP_START:
    case VIEW_MAP_OPEN:
    case VIEW_MAP:
    case VIEW_MAP_CLOSE:
        kkFillMask2(255, 255, 255, (int) view.fade, 160, 192, 255, (int) view.fade);
        kkCloudMask(MIX_DARK);
        kkEmbossOff(-4.0f, -2.0f, view.fade);
        kkDispMap();
        break;
    case VIEW_MENU_START:
    case VIEW_MENU_OPEN:
    case VIEW_MENU:
    case VIEW_MENU_CLOSE:
        kkBackupDrawFrame();
        kkSetAlphaDrawFrame(0, 0);
        kkFillMask2(255, 255, 255, (int) view.fade, 160, 192, 255, (int) view.fade);
        kkCloudMask(MIX_DARK);
        kkEmbossOff(-4.0f, -2.0f, view.fade);
        kkDispMenu();
        break;
    case VIEW_USE_START:
    case VIEW_USE_SPOUT:
    case VIEW_USE_END:
        kkDispEmoUseSpout();
        kkDrawWorldParticle(PARTICLE_SPOUT);
        break;
    case VIEW_USE_OPEN:
    case VIEW_USE:
    case VIEW_USE_CLOSE:
        kkDispEmoUse();
        kkScreenBound();
        kkDrawWorldParticle(PARTICLE_SPOUT);
        kkDrawWorldParticle(PARTICLE_DIRECT_HIT);
        break;
    case VIEW_DIALOG_START:
    case VIEW_DIALOG:
        kkFillMask2(255, 255, 255, (int) view.fade, 160, 192, 255, (int) view.fade);
        kkCloudMask(MIX_DARK);
        kkEmbossOff(-4.0f, -2.0f, view.fade);
        break;
    case VIEW_MASK_OPEN:
    case VIEW_MASK_CLOSE:
        kkFillMask(col);
        kkDrawHalo();
        kkDispSpecialAnim();
        kkDrawWorldParticle(PARTICLE_BRILLIANT_TOP);
        break;
    case VIEW_ZOOM_OPEN:
    case VIEW_ZOOM_DAWN:
    case VIEW_ZOOM_DUSK:
    case VIEW_ZOOM_CLOSE:
        kkZoomEffect((int) view.fade);
        break;
    }
    if (kke.haze_fade > 0.0f) {
        col[3] = kke.haze_fade;
        kkFillMask(col);
    }
    if ((kke.flg & KKE_FADE) && kke.fade_mode == FADE_LOW) {
        kkFillMask(kke.fade_col);
    }
}

/*
================
kkViewMaskMid

What covers the display at the top, too
================
*/
void kkViewMaskMid(void)
{
    if ((kke.flg & KKE_FADE) && kke.fade_mode == FADE_MID) {
        kkFillMask(kke.fade_col);
    }
}

/*
================
kkViewMaskTop

What covers everything
================
*/
void kkViewMaskTop(void)
{
    switch (view.mode) {
    case VIEW_ZOOM_OPEN:
    case VIEW_ZOOM_DAWN:
    case VIEW_ZOOM_DUSK:
    case VIEW_ZOOM_CLOSE:
        kkFillMask2(192, 192, 192, (int) view.fade, 128, 144, 160, (int) view.fade);
        break;
    }
    if ((kke.flg & KKE_FADE) && kke.fade_mode == FADE_ALL) {
        kkFillMask(kke.fade_col);
    }
    if (pGameWork->effect_flg & EFFECT_PLAYER_CAMERA) {
        pGameWork->pactPlayer->pos[0] = view.target_pos[0];
        pGameWork->pactPlayer->pos[1] = view.target_pos[1] - 512.0f;
        pGameWork->pactPlayer->pos[2] = view.target_pos[2];
    }
}

/*
================
kkExecEffect

The next picture of everything that runs: the water, the clouds, rain, lightning, fade, tide, particles
================
*/
void kkExecEffect(void)
{
    if (kke.flg & KKE_GOD_READING) {
        kkCheckGodAppear();
    }

    kke.timer++;
    kke.water_cnt++;
    kke.water_rot += 0.004f;
    if (kke.water_rot > KK_PI) {
        kke.water_rot -= KK_PI * 2.0f;
    }
    kke.cloud_scroll += 0.0005f;
    if (kke.cloud_scroll > 1.0f) {
        kke.cloud_scroll -= 1.0f;
    }
    if (!(pGameWork->effect_flg & EFFECT_CLOUD) && kke.cloud_cnt > 0) {
        if (--kke.cloud_cnt <= 0) {
            kke.cloud_cnt = 0;
        }
    }

    kkExecActRange();
    kkExecWaterWorld();
    kkEcexHaze();

    if (pGameWork->effect_flg & EFFECT_MASK) {
        view.mode = VIEW_MASK_OPEN;
    } else if (pGameWork->effect_flg & EFFECT_ZOOM) {
        view.mode = VIEW_ZOOM_OPEN;
    }

    if (kke.flg & KKE_BLAST) {
        if (--kke.blast_cnt < 0) {
            kke.flg &= ~KKE_BLAST;
        }
    }
    if (kke.flg & KKE_ACTOR_411) {
        ACTOR *pActor;

        pActor = search_actor(411);
        if (pActor != NULL) {
            sceVu0CopyVector(pActor->pos, kke.player_pos);
        }
    }

    if ((kke.timer & 3) == 0) {
        kke.rain_seed = RANDOM(0, 65535);
    }
    if (kke.flg & KKE_UMBRELLA) {
        kkExecUmbrella();
    }
    kkExecTexBankEffect();
    kkExecThunderFade();
    kkInitWaterOffset();
    kkExecTide();
    kkExecParticle();

    kke.health = pGameWork->p_condition.health;
}

/*
================
kkDispEffect

Draws what lies above the world, from the lowest to the highest
================
*/
void kkDispEffect(void)
{
    kkDrawSpotLight();
    kkDrawRay();
    if (kke.flg & KKE_SANDSTORM) {
        kkSandStorm();
    }
    if (!(pGameWork->effect_flg & EFFECT_NO_RANGE)) {
        kkDispActRange();
    }
    kkDrawScreenParticle(PARTICLE_HAZE);
    if (kke.flg & KKE_BLAST) {
        kkZoomEffect(kke.blast_cnt * 64 / kke.blast_time);
    }
    kkDispEmotion();
    kkMaskDarkness();
    if (kke.flg & KKE_BINOCULARS) {
        kkMaskBinoculars();
    }
    if (kke.flg & KKE_RECT) {
        kke.rect_cnt++;
        if (kke.rect_cnt > kke.rect_time) {
            kke.rect_cnt = kke.rect_time;
        }
        if (kke.flg & KKE_SHIFT) {
            kke.shift_cnt++;
            if (kke.shift_cnt > kke.shift_time) {
                kke.shift_cnt = kke.shift_time;
            }
        }
        kkEndMask();
    }
    {
        // nothing reads these two. What stood here with them isn't known
        static float nnn = 0.0f;
        static int vvv = 1;
    }
    kkViewMaskLow();
    kkDrawWorldParticle(PARTICLE_GOD);
    kkDispGauge();
    kkViewMaskMid();
    if (kke.flg & KKE_LETTER_MENU) {
        kkDispLetterMenu();
    }
}

/*
================
kkInitEffect
================
*/
void kkInitEffect(void)
{
    kke.flg = 0;
    kke.timer = 0;
    kkInitParticle();
    kkInitSpotLight();
    kkInitRay();
    kkInitPointLight();
    kkInitRain();

    kke.health = 0;

    kke.haze_life = 0;
    kke.haze_size = kke.haze_add = kke.haze_adda = kke.haze_fade = 0.0f;

    kke.rain_seed = kke.rain_next = 1;
    kke.rain_fade = kke.thunder_fade = kke.forest_fade = 0.0f;

    kke.wave = 0.0f;
    kke.wave_rot = 0.0f;
    kke.wave_speed = 1.0f;
    kke.wave_height = 12.0f;

    kke.water_cnt = 0;
    kke.water_rot = 0.0f;

    kke.god_id = kke.god_anm = kke.god_life = kke.god_mode = 0;

    kke.gzoom_cnt = 0;

    kke.spray_col[0] = kke.spray_col[1] = kke.spray_col[2] = 255.0f;
    kke.spray_col[3] = 128.0f;

    kke.spot_col[0] = kke.spot_col[1] = kke.spot_col[2] = 255.0f;
    kke.spot_col[3] = 128.0f;

    kke.mask_fade = 0.0f;

    kke.bril_col[0] = kke.bril_col[1] = kke.bril_col[2] = 128.0f;
    kke.bril_col[3] = 128.0f;

    kke.smoke_col[0] = kke.smoke_col[1] = kke.smoke_col[2] = 128.0f;
    kke.smoke_col[3] = 128.0f;

    kke.dust_col[0] = kke.dust_col[1] = kke.dust_col[2] = 128.0f;
    kke.dust_col[3] = 128.0f;

    kke.genki_col[0] = kke.genki_col[1] = kke.genki_col[2] = 128.0f;
    kke.genki_col[3] = 0.0f;
    kke.genki_life = 60;
    kke.genki_speed = 0.5f;

    kke.fade_add = 0.0f;
    kke.fade_col[0] = kke.fade_col[1] = kke.fade_col[2] = kke.fade_col[3] = 0.0f;

    kke.wind_dir[0] = kke.wind_dir[1] = kke.wind_dir[2] = kke.wind_dir[3] = 0.0f;

    kke.emboss = -2.0f;
    kke.track_lr = 0;

    kke.cloud_cnt = 0;
    kke.cloud_scroll = 0.0f;

    kke.menu_cursor = 0;

    kke.sand_span = kke.sand_time = 0;
    kke.sand_fade = kke.sand_max = 0.0f;

    kke.rect_x0 = kke.rect_y0 = kke.rect_x1 = kke.rect_y1 = 0.0f;
    kke.rect_cnt = kke.rect_time = 0;

    kke.shift_x = kke.shift_y = 0.0f;
    kke.shift_cnt = kke.shift_time = 0;

    kke.dust_min = kke.dust_max = kke.dust_dx = kke.dust_dy = 0.0f;
}

/*
================
kkEffectOn

Starts effect no, or gives it a value. What a0 to a3 are for depends on the effect; for many they are a place and a number. The scripts count z the
other way round. Returns FALSE if there is no such effect, or if it can't be shown now
================
*/
BOOL kkEffectOn(int no, int a0, int a1, int a2, int a3)
{
    sceVu0FVECTOR pos;

    pos[0] = a0;
    pos[1] = a1;
    pos[2] = -(float) a2;
    pos[3] = 1.0f;

    switch (no) {
    case 1:                               // haze: its life, size and growth
        pGameWork->effect_flg |= EFFECT_HAZE;
        kke.haze_life = a0;
        kke.haze_size = a1;
        kke.haze_add = a2;
        kke.haze_adda = -128.0f / a0;
        break;
    case 3:
        pGameWork->effect_flg |= EFFECT_NO_LIFE;
        break;
    case 4:
        pGameWork->effect_flg |= EFFECT_NO_HUNGER;
        break;
    case 5:                               // nothing in the demo asks for this flag
        pGameWork->effect_flg |= 0x20;
        break;
    case 8:
        pGameWork->effect_flg |= EFFECT_NO_GAUGE;
        break;
    case 61:
        pGameWork->effect_flg |= EFFECT_NO_CLOCK;
        break;
    case 7:                               // nor for this one, which the player's death sets, too
        pGameWork->effect_flg |= 0x100;
        break;
    case 99:                              // the camera goes back to the player, in a0 pictures
        view.cam_time = 0.0f;
        view.tcam_time = 0.0f;
        kkSetSplineCamStart(view.cam_pos, view.pos);
        kkSetSplineCamStart(view.tcam_pos, view.tpos);
        if (a0 <= 0) {
            view.cam_span = 120.0f;
            view.tcam_span = 120.0f;
        } else {
            view.cam_span = a0;
            view.tcam_span = a0;
        }
        break;
    case 9:                               // a soap bubble that flies up, to the right or to the left
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        if (a3 == 0) {
            kkSetSoapBubble(pos, 0.0f, -2.1f, 0.0f, RANDOM(4, 16));
        } else if (a3 == 1) {
            kkSetSoapBubble(pos, 2.1f, 0.0f, 0.0f, RANDOM(4, 16));
        } else if (a3 == 2) {
            kkSetSoapBubble(pos, -2.1f, 0.0f, 0.0f, RANDOM(4, 16));
        }
        break;
    case 10:                              // a bubble in the water, or a drop of it
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        if (a3 == 0) {
            kkSetBubble(pos, RANDOM(64, 192) * 0.01f);
        } else if (a3 == 1) {
            kkSetSplash(pos, RANDOM(-192, 192) * 0.01f, RANDOM(384, 512) * -0.01f, RANDOM(-192, 192) * 0.01f, 0.3f);
        } else if (a3 == 2) {
            kkSetSplash(pos, 0.0f, 0.0f, 0.0f, 0.1f);
        }
        break;
    case 11:                              // rain: how much
        if (a0 == 0) {
            a0 = 64;
        }
        pGameWork->effect_flg |= EFFECT_RAIN;
        rain_level = a0 < 1 ? 1 : a0 > 128 ? 128 : a0;
        break;
    case 12:                              // the light in a room
        room_light.c2[0] = a0 / 255.0f;
        room_light.c2[1] = a1 / 255.0f;
        room_light.c2[2] = a2 / 255.0f;
        break;

    case 13:                              // a god appears: actor a0 with the animation a1
        kke.god_id = a0;
        kke.god_anm = a1;
        kke.god_life = a2 < 8 ? 8 : a2 > 1200 ? 1200 : a2;
        kke.gzoom = 1.0f;
        kke.god_mode = GOD_APPEARS;
        kkSetGodAppear();
        break;
    case 30:                              // ... and the lights come together
        kke.god_life = a0 < 8 ? 8 : a0 > 1200 ? 1200 : a0;
        kke.god_mode = GOD_GOES_ON;
        kkSetGodAppearNext();
        break;
    case 31:                              // the god leaves
        kke.god_id = a0;
        kke.god_life = a2 < 8 ? 8 : a2 > 1200 ? 1200 : a2;
        kke.god_mode = GOD_LEAVES;
        kkSetGodLeave();
        break;
    case 57:
        kke.god_anm = a0;
        break;
    case 74: {                            // the god a0 comes to where the camera will look
        ACTOR *pActor;

        kke.god_id = a0;
        pActor = search_actor(97);
        ASSERT(pActor != NULL, 1336);
        pActor->pos[0] = view.tcam_epos[1][0];
        pActor->pos[1] = view.tcam_epos[1][1] - 500.0f;
        pActor->pos[2] = -view.tcam_epos[1][2];

        pActor = search_actor(kke.god_id);
        ASSERT(pActor != NULL, 1342);
        pActor->pos[0] = view.tcam_epos[1][0];
        pActor->pos[1] = view.tcam_epos[1][1] - 500.0f;
        pActor->pos[2] = -view.tcam_epos[1][2];

        kkCheckGodAppear();
        break;
    }

    case 14:                              // a beam of light on the ground at a0, a1: its size and its number
        pos[2] = -(float) a1;
        pos[1] = kkGetY(pos) + 64.0f;
        kkSetSpotLight(pos, kke.spot_col, a2, a3);
        break;
    case 15:                              // the colour of the beams that follow
        kke.spot_col[0] = a0;
        kke.spot_col[1] = a1;
        kke.spot_col[2] = a2;
        kke.spot_col[3] = a3;
        break;
    case 16:
        kkEndSpotLight(a0);
        break;
    case 17:                              // the picture is covered in a0 pictures
        kke.mask_fade = 128.0f / a0;
        pGameWork->effect_flg |= EFFECT_MASK;
        break;
    case 18:                              // the camera flies to another place, in a3 pictures
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        if (pGameWork->effect_flg & EFFECT_ZOOM) {
            return FALSE;
        }
        kkSetSplineCamStartEnd(view.tcam_epos, view.tpos, pos);
        pos[1] += -440.0f;
        pos[2] -= 800.0f;
        kkSetSplineCamStartEnd(view.cam_epos, view.pos, pos);
        if (a3 <= 0) {
            kke.zoom_time = 120;
            view.cam_espan = view.tcam_espan = 120.0f;
        } else {
            kke.zoom_time = a3;
            view.cam_espan = view.tcam_espan = a3;
        }
        kke.zoom_cnt = 0;
        view.cam_etime = view.tcam_etime = 0.0f;
        pGameWork->effect_flg |= EFFECT_ZOOM;
        break;
    case 19:                              // ... and the picture comes back there, in a0 pictures
        scePrintf("EFFECT_ZOOM_DAWN\n");
        if (!(pGameWork->effect_flg & EFFECT_ZOOM)) {
            return FALSE;
        }
        if (a0 <= 0) {
            kke.zoom_dawn_time = 30;
        } else {
            kke.zoom_dawn_time = a0;
        }
        pGameWork->effect_flg |= EFFECT_ZOOM_DAWN;
        break;

    case 20:                              // a glitter, for a3 pictures
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        kkSetBrilliant(pos, kke.bril_col, a3, 0.0f, 0.8f, PARTICLE_BRILLIANT);
        break;
    case 76:                              // the same above what covers the picture
        kkSetBrilliant(pos, kke.bril_col, a3, 0.0f, 0.8f, PARTICLE_BRILLIANT_TOP);
        break;
    case 21:                              // its colour
        kke.bril_col[0] = a0;
        kke.bril_col[1] = a1;
        kke.bril_col[2] = a2;
        kke.bril_col[3] = a3;
        break;

    case 22:                              // the tide with the number a0: its place
        pos[0] = a1;
        pos[1] = 0.0f;
        pos[2] = a2;
        pos[3] = 1.0f;
        kkSetTidePos(pos, a0);
        break;
    case 23:                              // ... its width, length and height
        kkSetTideWHY(a1, a2, a3, a0);
        break;
    case 24:
        kkEndTide(a0);
        break;
    case 25:                              // clouds: for how long they stay after the end, and their height
        pGameWork->effect_flg |= EFFECT_CLOUD;
        a0 = a0 <= 0 ? 60 : a0;
        kke.cloud_cnt = a0;
        kke.cloud_y = a1;
        break;
    case 26:                              // a3 drops of sweat
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        kkSetSweat(pos, a3);
        break;

    case 27:                              // the camera goes to a place, in a3 pictures. -1: at once
        pGameWork->effect_flg |= EFFECT_CAM_POS;
        kkSetSplineCamStart(view.cam_pos, view.pos);
        kkSetSplineCamEnd(view.cam_pos, pos);
        if (a3 == 0) {
            view.cam_span = 100.0f;
            view.cam_time = 0.0f;
        } else if (a3 < 0) {
            view.cam_span = 120.0f;
            view.cam_time = 120.0f;
        } else {
            view.cam_span = a3;
            view.cam_time = 0.0f;
        }
        break;
    case 28:                              // ... and what it looks at
        pGameWork->effect_flg |= EFFECT_TCAM_POS;
        kkSetSplineCamStart(view.tcam_pos, view.tpos);
        kkSetSplineCamEnd(view.tcam_pos, pos);
        if (a3 == 0) {
            view.tcam_span = 120.0f;
            view.tcam_time = 0.0f;
        } else if (a3 < 0) {
            view.tcam_span = 120.0f;
            view.tcam_time = 120.0f;
        } else {
            view.tcam_span = a3;
            view.tcam_time = 0.0f;
        }
        break;

    case 29:                              // a ray of light at a0, a1
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        pos[2] = -(float) a1;
        pos[1] = kkGetY(pos);
        kkSetRay(pos, kke.spot_col, a2);
        break;
    case 35:                              // lightning: in how many pictures it comes and goes
        pGameWork->effect_flg |= EFFECT_THUNDER;
        if (a0 != 0) {
            kke.thunder_add = 1.0f / abs(a0);
        } else {
            kke.thunder_add = 1.0f;
        }
        if (a1 != 0) {
            kke.thunder_sub = 1.0f / abs(a1);
        } else {
            kke.thunder_sub = 1.0f;
        }
        break;
    case 36:                              // black, white or a colour (a1) covers the picture in a0 pictures, all or a part (a2), from alpha a3 on
        a0 = a0 <= 0 ? 1 : a0;
        a3 = a3 < 0 ? 0 : a3;
        kke.fade_add = 128.0f / a0;
        if (a1 == 0) {
            kke.fade_col[0] = kke.fade_col[1] = kke.fade_col[2] = 0.0f;
            kke.fade_col[3] = a3;
        } else if (a1 == 1) {
            kke.fade_col[0] = kke.fade_col[1] = kke.fade_col[2] = 255.0f;
            kke.fade_col[3] = a3;
        } else if (a1 == 2) {
            sceVu0CopyVector(kke.fade_col, kke.spot_col);
            kke.fade_col[3] = a3;
        }
        if (a2 <= 0) {
            kke.fade_mode = FADE_ALL;
        } else if (a2 == 1) {
            kke.fade_mode = FADE_MID;
        } else {
            kke.fade_mode = FADE_LOW;
        }
        pGameWork->effect_flg |= EFFECT_FADE;
        break;

    case 37:                              // dust of the size a3
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        kkSetDust(pos, a3);
        break;
    case 38:                              // smoke
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        kkSetSmoke(pos, a3);
        break;
    case 39:                              // the wind that takes the smoke with it
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        kke.wind_dir[0] = a0 * 0.001f;
        kke.wind_dir[1] = a1 * 0.001f;
        kke.wind_dir[2] = a2 * 0.001f;
        break;
    case 40:                              // a dungeon: its light
        pGameWork->effect_flg |= EFFECT_DUNGEON;
        dungeon_env.sun_col[0] = a0 / 128.0f;
        dungeon_env.sun_col[1] = a1 / 128.0f;
        dungeon_env.sun_col[2] = a2 / 128.0f;
        dungeon_env.shadow_alpha = a3;
        break;
    case 41:                              // ... and its fog
        dungeon_env.fog[0] = a0;
        dungeon_env.fog_col[0] = a1;
        dungeon_env.fog_col[1] = a2;
        dungeon_env.fog_col[2] = a3;
        break;
    case 42:                              // the player gets a feeling
        kkSetEmoDemo(a0, a1);
        break;
    case 43:                              // a ring on the water at a0, a1: its life and size
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        pos[2] = -(float) a1;
        pos[1] = kkGetWaterY(pos);
        kkSetRipple(pos, a2, a3, 0.6f, 0);
        break;
    case 44:                              // a tear
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        kkSetTear(pos, a3);
        break;
    case 45:                              // spray around something of the size a3 that stands in the water
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        kkSetSpray(pos, a3);
        break;
    case 62:                              // ... in a colour of its own
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        kkSetSprayEx(pos, a3);
        break;
    case 63:
        kke.spray_col[0] = a0;
        kke.spray_col[1] = a1;
        kke.spray_col[2] = a2;
        kke.spray_col[3] = a3;
        break;
    case 46:
        kke.dust_col[0] = a0;
        kke.dust_col[1] = a1;
        kke.dust_col[2] = a2;
        kke.dust_col[3] = a3;
        break;
    case 47:
        kke.smoke_col[0] = a0;
        kke.smoke_col[1] = a1;
        kke.smoke_col[2] = a2;
        kke.smoke_col[3] = a3;
        break;

    case 48:                              // a place with a camera of its own, a0, a1. That counts from the distance a3 on, and within a2 it alone
        view.flg |= VIEW_CAM_OFFS_POS;
        view.cam_offs_pos[0] = a0;
        view.cam_offs_pos[1] = 0.0f;
        view.cam_offs_pos[2] = -(float) a1;
        view.cam_offs_pos[3] = 1.0f;
        view.cam_offs_in = a2;
        view.cam_offs_out = a3;
        break;
    case 49:                              // ... where the camera is then
        if (view.flg & VIEW_CAM_OFFS_POS) {
            view.flg |= VIEW_CAM_OFFS;
            view.cam_offs[0] = a0;
            view.cam_offs[1] = a1;
            view.cam_offs[2] = -(float) a2;
            view.cam_offs[3] = 1.0f;
            if (a3 == 1) {
                view.flg |= VIEW_CAM_OFFS_Y;
            }
        }
        break;
    case 50:                              // ... and what it looks at
        if (view.flg & VIEW_CAM_OFFS_POS) {
            view.flg |= VIEW_TCAM_OFFS;
            view.tcam_offs[0] = a0;
            view.tcam_offs[1] = a1;
            view.tcam_offs[2] = -(float) a2;
            view.tcam_offs[3] = 1.0f;
            if (a3 == 1) {
                view.flg |= VIEW_TCAM_OFFS_Y;
            }
        }
        break;

    case 52:                              // a ball of light of the size a3
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        kkSetGenkidama(pos, kke.genki_col, a3, kke.genki_life, kke.genki_speed);
        break;
    case 53:                              // its colour
        kke.genki_col[0] = a0;
        kke.genki_col[1] = a1;
        kke.genki_col[2] = a2;
        kke.genki_col[3] = a3;
        break;
    case 54:                              // its life and speed
        kke.genki_life = a0 < 60 ? 60 : a0 > 600 ? 600 : a0;
        kke.genki_speed = (a1 < -800 ? -800 : a1 > 800 ? 800 : a1) * 0.01f;
        break;

    case 55:                              // like 27 and 28, from where the camera is: it keeps the way back
    case 84:                              // ... and takes the player with it
        pGameWork->effect_flg |= EFFECT_CAM_EPOS;
        kkSetSplineCamStart(view.cam_epos, view.pos);
        kkSetSplineCamEnd(view.cam_epos, pos);
        if (a3 == 0) {
            view.cam_espan = 100.0f;
            view.cam_etime = 0.0f;
        } else if (a3 < 0) {
            view.cam_espan = 120.0f;
            view.cam_etime = 120.0f;
        } else {
            view.cam_espan = a3;
            view.cam_etime = 0.0f;
        }
        if (no == 84) {
            pGameWork->effect_flg |= EFFECT_PLAYER_CAMERA;
        }
        break;
    case 56:
        pGameWork->effect_flg |= EFFECT_TCAM_EPOS;
        kkSetSplineCamStart(view.tcam_epos, view.tpos);
        kkSetSplineCamEnd(view.tcam_epos, pos);
        if (a3 == 0) {
            view.tcam_espan = 120.0f;
            view.tcam_etime = 0.0f;
        } else if (a3 < 0) {
            view.tcam_espan = 120.0f;
            view.tcam_etime = 120.0f;
        } else {
            view.tcam_espan = a3;
            view.tcam_etime = 0.0f;
        }
        break;

    case 58:                              // binoculars: their size, and the colour around them
        kke.flg |= KKE_BINOCULARS;
        kke.bino_size = a0 < 1 ? 1 : a0 > 512 ? 512 : a0;
        kke.bino_col[0] = a1 < 0 ? 0 : a1 > 255 ? 255 : a1;
        kke.bino_col[1] = a2 < 0 ? 0 : a2 > 255 ? 255 : a2;
        kke.bino_col[2] = a3 < 0 ? 0 : a3 > 255 ? 255 : a3;
        kke.bino_col[3] = 128.0f;
        break;
    case 59:                              // an umbrella: the rain ends above it
        kke.flg |= KKE_UMBRELLA;
        kkCopyVector(kke.umbrella_pos, pos);
        kke.umbrella_scale = a3;
        break;
    case 60:                              // the player uses the feeling a3 on what stands there
        kke.flg |= KKE_EMO_USE;
        kkCopyVector(kkemo.item_pos, pos);
        kkemo.item_rad = 96.0f;
        kkSetEmoUse(a3, 1);
        break;

    case 64:                              // the spray of a fountain. a3: its speed, which has turned round after 72 pictures
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        kkSetFountain(pos, RANDOM(-100, 100) * 0.01f, a3, -0.2f, -(float) a3 / 72.0f);
        break;
    case 65:                              // an explosion of a3 parts
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        a3 = a3 < 8 ? 8 : a3 > 24 ? 24 : a3;
        kkSetExplosion(pos, a3);
        break;
    case 66:                              // a cone of light. a3: how fast it grows
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        a3 = a3 < 1 ? 1 : a3 > 8 ? 8 : a3;
        kkSetRadar(pos, a3);
        break;

    case 67:                              // the window that is left of the picture
        kke.rect_x0 = a0;
        kke.rect_y0 = a1;
        kke.rect_x1 = a2;
        kke.rect_y1 = a3;
        break;
    case 68:                              // ... it closes in a0 pictures
        kke.rect_time = (float) a0;
        kke.rect_cnt = 0;
        kke.flg |= KKE_RECT;
        break;
    case 69:                              // ... and moves, in a0 pictures
        kke.shift_time = (float) a0;
        kke.shift_x = a1;
        kke.shift_y = a2;
        kke.shift_cnt = 0;
        kke.flg |= KKE_SHIFT;
        break;

    case 70:                              // dust in many sizes: the smallest and the largest, and how it moves
        kke.dust_min = a0;
        kke.dust_max = a1;
        kke.dust_dx = a2;
        kke.dust_dy = a3;
        break;
    case 71:                              // ... a3: its life
        kkSetDustEx(pos, (float) a3);
        break;
    case 72:                              // shows the collection of gods, from a0 on
        kkStartCollection(a0);
        break;
    case 73:                              // the picture bursts, for a0 pictures
        kke.flg |= KKE_BLAST;
        kke.blast_time = kke.blast_cnt = a0;
        break;
    case 75:                              // the slime of a slug at a0, a1, for a2 pictures
        if (view.mode != VIEW_PLAYER) {
            return FALSE;
        }
        pos[2] = -(float) a1;
        pos[1] = kkGetY(pos);
        kkSetSlug(pos, a2);
        break;
    case 77:                              // something hits the ground at a0, a1
        pos[2] = -(float) a1;
        pos[1] = kkGetY(pos);
        kkSetImpact(pos);
        break;
    case 78:
        kkSetBlood(pos);
        break;
    case 79:                              // shows the map a0
        kkStartMap(a0);
        break;
    case 80:                              // sparks, a3: how strong
        kkSetSpark(pos, a3);
        break;
    case 81:                              // the god and the light around them become a1 times as large, in a0 pictures
        kke.flg |= KKE_GOD_ZOOM;
        kke.gzoom_cnt = 0;
        kke.gzoom_time = a0;
        kke.gzoom_last = a1;
        break;

    case 82:                              // the player goes away
        kke.flg |= KKE_PLAYER_AWAY;
        sceVu0CopyVector(kke.player_pos, pGameWork->pactPlayer->pos);
        pGameWork->pactPlayer->anm->flg |= APD_HIDDEN;
        pGameWork->effect_flg |= EFFECT_NO_RANGE;
        break;
    case 83:                              // ... and comes back to the same place
        if (kke.flg & KKE_PLAYER_AWAY) {
            kke.flg &= ~KKE_PLAYER_AWAY;
            sceVu0CopyVector(pGameWork->pactPlayer->pos, kke.player_pos);
            pGameWork->pactPlayer->anm->flg &= ~APD_HIDDEN;
            pGameWork->effect_flg &= ~EFFECT_NO_RANGE;
        }
        break;
    case 85:
        kke.nega_cnt = 0;
        kke.nega_span = a0;
        kke.flg |= KKE_NEGA;
        break;
    case 86:                              // actor 411 stays where the player is now
        kke.flg |= KKE_ACTOR_411;
        sceVu0CopyVector(kke.player_pos, pGameWork->pactPlayer->pos);
        break;

    default:
        return FALSE;
    }
    return TRUE;
}

/*
================
kkEffectOff

Ends effect no, a number of kkEffectOn. Returns FALSE if there is nothing to end
================
*/
BOOL kkEffectOff(int no)
{
    switch (no) {
    case 1:
        pGameWork->effect_flg &= ~EFFECT_HAZE;
        break;
    case 2:                               // nothing in the demo sets or asks for this flag
        pGameWork->effect_flg &= ~0x40;
        break;
    case 3:
        pGameWork->effect_flg &= ~EFFECT_NO_LIFE;
        break;
    case 4:
        pGameWork->effect_flg &= ~EFFECT_NO_HUNGER;
        break;
    case 5:
        pGameWork->effect_flg &= ~0x20;
        break;
    case 8:
        pGameWork->effect_flg &= ~EFFECT_NO_GAUGE;
        break;
    case 61:
        pGameWork->effect_flg &= ~EFFECT_NO_CLOCK;
        break;
    case 7:
        pGameWork->effect_flg &= ~0x100;
        break;
    case 11:
        pGameWork->effect_flg &= ~EFFECT_RAIN;
        break;
    case 13:                              // the lights around the god fly away
    case 31:
        kke.god_mode = GOD_SCATTERS;
        break;
    case 17:
        pGameWork->effect_flg &= ~EFFECT_MASK;
        break;
    case 18:
        if (!(pGameWork->effect_flg & EFFECT_ZOOM)) {
            return FALSE;
        }
        pGameWork->effect_flg &= ~EFFECT_ZOOM;
        break;
    case 19:                              // the camera flies back
        if (!(pGameWork->effect_flg & EFFECT_ZOOM_DAWN)) {
            return FALSE;
        }
        pGameWork->effect_flg &= ~EFFECT_ZOOM_DAWN;
        kkSwapSplineCam(view.cam_epos);
        kkSwapSplineCam(view.tcam_epos);
        view.cam_etime = view.tcam_etime = 0.0f;
        break;
    case 25:
        pGameWork->effect_flg &= ~EFFECT_CLOUD;
        break;
    case 27:                              // from here on the camera goes back to the player
        if (!(pGameWork->effect_flg & EFFECT_CAM_POS)) {
            return FALSE;
        }
        pGameWork->effect_flg &= ~EFFECT_CAM_POS;
        kkSetSplineCamStart(view.cam_pos, view.pos);
        view.cam_time = 0.0f;
        break;
    case 28:
        if (!(pGameWork->effect_flg & EFFECT_TCAM_POS)) {
            return FALSE;
        }
        pGameWork->effect_flg &= ~EFFECT_TCAM_POS;
        kkSetSplineCamStart(view.tcam_pos, view.tpos);
        view.tcam_time = 0.0f;
        break;
    case 35:
        pGameWork->effect_flg &= ~EFFECT_THUNDER;
        kke.flg &= ~KKE_THUNDER;
        break;
    case 36:
        pGameWork->effect_flg &= ~EFFECT_FADE;
        break;
    case 40:
        pGameWork->effect_flg &= ~EFFECT_DUNGEON;
        break;
    case 49:
        view.flg &= ~(VIEW_CAM_OFFS_POS | VIEW_CAM_OFFS | VIEW_CAM_OFFS_Y);
        break;
    case 50:
        view.flg &= ~(VIEW_CAM_OFFS_POS | VIEW_TCAM_OFFS | VIEW_TCAM_OFFS_Y);
        break;
    case 55:
        if (!(pGameWork->effect_flg & EFFECT_CAM_EPOS)) {
            return FALSE;
        }
        pGameWork->effect_flg &= ~(EFFECT_CAM_EPOS | EFFECT_PLAYER_CAMERA);
        kkSetSplineCamStart(view.cam_pos, view.pos);
        view.cam_time = 0.0f;
        view.cam_span = view.cam_espan;
        break;
    case 56:
        if (!(pGameWork->effect_flg & EFFECT_TCAM_EPOS)) {
            return FALSE;
        }
        pGameWork->effect_flg &= ~EFFECT_TCAM_EPOS;
        kkSetSplineCamStart(view.tcam_pos, view.tpos);
        view.tcam_time = 0.0f;
        view.tcam_span = view.tcam_espan;
        break;
    case 58:
        kke.flg &= ~KKE_BINOCULARS;
        break;
    case 59:
        kke.flg &= ~KKE_UMBRELLA;
        // BUG: no break. The end of the umbrella ends the window (68), too
    case 68:
        kke.flg &= ~KKE_RECT;
        break;
    case 69:
        kke.flg &= ~KKE_SHIFT;
        break;
    case 81:
        kke.flg &= ~KKE_GOD_ZOOM;
        break;
    case 86:
        kke.flg &= ~KKE_ACTOR_411;
        break;
    default:
        return FALSE;
    }
    return TRUE;
}
