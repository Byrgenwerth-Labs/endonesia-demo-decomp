/*
====================================================================================================

    particle.c -- the particles: small pictures that move by themselves for a while, such as smoke,
    drops, rings on the water and footprints. The beams of light and the tide use the same table

    There is one table for all of them, and KK_PARTICLE.type says what a place holds, 0 for nothing.
    A kkSet function puts one kind into a free place. kkExecParticle and kkExecParticleNonBlock work
    out the next picture of each one, and free its place when its time is over. Most of them are
    drawn between the other things of the world (kkSortParticles), the others by their own functions.

    Each particle has the packet with which vector unit 1 draws it, obj. All pictures are parts of
    one texture, efe_tex.

====================================================================================================
*/
#include "common.h"
#include "../disp/inline.h"

#define PARTICLE_MAX 256

#define ACTOR_NO_GOD_LIGHT 150            // guess: an actor that is put to where the camera looks when a god appears

// What decides whether a pixel is drawn, as TEST_NONE
#define TEST_TEX_DEPTH SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 2)   // not where its alpha is 0, and not behind other things
#define TEST_TEX SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 1)         // not where its alpha is 0
#define TEST_DEPTH SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 2)       // not behind other things

static u_int r_next = 1;
kkSpotLightDmaPacket spot_vu1;
kkRayDmaPacket ray_vu1;
kkRainDmaPacket rain_vu1;
kkVu1TexEnvPacket tex_env;
static KK_PARTICLE kkp[PARTICLE_MAX];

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
kkInitParticle

Frees all places, and makes the packet that goes to vector unit 1 in front of the particles: the corners of a square, and the normals between them
================
*/
void kkInitParticle(void)
{
    int i;

    for (i = 0; i < PARTICLE_MAX; i++) {
        kkp[i].type = PARTICLE_NONE;
    }
    for (i = 0; i < 8; i++) {
        kkInitVector(tex_env.vn[i]);
    }
    tex_env.vn[0][0] = -1.0f;
    tex_env.vn[0][1] = -1.0f;
    tex_env.vn[2][0] = -1.0f;
    tex_env.vn[2][1] = 1.0f;
    tex_env.vn[4][0] = 1.0f;
    tex_env.vn[4][1] = -1.0f;
    tex_env.vn[6][0] = 1.0f;
    tex_env.vn[6][1] = 1.0f;
    for (i = 1; i < 8; i += 2) {
        tex_env.vn[i][2] = -1.0f;
    }
    kkSetEnvTag(&tex_env.dmatag, &tex_env.Vifend, 9);
    kkSetObjTag(&tex_env.ObjDmatag, &tex_env.ObjVifend, 14, (u_int) VU1_PARTICLE_MAIN >> 3);
}

/*
================
kkGetNotUseParticle

The number of the first free place from start on, or -1
================
*/
int kkGetNotUseParticle(int start)
{
    int i;

    for (i = start; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_NONE) {
            return i;
        }
    }
    return -1;
}

/*
================
kkGetNotUseParticle2

The first free place, or NULL
================
*/
KK_PARTICLE *kkGetNotUseParticle2(void)
{
    int i;    // our name

    for (i = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_NONE) {
            return &kkp[i];
        }
    }
    return NULL;
}

/*
================
kkGetParticleCount

How many places are taken. Nothing in the demo calls it
================
*/
int kkGetParticleCount(void)
{
    int i;
    int cnt;

    for (i = 0, cnt = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type != PARTICLE_NONE) {
            cnt++;
        }
    }
    return cnt;
}

/*
================
kkCheckParticleRange

TRUE when pos is too far from what the camera looks at for a particle to be of use
================
*/
BOOL kkCheckParticleRange(float *pos)
{
    float rx;
    float rz;

    rx = view.tpos[0] - pos[0];
    rz = view.tpos[2] - pos[2];
    if (rx * rx > 512.0f * 512.0f) {
        return TRUE;
    }
    if (rz * rz > 1024.0f * 1024.0f) {
        return TRUE;
    }
    return FALSE;
}

/*
================
kkSetPartcleStandard

The matrix of a particle that only has a size, an angle and a place
================
*/
void kkSetPartcleStandard(KK_PARTICLE *kkpp)
{
    kkScaleMatrix(kkpp->obj.mat, kkpp->size);
    sceVu0RotMatrixZ(kkpp->obj.mat, kkpp->obj.mat, kkpp->rot);
    sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
}

/*
================
kkSetParticleAlpha

It appears during its first pictures, in of them, and vanishes during its last, out. Between them its alpha is max
================
*/
void kkSetParticleAlpha(KK_PARTICLE *kkpp, int in, int out, float max)
{
    if (kkpp->cnt < in) {
        kkpp->obj.col[3] = kkpp->cnt * max / in;
    } else if (kkpp->life - kkpp->cnt < out) {
        kkpp->obj.col[3] = (kkpp->life - kkpp->cnt) * max / out;
    } else {
        kkpp->obj.col[3] = max;
    }
}

/*
================
kkExecParticle

The next picture of the particles of the world. They stand still when the world does. kkpp->life is how many pictures a particle has, cnt which one it
is
================
*/
void kkExecParticle(void)
{
    sceVu0FVECTOR tnor = { 0.0f, 0.0f, -1.0f, 1.0f };
    sceVu0FVECTOR unor = { 0.0f, -1.0f, 0.0f, 1.0f };
    sceVu0FVECTOR scale;
    sceVu0FVECTOR nor;
    sceVu0FMATRIX m0;
    sceVu0FMATRIX m1;
    KK_PARTICLE *kkpp;
    int i;
    int j;
    float rot;

    scale[3] = 1.0f;
    rot = kkRotation(512, pGameWork->clock);
    sceVu0UnitMatrix(m1);
    sceVu0RotMatrixZ(m1, m1, rot);

    for (i = 0, kkpp = kkp; i < PARTICLE_MAX; i++, kkpp++) {
        switch (kkpp->type) {
        case PARTICLE_RIPPLE:
        case PARTICLE_SPRAY:
            kkpp->size += kkpp->add;
            kkSetParticleAlpha(kkpp, kkpp->tmp0[0], kkpp->tmp0[1], kkpp->tmp0[2]);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                sceVu0UnitMatrix(m0);
                scale[0] = scale[2] = kkpp->size;
                scale[1] = kkSpline2(0.0f, kkpp->tmp0[3], kkpp->life, kkpp->cnt);
                kkScaleMatrixVector(kkpp->obj.mat, scale);
                if (kkpp->mode == 0) {
                    kkGetWaterNormal(nor, kkpp->pos);
                } else {
                    kkGetNormal(nor, kkpp->pos);
                }
                if (nor[1] != -1.0f) {
                    kkMakeRotTarget(nor, unor, m0);
                }
                sceVu0MulMatrix(kkpp->obj.mat, m0, kkpp->obj.mat);
                sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            }
            break;

        case PARTICLE_IMPACT:
            kkpp->obj.st[1][3] = kkSpline3(0.0f, 128.0f, kkpp->life, kkpp->cnt);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                sceVu0UnitMatrix(m0);
                scale[0] = scale[2] = kkpp->size;
                scale[1] = kkSpline3(0.0f, 48.0f, kkpp->life, kkpp->cnt);
                kkScaleMatrixVector(kkpp->obj.mat, scale);
                sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            }
            break;

        case PARTICLE_RADAR:
            kkpp->obj.st[1][3] += kkpp->tmp0[0];
            kkpp->size += kkpp->add;
            if (kkpp->obj.st[1][3] < 0.0f) {
                kkpp->obj.st[1][3] = 0.0f;
            }
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                scale[0] = scale[2] = kkpp->size;
                scale[1] = 1.0f;
                kkScaleMatrixVector(kkpp->obj.mat, scale);
                sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            }
            break;

        case PARTICLE_TRACK:
            // Water and a sandstorm take footprints away within a second
            if (kkGetWaterY(kkpp->pos) - kkGetY(kkpp->pos) < 0.0f) {
                if (kkpp->life - kkpp->cnt > 60) {
                    kkpp->cnt = kkpp->life - 60;
                }
            } else if ((kke.flg & KKE_SANDSTORM) && kke.sand_fade > 96.0f) {
                if (kkpp->life - kkpp->cnt > 60) {
                    kkpp->cnt = kkpp->life - 60;
                }
            }
            kkSetParticleAlpha(kkpp, 8, 60, 32.0f);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            }
            break;

        case PARTICLE_SLUG:
            kkSetParticleAlpha(kkpp, 8, 60, 32.0f);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            }
            break;

        case PARTICLE_BRILLIANT:
            kkpp->size += kkpp->add;
            kkSetParticleAlpha(kkpp, kkpp->life >> 2, kkpp->life - (kkpp->life >> 2), 128.0f);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                kkScaleMatrix(kkpp->obj.mat, kkpp->size);
                sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            }
            break;

        case PARTICLE_BUBBLE:
            sceVu0AddVector(kkpp->pos, kkpp->pos, kkpp->vec);
            kkpp->pos[0] += RANDOM(-48, 48) * 0.01f;
            kkpp->vec[1] -= 0.02f;
            kkpp->pos[2] += RANDOM(-48, 48) * 0.01f;
            if (kkpp->pos[1] < kkGetWaterY(kkpp->pos)) {
                kkpp->type = PARTICLE_NONE;
                kkSetRipple(kkpp->pos, 30, 4.0f, 0.5f, 0);
                break;
            }
            kkpp->size += 0.05f;
            if (kkpp->size > 4.0f) {
                kkpp->size = 4.0f;
            }
            kkSetParticleAlpha(kkpp, 10, 30, 128.0f);
            if (++kkpp->cnt >= 180) {
                kkpp->type = PARTICLE_NONE;
            } else {
                kkScaleMatrix(kkpp->obj.mat, kkpp->size);
                sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            }
            break;

        case PARTICLE_FOUNTAIN:
            sceVu0AddVector(kkpp->pos, kkpp->pos, kkpp->vec);
            kkpp->vec[1] += kkpp->add;
            kkpp->size += 2.0f;
            if (kkpp->size > 32.0f) {
                kkpp->size = 32.0f;
            }
            rot = -atan2f(kkpp->vec[0], kkpp->vec[1]);
            kkpp->rot += (rot - kkpp->rot) * 0.1f;
            for (j = 0; j < 3; j++) {
                kkpp->obj.col[j] += 2.0f;
                kkpp->obj.col[j] = kkpp->obj.col[j] < 0.0f ? 0.0f : kkpp->obj.col[j] > 255.0f ? 255.0f : kkpp->obj.col[j];
            }
            kkSetParticleAlpha(kkpp, 10, 60, 128.0f);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                scale[0] = kkpp->size;
                scale[1] = kkpp->size * 1.3f;
                scale[2] = 1.0f;
                kkScaleMatrixVector(kkpp->obj.mat, scale);
                sceVu0RotMatrixZ(kkpp->obj.mat, kkpp->obj.mat, kkpp->rot);
                sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            }
            break;

        case PARTICLE_SOAP_BUBBLE:
            sceVu0AddVector(kkpp->pos, kkpp->pos, kkpp->vec);
            kkpp->vec[0] += RANDOM(-16, 16) * 0.01f;
            kkpp->vec[1] += RANDOM(-16, 16) * 0.01f;
            kkpp->vec[2] += RANDOM(-16, 16) * 0.01f;
            kkSetParticleAlpha(kkpp, 30, 10, 64.0f);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                kkScaleMatrix(kkpp->obj.mat, kkpp->size);
                sceVu0MulMatrix(kkpp->obj.mat, kkpp->obj.mat, m1);
                sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            }
            break;

        case PARTICLE_DUST:
        case PARTICLE_SMOKE:
            sceVu0AddVector(kkpp->pos, kkpp->pos, kkpp->vec);
            if (kkpp->mode == 1) {
                kkpp->vec[0] += kke.wind_dir[0];
                kkpp->vec[1] += kke.wind_dir[1];
                kkpp->vec[2] += kke.wind_dir[2];
                kkpp->rot += kke.wind_dir[0];
                if (kkpp->rot >= KK_PI) {
                    kkpp->rot -= KK_PI * 2.0f;
                } else if (kkpp->rot <= -KK_PI) {
                    kkpp->rot += KK_PI * 2.0f;
                }
            }
            kkpp->vec[0] *= 0.99f;
            kkpp->vec[1] += kkpp->tmp0[1];
            kkpp->vec[2] *= 0.99f;
            kkpp->size += kkpp->tmp0[0];
            kkpp->obj.col[3] = kkSpline3(0.0f, kkpp->add, kkp[i].life, kkpp->cnt);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                kkSetPartcleStandard(kkpp);
            }
            break;

        case PARTICLE_SPARK:
            sceVu0AddVector(kkpp->pos, kkpp->pos, kkpp->vec);
            kkpp->vec[0] *= 0.99f;
            kkpp->vec[2] *= 0.99f;
            kkpp->vec[1] += kkpp->add;
            if (kkpp->pos[1] > kkGetY(kkpp->pos) && kkpp->vec[1] > 0.0f) {
                kkpp->vec[1] = -kkpp->vec[1] * 0.8f;
            }
            kkpp->obj.col[3] = kkSpline3(0.0f, 128.0f, kkp[i].life, kkpp->cnt);
            kkpp->size = kkSpline(kkpp->tmp0[1], kkpp->tmp0[2], kkpp->life, kkpp->cnt);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                kkSetPartcleStandard(kkpp);
            }
            break;

        case PARTICLE_GENKIDAMA:
            sceVu0AddVector(kkpp->pos, kkpp->pos, kkpp->vec);
            kkpp->size *= 0.999f;
            kkSetParticleAlpha(kkpp, 30, 30, kkpp->add);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                kkScaleMatrix(kkpp->obj.mat, kkpp->size);
                sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            }
            break;

        case PARTICLE_SNOW:
            sceVu0AddVector(kkpp->pos, kkpp->pos, kkpp->vec);
            kkpp->vec[0] += RANDOM(-100, 100) * 0.001f;
            kkpp->vec[0] = kkpp->vec[0] < -1.0f ? -1.0f : kkpp->vec[0] > 1.0f ? 1.0f : kkpp->vec[0];
            kkpp->rot += kkpp->add;
            if (kkpp->rot >= KK_PI) {
                kkpp->rot -= KK_PI * 2.0f;
            } else if (kkpp->rot <= -KK_PI) {
                kkpp->rot += KK_PI * 2.0f;
            }
            if (kkpp->pos[1] > kkGetY(kkpp->pos)) {
                kkpp->type = PARTICLE_NONE;
                break;
            }
            kkpp->obj.col[3] = kkSpline3(0.0f, 128.0f, kkp[i].life, kkpp->cnt);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                kkSetPartcleStandard(kkpp);
            }
            break;

        case PARTICLE_SWEAT:
        case PARTICLE_SPLASH:
        case PARTICLE_TEAR:
            kkpp->vec[1] += kkpp->add;
            sceVu0AddVector(kkpp->pos, kkpp->pos, kkpp->vec);
            rot = -atan2f(kkpp->vec[0], kkpp->vec[1]);
            kkpp->rot += (rot - kkpp->rot) * 0.1f;
            if (kkpp->pos[1] > kkGetY(kkpp->pos) && kkpp->vec[1] > 0.0f) {
                kkpp->type = PARTICLE_NONE;
                kkpp->pos[1] = kkGetY(kkpp->pos) - 8.0f;
                kkSetRipple(kkpp->pos, 30, 4.0f, 0.5f, 1);
                break;
            }
            if (kkpp->pos[1] > kkGetWaterY(kkpp->pos) && kkpp->vec[1] > 0.0f) {
                kkpp->type = PARTICLE_NONE;
                kkSetRipple(kkpp->pos, 30, 4.0f, 0.5f, 0);
                break;
            }
            kkpp->size += 0.5f;
            if (kkpp->size > 6.0f) {
                kkpp->size = 6.0f;
            }
            kkSetParticleAlpha(kkpp, kkpp->tmp0[0], kkpp->tmp0[1], kkpp->tmp0[2]);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                kkSetPartcleStandard(kkpp);
            }
            break;

        case PARTICLE_BLOOD:
            kkpp->vec[1] += 0.03f;
            sceVu0AddVector(kkpp->pos, kkpp->pos, kkpp->vec);
            rot = -atan2f(kkpp->vec[0], kkpp->vec[1]);
            kkpp->rot += (rot - kkpp->rot) * 0.1f;
            kkpp->size += 0.5f;
            if (kkpp->size > 6.0f) {
                kkpp->size = 6.0f;
            }
            kkSetParticleAlpha(kkpp, 0, kkpp->life - kkpp->life / 4, 128.0f);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                kkSetPartcleStandard(kkpp);
            }
            break;

        case PARTICLE_WAVE:
            kkpp->pos[1] = kkGetWaterY(kkpp->pos);
            kkpp->obj.col[3] = kkSpline2(0.0f, 128.0f, kkp[i].life, kkpp->cnt);
            kkpp->size += 1.0f;
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                scale[0] = 64.0f;
                scale[1] = kkpp->size + 64.0f;
                scale[2] = 1.0f;
                kkScaleMatrixVector(kkpp->obj.mat, scale);
                kkGetWaterNormal(nor, kkpp->pos);
                kkMakeRotTarget(nor, tnor, m0);
                sceVu0RotMatrixZ(kkpp->obj.mat, kkpp->obj.mat, kkpp->add);
                kkMulMatrix(kkpp->obj.mat, m0, kkpp->obj.mat);
                sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            }
            break;

        case PARTICLE_HAZE:
            kkpp->size += kkpp->add;
            kkpp->obj.col[3] = kkSpline2(0.0f, 128.0f, kkp[i].life, kkpp->cnt);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                kkScaleMatrix(kkpp->obj.mat, kkpp->size);
                kkpp->obj.mat[1][1] *= 0.5f;
                sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            }
            break;
        }
    }
}

