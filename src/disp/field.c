// field.c -- the ground and the water: reading them from the disc, drawing them, their height, and what stands in the way
//
// Where assembly stands in a function, the comment in front of it says what it works out. It is for vector unit 0, for which C has no instructions.

#include "common.h"
#include "../disp/inline.h"

#define MAP_SECT 19                       // sectors of an area in WORLD.MDD: a KK_FIELD_INFO, and what stands in front of KK_FIELD_BLOCK.use_tex
#define MAP_SIZE 0x9200                   // ... in bytes
#define TEX_SECT 17                       // sectors of a texture in WORLD.TEX: 256 colours, then the picture
#define FIELD_CLUT_ADRS 4832              // in the GS's memory: room for the palettes of the textures, 10 for each of the four areas
#define FIELD_TEX_ADRS 0x1400             // ... and behind them for a texture of 32 x 32 points for each square
#define SE_SHIOSAI 0x20000000             // the sound of the waves
#define SHIOSAI_TIME 726                  // ... after so many pictures it starts again
#define SHIOSAI_NONE 1000000.0f           // the square of a distance: no water's edge in sight

static u_int r_next = 1;

/*
================
pp_rand

A random number from 0 to 32767
================
*/
inline int pp_rand(void)
{
    r_next = r_next * 1103515245 + 12345;
    return (r_next >> 16) & 0x7FFF;
}

/*
================
kkCdLoadStart

Starts to read size sectors of a file, offset sectors behind its beginning. sceCdSync tells when they are there.
================
*/
void kkCdLoadStart(sceCdlFILE *fd, u_int size, u_int offset, char *buffer)
{
    sceCdRMode mode;

    mode.trycount = 0;
    mode.spindlctrl = SCECdSpinNom;
    mode.datapattern = SCECdSecS2048;
    FlushCache(WRITEBACK_DCACHE);
    if (sceCdRead(fd->lsn + offset, size, buffer, &mode) == 0) {
        exit(1);
    }
}

/*
================
kkCheckFieldTex

Looks for a texture among those that the four areas have already. NULL: it isn't there.
================
*/
KK_FIELD_TEX *kkCheckFieldTex(int tex_num)
{
    int i;
    int dx;
    int dz;

    for (dz = 0; dz < 2; dz++) {
        for (dx = 0; dx < 2; dx++) {
            for (i = 0; i < kkf->block[dz][dx].use_tex; i++) {
                if (kkf->block[dz][dx].tex_buf[i].tex_num == tex_num) {
                    return &kkf->block[dz][dx].tex_buf[i];
                }
            }
        }
    }
    return NULL;
}

/*
================
kkCdTexLoad

Brings the textures of kkf->info into an area: from another area that has them, or from the disc. With bBlock it waits for the disc and brings all
of them. Otherwise it is called with each picture, does a step (KK_FIELD.loadTex), and returns TRUE when the last one is there.
================
*/
BOOL kkCdTexLoad(int z, int x, BOOL bBlock)
{
    KK_FIELD_TEX *tex;
    KK_FIELD_BLOCK *kfb;

    kfb = &kkf->block[z][x];
    if (bBlock) {
        while (TRUE) {
            if ((tex = kkCheckFieldTex(kkf->info.tex[kkf->countTex])) == NULL) {
                kkCdLoadStart(&kkf->tfd, TEX_SECT, kkf->info.tex[kkf->countTex] * TEX_SECT, kkf->buff);
                while (TRUE) {
                    FlushCache(WRITEBACK_DCACHE);
                    if (!sceCdSync(1)) {
                        kfb->tex_buf[kkf->countTex].tex_num = kkf->info.tex[kkf->countTex];
                        memcpy(kfb->tex_buf[kkf->countTex].clut, kkf->buff, 1024);
                        memcpy(kfb->tex_buf[kkf->countTex].tex, kkf->buff + 1024, 32768);
                        if (kkf->info.use_tex == kkf->countTex + 1) {
                            return TRUE;
                        }
                        kkf->countTex++;
                        break;
                    }
                }
            } else {
                if (tex->tex_num != kfb->tex_buf[kkf->countTex].tex_num) {
                    memcpy(&kfb->tex_buf[kkf->countTex], tex, sizeof(KK_FIELD_TEX));
                }
                if (kkf->info.use_tex == kkf->countTex + 1) {
                    return TRUE;
                }
                kkf->countTex++;
            }
        }
    }
    switch (kkf->loadTex) {
    case 0:                               // those that are here already, then begin to read
        while (TRUE) {
            if ((tex = kkCheckFieldTex(kkf->info.tex[kkf->countTex])) == NULL) {
                kkCdLoadStart(&kkf->tfd, TEX_SECT, kkf->info.tex[kkf->countTex] * TEX_SECT, kkf->buff);
                break;
            } else {
                if (tex->tex_num != kfb->tex_buf[kkf->countTex].tex_num) {
                    memcpy(&kfb->tex_buf[kkf->countTex], tex, sizeof(KK_FIELD_TEX));
                }
                if (kkf->info.use_tex == kkf->countTex + 1) {
                    return TRUE;
                }
                kkf->countTex++;
            }
        }
        kkf->loadTex++;
        break;
    case 1:                               // wait for it
        FlushCache(WRITEBACK_DCACHE);
        if (sceCdSync(1)) {
            return FALSE;
        }
        kfb->tex_buf[kkf->countTex].tex_num = kkf->info.tex[kkf->countTex];
        memcpy(kfb->tex_buf[kkf->countTex].clut, kkf->buff, 1024);
        memcpy(kfb->tex_buf[kkf->countTex].tex, kkf->buff + 1024, 32768);
        if (kkf->info.use_tex == kkf->countTex + 1) {
            return TRUE;
        }
        kkf->countTex++;
        kkf->loadTex = 0;
        break;
    }
    return FALSE;
}

/*
================
kkCdMapLoad

Reads the four areas around kkf->wx and kkf->wz. With bBlock it waits until all are there. Otherwise it is called with each picture, does a step
(KK_FIELD.loadMap), and returns TRUE when the last one is there.
================
*/
BOOL kkCdMapLoad(BOOL bBlock)
{
    int x;
    int z;

    x = kkf->countMap % 2;
    z = kkf->countMap / 2;
    if (bBlock) {
        int dx;
        int dz;

        for (dz = 0; dz < 2; dz++) {
            for (dx = 0; dx < 2; dx++) {
                kkCdLoadStart(&kkf->mfd, MAP_SECT, ((kkf->wz + dz) * 12 + kkf->wx + dx) * MAP_SECT, kkf->buff);
                for (;;) {
                    FlushCache(WRITEBACK_DCACHE);
                    if (!sceCdSync(1)) {
                        memcpy(&kkf->info, kkf->buff, sizeof(KK_FIELD_INFO));
                        memcpy(&kkf->block[dz][dx], kkf->buff + sizeof(KK_FIELD_INFO), MAP_SIZE);
                        kkf->block[dz][dx].use_line = kkf->info.use_line;
                        kkf->loadTex = kkf->countTex = 0;
                        if ((kkf->block[dz][dx].use_tex = kkf->info.use_tex) != 0) {
                            kkCdTexLoad(dz, dx, TRUE);
                        }
                        break;
                    }
                }
            }
        }
        fCdBusy = 0;
        kkf->flg &= ~KKF_READING;
        return TRUE;
    }

    kkf->time++;
    switch (kkf->loadMap) {
    case 0:
        kkCdLoadStart(&kkf->mfd, MAP_SECT, ((kkf->wz + z) * 12 + kkf->wx + x) * MAP_SECT, kkf->buff);
        kkf->loadMap++;
        break;
    case 1:
        FlushCache(WRITEBACK_DCACHE);
        if (sceCdSync(1)) {
            return FALSE;
        }
        memcpy(&kkf->info, kkf->buff, sizeof(KK_FIELD_INFO));
        memcpy(&kkf->block[z][x], kkf->buff + sizeof(KK_FIELD_INFO), MAP_SIZE);
        kkf->block[z][x].use_line = kkf->info.use_line;
        kkf->loadTex = kkf->countTex = 0;
        if ((kkf->block[z][x].use_tex = kkf->info.use_tex) == 0) {
            kkf->loadMap++;
        } else if (kkCdTexLoad(z, x, FALSE)) {
            kkf->loadMap++;
        }
        kkf->loadMap++;
        break;
    case 2:
        if (!kkCdTexLoad(z, x, FALSE)) {
            return FALSE;
        }
    case 3:
        kkf->countMap++;
        if (kkf->countMap >= 4) {
            return TRUE;
        }
        kkf->loadMap = 0;
        break;
    }
    return FALSE;
}