/*
================
kkExecParticleNonBlock

The next picture of the particles that move even when the world stands still
================
*/
void kkExecParticleNonBlock(void)
{
    sceVu0FVECTOR scale;
    sceVu0FVECTOR vtmp;
    KK_PARTICLE *kkpp;
    int i;
    int j;

    scale[3] = 1.0f;
    for (i = 0, kkpp = kkp; i < PARTICLE_MAX; i++, kkpp++) {
        switch (kkpp->type) {
        case PARTICLE_SPERM:
            kkpp->pos[0] += kkpp->vec[0];
            kkpp->pos[1] += kkpp->vec[1];
            if (kkpp->pos[0] < 0.0f || kkpp->pos[0] >= 512.0f) {
                kkpp->vec[0] = -kkpp->vec[0];
            }
            if (kkpp->pos[1] < 0.0f || kkpp->pos[1] >= 224.0f) {
                kkpp->vec[1] = -kkpp->vec[1];
            }
            kkpp->vec[0] *= 0.98f;
            kkpp->vec[1] *= 0.98f;
            if (kkpp->vec[0] * kkpp->vec[0] < 0.01f && kkpp->vec[1] * kkpp->vec[1] < 0.01f) {
                kkpp->vec[0] = RANDOM(-512, 512) * 0.01f;
                kkpp->vec[1] = RANDOM(-256, 256) * 0.01f;
            }
            kkpp->obj.col[3] = view.fade * 0.125f;
            kkScaleMatrix(kkpp->obj.mat, kkpp->size);
            kkpp->obj.mat[1][1] *= 0.5f;
            sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            break;

        case PARTICLE_GOD:
            switch (kke.god_mode) {
            case GOD_APPEARS:
                if (++kkpp->cnt > kkpp->life) {
                    kkpp->cnt = kkpp->life;
                }
                for (j = 0; j < 3; j++) {
                    kkpp->pos[j] = kkSpline(kkpp->vec[j], kkpp->scale[j], kkpp->life, kkpp->cnt);
                }
                kkpp->size = kkSpline2(0.0f, 16.0f, kkpp->life, kkpp->cnt);
                break;
            case GOD_GOES_ON:
                if (++kkpp->cnt > kkpp->life) {
                    kkpp->cnt = kkpp->life;
                }
                for (j = 0; j < 3; j++) {
                    kkpp->pos[j] = kkSpline(kkpp->scale[j], kkpp->tmp0[j], kkpp->life, kkpp->cnt);
                }
                kkpp->size = kkSpline(0.0f, 40.0f, kkpp->life, kkpp->cnt);
                break;
            case GOD_SCATTERS:
                if (--kkpp->cnt < 0) {
                    kkpp->type = PARTICLE_NONE;
                } else {
                    for (j = 0; j < 3; j++) {
                        kkpp->pos[j] = kkSpline(kkpp->vec[j], kkpp->tmp0[j], kkpp->life, kkpp->cnt);
                    }
                    kkpp->size = kkSpline(0.0f, 40.0f, kkpp->life, kkpp->cnt);
                }
                break;
            case GOD_LEAVES:
                if (++kkpp->cnt > kkpp->life) {
                    kkpp->cnt = kkpp->life;
                }
                kkpp->size = kkSpline(0.0f, 40.0f, kkpp->life, kkpp->cnt);
                break;
            }
            kkpp->rot = RANDOM(-180, 180) * DEGREE;
            kkSetPartcleStandard(kkpp);
            break;

        case PARTICLE_SPOT_LIGHT:
            if (kkCheckParticleRange(kkpp->pos)) {
                kkpp->type = PARTICLE_NONE;
                break;
            }
            scale[0] = scale[2] = kkpp->size;
            scale[1] = 512.0f;
            kkScaleMatrixVector(kkpp->obj.mat, scale);
            sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            break;

        case PARTICLE_RAY:
            if (kkCheckParticleRange(kkpp->pos)) {
                kkpp->type = PARTICLE_NONE;
                break;
            }
            kkpp->rot += DEGREE;
            if (kkpp->rot >= KK_PI) {
                kkpp->rot -= KK_PI * 2.0f;
            } else if (kkpp->rot <= -KK_PI) {
                kkpp->rot += KK_PI * 2.0f;
            }
            kkpp->size += 1.0f;
            kkSetParticleAlpha(kkpp, kkpp->life >> 2, kkpp->life - (kkpp->life >> 2), 64.0f);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                scale[1] = 1.0f;
                scale[0] = scale[2] = kkpp->size;
                kkScaleMatrixVector(kkpp->obj.mat, scale);
                sceVu0RotMatrixY(kkpp->obj.mat, kkpp->obj.mat, kkpp->rot);
                sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            }
            break;

        case PARTICLE_CYCLONE:
            kkpp->size += 3.0f;
            kkpp->rot += kkpp->add;
            if (kkpp->rot >= KK_PI) {
                kkpp->rot -= KK_PI * 2.0f;
            }
            kkSetParticleAlpha(kkpp, 30, 30, 128.0f);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                vtmp[0] = kkpp->size * cosf(kkpp->rot) * 0.7f;
                vtmp[1] = kkpp->size * sinf(kkpp->rot) * 0.7f;
                vtmp[2] = 0.0f;
                sceVu0AddVector(vtmp, vtmp, kkpp->pos);
                kkpp->pos[3] = 1.0f;
                sceVu0SubVector(kkpp->vec, view.pos, kkpp->pos);
                sceVu0ScaleVector(scale, kkpp->vec, (float) kkpp->cnt / (float) kkpp->life * 0.8f);
                sceVu0AddVector(vtmp, vtmp, scale);
                kkScaleMatrix(kkpp->obj.mat, kkpp->size);
                sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, vtmp);
            }
            break;

        case PARTICLE_STAR:
            kkpp->size = kkSpline(0.0f, kkpp->add, kkpp->life, kkpp->cnt);
            kkSetParticleAlpha(kkpp, kkpp->life >> 2, kkpp->life - (kkpp->life >> 2), 128.0f);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                kkScaleMatrix(kkpp->obj.mat, kkpp->size);
                sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            }
            break;

        case PARTICLE_SPOUT:
            sceVu0AddVector(kkpp->pos, kkpp->pos, kkpp->vec);
            kkpp->size += 0.5f;
            kkpp->obj.col[3] = kkSpline3(0.0f, 128.0f, kkpp->life, kkpp->cnt);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                kkScaleMatrix(kkpp->obj.mat, kkpp->size);
                sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            }
            break;

        case PARTICLE_DIRECT_HIT:
            kkpp->pos[1] += kkpp->add;
            kkpp->obj.col[3] = kkSpline3(0.0f, 128.0f, kkpp->life, kkpp->cnt);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                scale[0] = scale[2] = kkpp->size;
                scale[1] = kkSpline2(0.0f, 256.0f, kkpp->life, kkpp->cnt);
                kkScaleMatrixVector(kkpp->obj.mat, scale);
                sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            }
            break;

        case PARTICLE_BRILLIANT_TOP:
            kkpp->size += kkpp->add;
            kkSetParticleAlpha(kkpp, kkpp->life >> 2, kkpp->life - (kkpp->life >> 2), 128.0f);
            if (++kkpp->cnt >= kkpp->life) {
                kkpp->type = PARTICLE_NONE;
            } else {
                kkScaleMatrix(kkpp->obj.mat, kkpp->size);
                sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
            }
            break;
        }
    }

    if (kke.flg & KKE_GOD_ZOOM) {
        if (++kke.gzoom_cnt > kke.gzoom_time) {
            kke.gzoom_cnt = kke.gzoom_time;
        }
        kke.gzoom = kkSpline(1.0f, kke.gzoom_last, kke.gzoom_time, kke.gzoom_cnt);
    } else if (kke.gzoom_cnt > 0) {
        kke.gzoom_cnt--;
        kke.gzoom = kkSpline(1.0f, kke.gzoom_last, kke.gzoom_time, kke.gzoom_cnt);
    }
}

/*
================
kkSetEnvTag

The two ends of a packet that goes to vector unit 1 once, in front of the things that need it: size quadwords from address 16 on. The unit has two
buffers for the things themselves, which take turns
================
*/
void kkSetEnvTag(QWdata *dmatag, QWdata *Vifend, int size)
{
    dmatag->ul128 = 0;
    dmatag->ui32[0] = DMA_TAG_END | size;
    dmatag->ui32[2] = 0x10000000;
    dmatag->ui32[3] = SCE_VIF1_SET_UNPACK(16, size - 1, UNPACK_V4_32, 0);
    Vifend->ui32[0] = SCE_VIF1_SET_BASE(0xE0, 0);
    Vifend->ui32[1] = SCE_VIF1_SET_OFFSET(0x190, 0);
    Vifend->ui32[2] = Vifend->ui32[3] = 0;
}

/*
================
kkSetObjTag

The two ends of the packet of one thing: size quadwords into the buffer that is free, then the program at addr starts
================
*/
void kkSetObjTag(QWdata *dmatag, QWdata *Vifend, int size, u_int addr)
{
    dmatag->ul128 = 0;
    dmatag->ui32[0] = DMA_TAG_CNT | size;
    dmatag->ui32[2] = 0;
    dmatag->ui32[3] = SCE_VIF1_SET_UNPACK(UNPACK_TOPS, size - 1, UNPACK_V4_32, 0);
    Vifend->ui32[0] = SCE_VIF1_SET_MSCALF(addr, 0);
    Vifend->ui32[1] = Vifend->ui32[2] = Vifend->ui32[3] = 0;
}

/*
================
kkSetGsDrawEnv

Gets the graphics unit ready for things with efe_tex. With zbuf 1 they leave no depth
================
*/
void kkSetGsDrawEnv(int zbuf, u_long test, u_long alpha)
{
    QWdata *buf = (QWdata *) 0x70002000;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(9, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul64[0] = view.de->zbuf1.ZBP | view.de->zbuf1.PSM << 24 | (u_long) zbuf << 32;
    buf[2].ul64[1] = SCE_GS_ZBUF_1;
    buf[3].ul64[0] = test;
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
    buf[9].ul64[0] = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
    buf[9].ul64[1] = SCE_GS_CLAMP_1;
    SEND_GIF((u_int) buf | DMA_SPR, 10);
    sceGsSyncPath(0, 0);
}

/*
================
kkLoadParticleTex
================
*/
void kkLoadParticleTex(void)
{
    sceGsSetDefLoadImage((sceGsLoadImage *) 0x70000000, PARTICLE_TEX_ADRS, 2, SCE_GS_PSMT8, 0, 0, 128, 256);
    sceGsExecLoadImage((sceGsLoadImage *) 0x70000000, (u_long128 *) &efe_tex[256]);
    sceGsSyncPath(0, 0);
    sceGsSetDefLoadImage((sceGsLoadImage *) 0x70000000, PARTICLE_TEX_ADRS, 1, SCE_GS_PSMCT32, 0, 0, 16, 16);
    sceGsExecLoadImage((sceGsLoadImage *) 0x70000000, (u_long128 *) efe_tex);
    sceGsSyncPath(0, 0);
}

/*
================
kkParticleSortPacket

Puts a particle into the list of what is drawn, which begins with what is farthest away. offs moves it in the order only. Returns the new length of
the list. kkApdSortPacket does the same with an animated picture
================
*/
int kkParticleSortPacket(KK_PARTICLE *ppar, APD_WORK **apdw_buff, int buff_len, int buff_max, float offs)
{
    int i;
    int j;

    ppar->z = ppar->pos[2] + offs;
    ppar->flg = APD_PARTICLE;
    if (buff_max >= buff_len) {
        return buff_max;
    }
    if (buff_max == 0) {
        apdw_buff[0] = (APD_WORK *) ppar;
        return 1;
    }
    for (i = 0; i < buff_max; i++) {
        if (apdw_buff[i]->z < ppar->z) {
            for (j = buff_max; j > i; j--) {
                apdw_buff[j] = apdw_buff[j - 1];
            }
            apdw_buff[i] = (APD_WORK *) ppar;
            return buff_max + 1;
        }
    }
    apdw_buff[buff_max] = (APD_WORK *) ppar;
    return buff_max + 1;
}

/*
================
kkSortParticles

Puts the particles that stand between the other things of the world into the list of what is drawn. The others have a function of their own
================
*/
void kkSortParticles(void)
{
    int i;

    for (i = 0; i < PARTICLE_MAX; i++) {
        switch (kkp[i].type) {
        case PARTICLE_RIPPLE:
        case PARTICLE_BUBBLE:
        case PARTICLE_SOAP_BUBBLE:
        case PARTICLE_DUST:
        case PARTICLE_SMOKE:
        case PARTICLE_SWEAT:
        case PARTICLE_WAVE:
        case PARTICLE_BRILLIANT:
        case PARTICLE_SPLASH:
        case PARTICLE_TEAR:
        case PARTICLE_GENKIDAMA:
        case PARTICLE_SNOW:
        case PARTICLE_FOUNTAIN:
        case PARTICLE_SPARK:
        case PARTICLE_SLUG:
        case PARTICLE_IMPACT:
        case PARTICLE_BLOOD:
            apdw_max = kkParticleSortPacket(&kkp[i], apdw_buff, 2048, apdw_max, 0.0f);
            break;
        case PARTICLE_SPRAY:
            apdw_max = kkParticleSortPacket(&kkp[i], apdw_buff, 2048, apdw_max, -96.0f);
            break;
        case PARTICLE_RADAR:
            apdw_max = kkParticleSortPacket(&kkp[i], apdw_buff, 2048, apdw_max, 128.0f);
            break;
        }
    }
}

/*
================
kkDrawWorldParticle

Draws all particles of one type, ten at a time: while a packet is on its way to vector unit 1, the next one is made in the other half of the
scratchpad
================
*/
void kkDrawWorldParticle(u_int type)
{
    kkVu1TexObj *objhead[2] = { (kkVu1TexObj *) 0x70000000, (kkVu1TexObj *) 0x70002000 };
    kkVu1TexObj *current;
    int i;
    int count;
    int ab;
    int f;

    current = objhead[0];

    for (i = 0, count = 0, ab = 0, f = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == type) {
            memcpy(current, &kkp[i].obj, sizeof(kkVu1TexObj));
            current++;
            count++;
        }
        if ((i == PARTICLE_MAX - 1 && count) || count == 10) {
            if (!f) {
                kkSetGsDrawEnv(1, TEST_TEX, MIX_ALPHA);
                SEND_VIF1(&tex_env);
            }
            count = 0;
            current->dmatag.ul128 = 0;
            current->dmatag.ui32[0] = DMA_TAG_END;
            sceGsSyncPath(0, 0);
            SEND_VIF1((u_int) objhead[ab] | DMA_SPR);
            ab = !ab;
            current = objhead[ab];
            f++;
        }
    }
    if (f) {
        sceGsSyncPath(0, 0);
    }
}

/*
================
kkDrawScreenParticle

The same as kkDrawWorldParticle. The particles that it is used for have a place on the screen, and a program of their own (PARTICLE_HAZE)
================
*/
void kkDrawScreenParticle(u_int type)
{
    kkVu1TexObj *objhead[2] = { (kkVu1TexObj *) 0x70000000, (kkVu1TexObj *) 0x70002000 };
    kkVu1TexObj *current;
    int i;
    int count;
    int ab;
    int f;

    for (i = 0, count = 0, ab = 0, f = 0, current = objhead[0]; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == type) {
            memcpy(current, &kkp[i].obj, sizeof(kkVu1TexObj));
            current++;
            count++;
        }
        if ((i == PARTICLE_MAX - 1 && count) || count == 10) {
            if (!f) {
                kkSetGsDrawEnv(1, TEST_TEX, MIX_ALPHA);
                SEND_VIF1(&tex_env);
            }
            count = 0;
            current->dmatag.ul128 = 0;
            current->dmatag.ui32[0] = DMA_TAG_END;
            sceGsSyncPath(0, 0);
            SEND_VIF1((u_int) objhead[ab] | DMA_SPR);
            ab = !ab;
            current = objhead[ab];
            f++;
        }
    }
    if (f) {
        sceGsSyncPath(0, 0);
    }
}

/*
================
kkSetTexObj

The packet of a square with a picture. fog: whether it vanishes in the fog
================
*/
void kkSetTexObj(kkVu1TexObj *obj, int fog, u_long test, u_long alpha)
{
    kkUnitMatrix(obj->mat);
    obj->giftag.ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 1, 1, fog, 1, 0, 0, 0, 0), 0, 15);
    obj->giftag.ul64[1] = 0x412412412412EE;    // two registers with their numbers (test, alpha), then four times texture, colour and place
    obj->test.ul64[0] = test;
    obj->test.ul64[1] = SCE_GS_TEST_1;
    obj->alpha.ul64[0] = alpha;
    obj->alpha.ul64[1] = SCE_GS_ALPHA_1;
    obj->dmatag.ul128 = tex_env.ObjDmatag.ul128;
    obj->Vifend.ul128 = tex_env.ObjVifend.ul128;
}