/*
================
kkLoadMap

Sees to it that the four areas around x, z are there: when the place comes near the edge of what has been read, it moves the areas that stay, and
reads the others. With bBlock it waits for them. The first call looks for the files on the disc.
================
*/
void kkLoadMap(float x, float z, BOOL bBlock)
{
    int dx;
    int dz;
    int wx;
    int wz;
    int bx;
    int bz;
    int ix;
    int iz;
    int ax;                               // our name: the area
    int az;                               // our name

    if (!(kkf->flg & KKF_FILES)) {
        if (fCdBusy != 1) {
            char texName[22] = "\\ENDNESIA\\WORLD.TEX;1";
            char mapName[22] = "\\ENDNESIA\\WORLD.MDD;1";
            sceCdRMode mode;              // nothing reads it

            mode.trycount = 0;
            mode.spindlctrl = SCECdSpinNom;
            mode.datapattern = SCECdSecS2048;
            FlushCache(WRITEBACK_DCACHE);
            if (!sceCdSearchFile(&kkf->mfd, mapName)) {
                exit(1);
            }
            if (!sceCdSearchFile(&kkf->tfd, texName)) {
                exit(1);
            }
            kkf->flg |= KKF_FILES;
        }
    }

    if (kkf->flg & KKF_READING) {
        if (kkCdMapLoad(bBlock)) {
            fCdBusy = 0;
            kkf->flg &= ~KKF_READING;
            pGameWork->flg |= GAME_SLEEP_OFF;
        }
    } else if ((kkf->flg & KKF_FILES) && fCdBusy != 1) {
        ix = (int) x;
        iz = (int) z;
        wx = kkf->wx;
        wz = kkf->wz;
        dx = ix % 4096 / 1024;
        dz = iz % 4096 / 1024;
        ax = ix / 4096;
        az = iz / 4096;
        bx = (ax - wx) * 4 + dx;          // the place in quarters of an area, from the corner of what has been read
        bz = (az - wz) * 4 + dz;
        wx = bx <= 0 ? ax - 1 : bx < 7 ? wx : ax;
        wx = wx < 0 ? 0 : wx > 10 ? 10 : wx;
        wz = bz <= 0 ? az - 1 : bz < 7 ? wz : az;
        wz = wz < 0 ? 0 : wz > 8 ? 8 : wz;
        if (kkf->wx != wx || kkf->wz != wz) {
            fCdBusy = 1;
            if (wx + 1 == kkf->wx) {
                kkf->block[0][1] = kkf->block[0][0];
                kkf->block[1][1] = kkf->block[1][0];
            } else if (wx - 1 == kkf->wx) {
                kkf->block[0][0] = kkf->block[0][1];
                kkf->block[1][0] = kkf->block[1][1];
            }
            if (wz + 1 == kkf->wz) {
                kkf->block[1][0] = kkf->block[0][0];
                kkf->block[1][1] = kkf->block[0][1];
            } else if (wz - 1 == kkf->wz) {
                kkf->block[0][0] = kkf->block[1][0];
                kkf->block[0][1] = kkf->block[1][1];
            }
            kkf->wx = wx;
            kkf->wz = wz;
            kkf->flg |= KKF_READING;
            kkf->time = 0;
            kkf->loadMap = 0;
            kkf->countMap = 0;
            kkCdMapLoad(bBlock);
        }
    }
}

/*
================
FieldInit

Allocates the field, empty at first, and gets the demo with the leaves ready
================
*/
void FieldInit(void)
{
    kkf = malloc(sizeof(KK_FIELD));
    kkInitField();
    kkInitMegaDemo();
}

/*
================
kkInitField

An empty field: no area has been read, everywhere is the same water, and the squares that are drawn have in their packets what never changes
================
*/
void kkInitField(void)
{
    int i;
    int j;
    int dx;
    int dz;
    int n;
    KK_FIELD_POLY *pp;

    kkf->flg = 0;
    // each square's packet begins with 20 quadwords for vector unit 1, and ends with the start of the program that draws it
    kkf->dmatag.ul128 = 0;
    kkf->dmatag.ui32[0] = DMA_TAG_NEXT | 20;
    kkf->dmatag.ui32[2] = 0;
    kkf->dmatag.ui32[3] = SCE_VIF1_SET_UNPACK(UNPACK_TOPS, 19, UNPACK_V4_32, 0);
    kkf->Vifend.ui32[0] = SCE_VIF1_SET_MSCALF((u_int) VU1_FIELD_MAIN >> 3, 0);
    kkf->Vifend.ui32[1] = 0;
    kkf->Vifend.ui32[2] = 0;
    kkf->Vifend.ui32[3] = 0;
    for (dz = 0; dz < 32; dz++) {
        for (dx = 0; dx < 16; dx++) {
            pp = &kkf->poly[dz][dx];
            pp->tex01.ul64[0] = 0;
            pp->tex01.ul64[1] = SCE_GS_TEX0_1;
            pp->giftag.ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(4, 1, 1, 1, 1, 1, 0, 0, 0), 0, 14);
            pp->giftag.ul64[1] = 0x412412412412EE;
            pp->flush.ul64[0] = 0;
            pp->flush.ul64[1] = SCE_GS_TEXFLUSH;
            pp->dmatag.ul128 = kkf->dmatag.ul128;
            pp->Vifend.ul128 = kkf->Vifend.ul128;
            for (i = 0; i < 4; i++) {
                pp->ver[i][3] = pp->tex[i][2] = pp->tex[i][3] = 1.0f;
                pp->col[i][0] = pp->col[i][1] = pp->col[i][2] = pp->col[i][3] = 128.0f;
                pp->wver[i][3] = 1.0f;
            }
            pp->flg = 0;
        }
    }
    for (dz = 0; dz < 2; dz++) {
        for (dx = 0; dx < 2; dx++) {
            for (n = 0; n < 64; n++) {
                for (j = 0; j < 64; j++) {
                    kkf->block[dz][dx].y[n][j] = kkf->block[dz][dx].wy[n][j] = kkf->block[dz][dx].woy[n][j] = 0;
                    kkf->block[dz][dx].bank[n][j] = kkf->block[dz][dx].tex[n][j] = kkf->block[dz][dx].flg[n][j] = 0;
                }
            }
            for (n = 0; n < 10; n++) {
                for (j = 0; j < 32; j++) {
                    kkf->block[dz][dx].tex_id[n][j] = 0;
                }
            }
            kkf->block[dz][dx].use_tex = 0;
            kkf->block[dz][dx].use_line = 0;
            for (n = 0; n < 10; n++) {
                kkf->block[dz][dx].tex_buf[n].tex_num = -1;
            }
        }
    }
    kkf->wx = kkf->wz = 0;
    kkf->px = kkf->pz = 0;
    kkf->shiosai = -1;
    for (dz = 0; dz < 10; dz++) {
        for (dx = 0; dx < 12; dx++) {     // BUG: a row has 10 places. The last one writes over the first 8 bytes of info
            kkf->water_ex_table[dz][dx] = &ent_blue;
        }
    }
    kkf->water_ex_table[8][5] = &lake_pink;
    kkf->water_ex_table[5][3] = &jungle_swamp;
    kkf->water_ex_table[1][3] = &spa_milk;
    kkf->water_ex_table[4][3] = &spa_milk;
    kkf->water_ex_table[3][4] = &kumo_kumo;
    kkf->water_ex_table[3][5] = &kumo_kumo;

    kkf->water[0] = kkf->water[1] = &sea_blue;
    kkf->water[2] = &river_green;
}

/*
================
kkApdLineSortPacket

Puts the rows 4 to 28 of the field, for example those of the rain, into the list of what is drawn, which begins with what is farthest away. flg
tells otkApdMakePacket what they are.
================
*/
void kkApdLineSortPacket(KK_APD_LINE *apd_line, u_int flg)
{
    int lz;
    int i;
    int j;

    for (lz = 4; lz < 29; lz++) {
        apd_line[lz].flg = flg;
        if (apdw_max >= 2048) {
            return;
        }
        for (i = 0; i < apdw_max; i++) {
            if (apdw_buff[i]->z < apd_line[lz].z) {
                for (j = apdw_max; j > i; j--) {
                    apdw_buff[j] = apdw_buff[j - 1];
                }
                apdw_buff[i] = (APD_WORK *) &apd_line[lz];
                apdw_max++;
                break;
            }
        }
        if (i == apdw_max) {
            apdw_buff[apdw_max] = (APD_WORK *) &apd_line[lz];
            apdw_max++;
        }
    }
}

/*
================
kkSeaSortPacket

Puts the rows of water that kkSetField has found into the list of what is drawn
================
*/
void kkSeaSortPacket(void)
{
    int lz;
    int i;
    int j;

    for (lz = 1; lz < 31; lz++) {
        if (kksea[lz].flg) {
            if (apdw_max >= 2048) {
                return;
            }
            for (i = 0; i < apdw_max; i++) {
                if (apdw_buff[i]->z < kksea[lz].z) {
                    for (j = apdw_max; j > i; j--) {
                        apdw_buff[j] = apdw_buff[j - 1];
                    }
                    apdw_buff[i] = (APD_WORK *) &kksea[lz];
                    apdw_max++;
                    break;
                }
            }
            if (i == apdw_max) {
                apdw_buff[apdw_max] = (APD_WORK *) &kksea[lz];
                apdw_max++;
            }
        }
    }
}