/*
================
kkSetTexObjCone

The packet of a cone without a picture: a fan of 24 triangles, with one colour in the middle and another at the edge (guess: which is which). It is a
packet of the same size as kkSetTexObj's. st, which holds the places in the picture there, begins with the tag of the fan here
================
*/
void kkSetTexObjCone(kkVu1TexObj *obj, int fog, u_long test, u_long alpha)
{
    sceVu0UnitMatrix(obj->mat);
    obj->giftag.ul64[0] = SCE_GIF_SET_TAG(1, 0, 0, 0, 0, 2);
    obj->giftag.ul64[1] = SCE_GIF_PACKED_AD | SCE_GIF_PACKED_AD << 4;
    ((QWdata *) obj->st)->ul64[0] = SCE_GIF_SET_TAG(26, 1, 1, SCE_GS_SET_PRIM(5, 1, 0, fog, 1, 0, 0, 0, 0), 0, 2);
    ((QWdata *) obj->st)->ul64[1] = SCE_GS_RGBAQ | SCE_GS_XYZF2 << 4;
    obj->test.ul64[0] = test;
    obj->test.ul64[1] = SCE_GS_TEST_1;
    obj->alpha.ul64[0] = alpha;
    obj->alpha.ul64[1] = SCE_GS_ALPHA_1;
    obj->dmatag.ul128 = tex_env.ObjDmatag.ul128;
    obj->Vifend.ul128 = tex_env.ObjVifend.ul128;
    obj->Vifend.ui32[0] = SCE_VIF1_SET_MSCALF((u_int) VU1_CONE_MAIN >> 3, 0);
}

/*
================
kkSetTexObjST

Which part of efe_tex the square shows, in pixels
================
*/
void kkSetTexObjST(kkVu1TexObj *obj, float u, float v, float w, float h)
{
    int i;

    for (i = 0; i < 4; i++) {
        kkInitVector(obj->st[i]);
        obj->st[i][2] = 1.0f;
    }
    obj->st[0][0] = obj->st[1][0] = u / 128.0f;
    obj->st[0][1] = obj->st[2][1] = v / 256.0f;
    obj->st[2][0] = obj->st[3][0] = (u + w) / 128.0f;
    obj->st[1][1] = obj->st[3][1] = (v + h) / 256.0f;
}

/*
================
kkSetTexObjRGBL

The colour, up to 255, and how much of the light around it counts
================
*/
void kkSetTexObjRGBL(kkVu1TexObj *obj, float r, float g, float b, float light)
{
    obj->col[0] = r;
    obj->col[1] = g;
    obj->col[2] = b;
    obj->light[0] = obj->light[1] = obj->light[2] = light;
}

/*
================
kkSetTexObjConeRGBL

The same for a cone, with two colours. The second one stands in st[1], and its alpha there is st[1][3]
================
*/
void kkSetTexObjConeRGBL(kkVu1TexObj *obj, float r0, float g0, float b0, float r1, float g1, float b1, float light)
{
    obj->col[0] = r0;
    obj->col[1] = g0;
    obj->col[2] = b0;
    obj->st[1][0] = r1;
    obj->st[1][1] = g1;
    obj->st[1][2] = b1;
    obj->light[0] = obj->light[1] = obj->light[2] = light;
}

/*
================
kkSetRipple

A ring that grows on the water, or on the ground with mode 1
================
*/
BOOL kkSetRipple(float *pos, int life, float size, float add, u_int mode)
{
    sceVu0FVECTOR col;
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_RIPPLE;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->life = life;
    kkpp->cnt = 0;
    kkpp->size = size;
    kkpp->add = add;
    kkpp->mode = mode;
    kkpp->tmp0[0] = life / 4;
    kkpp->tmp0[1] = life - life / 4;
    kkpp->tmp0[2] = 128.0f;
    kkpp->tmp0[3] = 12.0f;
    kkSetTexObjCone(&kkpp->obj, 1, TEST_TEX_DEPTH, MIX_ALPHA);
    kkGetWaterColor(pos, col);
    kkSetTexObjConeRGBL(&kkpp->obj, 255.0f, 255.0f, 255.0f, col[0], col[1], col[2], 0.3f);
    kkpp->obj.st[1][3] = 0.0f;
    return TRUE;
}

/*
================
kkSetImpact

A cone that rises where something hits the ground
================
*/
BOOL kkSetImpact(float *pos)
{
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_IMPACT;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->life = RANDOM(30, 50);
    kkpp->cnt = 0;
    kkpp->size = 3.0f;
    kkSetTexObjCone(&kkpp->obj, 1, TEST_DEPTH, MIX_ALPHA);
    kkSetTexObjConeRGBL(&kkpp->obj, 192.0f, 192.0f, 192.0f, 128.0f, 128.0f, 64.0f, 0.3f);
    kkpp->obj.col[3] = 0.0f;
    return TRUE;
}

/*
================
kkSetBubble

A bubble in the water, which goes up with vecy and makes a ring where it comes out
================
*/
BOOL kkSetBubble(float *pos, float vecy)
{
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_BUBBLE;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->cnt = 0;
    kkpp->life = 180;
    kkpp->vec[0] = RANDOM(-48, 48) * 0.01f;
    kkpp->vec[1] = vecy;
    kkpp->vec[2] = RANDOM(-48, 48) * 0.01f;
    kkpp->vec[3] = 1.0f;
    kkpp->size = 0.0f;
    kkSetTexObj(&kkpp->obj, 1, TEST_TEX_DEPTH, MIX_ALPHA);
    kkSetTexObjST(&kkpp->obj, 1.0f, 97.0f, 14.0f, 14.0f);
    kkSetTexObjRGBL(&kkpp->obj, 128.0f, 128.0f, 128.0f, 0.5f);
    return TRUE;
}

/*
================
kkSetSplash

A drop of water that flies off with vecx, vecy and vecz, and falls faster by speed with each picture
================
*/
BOOL kkSetSplash(float *pos, float vecx, float vecy, float vecz, float speed)
{
    KK_PARTICLE *kkpp;
    sceVu0FVECTOR col;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_SPLASH;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->cnt = 0;
    kkpp->life = 180;
    kkpp->vec[0] = vecx;
    kkpp->vec[1] = vecy;
    kkpp->vec[2] = vecz;
    kkpp->vec[3] = 1.0f;
    kkpp->rot = -atan2f(kkpp->vec[0], kkpp->vec[1]);
    kkpp->size = 0.0f;
    kkpp->add = speed;
    kkpp->tmp0[0] = 10.0f;
    kkpp->tmp0[1] = 30.0f;
    kkpp->tmp0[2] = 96.0f;
    kkSetTexObj(&kkpp->obj, 1, TEST_TEX_DEPTH, MIX_ALPHA);
    kkSetTexObjST(&kkpp->obj, 17.0f, 97.0f, 14.0f, 14.0f);
    kkGetWaterColor(pos, col);
    kkSetTexObjRGBL(&kkpp->obj, col[0], col[1], col[2], 0.3f);
    return TRUE;
}

/*
================
kkSetRadar

A cone of light between red and green, which grows by speed with each picture
================
*/
BOOL kkSetRadar(float *pos, float speed)
{
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_RADAR;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->cnt = 0;
    kkpp->life = 60;
    kkInitVector(kkpp->vec);
    kkpp->rot = 0.0f;
    kkpp->size = 0.0f;
    kkpp->add = speed;
    kkpp->tmp0[0] = -128.0f / 60.0f;
    kkSetTexObjCone(&kkpp->obj, 1, TEST_NONE, MIX_LIGHT);
    kkSetTexObjConeRGBL(&kkpp->obj, 255.0f, 0.0f, 0.0f, 0.0f, 255.0f, 0.0f, 1.0f);
    kkpp->obj.st[1][3] = 128.0f;
    kkpp->obj.col[3] = 0.0f;
    return TRUE;
}

/*
================
kkSetFountain

A cloud of spray that flies off with vecx, vecy and vecz, and falls faster by speed with each picture. It gets larger and brighter
================
*/
BOOL kkSetFountain(float *pos, float vecx, float vecy, float vecz, float speed)
{
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_FOUNTAIN;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->cnt = 0;
    kkpp->life = 120;
    kkpp->vec[0] = vecx;
    kkpp->vec[1] = vecy;
    kkpp->vec[2] = vecz;
    kkpp->vec[3] = 1.0f;
    kkpp->size = 24.0f;
    kkpp->add = speed;
    kkpp->rot = -atan2f(kkpp->vec[0], kkpp->vec[1]);
    kkSetTexObj(&kkpp->obj, 1, TEST_TEX_DEPTH, MIX_ALPHA);
    kkSetTexObjST(&kkpp->obj, 17.0f, 113.0f, 14.0f, 14.0f);
    kkSetTexObjRGBL(&kkpp->obj, 32.0f, 64.0f, 128.0f, 0.0f);
    return TRUE;
}

/*
================
kkSetSoapBubble

A soap bubble of a random light colour, which drifts through the air
================
*/
BOOL kkSetSoapBubble(float *pos, float vecx, float vecy, float vecz, float size)
{
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_SOAP_BUBBLE;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->cnt = 0;
    kkpp->life = RANDOM(180, 360);
    kkpp->vec[0] = vecx;
    kkpp->vec[1] = vecy;
    kkpp->vec[2] = vecz;
    kkpp->vec[3] = 0.0f;
    kkpp->size = size;
    kkSetTexObj(&kkpp->obj, 1, TEST_TEX_DEPTH, MIX_ALPHA);
    kkSetTexObjST(&kkpp->obj, 1.0f, 97.0f, 14.0f, 14.0f);
    kkSetTexObjRGBL(&kkpp->obj, RANDOM(128, 255), RANDOM(128, 255), RANDOM(128, 255), 0.3f);
    kkpp->obj.col[3] = 64.0f;
    return TRUE;
}

/*
================
kkSetDust

A puff of dust that rolls to one side and rises. Its colour is kke.dust_col, the fourth value is how dense it is
================
*/
BOOL kkSetDust(float *pos, float size)
{
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_DUST;
    kkpp->mode = 0;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->life = RANDOM(60, 120);
    kkpp->cnt = 0;
    kkpp->vec[0] = RANDOM(-64, 64) * 0.01f;
    kkpp->vec[1] = 0.5f;
    kkpp->vec[2] = 0.0f;
    kkpp->vec[3] = 1.0f;
    kkpp->size = size;
    kkpp->rot = -KK_PI;
    kkpp->add = kke.dust_col[3];
    kkpp->tmp0[0] = 0.4f;
    kkpp->tmp0[1] = -0.02f;
    kkSetTexObj(&kkpp->obj, 1, TEST_TEX, MIX_ALPHA);
    kkSetTexObjST(&kkpp->obj, 17.0f, 113.0f, 14.0f, 14.0f);
    kkSetTexObjRGBL(&kkpp->obj, kke.dust_col[0], kke.dust_col[1], kke.dust_col[2], 0.5f);
    return TRUE;
}

/*
================
kkSetDustEx

The same with the way (kke.dust_dx, dust_dy) and the sizes (kke.dust_min, dust_max) that a script has set for the whole time
================
*/
BOOL kkSetDustEx(float *pos, int life)
{
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_DUST;
    kkpp->mode = 0;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->life = life;
    kkpp->cnt = 0;
    kkpp->vec[0] = kke.dust_dx / life;
    kkpp->vec[1] = kke.dust_dy / life;
    kkpp->vec[2] = 0.0f;
    kkpp->vec[3] = 1.0f;
    kkpp->size = kke.dust_min;
    kkpp->rot = -KK_PI;
    kkpp->add = kke.dust_col[3];
    kkpp->tmp0[0] = (kke.dust_max - kke.dust_min) / life;
    kkpp->tmp0[1] = 0.0f;
    kkSetTexObj(&kkpp->obj, 1, TEST_TEX, MIX_ALPHA);
    kkSetTexObjST(&kkpp->obj, 17.0f, 113.0f, 14.0f, 14.0f);
    kkSetTexObjRGBL(&kkpp->obj, kke.dust_col[0], kke.dust_col[1], kke.dust_col[2], 0.5f);
    return TRUE;
}