/*
================
kkSetField

Gets everything ready for the ground around x, z: the 16 x 32 squares that are drawn, as a chain of packets in kkf->poly, their textures in the GS's
memory, the squares of water above them, the waves, and how loud the sea is.
================
*/
void kkSetField(float x, float z)
{
    static int water_cnt = 0;             // nothing reads it
    sceVu0FVECTOR tnor = { 0.0f, 0.0f, -1.0f, 1.0f };
    sceVu0FVECTOR vtx;
    sceVu0FVECTOR wvtx;
    sceVu0FVECTOR wnor;
    sceVu0FVECTOR col;
    sceVu0FMATRIX m0;
    QWdata *dmatag_add = NULL;
    u_int tex_addr;
    u_long128 *src_addr;
    int px;
    int pz;
    int fx;                               // our name: the first square that is drawn
    int fz;                               // our name
    int bx;
    int bz;
    int mx;
    int mz;
    int lx;
    int lz;
    int bank;
    int wcnt;
    float x0;
    float z0;
    float rad;
    KK_FIELD_BLOCK *kkfb;
    KK_FIELD_POLY *poly;
    KK_WATER *water;
    float shiosai = SHIOSAI_NONE;
    QWdata *buf = (QWdata *) 0x70000000;  // our name

    water_cnt++;
    px = (((int) x + 32) >> 6) - 8;
    pz = (((int) z + 32) >> 6) - 16;
    fx = kkf->px = px < 0 ? 0 : px > 12 * 64 - 16 ? 12 * 64 - 16 : px;
    fz = kkf->pz = pz < 0 ? 0 : pz > 10 * 64 - 32 ? 10 * 64 - 32 : pz;

    kkLoadMap(x, z, FALSE);

    vtx[3] = 1.0f;
    col[3] = 128.0f;

    if (view.mode == VIEW_PLAYER) {
        kke.wave_rot += kke.wave_speed;
        if (kke.wave_rot > 180.0f) {
            kke.wave_rot -= 360.0f;
        }
        if (kke.wave_rot < -180.0f) {
            kke.wave_rot += 360.0f;
        }
        kke.wave = sinf(kke.wave_rot * DEGREE) * kke.wave_height;
    }

    // the corners: each belongs to four squares
    for (lz = 0, z0 = -(float) (fz * 64); lz < 32; lz++, z0 -= 64.0f) {
        kkrain[lz].z = kkcloud[lz].z = z0;
        kkrain[lz].lz = kkcloud[lz].lz = lz;
        for (lx = 0, x0 = fx * 64; lx < 16; lx++, x0 += 64.0f) {
            mx = (fx + lx) & 0x3F;
            mz = (fz + lz) & 0x3F;
            kkfb = &kkf->block[((fz + lz) >> 6) - kkf->wz][((fx + lx) >> 6) - kkf->wx];
            vtx[0] = wvtx[0] = x0;
            vtx[1] = -(float) kkfb->y[mz][mx];
            wvtx[1] = -(float) kkfb->wy[mz][mx];
            vtx[2] = wvtx[2] = z0;
            kkf->poly[lz][lx].woy = kkfb->woy[mz][mx];
            kkf->poly[lz][lx].water = (kkfb->flg[mz][mx] >> 2) & 3;
            kkf->poly[lz][lx].wdir = (kkfb->flg[mz][mx] >> 4) & 7;

            // the deeper, the darker
            if (kkf->poly[lz][lx].water == WATER_SEA) {
                col[0] = col[1] = col[2] = vtx[1] - (wvtx[1] + kke.wave + kkf->poly[lz][lx].woy);
            } else {
                col[0] = col[1] = col[2] = vtx[1] - (wvtx[1] + kkf->poly[lz][lx].woy);
            }
            // col = 128 - col, where col is held between 0 and 96 first
            __asm__(
                    "lqc2 $vf2, 0(%0)\n"
                    "li.s $f0, 96.0\n"
                    "mfc1 $2, $f0\n"
                    "qmtc2 $2, $vf3\n"
                    "vmaxx.xyz $vf2, $vf2, $vf0x\n"
                    "li.s $f0, 128.0\n"
                    "mfc1 $2, $f0\n"
                    "qmtc2 $2, $vf4\n"
                    "vminix.xyz $vf2, $vf2, $vf3x\n"
                    "vsubx.xyz $vf2, $vf0, $vf2x\n"
                    "vaddx.xyz $vf2, $vf2, $vf4x\n"
                    "sqc2 $vf2, 0(%0)\n"
                    : : "r"(col) : "$2", "$f0");

            if (lx < 16) {
                if (lz < 32) {
                    kkCopyVector(kkf->poly[lz][lx].ver[0], vtx);
                    kkCopyVector(kkf->poly[lz][lx].col[0], col);
                    kkCopyVector(kkf->poly[lz][lx].wver[0], wvtx);
                }
                if (lz > 0) {
                    kkCopyVector(kkf->poly[lz - 1][lx].ver[1], vtx);
                    kkCopyVector(kkf->poly[lz - 1][lx].col[1], col);
                    kkCopyVector(kkf->poly[lz - 1][lx].wver[1], wvtx);
                }
            }
            if (lx > 0) {
                if (lz < 32) {
                    kkCopyVector(kkf->poly[lz][lx - 1].ver[2], vtx);
                    kkCopyVector(kkf->poly[lz][lx - 1].col[2], col);
                    kkCopyVector(kkf->poly[lz][lx - 1].wver[2], wvtx);
                }
                if (lz > 0) {
                    kkCopyVector(kkf->poly[lz - 1][lx - 1].ver[3], vtx);
                    kkCopyVector(kkf->poly[lz - 1][lx - 1].col[3], col);
                    kkCopyVector(kkf->poly[lz - 1][lx - 1].wver[3], wvtx);
                }
            }
        }
    }

    // the packet for a square's texture, of 32 x 32 points
    buf[0].ul64[0] = SCE_GIF_SET_TAG(4, 0, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[1] = SCE_GS_BITBLTBUF;
    buf[2].ul64[0] = 0;
    buf[2].ul64[1] = SCE_GS_TRXPOS;
    buf[3].ul64[0] = SCE_GS_SET_TRXREG(32, 32);
    buf[3].ul64[1] = SCE_GS_TRXREG;
    buf[4].ul64[0] = 0;
    buf[4].ul64[1] = SCE_GS_TRXDIR;
    buf[5].ul64[0] = SCE_GIF_SET_TAG(64, 1, 0, 0, 2, 1);

    tex_addr = FIELD_TEX_ADRS;
    for (lz = 1; lz < 31; lz++) {
        for (lx = 1, wcnt = 0; lx < 15; lx++) {
            poly = &kkf->poly[lz][lx];
            poly->flg = 0;

            bx = ((fx + lx) >> 6) - kkf->wx;
            bz = ((fz + lz) >> 6) - kkf->wz;
            kkfb = &kkf->block[bz][bx];
            mx = (fx + lx) & 0x3F;
            mz = (fz + lz) & 0x3F;

            bank = kkfb->bank[mz][mx];
            if (bank < 0) {
                src_addr = (u_long128 *) kkf->block[0][0].tex_buf[0].tex;
                poly->tex01.ul64[0] = SCE_GS_SET_TEX0(FIELD_TEX_ADRS, 1, SCE_GS_PSMT8, 5, 5, 0, 0, FIELD_CLUT_ADRS, SCE_GS_PSMCT32, 0, 0, 1);
            } else {
                src_addr = (u_long128 *) &kkfb->tex_buf[bank].tex[kkfb->tex[mz][mx] * 1024];
                poly->tex01.ul64[0] = SCE_GS_SET_TEX0(tex_addr, 1, SCE_GS_PSMT8, 5, 5, 0, 0, FIELD_CLUT_ADRS + (bz * 20 + bx * 10 + bank) * 4,
                        SCE_GS_PSMCT32, 0, 0, 1);
            }

            *D9_SADR = 6 * 16;            // the texture goes to buf[6]
            *D9_MADR = (u_int) src_addr;
            *D9_QWC = 64;
            *D_PCR = 1 << SCE_DMA_toSPR;
            *D_STAT = 1 << SCE_DMA_toSPR;
            *D9_CHCR = DMA_START;

            // meanwhile, how the light falls on the corner
            kkNormalCorner(poly->ver[0], kkf->poly[lz - 1][lx].ver[0], kkf->poly[lz][lx - 1].ver[0], kkf->poly[lz - 1][lx - 1].ver[0],
                    poly->nor[0], kkf->poly[lz - 1][lx].nor[1], kkf->poly[lz][lx - 1].nor[2], kkf->poly[lz - 1][lx - 1].nor[3]);

            sceGsSyncPath(0, 0);
            buf[1].ul64[0] = SCE_GS_SET_BITBLTBUF(0, 0, 0, tex_addr, 1, SCE_GS_PSMT8);
            SEND_GIF(0x70000000 | DMA_SPR, 70);

            // y goes down: water above at least one corner
            if (poly->ver[0][1] > poly->wver[0][1]
                    || poly->ver[1][1] > poly->wver[1][1]
                    || poly->ver[2][1] > poly->wver[2][1]
                    || poly->ver[3][1] > poly->wver[3][1]) {
                wcnt++;
                poly->rain = poly->wver[0][1];

                if (poly->water == WATER_RIVER) {
                    x0 = (wdir[poly->wdir][0] + wdir[kkf->poly[lz + 1][lx].wdir][0] + wdir[kkf->poly[lz - 1][lx].wdir][0]
                            + wdir[kkf->poly[lz][lx + 1].wdir][0] + wdir[kkf->poly[lz][lx - 1].wdir][0]) * 0.2f;
                    z0 = (wdir[poly->wdir][1] + wdir[kkf->poly[lz + 1][lx].wdir][1] + wdir[kkf->poly[lz - 1][lx].wdir][1]
                            + wdir[kkf->poly[lz][lx + 1].wdir][1] + wdir[kkf->poly[lz][lx - 1].wdir][1]) * 0.2f;
                    poly->wrot = atan2f(x0, z0);
                } else {
                    poly->wrot = 0.0f;
                }

                wvtx[0] = (poly->wver[0][0] + poly->wver[2][0]) * 0.5f;
                wvtx[1] = (poly->wver[0][1] + poly->wver[1][1] + poly->wver[2][1] + poly->wver[3][1]) * 0.25f;
                wvtx[2] = (poly->wver[0][2] + poly->wver[1][2]) * 0.5f;
                poly->wshake = (((int) (wvtx[0] + wvtx[2]) + kke.water_cnt) % 360 - 180) * DEGREE;
                kkNormalSquare(poly->wver[0], wnor);
                kkScaleMatrix(poly->wmat, 112.0f);
                sceVu0RotMatrixZ(poly->wmat, poly->wmat, poly->wrot);
                kkMakeRotTarget(wnor, tnor, m0);
                kkMulTransMatrix(poly->wmat, m0, poly->wmat, wvtx);

                if (poly->water == WATER_TABLE) {
                    water = kkf->water_ex_table[(fz + lz) >> 6][(fx + lx) >> 6];
                } else {
                    water = kkf->water[poly->water];
                }
                if (water == &kumo_kumo) {
                    poly->flg = POLY_WATER | POLY_CLOUD;
                } else {
                    poly->flg = POLY_WATER;
                }
                if (view.mode == VIEW_PLAYER) {
                    if (pp_rand() % 2049 == 0) {
                        kkCopyVector(vtx, wvtx);
                        vtx[1] += kke.wave + poly->woy;
                        if (!(poly->flg & POLY_CLOUD)) {
                            kkSetBrilliant(wvtx, sea_blue.wave, 30, 0.0f, 0.8f, PARTICLE_BRILLIANT);
                            if (poly->water == WATER_RIVER) {
                                kkSetWave(wvtx, sea_blue.wave, poly->wrot);
                            }
                        }
                    }
                }

                // ground above at least one corner: the water's edge
                if (poly->ver[0][1] < poly->wver[0][1]
                        || poly->ver[1][1] < poly->wver[1][1]
                        || poly->ver[2][1] < poly->wver[2][1]
                        || poly->ver[3][1] < poly->wver[3][1]) {
                    poly->flg |= POLY_SHORE;
                    if (poly->water == WATER_SEA) {
                        sceVu0SubVector(vtx, wvtx, view.tpos);
                        rad = vtx[0] * vtx[0] + vtx[2] * vtx[2];
                        if (rad < shiosai) {
                            shiosai = rad;
                        }
                    }
                    kkCopyVector(poly->wavecol, water->wave);
                }

                // the deeper the water, the more of the second colour. x0 and z0 are the two parts here, and below the corners of the texture
                x0 = (poly->ver[0][1] + poly->ver[1][1] + poly->ver[2][1] + poly->ver[3][1]) * 0.25f - wvtx[1];
                x0 = x0 < 0.0f ? 0.0f : x0 > 96.0f ? 1.0f : x0 / 96.0f;
                z0 = 1.0f - x0;
                kkInterVector(poly->wcol, water->shallow, z0, water->deep, x0);
            } else {
                poly->rain = poly->ver[0][1];
            }

            tex_addr += 4;
            // the texture may be turned over
            x0 = z0 = 1.0f;
            if (kkfb->flg[mz][mx] & 0x1) {
                x0 = 0.0f;
            }
            if (kkfb->flg[mz][mx] & 0x2) {
                z0 = 0.0f;
            }
            poly->tex[0][0] = poly->tex[1][0] = 1.0f - x0;
            poly->tex[2][0] = poly->tex[3][0] = x0;
            poly->tex[0][1] = poly->tex[2][1] = 1.0f - z0;
            poly->tex[1][1] = poly->tex[3][1] = z0;

            poly->dmatag.ul128 = kkf->dmatag.ul128;
            if (dmatag_add) {
                dmatag_add->ui32[1] = (u_int) poly;
            }
            dmatag_add = &poly->dmatag;
            sceGsSyncPath(0, 0);
        }
        if (wcnt > 0) {
            kksea[lz].flg = APD_SEA;
            kksea[lz].lz = lz;
            kksea[lz].z = -(float) ((fz + lz) * 64 + 32);
        } else {
            kksea[lz].flg = 0;
        }
    }
    dmatag_add->ul128 = 0;
    dmatag_add->ui32[0] = DMA_TAG_END;

    if (shiosai < SHIOSAI_NONE) {
        kkf->shiosai = (int) sqrtf(shiosai);
    } else {
        kkf->shiosai = -1;
    }
    if (kkf->shiosai >= 0) {
        if (kkf->flg & KKF_SHIOSAI) {
            if (pGameWork->clock % SHIOSAI_TIME != 0) {
                return;
            }
        }
        SD_Call(NULL, SD_SE_FIXON_EX, SE_SHIOSAI, 127 - kkf->shiosai / 8, 0, 0);
        kkf->flg |= KKF_SHIOSAI;
    } else if (kkf->flg & KKF_SHIOSAI) {
        SD_Call(NULL, SD_SE_OFF, SE_SHIOSAI);
        kkf->flg &= ~KKF_SHIOSAI;
    }
}

/*
================
kkGetShiosai

How far the nearest wet square of the sea is away from what the camera looks at, for the sound of the waves. -1: there is none.
================
*/
int kkGetShiosai(void)
{
    return kkf->shiosai;
}

/*
================
kkPlaneY

The height of the plane through v0, v1 and v2 at the place x, z
================
*/
static inline float kkPlaneY(float *v0, float *v1, float *v2, float x, float z)    // our name
{
    float ret;

    // n = the normal of the plane; ret = v0y + ((v0x - x) * nx + (v0z - z) * nz) / ny
    __asm__(
            "lqc2 $vf3, 0(%1)\n"
            "lqc2 $vf4, 0(%2)\n"
            "lqc2 $vf5, 0(%3)\n"
            "vsub.xyzw $vf6, $vf3, $vf4\n"
            "vsub.xyzw $vf7, $vf5, $vf3\n"
            "vopmula.xyz ACC, $vf6, $vf7\n"
            "vopmsub.xyz $vf8, $vf7, $vf6\n"
            "vmr32.xyzw $vf9, $vf8\n"
            "vmr32.xyzw $vf10, $vf9\n"
            "vmula.x ACC, $vf8, $vf8\n"
            "vmadda.x ACC, $vf9, $vf9\n"
            "vmadd.x $vf11, $vf10, $vf10\n"
            "vrsqrt Q, $vf0w, $vf11x\n"
            "mfc1 $2, %4\n"
            "qmtc2 $2, $vf1\n"
            "mfc1 $2, %5\n"
            "qmtc2 $2, $vf2\n"
            "vwaitq\n"
            "vmulq.xyz $vf8, $vf8, Q\n"
            "vsubx.x $vf12, $vf3, $vf1x\n"
            "vsubx.z $vf12, $vf3, $vf2x\n"
            "vmul.xz $vf12, $vf12, $vf8\n"
            "vaddz.x $vf13, $vf12, $vf12z\n"
            "vdiv Q, $vf13x, $vf8y\n"
            "vaddy.x $vf14, $vf0, $vf3y\n"
            "vwaitq\n"
            "vaddq.x $vf14, $vf14, Q\n"
            "qmfc2 $2, $vf14\n"
            "mtc1 $2, %0\n"
            : "=f"(ret) : "r"(v0), "r"(v1), "r"(v2), "f"(x), "f"(z) : "$2");
    return ret;
}

/*
================
kkVectorAngle

The angle between two vectors of length 1, in radians
================
*/
static inline float kkVectorAngle(float *v0, float *v1)    // our name
{
    float ret;

    // ret = v0 * v1
    __asm__(
            "lqc2 $vf1, 0(%1)\n"
            "lqc2 $vf2, 0(%2)\n"
            "vmul.xyz $vf3, $vf1, $vf2\n"
            "vaddy.x $vf3, $vf3, $vf3y\n"
            "vaddz.x $vf3, $vf3, $vf3z\n"
            "qmfc2 $2, $vf3\n"
            "mtc1 $2, %0\n"
            : "=f"(ret) : "r"(v0), "r"(v1) : "$2");
    return acosf(ret);
}

/*
================
kkGetSquareVector

The corners of a square of the ground: 0 and 1 are the left ones, 2 and 3 the right ones
================
*/
void kkGetSquareVector(sceVu0FVECTOR *ver, int px, int pz)
{
    int i;
    int lx;
    int lz;

    for (i = 0, lx = 0; lx < 2; lx++) {
        for (lz = 0; lz < 2; lz++, i++) {
            ver[i][0] = (px + lx) * 64;
            ver[i][1] = -(float) kkf->block[((pz + lz) >> 6) - kkf->wz][((px + lx) >> 6) - kkf->wx].y[(pz + lz) & 63][(px + lx) & 63];
            ver[i][2] = -(float) ((pz + lz) * 64);
            ver[i][3] = 1.0f;
        }
    }
}

/*
================
kkSetY

Sets pos on the ground, 4 above it
================
*/
void kkSetY(float *pos)
{
    int bx;
    int bz;
    float pos_z;
    sceVu0FVECTOR ver[4];

    FABS_S(pos_z, pos[2]);
    bx = ((int) pos[0] >> 12) - kkf->wx;
    bz = ((int) pos_z >> 12) - kkf->wz;
    if (bx >= 0 && bx < 2 && bz >= 0 && bz < 2) {
        kkGetSquareVector(ver, (int) pos[0] >> 6, (int) pos_z >> 6);
        if ((pos[0] - ver[0][0]) + (pos_z + ver[0][2]) < 64.0f) {
            pos[1] = kkPlaneY(ver[2], ver[1], ver[0], pos[0], -pos_z);
        } else {
            pos[1] = kkPlaneY(ver[1], ver[2], ver[3], pos[0], -pos_z);
        }
        pos[1] -= 4.0f;
    }
}

/*
================
kkGetY

The height of the ground at pos, or 0 when the place isn't in one of the areas that have been read
================
*/
float kkGetY(float *pos)
{
    int bx;
    int bz;
    float pos_z;
    sceVu0FVECTOR ver[4];

    FABS_S(pos_z, pos[2]);
    bx = ((int) pos[0] >> 12) - kkf->wx;
    bz = ((int) pos_z >> 12) - kkf->wz;
    if (bx >= 0 && bx < 2 && bz >= 0 && bz < 2) {
        kkGetSquareVector(ver, (int) pos[0] >> 6, (int) pos_z >> 6);
        if ((pos[0] - ver[0][0]) + (pos_z + ver[0][2]) < 64.0f) {
            return kkPlaneY(ver[2], ver[1], ver[0], pos[0], -pos_z);
        } else {
            return kkPlaneY(ver[1], ver[2], ver[3], pos[0], -pos_z);
        }
    }
    return 0.0f;
}

/*
================
kkGetSquareWaterVector

The corners of a square of the water, as kkGetSquareVector gives those of the ground
================
*/
void kkGetSquareWaterVector(sceVu0FVECTOR *ver, int px, int pz)
{
    KK_FIELD_BLOCK *kkfb;
    int i;
    int lx;
    int lz;
    float wave;

    wave = 0.0f;
    if (px >= kkf->px && px < kkf->px + 16 && pz >= kkf->pz && pz < kkf->pz + 32) {
        if (kkf->poly[pz - kkf->pz][px - kkf->px].water == WATER_SEA) {
            wave = kke.wave;
        }
    }
    for (i = 0, lx = 0; lx < 2; lx++) {
        for (lz = 0; lz < 2; lz++, i++) {
            kkfb = &kkf->block[((pz + lz) >> 6) - kkf->wz][((px + lx) >> 6) - kkf->wx];
            ver[i][0] = (px + lx) * 64;
            ver[i][1] = -(float) kkfb->wy[(pz + lz) & 63][(px + lx) & 63] + kkfb->woy[(pz + lz) & 63][(px + lx) & 63] + wave;
            ver[i][2] = -(float) ((pz + lz) * 64);
            ver[i][3] = 1.0f;
        }
    }
}

/*
================
kkGetWaterY

The height of the water at pos, as kkGetY gives that of the ground
================
*/
float kkGetWaterY(float *pos)
{
    int bx;
    int bz;
    float pos_z;
    sceVu0FVECTOR ver[4];

    FABS_S(pos_z, pos[2]);
    bx = ((int) pos[0] >> 12) - kkf->wx;
    bz = ((int) pos_z >> 12) - kkf->wz;
    if (bx >= 0 && bx < 2 && bz >= 0 && bz < 2) {
        kkGetSquareWaterVector(ver, (int) pos[0] >> 6, (int) pos_z >> 6);
        if ((pos[0] - ver[0][0]) + (pos_z + ver[0][2]) < 64.0f) {
            return kkPlaneY(ver[2], ver[1], ver[0], pos[0], -pos_z);
        } else {
            return kkPlaneY(ver[1], ver[2], ver[3], pos[0], -pos_z);
        }
    }
    return 0.0f;
}

/*
================
kkGetWaterType

Which water is at pos: 0 the sea, 1 and 2 the others of KK_FIELD.water, 3 that of the area (KK_FIELD.water_ex_table). -1: the place isn't in one of
the areas that have been read.
================
*/
int kkGetWaterType(float *pos)
{
    int bx;
    int bz;
    sceVu0IVECTOR ppos;

    // The square: ppos = |pos| / 64
    __asm__(
            "lqc2 $vf1, 0(%0)\n"
            "li.s $f0, 0.015625\n"
            "mfc1 $2, $f0\n"
            "qmtc2 $2, $vf2\n"
            "vabs.xz $vf3, $vf1\n"
            "vmulx.xz $vf3, $vf3, $vf2x\n"
            "vftoi0.xz $vf4, $vf3\n"
            "sqc2 $vf4, 0(%1)\n"
            : : "r"(pos), "r"(ppos) : "$2", "$f0");
    bx = (ppos[0] >> 6) - kkf->wx;
    bz = (ppos[2] >> 6) - kkf->wz;
    if (bx >= 0 && bx < 2 && bz >= 0 && bz < 2) {
        return (kkf->block[bz][bx].flg[ppos[2] & 63][ppos[0] & 63] >> 2) & 3;
    }
    return -1;
}

/*
================
kkGetWaterColor

The colour that waves have at pos, or (0, 0, 0, 1) when the place isn't in one of the areas that have been read
================
*/
void kkGetWaterColor(float *pos, float *col)
{
    int bx;
    int bz;
    int type;
    KK_WATER *water;
    sceVu0IVECTOR ppos;

    // The square: ppos = |pos| / 64
    __asm__(
            "lqc2 $vf1, 0(%0)\n"
            "li.s $f0, 0.015625\n"
            "mfc1 $2, $f0\n"
            "qmtc2 $2, $vf2\n"
            "vabs.xz $vf3, $vf1\n"
            "vmulx.xz $vf3, $vf3, $vf2x\n"
            "vftoi0.xz $vf4, $vf3\n"
            "sqc2 $vf4, 0(%1)\n"
            : : "r"(pos), "r"(ppos) : "$2", "$f0");
    bx = (ppos[0] >> 6) - kkf->wx;
    bz = (ppos[2] >> 6) - kkf->wz;
    if (bx >= 0 && bx < 2 && bz >= 0 && bz < 2) {
        type = (kkf->block[bz][bx].flg[ppos[2] & 63][ppos[0] & 63] >> 2) & 3;
        if (type == WATER_TABLE) {
            water = kkf->water_ex_table[ppos[2] >> 6][ppos[0] >> 6];
        } else {
            water = kkf->water[type];
        }
        kkCopyVector(col, water->wave);
    } else {
        kkInitVector(col);
    }
}

/*
================
kkInitWaterOffset

Takes back all that kkSetWaterOffset has set
================
*/
void kkInitWaterOffset(void)
{
    int dx;
    int dz;

    for (dz = 0; dz < 2; dz++) {
        for (dx = 0; dx < 2; dx++) {
            memset(kkf->block[dz][dx].woy, 0, sizeof(kkf->block[dz][dx].woy));
        }
    }
}

/*
================
kkSetWaterOffset

Moves the water between two corners by y0
================
*/
void kkSetWaterOffset(float x0, float z0, float x1, float z1, int y0)
{
    int px;
    int pz;
    int bx;
    int bz;
    int ix0;
    int iz0;                              // our name
    int ix1;
    int iz1;

    ix0 = (int) x0 >> 6;
    iz0 = (int) z0 >> 6;
    ix1 = (int) x1 >> 6;
    iz1 = (int) z1 >> 6;
    for (pz = iz0; pz < iz1; pz++) {
        for (px = ix0; px < ix1; px++) {
            bx = (px >> 6) - kkf->wx;
            bz = (pz >> 6) - kkf->wz;
            if (bx >= 0 && bx < 2 && bz >= 0 && bz < 2) {
                kkf->block[bz][bx].woy[pz & 63][px & 63] = y0;
            }
        }
    }
}

/*
================
kkGetNormal

The normal of the ground at pos. FALSE: the place isn't in one of the areas that have been read.
================
*/
BOOL kkGetNormal(float *nor, float *pos)
{
    int bx;
    int bz;
    float pos_z;
    sceVu0FVECTOR ver[4];

    FABS_S(pos_z, pos[2]);
    bx = ((int) pos[0] >> 12) - kkf->wx;
    bz = ((int) pos_z >> 12) - kkf->wz;
    if (bx >= 0 && bx < 2 && bz >= 0 && bz < 2) {
        kkGetSquareVector(ver, (int) pos[0] >> 6, (int) pos_z >> 6);
        if ((pos[0] - ver[0][0]) + (pos_z + ver[0][2]) < 64.0f) {
            kkNormalVector(nor, ver[2], ver[1], ver[0]);
            return TRUE;
        } else {
            kkNormalVector(nor, ver[1], ver[2], ver[3]);
            return TRUE;
        }
    }
    return FALSE;
}

/*
================
kkGetWaterNormal

The same as kkGetNormal, for the water
================
*/
BOOL kkGetWaterNormal(float *nor, float *pos)
{
    int bx;
    int bz;
    float pos_z;
    sceVu0FVECTOR ver[4];

    FABS_S(pos_z, pos[2]);
    bx = ((int) pos[0] >> 12) - kkf->wx;
    bz = ((int) pos_z >> 12) - kkf->wz;
    if (bx >= 0 && bx < 2 && bz >= 0 && bz < 2) {
        kkGetSquareWaterVector(ver, (int) pos[0] >> 6, (int) pos_z >> 6);
        if ((pos[0] - ver[0][0]) + (pos_z + ver[0][2]) < 64.0f) {
            kkNormalVector(nor, ver[2], ver[1], ver[0]);
            return TRUE;
        } else {
            kkNormalVector(nor, ver[1], ver[2], ver[3]);
            return TRUE;
        }
    }
    return FALSE;
}

/*
================
kkGetInclination

How steep the ground is at pos, in degrees, and its normal. Only squares that are marked as a slope count, the others are flat.
================
*/
float kkGetInclination(float *pos, float *nor)
{
    sceVu0FVECTOR up = { 0.0f, -1.0f, 0.0f, 1.0f };
    sceVu0FVECTOR ver[4];
    int bx;
    int bz;
    int px;
    int pz;
    float pos_z;

    pos_z = pos[2] < 0.0f ? -pos[2] : pos[2];
    px = (int) pos[0] >> 6;
    pz = (int) pos_z >> 6;
    bx = ((int) pos[0] >> 12) - kkf->wx;
    bz = ((int) pos_z >> 12) - kkf->wz;
    if (bx >= 0 && bx < 2 && bz >= 0 && bz < 2) {
        if (kkf->block[bz][bx].flg[pz & 63][px & 63] & 0x80) {
            kkGetSquareVector(ver, px, pz);
            if ((pos[0] - ver[0][0]) + (pos_z + ver[0][2]) < 64.0f) {
                kkNormalVector(nor, ver[2], ver[1], ver[0]);
            } else {
                kkNormalVector(nor, ver[1], ver[2], ver[3]);
            }
            return kkVectorAngle(nor, up) * (180.0f / KK_PI);
        }
        kkInitVector(nor);
        return 0.0f;
    }
    kkInitVector(nor);
    return 0.0f;
}

/*
================
kkGetFieldID

The number of the picture that the ground has at a place, or -1. ACTOR.map_id
================
*/
int kkGetFieldID(float x, float y)
{
    int px;
    int pz;
    int bx;
    int bz;
    float pos_z;

    FABS_S(pos_z, y);
    px = ((int) x >> 6) & 63;
    pz = ((int) pos_z >> 6) & 63;
    bx = ((int) x >> 12) - kkf->wx;
    bz = ((int) pos_z >> 12) - kkf->wz;
    if (bx >= 0 && bx < 2 && bz >= 0 && bz < 2) {
        return kkf->block[bz][bx].tex_id[kkf->block[bz][bx].bank[pz][px]][kkf->block[bz][bx].tex[pz][px]];
    }
    return -1;
}

/*
================
kkGetFieldTexBank

The number of the texture that the ground has at a place, or -1
================
*/
int kkGetFieldTexBank(float x, float y)
{
    int bx;
    int bz;
    float pos_z;

    FABS_S(pos_z, y);
    bx = ((int) x >> 12) - kkf->wx;
    bz = ((int) pos_z >> 12) - kkf->wz;
    if (bx >= 0 && bx < 2 && bz >= 0 && bz < 2) {
        return kkf->block[bz][bx].tex_buf[kkf->block[bz][bx].bank[((int) pos_z >> 6) & 63][((int) x >> 6) & 63]].tex_num;
    }
    return -1;
}

/*
================
kkMakeRotMatrix

m0 = the matrix that turns by r0 around v0, which has the length 1
================
*/
void kkMakeRotMatrix(float *v0, float r0, float (*m0)[4])
{
    sceVu0FVECTOR sc;

    sc[0] = cosf(r0);
    sc[1] = sinf(r0);
    sc[2] = 1.0f - sc[0];
    // The rows are v0 * v0x * (1 - cos) + (cos, -sin * v0z, sin * v0y) and so on
    __asm__(
            "vmove.xyzw $vf4, $vf0\n"
            "vmr32.xyzw $vf3, $vf4\n"
            "vmr32.xyzw $vf2, $vf3\n"
            "vmr32.xyzw $vf1, $vf2\n"
            "lqc2 $vf5, 0(%0)\n"
            "lqc2 $vf6, 0(%1)\n"
            "vmuly.xyz $vf7, $vf5, $vf6y\n"
            "vmulx.xyz $vf1, $vf5, $vf5x\n"
            "vmulz.xyz $vf1, $vf1, $vf6z\n"
            "vaddx.x $vf1, $vf1, $vf6x\n"
            "vsubz.y $vf1, $vf1, $vf7z\n"
            "vaddy.z $vf1, $vf1, $vf7y\n"
            "vmuly.xyz $vf2, $vf5, $vf5y\n"
            "vmulz.xyz $vf2, $vf2, $vf6z\n"
            "vaddz.x $vf2, $vf2, $vf7z\n"
            "vaddx.y $vf2, $vf2, $vf6x\n"
            "vsubx.z $vf2, $vf2, $vf7x\n"
            "vmulz.xyz $vf3, $vf5, $vf5z\n"
            "vmulz.xyz $vf3, $vf3, $vf6z\n"
            "vsuby.x $vf3, $vf3, $vf7y\n"
            "vaddx.y $vf3, $vf3, $vf7x\n"
            "vaddx.z $vf3, $vf3, $vf6x\n"
            "sqc2 $vf1, 0(%2)\n"
            "sqc2 $vf2, 0x10(%2)\n"
            "sqc2 $vf3, 0x20(%2)\n"
            "sqc2 $vf4, 0x30(%2)\n"
            : : "r"(v0), "r"(sc), "r"(m0));
}

/*
================
kkGetCrossPoint2D

p = where the lines from a to b and from c to d cross, seen from above. FALSE: they don't.
================
*/
BOOL kkGetCrossPoint2D(float *p, float *a, float *b, float *c, float *d)
{
    sceVu0FVECTOR ACD;
    sceVu0FVECTOR BCD;
    sceVu0FVECTOR CAB;
    sceVu0FVECTOR DAB;

    // Only y counts in the results: ACD[1] is twice the area of the triangle a, c, d, and its sign tells on
    // which side of the line from c to d a lies, and so on
    __asm__(
            "lqc2 $vf1, 0(%0)\n"
            "lqc2 $vf2, 0(%1)\n"
            "lqc2 $vf3, 0(%2)\n"
            "lqc2 $vf4, 0(%3)\n"
            "vsub.y $vf1, $vf1, $vf1\n"
            "vsub.y $vf2, $vf2, $vf2\n"
            "vsub.y $vf3, $vf3, $vf3\n"
            "vsub.y $vf4, $vf4, $vf4\n"
            "vsub.xyzw $vf5, $vf1, $vf3\n"
            "vsub.xyzw $vf6, $vf1, $vf4\n"
            "vsub.xyzw $vf7, $vf2, $vf3\n"
            "vsub.xyzw $vf8, $vf2, $vf4\n"
            "vsub.xyzw $vf9, $vf3, $vf1\n"
            "vsub.xyzw $vf10, $vf3, $vf2\n"
            "vsub.xyzw $vf11, $vf4, $vf1\n"
            "vsub.xyzw $vf12, $vf4, $vf2\n"
            "vopmula.xyz ACC, $vf5, $vf6\n"
            "vopmsub.xyz $vf13, $vf6, $vf5\n"
            "vopmula.xyz ACC, $vf7, $vf8\n"
            "vopmsub.xyz $vf14, $vf8, $vf7\n"
            "vopmula.xyz ACC, $vf9, $vf10\n"
            "vopmsub.xyz $vf15, $vf10, $vf9\n"
            "vopmula.xyz ACC, $vf11, $vf12\n"
            "vopmsub.xyz $vf16, $vf12, $vf11\n"
            "sqc2 $vf13, 0(%4)\n"
            "sqc2 $vf14, 0(%5)\n"
            "sqc2 $vf15, 0(%6)\n"
            "sqc2 $vf16, 0(%7)\n"
            : : "r"(a), "r"(b), "r"(c), "r"(d), "r"(ACD), "r"(BCD), "r"(CAB), "r"(DAB));

    if (ACD[1] < 0.0f && BCD[1] < 0.0f) {
        return FALSE;
    }
    if (ACD[1] > 0.0f && BCD[1] > 0.0f) {
        return FALSE;
    }
    if (CAB[1] < 0.0f && DAB[1] < 0.0f) {
        return FALSE;
    }
    if (CAB[1] > 0.0f && DAB[1] > 0.0f) {
        return FALSE;
    }
    if (CAB[1] - DAB[1] == 0.0f) {
        p[0] = c[0];
        p[1] = 0.0f;
        p[2] = c[2];
    } else {
        p[0] = c[0] + (d[0] - c[0]) * CAB[1] / (CAB[1] - DAB[1]);
        p[1] = 0.0f;
        p[2] = c[2] + (d[2] - c[2]) * CAB[1] / (CAB[1] - DAB[1]);
    }
    return TRUE;
}

/*
================
kkCheckAtari

Looks whether the way from start_pos to end_pos crosses the line pl. Returns how far away that is. When it is nearer than len0, line0 = the
direction of the line, with the length 1, and moved_pos = start_pos; otherwise it returns len0.
================
*/
float kkCheckAtari(float *moved_pos, float *start_pos, float *end_pos, FIELD_LINE *pl, float *v0, float *line0, float len0)
{
    sceVu0FVECTOR line;
    sceVu0FVECTOR c;
    sceVu0FVECTOR d;
    sceVu0FVECTOR cross_p;
    float len;

    // c = (x0, 0, z0), d = (x1, 0, z1)
    __asm__(
            "lqc2 $vf1, 0(%0)\n"
            "vsub.xyzw $vf2, $vf0, $vf0\n"
            "vitof0.xyzw $vf1, $vf1\n"
            "vsub.xyzw $vf3, $vf0, $vf0\n"
            "vaddx.x $vf2, $vf2, $vf1x\n"
            "vaddy.z $vf2, $vf2, $vf1y\n"
            "vaddz.x $vf3, $vf3, $vf1z\n"
            "vaddw.z $vf3, $vf3, $vf1w\n"
            "sqc2 $vf2, 0(%1)\n"
            "sqc2 $vf3, 0(%2)\n"
            : : "r"(pl), "r"(c), "r"(d));
    if (kkGetCrossPoint2D(cross_p, start_pos, end_pos, c, d)) {
        // len = the way from start_pos to cross_p
        __asm__(
                "lqc2 $vf1, 0(%1)\n"
                "lqc2 $vf2, 0(%2)\n"
                "vsub.xz $vf3, $vf2, $vf1\n"
                "vmul.xz $vf4, $vf3, $vf3\n"
                "vaddz.x $vf4, $vf4, $vf4z\n"
                "vsqrt Q, $vf4x\n"
                "vwaitq\n"
                "vaddq.x $vf5, $vf0, Q\n"
                "qmfc2 $2, $vf5\n"
                "mtc1 $2, %0\n"
                : "=f"(len) : "r"(cross_p), "r"(start_pos) : "$2");
        // line = d - c with the length 1
        __asm__(
                "lqc2 $vf1, 0(%0)\n"
                "lqc2 $vf2, 0(%1)\n"
                "vsub.xz $vf3, $vf2, $vf1\n"
                "vsub.yw $vf3, $vf3, $vf3\n"
                "vmul.xyz $vf4, $vf3, $vf3\n"
                "vaddy.x $vf4, $vf4, $vf4y\n"
                "vaddz.x $vf4, $vf4, $vf4z\n"
                "vrsqrt Q, $vf0w, $vf4x\n"
                "vwaitq\n"
                "vmulq.xyz $vf3, $vf3, Q\n"
                "sqc2 $vf3, 0(%2)\n"
                : : "r"(c), "r"(d), "r"(line));
        if (len < len0) {
            kkCopyVector(line0, line);
            kkCopyVector(moved_pos, start_pos);
            return len;
        }
    }
    return len0;
}

/*
================
kkCheckAtariRange

FALSE when both ends of the line lp are near pos, less than 384 away in x and in z
================
*/
BOOL kkCheckAtariRange(FIELD_LINE *lp, float *pos)
{
    int mac;

    // mac = the signs of |x0 - x|, |z0 - z|, |x1 - x| and |z1 - z|, each less 384. The five vnop wait for them
    __asm__(
            "mfc1 $2, %3\n"
            "qmtc2 $2, $vf3\n"
            "lqc2 $vf1, 0(%1)\n"
            "vitof0.xyzw $vf1, $vf1\n"
            "lqc2 $vf2, 0(%2)\n"
            "vsubx.xz $vf1, $vf1, $vf2x\n"
            "vsubz.yw $vf1, $vf1, $vf2z\n"
            "vabs.xyzw $vf1, $vf1\n"
            "vsubx.xyzw $vf0, $vf1, $vf3x\n"
            "vnop\n"
            "vnop\n"
            "vnop\n"
            "vnop\n"
            "vnop\n"
            "cfc2 %0, $vi17\n"
            "andi %0, %0, 0xF0\n"
            : "=r"(mac) : "r"(lp), "r"(pos), "f"(384.0f) : "$2");
    return mac != 0xF0;
}

/*
================
kkCheckAnmAtariRange

FALSE when the actor at apos is near pos, less than 256 away in x and in z
================
*/
BOOL kkCheckAnmAtariRange(float *apos, float *pos)
{
    int mac;

    // mac = the signs of |x| and |z| of pos - apos, each less 256
    __asm__(
            "mfc1 $2, %3\n"
            "qmtc2 $2, $vf5\n"
            "lqc2 $vf1, 0(%2)\n"
            "lqc2 $vf2, 0(%1)\n"
            "vsub.xz $vf3, $vf1, $vf2\n"
            "vabs.xz $vf4, $vf3\n"
            "vsubx.xz $vf0, $vf4, $vf5x\n"
            "vnop\n"
            "vnop\n"
            "vnop\n"
            "vnop\n"
            "vnop\n"
            "cfc2 %0, $vi17\n"
            "andi %0, %0, 0xA0\n"
            : "=r"(mac) : "r"(apos), "r"(pos), "f"(256.0f) : "$2");
    return mac != 0xA0;
}

/*
================
kkAtari

Moves start_pos by v0 (its z counts the other way round) and gives the place where that ends, after_pos. A line of the field or of an actor with
walls that the way crosses stops it: the rest of the way goes along the nearest line. When that crosses another line, it is done once more.
================
*/
void kkAtari(float *start_pos, float *v0, float *after_pos)
{
    sceVu0FVECTOR end_pos;
    sceVu0FVECTOR moved_pos;
    sceVu0FVECTOR vec;
    sceVu0FVECTOR line;
    float len;
    int lines;
    int dx;
    int dz;
    int i;
    int j;
    int fl_max;
    ACTOR *pActor;
    ATARI_TABLE *atari;
    APD_WORK *apdw;                       // our name
    FIELD_LINE *fl = (FIELD_LINE *) 0x70000000;    // our name. The lines that are near

    // vec = v0 with -z; end_pos = moved_pos = start_pos + vec
    __asm__(
            "lqc2 $vf1, 0(%0)\n"
            "lqc2 $vf2, 0(%1)\n"
            "vsub.z $vf2, $vf0, $vf2\n"
            "sqc2 $vf2, 0(%4)\n"
            "vadd.xyzw $vf3, $vf1, $vf2\n"
            "sqc2 $vf3, 0(%2)\n"
            "sqc2 $vf3, 0(%3)\n"
            : : "r"(start_pos), "r"(v0), "r"(end_pos), "r"(moved_pos), "r"(vec));

    fl_max = 0;
    len = 10000.0f;
    for (dz = 0; dz < 2; dz++) {
        for (dx = 0; dx < 2; dx++) {
            for (i = 0; i < kkf->block[dz][dx].use_line; i++) {
                if (!kkCheckAtariRange(&kkf->block[dz][dx].line[i], start_pos)) {
                    len = kkCheckAtari(moved_pos, start_pos, end_pos, &kkf->block[dz][dx].line[i], vec, line, len);
                    // fl[fl_max] = the line, copied as kkCopyVector does it
                    __asm__(
                            "lq $6, 0(%1)\n"
                            "sq $6, 0(%0)\n"
                            : : "r"(&fl[fl_max]), "r"(&kkf->block[dz][dx].line[i]) : "$6");
                    fl_max++;
                }
            }
        }
    }
    for (pActor = pGameWork->actor_list; pActor; pActor = pActor->next) {
        if (pActor->anm) {
            apdw = pActor->anm;
            if (apdw->flg & APD_WALLS) {
                if (!kkCheckAnmAtariRange(pActor->pos, start_pos)) {
                    lines = apdw->anim_h[apdw->anim].atari_nums;
                    atari = apdw->anim_h[apdw->anim].atari_table;
                    for (i = 0; i < lines; i++) {
                        fl[fl_max].z0 = pActor->pos[2] - atari[i].z0 * apdw->scale[1];
                        fl[fl_max].z1 = pActor->pos[2] - atari[i].z1 * apdw->scale[1];
                        if (apdw->flg & APD_MIRROR) {
                            fl[fl_max].x0 = pActor->pos[0] - atari[i].x0 * apdw->scale[0];
                            fl[fl_max].x1 = pActor->pos[0] - atari[i].x1 * apdw->scale[0];
                        } else {
                            fl[fl_max].x0 = pActor->pos[0] + atari[i].x0 * apdw->scale[0];
                            fl[fl_max].x1 = pActor->pos[0] + atari[i].x1 * apdw->scale[0];
                        }
                        len = kkCheckAtari(moved_pos, start_pos, end_pos, &fl[fl_max], vec, line, len);
                        fl_max++;
                    }
                }
            }
        }
    }
    for (j = 0; j < 2; j++) {
        if (len != 10000.0f) {
            // vec = the part of end_pos - moved_pos along the line; end_pos = moved_pos = moved_pos + vec
            __asm__(
                    "lqc2 $vf1, 0(%0)\n"
                    "lqc2 $vf2, 0(%1)\n"
                    "vsub.xzw $vf3, $vf2, $vf1\n"
                    "lqc2 $vf4, 0(%2)\n"
                    "vmul.xz $vf5, $vf4, $vf3\n"
                    "vaddz.x $vf5, $vf5, $vf5z\n"
                    "vmulx.xyzw $vf6, $vf4, $vf5x\n"
                    "sqc2 $vf6, 0(%3)\n"
                    "vadd.xyzw $vf7, $vf1, $vf6\n"
                    "sqc2 $vf7, 0(%1)\n"
                    "sqc2 $vf7, 0(%0)\n"
                    : : "r"(moved_pos), "r"(end_pos), "r"(line), "r"(vec));
            len = 10000.0f;
            for (i = 0; i < fl_max; i++) {
                len = kkCheckAtari(moved_pos, start_pos, end_pos, &fl[i], vec, line, len);
            }
        }
    }
    kkCopyVector(after_pos, moved_pos);
}

/*
================
kkWalkField

Moves pos by vx and vz along the ground: uphill and downhill the way seen from above gets shorter. Lines that stand in the way stop it. The height
stays.
================
*/
void kkWalkField(float *pos, float vx, float vz)
{
    int bx;
    int bz;
    int px;
    int pz;
    sceVu0FVECTOR fv;
    sceVu0FVECTOR pv;
    sceVu0FVECTOR pv2;
    sceVu0FVECTOR pv3;
    sceVu0FVECTOR ver[4];
    sceVu0FVECTOR pos2;
    sceVu0FMATRIX m;
    float old_y;
    float rot;                            // our name

    old_y = pos[1];
    if (vx == 0.0f && vz == 0.0f) {
        return;
    }
    px = (int) pos[0] >> 6;
    pz = (int) pos[2] >> 6;
    bx = ((int) pos[0] >> 12) - kkf->wx;
    bz = ((int) pos[2] >> 12) - kkf->wz;
    if (bx >= 0 && bx < 2 && bz >= 0 && bz < 2) {
        kkGetSquareVector(ver, px, pz);
        if ((pos[0] - ver[0][0]) + (pos[2] + ver[0][2]) < 64.0f) {
            kkNormalVector(fv, ver[2], ver[1], ver[0]);
        } else {
            kkNormalVector(fv, ver[1], ver[2], ver[3]);
        }
        pv[0] = vx;
        pv[1] = 0.0f;
        pv[2] = -vz;
        if (fv[0] != 0.0f || fv[1] != -1.0f || fv[2] != 0.0f) {
            // pv2 = up; pv3 = pv x pv2, to the side; pv = fv x pv3, along the slope. All with the length 1
            __asm__(
                    "lqc2 $vf1, 0(%0)\n"
                    "vmul.xyz $vf2, $vf1, $vf1\n"
                    "vaddy.x $vf2, $vf2, $vf2y\n"
                    "vaddz.x $vf2, $vf2, $vf2z\n"
                    "vrsqrt Q, $vf0w, $vf2x\n"
                    "vwaitq\n"
                    "vmulq.xyz $vf1, $vf1, Q\n"
                    "vmove.xzw $vf2, $vf0\n"
                    "vsubw.y $vf2, $vf0, $vf0w\n"
                    "sqc2 $vf2, 0(%1)\n"
                    "vopmula.xyz ACC, $vf1, $vf2\n"
                    "vopmsub.xyz $vf3, $vf2, $vf1\n"
                    "vmul.xyz $vf4, $vf3, $vf3\n"
                    "vaddy.x $vf4, $vf4, $vf4y\n"
                    "vaddz.x $vf4, $vf4, $vf4z\n"
                    "vrsqrt Q, $vf0w, $vf4x\n"
                    "vwaitq\n"
                    "vmulq.xyz $vf3, $vf3, Q\n"
                    "sqc2 $vf3, 0(%2)\n"
                    "lqc2 $vf4, 0(%3)\n"
                    "vopmula.xyz ACC, $vf4, $vf3\n"
                    "vopmsub.xyz $vf5, $vf3, $vf4\n"
                    "vmul.xyz $vf6, $vf5, $vf5\n"
                    "vaddy.x $vf6, $vf6, $vf6y\n"
                    "vaddz.x $vf6, $vf6, $vf6z\n"
                    "vrsqrt Q, $vf0w, $vf6x\n"
                    "vwaitq\n"
                    "vmulq.xyz $vf5, $vf5, Q\n"
                    "sqc2 $vf5, 0(%0)\n"
                    : : "r"(pv), "r"(pv2), "r"(pv3), "r"(fv));
            rot = kkVectorAngle(pv, pv2) - KK_PI / 2.0f;
            kkMakeRotMatrix(pv3, rot, m);
            pv2[0] = vx;
            pv2[1] = 0.0f;
            pv2[2] = -vz;
            kkApplyMatrix(pv, m, pv2);
        }
        if (!(kkf->flg & KKF_NO_WALLS)) {
            kkAtari(pos, pv, pos2);
            kkCopyVector(pos, pos2);
        } else {
            pv[2] = -pv[2];
            kkAddVector(pos, pv);
        }
    }
    pos[1] = old_y;
}

/*
================
kkFieldMakePacket

Draws the field: sends the palettes of all its textures to the graphics unit, then the squares that kkSetField has got ready
================
*/
void kkFieldMakePacket(void)
{
    int i;
    int j;
    int k;
    QWdata *buf = (QWdata *) 0x70000000;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(6, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul128 = view.frame_rgb.ul128;
    buf[2].ul128 = view.zbuf_w.ul128;
    buf[3].ul64[0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 2);
    buf[3].ul64[1] = SCE_GS_TEST_1;
    buf[4].ul64[0] = 0;
    buf[4].ul64[1] = SCE_GS_PABE_1;
    buf[5].ul64[0] = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
    buf[5].ul64[1] = SCE_GS_ALPHA_1;
    buf[6].ul64[0] = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
    buf[6].ul64[1] = SCE_GS_CLAMP_1;
    SEND_GIF((u_int) buf | DMA_SPR, 7);
    sceGsSyncPath(0, 0);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(4, 0, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[1] = SCE_GS_BITBLTBUF;
    buf[2].ul64[0] = 0;
    buf[2].ul64[1] = SCE_GS_TRXPOS;
    buf[3].ul64[0] = SCE_GS_SET_TRXREG(16, 16);
    buf[3].ul64[1] = SCE_GS_TRXREG;
    buf[4].ul64[0] = 0;
    buf[4].ul64[1] = SCE_GS_TRXDIR;
    buf[5].ul64[0] = SCE_GIF_SET_TAG(64, 1, 0, 0, 2, 1);
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 2; j++) {
            for (k = 0; k < kkf->block[i][j].use_tex; k++) {
                *D9_SADR = 6 * 16;        // the palette goes to buf[6]
                *D9_MADR = (u_int) kkf->block[i][j].tex_buf[k].clut;
                *D9_QWC = 64;
                *D_PCR = 1 << SCE_DMA_toSPR;
                *D_STAT = 1 << SCE_DMA_toSPR;
                *D9_CHCR = DMA_START;
                WAIT_DMA();

                buf[1].ul64[0] = SCE_GS_SET_BITBLTBUF(0, 0, 0, FIELD_CLUT_ADRS + (i * 20 + j * 10 + k) * 4, 1, SCE_GS_PSMCT32);
                SEND_GIF((u_int) buf | DMA_SPR, 70);
                sceGsSyncPath(0, 0);
            }
        }
    }
    SEND_VIF1((u_int) &kkf->poly[1][1]);
}

/*
================
kkWetMakePacket

Darkens the ground as far as the waves reach at their highest: on each square at the edge of the sea the round light of the particles' texture is
taken away from what is there. While a row is on its way to vector unit 1, the next one is made in the other half of the scratchpad.
================
*/
void kkWetMakePacket(void)
{
    kkVu1TexObj *objhead[2] = { (kkVu1TexObj *) 0x70000000, (kkVu1TexObj *) 0x70002000 };
    kkVu1TexObj *current;
    sceVu0FVECTOR scale;                  // nothing reads it
    KK_FIELD_POLY *poly;
    int lx;
    int lz;
    int f;
    int count;
    int ab;                               // our name, after kkDrawCloud

    ab = 0;
    current = objhead[ab];
    scale[0] = scale[1] = 96.0f;
    scale[2] = scale[3] = 1.0f;
    for (lz = 1, f = 0, count = 0; lz < 31; lz++) {
        if (kksea[lz].flg) {
            poly = &kkf->poly[lz][1];
            for (lx = 1; lx < 15; lx++, poly++) {
                if ((poly->flg & POLY_SHORE) && poly->water == WATER_SEA) {
                    *current = wet_obj;
                    memcpy(current->mat, poly->wmat, sizeof(sceVu0FMATRIX));
                    current->mat[3][1] += -kke.wave_height + poly->woy;
                    current++;
                    count++;
                }
            }
            if (count) {
                if (f == 0) {
                    kkSetGsDrawEnv(1, SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 2), SCE_GS_SET_ALPHA(2, 0, 0, 1, 0));
                    SEND_VIF1((u_int) &tex_env);
                }
                current->dmatag.ul128 = 0;
                current->dmatag.ui32[0] = DMA_TAG_END;
                count = 0;
                sceGsSyncPath(0, 0);
                SEND_VIF1((u_int) objhead[ab] | DMA_SPR);
                ab = !ab;
                current = objhead[ab];
                f++;
            }
        }
    }
}