/*
================
kkSetSmoke

A puff of smoke, which rises faster than dust and goes with the wind. Its colour is kke.smoke_col
================
*/
BOOL kkSetSmoke(float *pos, float size)
{
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_SMOKE;
    kkpp->mode = 1;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->life = RANDOM(60, 120);
    kkpp->cnt = 0;
    kkpp->vec[0] = RANDOM(-100, 100) * 0.01f;
    kkpp->vec[1] = RANDOM(-200, -100) * 0.01f;
    kkpp->vec[2] = 0.0f;
    kkpp->vec[3] = 1.0f;
    kkpp->size = size;
    kkpp->rot = -KK_PI;
    kkpp->add = kke.smoke_col[3];
    kkpp->tmp0[0] = 0.8f;
    kkpp->tmp0[1] = -0.02f;
    kkSetTexObj(&kkpp->obj, 1, TEST_TEX, MIX_ALPHA);
    kkSetTexObjST(&kkpp->obj, 17.0f, 113.0f, 14.0f, 14.0f);
    kkSetTexObjRGBL(&kkpp->obj, kke.smoke_col[0], kke.smoke_col[1], kke.smoke_col[2], 0.5f);
    return TRUE;
}

/*
================
kkSetGenkidama

A ball of light that goes straight up or down with speed. The fourth value of col is how bright it is
================
*/
BOOL kkSetGenkidama(float *pos, float *col, float size, int life, float speed)
{
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_GENKIDAMA;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->cnt = 0;
    kkpp->life = life;
    kkInitVector(kkpp->vec);
    kkpp->vec[1] = speed;
    kkpp->size = size;
    kkpp->add = col[3];
    kkSetTexObj(&kkpp->obj, 1, TEST_TEX, MIX_LIGHT);
    kkSetTexObjST(&kkpp->obj, 33.0f, 65.0f, 30.0f, 30.0f);
    kkSetTexObjRGBL(&kkpp->obj, col[0], col[1], col[2], 1.0f);
    return TRUE;
}

/*
================
kkSetSweat

n drops of sweat that fly off a head in half a circle
================
*/
BOOL kkSetSweat(float *pos, int n)
{
    int i;
    int j;
    KK_PARTICLE *kkpp;
    float rot;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    for (i = 0, j = 0; j < n; j++) {
        i = kkGetNotUseParticle(i);
        if (i == -1) {
            return FALSE;
        }
        kkpp = &kkp[i];
        kkpp->type = PARTICLE_SWEAT;
        sceVu0CopyVector(kkpp->pos, pos);
        rot = (j * 180 / (float) n + 90.0f / n - 90.0f) * DEGREE;
        kkpp->vec[0] = sinf(rot) * 1.7f;
        kkpp->vec[1] = -cosf(rot) * 2.0f;
        kkpp->vec[2] = kkpp->vec[3] = 0.0f;
        kkpp->rot = -atan2f(kkpp->vec[0], kkpp->vec[1]);
        kkpp->pos[0] += kkpp->vec[0] * 12.0f;
        kkpp->pos[1] += kkpp->vec[1] * 12.0f;
        kkpp->size = 4.0f;
        kkpp->cnt = 0;
        kkpp->life = RANDOM(20, 30);
        kkpp->add = 2.0f / kkpp->life;
        kkpp->tmp0[0] = kkpp->life / 4;
        kkpp->tmp0[1] = kkpp->life - kkpp->life / 4;
        kkpp->tmp0[2] = 128.0f;
        kkSetTexObj(&kkpp->obj, 1, TEST_TEX, MIX_ALPHA);
        kkSetTexObjST(&kkpp->obj, 17.0f, 97.0f, 14.0f, 14.0f);
        kkSetTexObjRGBL(&kkpp->obj, 128.0f, 128.0f, 128.0f, 0.3f);
    }
    return TRUE;
}

/*
================
kkSetBlood

Twelve drops of blood that fly in all directions
================
*/
BOOL kkSetBlood(float *pos)
{
    int i;
    int j;
    float rot;
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    for (i = 0, j = 0; j < 12; j++) {
        i = kkGetNotUseParticle(i);
        if (i == -1) {
            return FALSE;
        }
        kkpp = &kkp[i];
        kkpp->type = PARTICLE_BLOOD;
        sceVu0CopyVector(kkpp->pos, pos);
        rot = j * 360 / 12.0f * DEGREE;
        kkpp->vec[0] = sinf(rot) * RANDOM(50, 100) * 0.01f;
        kkpp->vec[1] = -cosf(rot) * 0.5f;
        kkpp->vec[2] = kkpp->vec[3] = 0.0f;
        kkpp->rot = -atan2f(kkpp->vec[0], kkpp->vec[1]);
        kkpp->size = 2.0f;
        kkpp->cnt = 0;
        kkpp->life = RANDOM(10, 30);
        kkSetTexObj(&kkpp->obj, 1, TEST_TEX, MIX_ALPHA);
        kkSetTexObjST(&kkpp->obj, 17.0f, 97.0f, 14.0f, 14.0f);
        kkSetTexObjRGBL(&kkpp->obj, RANDOM(64, 96), 16.0f, 16.0f, 0.3f);
    }
    return TRUE;
}

/*
================
kkSetExplosion

An explosion of n parts in a circle. Each part has a yellow cloud, a brighter one that is slower, and a spark that jumps
================
*/
BOOL kkSetExplosion(float *pos, int n)
{
    int i;
    int j;
    KK_PARTICLE *kkpp;
    KK_PARTICLE *kkppp;
    float x;
    float z;
    float fn;

    fn = n;
    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    for (i = 0, j = 0; j < n; j++) {
        x = sinf(KK_PI * 2.0f / fn * j);
        z = cosf(KK_PI * 2.0f / fn * j);
        i = kkGetNotUseParticle(i);
        if (i == -1) {
            return FALSE;
        }
        kkpp = &kkp[i];
        kkpp->type = PARTICLE_SPARK;
        sceVu0CopyVector(kkpp->pos, pos);
        kkpp->vec[0] = x * 3.0f;
        kkpp->vec[1] = 0.0f;
        kkpp->vec[2] = z * 3.0f;
        kkpp->vec[3] = 0.0f;
        kkpp->size = 0.0f;
        kkpp->cnt = 0;
        kkpp->life = RANDOM(80, 120);
        kkpp->add = -0.01f;
        kkpp->rot = RANDOM(-180, 180) * DEGREE;
        kkpp->tmp0[1] = 32.0f;
        kkpp->tmp0[2] = 128.0f;
        kkSetTexObj(&kkpp->obj, 1, TEST_TEX, MIX_ALPHA);
        kkSetTexObjST(&kkpp->obj, 33.0f, 65.0f, 30.0f, 30.0f);
        kkSetTexObjRGBL(&kkpp->obj, 64.0f, 48.0f, 0.0f, 1.0f);
        kkppp = kkpp;

        i = kkGetNotUseParticle(i);
        if (i == -1) {
            return FALSE;
        }
        kkpp = &kkp[i];
        *kkpp = *kkppp;
        kkpp->vec[0] = x * 1.5f;
        kkpp->vec[2] = z * 1.5f;
        kkpp->add = -0.03f;
        kkpp->tmp0[2] = 64.0f;
        kkSetTexObj(&kkpp->obj, 1, TEST_TEX, MIX_LIGHT);
        kkSetTexObjRGBL(&kkpp->obj, 96.0f, 64.0f, 16.0f, 1.0f);

        i = kkGetNotUseParticle(i);
        if (i == -1) {
            return FALSE;
        }
        kkpp = &kkp[i];
        *kkpp = *kkppp;
        kkpp->vec[0] = x * RANDOM(100, 600) * 0.01f;
        kkpp->vec[1] = RANDOM(-8, -4);
        kkpp->vec[2] = z * RANDOM(100, 600) * 0.01f;
        kkpp->add = 0.4f;
        kkpp->tmp0[1] = kkpp->tmp0[2] = RANDOM(8, 16);
        kkSetTexObj(&kkpp->obj, 1, TEST_TEX, MIX_LIGHT);
        kkSetTexObjRGBL(&kkpp->obj, 255.0f, 64.0f, 32.0f, 1.0f);
    }
    return TRUE;
}

/*
================
kkSetSpark

A spark of the colour kke.bril_col that jumps up. str is how far it can fly
================
*/
BOOL kkSetSpark(float *pos, int str)
{
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_SPARK;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->vec[0] = RANDOM(-str, str) * 0.01f;
    kkpp->vec[1] = RANDOM(-str, 100 - str) * 0.01f;
    kkpp->vec[2] = kkpp->vec[3] = kkpp->size = 0.0f;
    kkpp->cnt = 0;
    kkpp->life = RANDOM(20, 30);
    kkpp->add = 0.15f;
    kkpp->rot = RANDOM(-180, 180) * DEGREE;
    kkpp->tmp0[1] = RANDOM(100, 500) * 0.01f;
    kkpp->tmp0[2] = kkpp->tmp0[1] + 4.0f;
    kkSetTexObj(&kkpp->obj, 1, TEST_TEX, MIX_LIGHT);
    kkSetTexObjST(&kkpp->obj, 1.0f, 113.0f, 14.0f, 14.0f);
    kkSetTexObjRGBL(&kkpp->obj, kke.bril_col[0], kke.bril_col[1], kke.bril_col[2], 1.0f);
    return TRUE;
}

/*
================
kkSetBrilliant

A glitter that grows by add with each picture. mode is its type, PARTICLE_BRILLIANT or PARTICLE_BRILLIANT_TOP
================
*/
BOOL kkSetBrilliant(float *pos, float *col, int life, float size, float add, int mode)
{
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = mode;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->cnt = 0;
    kkpp->life = life;
    kkpp->size = size;
    kkpp->add = add * 0.7f;
    kkSetTexObj(&kkpp->obj, 0, TEST_TEX_DEPTH, MIX_LIGHT);
    kkSetTexObjST(&kkpp->obj, 1.0f, 113.0f, 14.0f, 14.0f);
    kkSetTexObjRGBL(&kkpp->obj, col[0], col[1], col[2], 1.0f);
    return TRUE;
}

/*
================
kkSetStar

A star that grows to size and vanishes, in front of everything
================
*/
BOOL kkSetStar(float *pos, float *col, int life, float size)
{
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_STAR;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->cnt = 0;
    kkpp->life = life;
    kkpp->size = 0.0f;
    kkpp->add = size;
    kkSetTexObj(&kkpp->obj, 0, TEST_TEX, MIX_LIGHT);
    kkSetTexObjST(&kkpp->obj, 1.0f, 113.0f, 14.0f, 14.0f);
    kkSetTexObjRGBL(&kkpp->obj, col[0], col[1], col[2], 1.0f);
    return TRUE;
}

/*
================
kkSetWave

The foam of a wave on the water near pos, turned by rot
================
*/
BOOL kkSetWave(float *pos, float *col, float rot)
{
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_WAVE;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->pos[0] += RANDOM(-32, 32);
    kkpp->pos[2] += RANDOM(-32, 32);
    kkpp->add = rot;
    if (kkpp->add > KK_PI) {
        kkpp->add -= KK_PI * 2.0f;
    }
    kkpp->cnt = 0;
    kkpp->life = 60;
    kkpp->size = 32.0f;
    kkSetTexObj(&kkpp->obj, 0, TEST_TEX_DEPTH, MIX_LIGHT);
    kkSetTexObjST(&kkpp->obj, 65.0f, 97.0f, 14.0f, 14.0f);
    kkSetTexObjRGBL(&kkpp->obj, col[0], col[1], col[2], 0.0f);
    return TRUE;
}

/*
================
kkSetTrack

A footprint on the ground behind somebody at opos who goes in the direction rot, one for the left and one for the right foot in turn
================
*/
BOOL kkSetTrack(float *opos, float rot)
{
    sceVu0FVECTOR pos;
    sceVu0FVECTOR foot = { 0.0f };
    sceVu0FMATRIX m0;
    sceVu0FVECTOR tnor = { 0.0f, 0.0f, -1.0f, 1.0f };
    sceVu0FVECTOR nor;
    KK_PARTICLE *kkpp;

    kkCopyVector(pos, opos);
    pos[2] = -pos[2];
    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_TRACK;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->pos[1] -= 4.0f;
    kkpp->cnt = 0;
    kkpp->life = 300;

    kkpp->rot = rot + DEGREE * 90.0f;
    if (kke.track_lr) {
        foot[0] = 6.0f;
        kkpp->rot += DEGREE * 18.0f;
    } else {
        foot[0] = -6.0f;
        kkpp->rot -= DEGREE * 18.0f;
    }
    if (kkpp->rot > KK_PI) {
        kkpp->rot -= KK_PI * 2.0f;
    }
    sceVu0UnitMatrix(m0);
    sceVu0RotMatrixY(m0, m0, kkpp->rot);
    sceVu0ApplyMatrix(foot, m0, foot);
    kkpp->pos[0] += foot[0];
    kkpp->pos[2] += foot[2];
    kke.track_lr = !kke.track_lr;

    kkSetTexObj(&kkpp->obj, 1, TEST_TEX_DEPTH, MIX_ALPHA);
    kkSetTexObjST(&kkpp->obj, 49.0f, 97.0f, 14.0f, 14.0f);
    kkSetTexObjRGBL(&kkpp->obj, 0.0f, 0.0f, 0.0f, 1.0f);
    kkScaleMatrix(kkpp->obj.mat, 12.0f);
    kkGetNormal(nor, kkpp->pos);
    kkMakeRotTarget(nor, tnor, m0);
    sceVu0RotMatrixZ(kkpp->obj.mat, kkpp->obj.mat, kkpp->rot);
    sceVu0MulMatrix(kkpp->obj.mat, m0, kkpp->obj.mat);
    sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
    return TRUE;
}

/*
================
kkSetSlug

The slimy spot that a slug leaves on the ground
================
*/
BOOL kkSetSlug(float *pos, int life)
{
    KK_PARTICLE *kkpp;
    sceVu0FVECTOR tnor = { 0.0f, 0.0f, -1.0f, 1.0f };
    sceVu0FVECTOR nor;
    sceVu0FMATRIX m0;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_SLUG;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->pos[1] -= 4.0f;
    kkpp->cnt = 0;
    kkpp->life = life;
    kkSetTexObj(&kkpp->obj, 1, TEST_TEX_DEPTH, MIX_LIGHT);
    kkSetTexObjST(&kkpp->obj, 17.0f, 113.0f, 14.0f, 14.0f);
    kkSetTexObjRGBL(&kkpp->obj, 128.0f, 128.0f, 128.0f, 1.0f);
    kkScaleMatrix(kkpp->obj.mat, 24.0f);
    kkGetNormal(nor, kkpp->pos);
    kkMakeRotTarget(nor, tnor, m0);
    sceVu0MulMatrix(kkpp->obj.mat, m0, kkpp->obj.mat);
    sceVu0TransMatrix(kkpp->obj.mat, kkpp->obj.mat, kkpp->pos);
    return TRUE;
}

/*
================
kkSetTear

A tear that flies off in the direction rot, in degrees
================
*/
BOOL kkSetTear(float *pos, float rot)
{
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_TEAR;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->vec[0] = sinf(rot * DEGREE) * 1.7f;
    kkpp->vec[1] = -cosf(rot * DEGREE) * 2.0f;
    kkpp->vec[2] = kkpp->vec[3] = 0.0f;
    kkpp->rot = -atan2f(kkpp->vec[0], kkpp->vec[1]);
    kkpp->cnt = 0;
    kkpp->life = RANDOM(60, 70);
    kkpp->add = (2.0f - kkpp->vec[1]) / kkpp->life;
    kkpp->size = 0.0f;
    kkpp->tmp0[0] = kkpp->life / 4;
    kkpp->tmp0[1] = kkpp->life - kkpp->life / 4;
    kkpp->tmp0[2] = 128.0f;
    kkSetTexObj(&kkpp->obj, 1, TEST_TEX, MIX_ALPHA);
    kkSetTexObjST(&kkpp->obj, 17.0f, 97.0f, 14.0f, 14.0f);
    kkSetTexObjRGBL(&kkpp->obj, 128.0f, 128.0f, 128.0f, 0.5f);
    return TRUE;
}

/*
================
kkSetCyclone

A light that goes round pos in a growing circle. Where it begins depends on timer, so that one after the other makes a spiral.
Nothing in the demo calls it
================
*/
BOOL kkSetCyclone(float *pos, float *col, int timer)
{
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_CYCLONE;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->cnt = 0;
    kkpp->life = 60;
    kkpp->size = 0.0f;
    kkpp->rot = (timer * 8 % 360 - 180) * DEGREE;
    kkpp->add = DEGREE * 12.0f;
    kkSetTexObj(&kkpp->obj, 1, TEST_TEX, MIX_LIGHT);
    kkSetTexObjST(&kkpp->obj, 33.0f, 65.0f, 30.0f, 30.0f);
    kkSetTexObjRGBL(&kkpp->obj, col[0], col[1], col[2], 1.0f);
    return TRUE;
}

/*
================
kkSetSpray

A wall of spray where something of the given size stands in the water: a cone every 10 units, in half a circle around it
================
*/
BOOL kkSetSpray(float *pos, float size)
{
    sceVu0FVECTOR col;
    KK_PARTICLE *kkpp;
    int i;
    int l;
    int n;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    n = size * 2.0f / 10.0f;
    if (n < 1) {
        n = 1;
    }
    kkGetWaterColor(pos, col);
    for (i = 0, l = 0; l < n + 1; l++) {
        i = kkGetNotUseParticle(i);
        if (i == -1) {
            return FALSE;
        }
        kkpp = &kkp[i];
        kkpp->type = PARTICLE_SPRAY;
        kkpp->mode = 0;
        kkInitVector(kkpp->vec);
        kkpp->vec[0] = -cosf(l * 180 / n * DEGREE) * 0.4f;
        kkpp->vec[2] = -sinf(l * 180 / n * DEGREE) * 0.6f;
        sceVu0CopyVector(kkpp->pos, pos);
        kkpp->pos[0] = kkpp->pos[0] - size + l * (size * 2.0f / n) + RANDOM(-4, 4);
        kkpp->cnt = 0;
        kkpp->life = RANDOM(40, 50);
        kkpp->size = RANDOM(-400, 400) * 0.01f + 40.0f;
        kkpp->add = 0.5f;
        kkpp->tmp0[0] = 10.0f;
        kkpp->tmp0[1] = 30.0f;
        kkpp->tmp0[2] = 128.0f;
        kkpp->tmp0[3] = 16.0f;
        kkSetTexObjCone(&kkpp->obj, 1, TEST_DEPTH, MIX_ALPHA);
        kkSetTexObjConeRGBL(&kkpp->obj, 255.0f, 255.0f, 255.0f, col[0], col[1], col[2], 0.3f);
        kkpp->obj.st[1][3] = 0.0f;
    }
    return TRUE;
}

/*
================
kkSetSprayEx

The same in a colour that a script has set, kke.spray_col, and not in that of the water
================
*/
BOOL kkSetSprayEx(float *pos, float size)
{
    KK_PARTICLE *kkpp;
    int i;
    int l;
    int n;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    n = size * 2.0f / 10.0f;
    if (n < 1) {
        n = 1;
    }
    for (i = 0, l = 0; l < n + 1; l++) {
        i = kkGetNotUseParticle(i);
        if (i == -1) {
            return FALSE;
        }
        kkpp = &kkp[i];
        kkpp->type = PARTICLE_SPRAY;
        kkInitVector(kkpp->vec);
        kkpp->vec[0] = -cosf(l * 180 / n * DEGREE) * 0.4f;
        kkpp->vec[2] = -sinf(l * 180 / n * DEGREE) * 0.4f;
        sceVu0CopyVector(kkpp->pos, pos);
        kkpp->pos[0] = kkpp->pos[0] - size + l * (size * 2.0f / n) + RANDOM(-4, 4);
        kkpp->cnt = 0;
        kkpp->life = RANDOM(40, 50);
        kkpp->size = RANDOM(-400, 400) * 0.01f + 40.0f;
        kkpp->add = 0.2f;
        kkpp->tmp0[0] = 10.0f;
        kkpp->tmp0[1] = 30.0f;
        kkpp->tmp0[2] = 128.0f;
        kkpp->tmp0[3] = 18.0f;
        kkSetTexObjCone(&kkpp->obj, 1, TEST_DEPTH, MIX_ALPHA);
        kkSetTexObjConeRGBL(&kkpp->obj, kke.spray_col[0], kke.spray_col[1], kke.spray_col[2], kke.spray_col[0] * 0.5f, kke.spray_col[1] * 0.5f,
                kke.spray_col[2] * 0.5f, 0.3f);
        kkpp->obj.st[1][3] = 0.0f;
    }
    return TRUE;
}

/*
================
kkSetSnow

A flake of snow that falls somewhere around pos
================
*/
BOOL kkSetSnow(float *pos)
{
    KK_PARTICLE *kkpp;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_SNOW;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->pos[0] += RANDOM(-512, 512);
    kkpp->pos[1] -= 128.0f;
    kkpp->pos[2] += RANDOM(-512, 512);
    kkpp->pos[3] = 1.0f;
    kkpp->vec[0] = kkpp->vec[2] = kkpp->vec[3] = 0.0f;
    kkpp->vec[1] = RANDOM(80, 100) * 0.01f;
    kkpp->cnt = 0;
    kkpp->life = 180;
    kkpp->size = RANDOM(80, 120) * 0.1f;
    kkpp->rot = 0.0f;
    kkpp->add = RANDOM(-20, 20) * (DEGREE * 0.1f);
    kkSetTexObj(&kkpp->obj, 1, TEST_TEX_DEPTH, MIX_LIGHT);
    kkSetTexObjST(&kkpp->obj, 17.0f, 113.0f, 14.0f, 14.0f);
    kkSetTexObjRGBL(&kkpp->obj, 128.0f, 128.0f, 128.0f, 0.5f);
    return TRUE;
}

/*
================
kkSetSpout

A light that flies off in any direction, rad to the side and speed up or down with each picture
================
*/
BOOL kkSetSpout(float *pos, float *col, float size, int life, float speed, float rad)
{
    KK_PARTICLE *kkpp;
    float rot;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_SPOUT;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->cnt = 0;
    kkpp->life = life;
    rot = RANDOM(-180, 180) * DEGREE;
    kkpp->vec[0] = cosf(rot) * rad;
    kkpp->vec[1] = speed;
    kkpp->vec[2] = sinf(rot) * rad;
    kkpp->size = size;
    kkSetTexObj(&kkpp->obj, 1, TEST_TEX, MIX_LIGHT);
    kkSetTexObjST(&kkpp->obj, 33.0f, 65.0f, 30.0f, 30.0f);
    kkSetTexObjRGBL(&kkpp->obj, col[0], col[1], col[2], 1.0f);
    return TRUE;
}

/*
================
kkSetDirectHit

A light that comes down on the ground, rad away from pos, from 256 above it
================
*/
BOOL kkSetDirectHit(float *pos, float *col, float size, int life, float speed, float rad)
{
    KK_PARTICLE *kkpp;
    float rot;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_DIRECT_HIT;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->cnt = 0;
    kkpp->life = life;
    rot = RANDOM(-180, 180) * DEGREE;
    kkpp->pos[0] += cosf(rot) * rad;
    kkpp->pos[2] += sinf(rot) * rad;
    kkSetY(kkpp->pos);
    kkpp->pos[1] -= 256.0f;
    kkpp->size = size;
    kkpp->add = 256.0f / kkpp->life;
    kkSetTexObj(&kkpp->obj, 1, TEST_TEX, MIX_LIGHT);
    kkSetTexObjST(&kkpp->obj, 33.0f, 65.0f, 30.0f, 30.0f);
    kkSetTexObjRGBL(&kkpp->obj, col[0], col[1], col[2], 1.0f);
    return TRUE;
}

/*
================
kkSetHaze

A light in the haze on the screen: pos is a place there
================
*/
BOOL kkSetHaze(float *pos, float *col, int life, float size, float add)
{
    KK_PARTICLE *kkpp;

    kkpp = kkGetNotUseParticle2();
    if (kkpp == NULL) {
        return FALSE;
    }
    kkpp->type = PARTICLE_HAZE;
    sceVu0CopyVector(kkpp->pos, pos);
    kkpp->cnt = 0;
    kkpp->life = life;
    kkpp->size = size;
    kkpp->add = add;
    kkSetTexObj(&kkpp->obj, 0, TEST_TEX, MIX_LIGHT);
    kkSetTexObjST(&kkpp->obj, 33.0f, 65.0f, 30.0f, 30.0f);
    kkSetTexObjRGBL(&kkpp->obj, col[0], col[1], col[2], 1.0f);
    kkpp->obj.Vifend.ui32[0] = SCE_VIF1_SET_MSCALF((u_int) VU1_SCR_PARTICLE_MAIN >> 3, 0);
    return TRUE;
}

/*
================
kkSetSperm

nums lights that swim about on the screen until kkEndSperm. Nothing in the demo calls it
================
*/
void kkSetSperm(int nums)
{
    int i;
    int cnt;

    for (i = 0, cnt = 0; cnt < nums; cnt++) {
        i = kkGetNotUseParticle(i);
        if (i == -1) {
            return;
        }
        kkp[i].type = PARTICLE_SPERM;
        kkp[i].pos[0] = RANDOM(0, 511);
        kkp[i].pos[1] = RANDOM(0, 223);
        kkp[i].pos[2] = 0.0f;
        kkp[i].pos[3] = 1.0f;
        kkp[i].vec[0] = RANDOM(-512, 512) * 0.01f;
        kkp[i].vec[1] = RANDOM(-256, 256) * 0.01f;
        kkp[i].size = RANDOM(24, 64);
        kkSetTexObj(&kkp[i].obj, 0, TEST_TEX, MIX_ALPHA);
        kkSetTexObjST(&kkp[i].obj, 33.0f, 65.0f, 30.0f, 30.0f);
        kkSetTexObjRGBL(&kkp[i].obj, 128.0f, 128.0f, 128.0f, 1.0f);
        kkp[i].obj.Vifend.ui32[0] = SCE_VIF1_SET_MSCALF((u_int) VU1_SCR_PARTICLE_MAIN >> 3, 0);
    }
}

/*
================
kkEndSperm
================
*/
void kkEndSperm(void)
{
    int i;    // our name

    for (i = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_SPERM) {
            kkp[i].type = PARTICLE_NONE;
        }
    }
}

/*
================
kkSetGodAppear

The lights from which a god (the actor kke.god_id) comes. There is one for each part of its picture, and a light has three places: vec on a circle
around what the camera will look at, scale close to the middle, and tmp0, where the part of the god is. kke.god_mode says from which to which they fly
================
*/
BOOL kkSetGodAppear(void)
{
    sceVu0FMATRIX mScale;
    sceVu0FMATRIX mWorld;
    sceVu0FMATRIX mUnit;
    int i;
    int j;
    int life;
    ACTOR *pActor;
    PATTERN_HEADER *pat_h;
    ANIME_TIMER *timer_table;
    PATTERN_OBJ *pobj;
    int part_nums;
    sceVu0FVECTOR pos;
    sceVu0FVECTOR vec;
    sceVu0FVECTOR tmp;
    float rot;
    float rad;

    pActor = search_actor(kke.god_id);
    ASSERT(pActor != NULL, 1629);

    pat_h = pActor->apd->pattern_table;
    timer_table = pActor->apd->anime_table[kke.god_anm].timer_table;
    part_nums = pat_h[timer_table->pattern_no].obj_nums;
    pobj = pat_h[timer_table->pattern_no].obj_table;

    sceVu0UnitMatrix(mUnit);
    sceVu0CopyVector(pos, pActor->pos);
    pos[2] = -pos[2];
    pos[3] = 1.0f;
    kkScaleMatrixVector(mScale, pActor->anm->scale);
    if (pActor->anm->flg & APD_MIRROR) {
        mScale[0][0] = -mScale[0][0];
    }
    sceVu0RotMatrix(mWorld, mUnit, pActor->anm->rot);
    sceVu0MulMatrix(mWorld, mScale, mWorld);
    sceVu0TransMatrix(mWorld, mWorld, pos);

    for (i = 0; i < part_nums; i++, pobj++) {
        life = kke.god_life / 2;
        life = RANDOM(life, kke.god_life);

        pos[0] = pobj->x;
        pos[1] = pobj->y;
        pos[2] = 0.0f;
        pos[3] = 1.0f;
        sceVu0ApplyMatrix(tmp, mWorld, pos);
        tmp[3] = 1.0f;

        rad = RANDOM(128, 256);
        rot = i * 360.0f / part_nums;
        pos[0] = view.tcam_epos[1][0] + sinf(rot * DEGREE) * rad;
        pos[1] = view.tcam_epos[1][1] + cosf(rot * DEGREE) * rad;
        pos[2] = view.tcam_epos[1][2];

        sceVu0CopyVector(vec, view.tcam_epos[1]);
        vec[0] += sinf(rot * DEGREE) * 12.0f;
        vec[1] += cosf(rot * DEGREE) * 12.0f;
        if (kkCheckParticleRange(pos)) {
            continue;
        }
        for (j = 0; j < PARTICLE_MAX; j++) {
            if (kkp[j].type == PARTICLE_NONE) {
                kkp[j].type = PARTICLE_GOD;
                sceVu0CopyVector(kkp[j].vec, pos);
                sceVu0CopyVector(kkp[j].scale, vec);
                sceVu0CopyVector(kkp[j].tmp0, tmp);
                kkp[j].cnt = 0;
                kkp[j].life = life;
                kkp[j].add = rot * DEGREE;
                kkSetTexObj(&kkp[j].obj, 0, TEST_TEX, MIX_LIGHT);
                kkSetTexObjST(&kkp[j].obj, 65.0f, 193.0f, 62.0f, 62.0f);
                kkSetTexObjRGBL(&kkp[j].obj, 128.0f, 128.0f, 128.0f, 1.0f);
                kkp[j].obj.col[3] = 128.0f;
                break;
            }
        }
    }

    pActor = search_actor(ACTOR_NO_GOD_LIGHT);
    ASSERT(pActor != NULL, 1691);
    pActor->pos[0] = pGameWork->cam.target->pos[0];
    pActor->pos[2] = pGameWork->cam.target->pos[2];
    pActor->area_no = (int) pActor->pos[2] / AREA_SIZE * AREA_COLUMNS + (int) pActor->pos[0] / AREA_SIZE;
    return TRUE;
}

/*
================
kkCheckGodAppear

Tells the scripts, by a flag of theirs, whether the god's texture is still on its way from the disc
================
*/
void kkCheckGodAppear(void)
{
    ACTOR *pActor;

    pActor = search_actor(kke.god_id);
    ASSERT(pActor != NULL, 1706);

    if (!(pActor->flg & ACTOR_TEX_IN_MEMORY)) {
        kke.flg |= KKE_GOD_READING;
        pGameWork->flg_array[25] |= 1;
    } else {
        kke.flg &= ~KKE_GOD_READING;
        pGameWork->flg_array[25] &= ~1;
    }
}

/*
================
kkSetGodAppearNext

Makes the lights once more, for the second half: they leave the middle for the parts of the god
================
*/
BOOL kkSetGodAppearNext(void)
{
    int i;    // our name
    int life;

    for (i = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_GOD) {
            kkp[i].type = PARTICLE_NONE;
        }
    }
    kkSetGodAppear();
    for (i = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_GOD) {
            life = kke.god_life * 3 / 4;
            life = RANDOM(life, kke.god_life);
            kkp[i].cnt = 0;
            kkp[i].life = life;
            sceVu0CopyVector(kkp[i].vec, kkp[i].tmp0);
            kkp[i].vec[0] += sinf(kkp[i].add) * 128.0f;
            kkp[i].vec[1] += cosf(kkp[i].add) * 128.0f;
        }
    }
    return TRUE;
}

/*
================
kkSetGodLeave

Makes the lights into which a god dissolves
================
*/
BOOL kkSetGodLeave(void)
{
    int i;    // our name

    kkSetGodAppear();
    for (i = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_GOD) {
            sceVu0CopyVector(kkp[i].pos, kkp[i].tmp0);
            sceVu0CopyVector(kkp[i].vec, kkp[i].tmp0);
            kkp[i].vec[0] += sinf(kkp[i].add) * 64.0f;
            kkp[i].vec[1] += cosf(kkp[i].add) * 64.0f;
        }
    }
    return TRUE;
}

/*
================
kkInitSpotLight

The shape of all spotlights: a cone of 24 triangles with its point at the top
================
*/
void kkInitSpotLight(void)
{
    int i;
    sceVu0FVECTOR *data;

    spot_vu1.envhead.giftag.ul64[0] = SCE_GIF_SET_TAG(26, 1, 1, SCE_GS_SET_PRIM(5, 1, 0, 0, 1, 0, 0, 0, 0), 0, 2);
    spot_vu1.envhead.giftag.ul64[1] = SCE_GS_RGBAQ | SCE_GS_XYZF2 << 4;

    data = spot_vu1.envhead.vtx;
    kkInitVector(data[0]);
    data[0][1] = -1.0f;
    for (i = 1; i < 26; i++) {
        data[i][0] = sinf(i * (DEGREE * 15.0f));
        data[i][1] = 0.0f;
        data[i][2] = cosf(i * (DEGREE * 15.0f));
        data[i][3] = 1.0f;
    }

    kkSetEnvTag(&spot_vu1.envhead.dmatag, &spot_vu1.envhead.Vifend, 28);
    spot_vu1.envhead.dmatag.ui32[3] = SCE_VIF1_SET_UNPACK(0x30, 27, UNPACK_V4_32, 0);
    kkSetObjTag(&spot_vu1.dmatag, &spot_vu1.Vifend, 7, (u_int) VU1_SPOT0_MAIN >> 3);
}

/*
================
kkSetSpotLight

A spotlight that shines on pos until kkEndSpotLight. If there is one with this id, it moves there
================
*/
BOOL kkSetSpotLight(float *pos, float *col, float size, u_int id)
{
    int i;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    for (i = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_SPOT_LIGHT) {
            if (kkp[i].mode == id) {
                sceVu0CopyVector(kkp[i].pos, pos);
                sceVu0CopyVector(kkp[i].obj.col, col);
                kkp[i].size = size;
                return TRUE;
            }
        }
    }
    for (i = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_NONE) {
            kkp[i].type = PARTICLE_SPOT_LIGHT;
            sceVu0CopyVector(kkp[i].pos, pos);
            sceVu0CopyVector(kkp[i].obj.col, col);
            kkp[i].size = size;
            kkp[i].mode = id;
            return TRUE;
        }
    }
    return FALSE;
}

/*
================
kkDrawSpotLight

Draws the spotlights three times: the cones, then a second program takes away light, and then the cones without a test of the depth
================
*/
void kkDrawSpotLight(void)
{
    kkVu1ObjPacket *objhead[2] = { (kkVu1ObjPacket *) 0x70000000, (kkVu1ObjPacket *) 0x70002000 };
    kkVu1ObjPacket *current;
    int i;
    int j;
    int ab;
    int f;
    int spot_buf[16];    // BUG: nothing stops a 17th light, whose number would be written behind the end

    current = objhead[0];
    for (i = 0, ab = 0, f = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_SPOT_LIGHT) {
            if (!f) {
                kkSetGsDrawEnv(1, TEST_DEPTH, MIX_LIGHT);
                SEND_VIF1(&spot_vu1);
                for (j = 0; j < 16; j++) {
                    spot_buf[j] = -1;
                }
            }
            sceVu0CopyMatrix(current->Local_world, kkp[i].obj.mat);
            sceVu0CopyVector(current->Obj_color0, kkp[i].obj.col);
            sceVu0CopyVector(current->Obj_color1, kkp[i].obj.col);
            current->Obj_color1[3] = 0.0f;
            current->dmatag.ul128 = spot_vu1.dmatag.ul128;
            current->Vifend.ul128 = spot_vu1.Vifend.ul128;
            current++;
            current->dmatag.ul128 = 0;
            current->dmatag.ui32[0] = DMA_TAG_END;
            sceGsSyncPath(0, 0);
            SEND_VIF1((u_int) objhead[ab] | DMA_SPR);
            ab = !ab;
            current = objhead[ab];
            spot_buf[f] = i;
            f++;
        }
    }
    if (!f) {
        return;
    }
    sceGsSyncPath(0, 0);

    kkSetGsDrawEnv(1, TEST_DEPTH, MIX_DARK);
    for (i = 0; i < f; i++) {
        sceVu0CopyMatrix(current->Local_world, kkp[spot_buf[i]].obj.mat);
        sceVu0CopyVector(current->Obj_color0, kkp[spot_buf[i]].obj.col);
        sceVu0CopyVector(current->Obj_color1, kkp[spot_buf[i]].obj.col);
        current->Obj_color1[3] = 0.0f;
        current->dmatag.ul128 = spot_vu1.dmatag.ul128;
        current->Vifend.ul128 = spot_vu1.Vifend.ul128;
        current->Vifend.ui32[0] = SCE_VIF1_SET_MSCALF((u_int) VU1_SPOT1_MAIN >> 3, 0);
        current++;
        current->dmatag.ul128 = 0;
        current->dmatag.ui32[0] = DMA_TAG_END;
        sceGsSyncPath(0, 0);
        SEND_VIF1((u_int) objhead[ab] | DMA_SPR);
        ab = !ab;
        current = objhead[ab];
    }
    sceGsSyncPath(0, 0);

    kkSetGsDrawEnv(1, TEST_NONE, MIX_LIGHT);
    for (i = 0; i < f; i++) {
        sceVu0CopyMatrix(current->Local_world, kkp[spot_buf[i]].obj.mat);
        sceVu0CopyVector(current->Obj_color0, kkp[spot_buf[i]].obj.col);
        sceVu0CopyVector(current->Obj_color1, kkp[spot_buf[i]].obj.col);
        current->Obj_color1[3] = 0.0f;
        current->dmatag.ul128 = spot_vu1.dmatag.ul128;
        current->Vifend.ul128 = spot_vu1.Vifend.ul128;
        current++;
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
kkEndSpotLight
================
*/
void kkEndSpotLight(u_int id)
{
    int i;    // our name

    for (i = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_SPOT_LIGHT && kkp[i].mode == id) {
            kkp[i].type = PARTICLE_NONE;
        }
    }
}

/*
================
kkSetTidePos

A rectangle of the field in which the water has another height, until kkEndTide. pos is its first corner here, and kkSetTideWHY gives the rest. If
there is one with this id, it moves there
================
*/
BOOL kkSetTidePos(float *pos, u_int id)
{
    int i;

    if (abs((int) (view.tpos[0] - pos[0])) > 2048 || abs((int) (view.tpos[2] + pos[2])) > 2048) {
        return FALSE;
    }
    for (i = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_TIDE) {
            if (kkp[i].mode == id) {
                sceVu0CopyVector(kkp[i].pos, pos);
                sceVu0CopyVector(kkp[i].obj.col, pos);
                return TRUE;
            }
        }
    }
    for (i = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_NONE) {
            kkp[i].type = PARTICLE_TIDE;
            sceVu0CopyVector(kkp[i].pos, pos);
            sceVu0CopyVector(kkp[i].obj.col, pos);
            kkp[i].mode = id;
            kkp[i].life = 0;
            return TRUE;
        }
    }
    return FALSE;
}

/*
================
kkSetTideWHY

The size of the rectangle and the height of the water in it. obj.col is the corner across from pos, and life the height
================
*/
BOOL kkSetTideWHY(int w, int h, int y, u_int id)
{
    int i;    // our name

    for (i = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_TIDE) {
            if (kkp[i].mode == id) {
                sceVu0CopyVector(kkp[i].obj.col, kkp[i].pos);
                kkp[i].obj.col[0] += w;
                kkp[i].obj.col[2] += h;
                kkp[i].life = y;
                return TRUE;
            }
        }
    }
    return FALSE;
}

/*
================
kkExecTide

Gives the field the heights of the water, and ends those that are too far away
================
*/
void kkExecTide(void)
{
    int i;    // our name

    for (i = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_TIDE) {
            if (abs((int) (view.tpos[0] - kkp[i].pos[0])) > 2048) {
                kkp[i].type = PARTICLE_NONE;
            } else if (abs((int) (view.tpos[2] + kkp[i].pos[2])) > 2048) {
                kkp[i].type = PARTICLE_NONE;
            } else {
                kkSetWaterOffset(kkp[i].pos[0], kkp[i].pos[2], kkp[i].obj.col[0], kkp[i].obj.col[2], kkp[i].life);
            }
        }
    }
}

/*
================
kkEndTide
================
*/
void kkEndTide(u_int id)
{
    int i;    // our name

    for (i = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_TIDE && kkp[i].mode == id) {
            kkp[i].type = PARTICLE_NONE;
        }
    }
}

/*
================
kkInitRay

The shape of all rays: a high narrow triangle
================
*/
void kkInitRay(void)
{
    sceVu0FVECTOR *data;

    ray_vu1.envhead.giftag.ul64[0] = SCE_GIF_SET_TAG(3, 1, 1, SCE_GS_SET_PRIM(3, 1, 0, 0, 1, 0, 0, 0, 0), 0, 2);
    ray_vu1.envhead.giftag.ul64[1] = SCE_GS_RGBAQ | SCE_GS_XYZF2 << 4;

    data = ray_vu1.envhead.vtx;
    kkInitVector(data[0]);
    kkInitVector(data[1]);
    kkInitVector(data[2]);
    data[1][0] = -2.5f;
    data[2][0] = 2.5f;
    data[0][1] = -512.0f;
    data[1][2] = data[2][2] = 1.0f;

    kkSetEnvTag(&ray_vu1.envhead.dmatag, &ray_vu1.envhead.Vifend, 5);
    ray_vu1.envhead.dmatag.ui32[3] = SCE_VIF1_SET_UNPACK(0x30, 4, UNPACK_V4_32, 0);
    kkSetObjTag(&ray_vu1.dmatag, &ray_vu1.Vifend, 7, (u_int) VU1_RAY_MAIN >> 3);
}

/*
================
kkSetRay

A ray of light from above that turns and vanishes again. size isn't used
================
*/
BOOL kkSetRay(float *pos, float *col, float size)
{
    int i;

    if (kkCheckParticleRange(pos)) {
        return FALSE;
    }
    for (i = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_NONE) {
            kkp[i].type = PARTICLE_RAY;
            sceVu0CopyVector(kkp[i].pos, pos);
            sceVu0CopyVector(kkp[i].obj.col, col);
            kkp[i].cnt = 0;
            kkp[i].life = RANDOM(50, 70);
            kkp[i].size = RANDOM(24, 32);
            kkp[i].obj.col[3] = 0.0f;
            kkp[i].rot = RANDOM(-180, 180) * DEGREE;
            return TRUE;
        }
    }
    return FALSE;
}

/*
================
kkDrawRay
================
*/
void kkDrawRay(void)
{
    kkVu1ObjPacket *objhead[2] = { (kkVu1ObjPacket *) 0x70000000, (kkVu1ObjPacket *) 0x70002000 };
    kkVu1ObjPacket *current;
    int i;
    int ab;
    int count;
    int f;

    current = objhead[0];
    for (i = 0, ab = 0, count = 0, f = 0; i < PARTICLE_MAX; i++) {
        if (kkp[i].type == PARTICLE_RAY) {
            kkCopyMatrix(current->Local_world, kkp[i].obj.mat);
            kkCopyVector(current->Obj_color0, kkp[i].obj.col);
            kkCopyVector(current->Obj_color1, kkp[i].obj.col);
            current->Obj_color1[3] = 0.0f;
            current->dmatag.ul128 = ray_vu1.dmatag.ul128;
            current->Vifend.ul128 = ray_vu1.Vifend.ul128;
            current++;
            count++;
        }
        if ((i == PARTICLE_MAX - 1 && count) || count == 8) {
            if (!f) {
                kkSetGsDrawEnv(1, TEST_DEPTH, MIX_LIGHT);
                SEND_VIF1(&ray_vu1);
            }
            count = 0;
            current->dmatag.ul128 = 0;
            current->dmatag.ui32[0] = DMA_TAG_END;
            sceGsSyncPath(0, 0);
            SEND_VIF1((u_int) objhead[ab] | DMA_SPR);
            ab = !ab;
            current = objhead[ab];
            f++;
        }
    }
    sceGsSyncPath(0, 0);
}

/*
================
kkInitRain

What all lines of the rain have in common (kkDrawRain): white, and transparent at one end
================
*/
void kkInitRain(void)
{
    rain_vu1.envhead.giftag.ul64[0] = SCE_GIF_SET_TAG(2, 1, 1, SCE_GS_SET_PRIM(1, 1, 0, 1, 1, 0, 0, 0, 0), 0, 2);
    rain_vu1.envhead.giftag.ul64[1] = SCE_GS_RGBAQ | SCE_GS_XYZF2 << 4;

    rain_vu1.envhead.col[0][0] = rain_vu1.envhead.col[0][1] = rain_vu1.envhead.col[0][2] = rain_vu1.envhead.col[1][0] = rain_vu1.envhead.col[1][1]
            = rain_vu1.envhead.col[1][2] = 255.0f;
    rain_vu1.envhead.col[0][3] = 0.0f;
    rain_vu1.envhead.col[1][3] = 64.0f;

    kkInitVector(rain_vu1.envhead.nor);
    rain_vu1.envhead.nor[2] = -1.0f;
    rain_vu1.envhead.light[0] = rain_vu1.envhead.light[1] = rain_vu1.envhead.light[2] = 0.5f;

    kkSetEnvTag(&rain_vu1.envhead.dmatag, &rain_vu1.envhead.Vifend, 6);
    rain_vu1.envhead.dmatag.ui32[3] = SCE_VIF1_SET_UNPACK(0x20, 5, UNPACK_V4_32, 0);
    kkSetObjTag(&rain_vu1.dmatag, &rain_vu1.Vifend, 4, (u_int) VU1_RAIN_MAIN >> 3);
}
