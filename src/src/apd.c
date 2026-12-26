// apd.c -- the animated pictures (APD) of the actors: their files are read from the disc, their textures sent to the GS
//
// apd_table has an entry for each APD of the game. An actor asks for one with InitApdRead and ReadApdStep, under the lock apd_sema (act_apd in
// act_func.c). The textures of an area's actors go straight to the GS. A world actor walks from area to area, so its texture stays on the disc until
// the player comes near: then the task ReadWorldActorApd reads it into the main memory, from where it is sent for each picture.

#include "common.h"
#include "util.h"

static volatile int apd_sema = 0;         // volatile: UnlockApdRead ends with sw, jr, nop, and not with the sw in the slot. How many actors read
APDINFO apd_table[512];
static _cd_read cr;
static _cd_read cr2;
static APD_READ_WORK wkReadApd;
static NEXT_DATA_ADDR next_data_addr[3];
static u_int tex_adrs;
static int fWorldApdReadBusy;

/*
================
LoadApdData

Makes pointers of the distances that an APD file has inside, once it is in its place. Returns the APD, which lies behind the file's head and texture
================
*/
APD_DATA *LoadApdData(u_int buffer)
{
    int i;
    APD_DATA *pApdData;
    PATTERN_HEADER *pPtnHdr;
    ANIME_HEADER *pAnmHdr;

    pApdData = (APD_DATA *) ((APD_HEADER *) buffer)->apd_data;
    pApdData = (APD_DATA *) ((u_int) pApdData + buffer);
    pApdData->pattern_table = (PATTERN_HEADER *) ((u_int) pApdData->pattern_table + buffer);
    pApdData->anime_table = (ANIME_HEADER *) ((u_int) pApdData->anime_table + buffer);
    pApdData->texture_info.addr = (void *) ((u_int) pApdData->texture_info.addr + buffer);

    pPtnHdr = pApdData->pattern_table;
    for (i = 0; i < pApdData->pattern_nums; i++) {
        pPtnHdr->obj_table = (PATTERN_OBJ *) ((u_int) pPtnHdr->obj_table + buffer);
        pPtnHdr++;
    }

    pAnmHdr = pApdData->anime_table;
    for (i = 0; i < pApdData->anime_nums; i++) {
        pAnmHdr->timer_table = (ANIME_TIMER *) ((u_int) pAnmHdr->timer_table + buffer);
        pAnmHdr->atari_table = (ATARI_TABLE *) ((u_int) pAnmHdr->atari_table + buffer);
        pAnmHdr++;
    }
    return pApdData;
}

/*
================
make_apd_packet

Allocates and fills the packet that tells the GS about a texture: a GIF tag, and the texture's registers for both contexts.
The height becomes a power of two. SetApdPacket is the same for a packet that is there already
================
*/
u_long *make_apd_packet(TEXTURE_INFO *pTexInfo, GSTEXINFO *gs_tex)
{
    KKTEXENV *pTexEnv;
    short tw;
    short th;
    short h;    // our name

    tw = bit_count(pTexInfo->width);
    th = bit_count(pTexInfo->height);
    h = 1 << th;
    if (pTexInfo->height != h) {
        pTexInfo->height = h;
    }

    pTexEnv = debug_malloc(sizeof(KKTEXENV));
    ASSERT(pTexEnv != NULL, 123);

    if (pTexInfo->bitcount == 4) {
        pTexInfo->size = sceGsSetDefTexEnv(&pTexEnv->gs_tex, 0, gs_tex->bmp, pTexInfo->width / 64, SCE_GS_PSMT4, tw, th, 0,
                gs_tex->clut, SCE_GS_PSMCT32, 1, 1);
        pTexInfo->size += sceGsSetDefTexEnv2(&pTexEnv->gs_tex2, 0, gs_tex->bmp, pTexInfo->width / 64, SCE_GS_PSMT4, tw, th, 0,
                gs_tex->clut, SCE_GS_PSMCT32, 1, 1);
    } else if (pTexInfo->bitcount == 8) {
        pTexInfo->size = sceGsSetDefTexEnv(&pTexEnv->gs_tex, 0, gs_tex->bmp, pTexInfo->width / 64, SCE_GS_PSMT8, tw, th, 0,
                gs_tex->clut, SCE_GS_PSMCT32, 1, 1);
        pTexInfo->size += sceGsSetDefTexEnv2(&pTexEnv->gs_tex2, 0, gs_tex->bmp, pTexInfo->width / 64, SCE_GS_PSMT8, tw, th, 0,
                gs_tex->clut, SCE_GS_PSMCT32, 1, 1);
    } else if (pTexInfo->bitcount == 16) {
        pTexInfo->size = sceGsSetDefTexEnv(&pTexEnv->gs_tex, 0, gs_tex->bmp, pTexInfo->width / 64, gs_tex->dpsm, tw, th, 0,
                0, 0, 0, 1);
        pTexInfo->size += sceGsSetDefTexEnv2(&pTexEnv->gs_tex2, 0, gs_tex->bmp, pTexInfo->width / 64, gs_tex->dpsm, tw, th, 0,
                0, 0, 0, 1);
    } else {
        pTexInfo->size = sceGsSetDefTexEnv(&pTexEnv->gs_tex, 0, gs_tex->bmp, pTexInfo->width / 64, gs_tex->dpsm, tw, th, 0,
                0, 0, 0, 1);
        pTexInfo->size += sceGsSetDefTexEnv2(&pTexEnv->gs_tex2, 0, gs_tex->bmp, pTexInfo->width / 64, gs_tex->dpsm, tw, th, 0,
                0, 0, 0, 1);
    }
    pTexInfo->size += sceGsSetDefAlphaEnv(&pTexEnv->gs_alpha, 0);
    *(u_long *) &pTexEnv->gs_test = SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 3);
    pTexEnv->gs_test_addr = SCE_GS_TEST_1;
    pTexInfo->size++;

    *(u_long *) &pTexEnv->gs_tex.clamp1 = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
    *(u_long *) &pTexEnv->gs_tex2.clamp2 = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);

    *(u_long128 *) &pTexEnv->giftag = 0;
    pTexEnv->giftag.NLOOP = pTexInfo->size;
    pTexEnv->giftag.EOP = 1;
    pTexEnv->giftag.NREG = 1;
    pTexEnv->giftag.REGS0 = SCE_GIF_PACKED_AD;
    return (u_long *) pTexEnv;
}

/*
================
SetApdPacket

make_apd_packet for a packet that is there already
================
*/
void SetApdPacket(KKTEXENV *pTexEnv, TEXTURE_INFO *pTexInfo, GSTEXINFO *gs_tex)
{
    short tw;
    short th;
    short h;    // our name

    tw = bit_count(pTexInfo->width);
    th = bit_count(pTexInfo->height);
    h = 1 << th;
    if (pTexInfo->height != h) {
        pTexInfo->height = h;
    }

    if (pTexInfo->bitcount == 4) {
        pTexInfo->size = sceGsSetDefTexEnv(&pTexEnv->gs_tex, 0, gs_tex->bmp, pTexInfo->width / 64, SCE_GS_PSMT4, tw, th, 0,
                gs_tex->clut, SCE_GS_PSMCT32, 1, 1);
        pTexInfo->size += sceGsSetDefTexEnv2(&pTexEnv->gs_tex2, 0, gs_tex->bmp, pTexInfo->width / 64, SCE_GS_PSMT4, tw, th, 0,
                gs_tex->clut, SCE_GS_PSMCT32, 1, 1);
    } else if (pTexInfo->bitcount == 8) {
        pTexInfo->size = sceGsSetDefTexEnv(&pTexEnv->gs_tex, 0, gs_tex->bmp, pTexInfo->width / 64, SCE_GS_PSMT8, tw, th, 0,
                gs_tex->clut, SCE_GS_PSMCT32, 1, 1);
        pTexInfo->size += sceGsSetDefTexEnv2(&pTexEnv->gs_tex2, 0, gs_tex->bmp, pTexInfo->width / 64, SCE_GS_PSMT8, tw, th, 0,
                gs_tex->clut, SCE_GS_PSMCT32, 1, 1);
    } else if (pTexInfo->bitcount == 16) {
        pTexInfo->size = sceGsSetDefTexEnv(&pTexEnv->gs_tex, 0, gs_tex->bmp, pTexInfo->width / 64, gs_tex->dpsm, tw, th, 0,
                0, 0, 0, 1);
        pTexInfo->size += sceGsSetDefTexEnv2(&pTexEnv->gs_tex2, 0, gs_tex->bmp, pTexInfo->width / 64, gs_tex->dpsm, tw, th, 0,
                0, 0, 0, 1);
    } else {
        pTexInfo->size = sceGsSetDefTexEnv(&pTexEnv->gs_tex, 0, gs_tex->bmp, pTexInfo->width / 64, gs_tex->dpsm, tw, th, 0,
                0, 0, 0, 1);
        pTexInfo->size += sceGsSetDefTexEnv2(&pTexEnv->gs_tex2, 0, gs_tex->bmp, pTexInfo->width / 64, gs_tex->dpsm, tw, th, 0,
                0, 0, 0, 1);
    }
    pTexInfo->size += sceGsSetDefAlphaEnv(&pTexEnv->gs_alpha, 0);
    *(u_long *) &pTexEnv->gs_test = SCE_GS_SET_TEST(1, 7, 0, 0, 0, 0, 1, 3);
    pTexEnv->gs_test_addr = SCE_GS_TEST_1;
    pTexInfo->size++;

    *(u_long *) &pTexEnv->gs_tex.clamp1 = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
    *(u_long *) &pTexEnv->gs_tex2.clamp2 = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);

    *(u_long128 *) &pTexEnv->giftag = 0;
    pTexEnv->giftag.NLOOP = pTexInfo->size;
    pTexEnv->giftag.EOP = 1;
    pTexEnv->giftag.NREG = 1;
    pTexEnv->giftag.REGS0 = SCE_GIF_PACKED_AD;
}

/*
================
get_block_size

How many rows of a texture fit into the 64 KB that one transfer to the GS may have: all of them for a small one
================
*/
static int get_block_size(TEXTURE_INFO *pTexInfo)
{
    int block;

    if (0x10000 / (pTexInfo->width * (pTexInfo->bitcount / 8)) < pTexInfo->height) {
        block = 0x10000 / (pTexInfo->width * (pTexInfo->bitcount / 8));
    } else {
        block = pTexInfo->height;
    }
    return block;
}

/*
================
SendImage

Gives a texture its place in the memory of the GS, at tex_adrs, and with trns sends it there: first the palette, if it has one, then the picture in
blocks of 64 KB. Behind it tex_adrs is the next free place.
A picture with a palette and without trns keeps its place, too: another one is sent there for each picture (send_image)
================
*/
void SendImage(GSTEXINFO *gs_tex, TEXTURE_INFO *pTexInfo, int trns)
{
    static u_long tex_flush[4] = { SCE_GIF_SET_TAG(1, 1, 0, 0, 1, 1), SCE_GIF_PACKED_AD, 0, SCE_GS_TEXFLUSH };
    sceGsLoadImage image;
    u_char *p;
    int block;
    int y;
    short tw;
    short th;
    int width_size;

    p = pTexInfo->addr;
    if (pTexInfo->bitcount == 24) {
        pTexInfo->bitcount = 32;
    }
    block = 0;
    width_size = 0;
    switch (pTexInfo->bitcount) {
    case 32:
        gs_tex->dpsm = SCE_GS_PSMCT32;
        block = get_block_size(pTexInfo);
        width_size = pTexInfo->width * pTexInfo->bitcount / 8;
        break;
    case 16:
        gs_tex->dpsm = SCE_GS_PSMCT16;
        block = get_block_size(pTexInfo);
        width_size = pTexInfo->width * pTexInfo->bitcount / 8;
        break;
    case 8:
        gs_tex->clut = tex_adrs;
        gs_tex->dpsm = SCE_GS_PSMT8;
        if (trns) {
            sceGsSetDefLoadImage(&image, tex_adrs, 1, SCE_GS_PSMCT32, 0, 0, 16, 16);
            FlushCache(WRITEBACK_DCACHE);
            sceGsExecLoadImage(&image, (u_long128 *) p);
            sceGsSyncPath(0, 0);
            tex_adrs += 4;
            p += 16 * 16 * 4;
            block = get_block_size(pTexInfo);
            width_size = pTexInfo->width * pTexInfo->bitcount / 8;
        }
        break;
    case 4:
        gs_tex->clut = tex_adrs;
        gs_tex->dpsm = SCE_GS_PSMT4;
        if (trns) {
            sceGsSetDefLoadImage(&image, tex_adrs, 1, SCE_GS_PSMCT32, 0, 0, 8, 2);
            FlushCache(WRITEBACK_DCACHE);
            sceGsExecLoadImage(&image, (u_long128 *) p);
            sceGsSyncPath(0, 0);
            tex_adrs++;
            p += 8 * 2 * 4;
            if (0x10000 / (pTexInfo->width / 2) < pTexInfo->height) {
                block = 0x10000 / (pTexInfo->width / 2);
            } else {
                block = pTexInfo->height;
            }
            width_size = pTexInfo->width / 2;
        }
        break;
    }

    y = 0;
    gs_tex->bmp = tex_adrs;
    if (trns) {
        while (y < pTexInfo->height) {
            sceGsSetDefLoadImage(&image, gs_tex->bmp, pTexInfo->width / 64, gs_tex->dpsm, 0, y, pTexInfo->width, block);
            FlushCache(WRITEBACK_DCACHE);
            sceGsExecLoadImage(&image, (u_long128 *) p);
            sceGsSyncPath(0, 0);
            p += block * width_size;
            y += block;
        }
        sceDmaSendN(sceDmaGetChan(SCE_DMA_GIF), tex_flush, 2);
        sceGsSyncPath(0, 0);

        tw = bit_count(pTexInfo->width);
        th = bit_count(pTexInfo->height);
        switch (pTexInfo->bitcount) {
        case 4:
            tex_adrs += (1 << tw << th) / 512;
            break;
        case 8:
            tex_adrs += (1 << tw << th) / 256;
            break;
        case 16:
            tex_adrs += (1 << tw << th) / 128;
            break;
        case 32:
            tex_adrs += (1 << tw << th) / 64;
            break;
        }
    }
}

/*
================
InitGsDataAddr
================
*/
void InitGsDataAddr(u_int adrs)
{
    tex_adrs = adrs;
}

/*
================
get_tex_adrs

The place in the memory of the GS behind the last texture
================
*/
u_int get_tex_adrs(void)
{
    return tex_adrs;
}

/*
================
InitApdTable
================
*/
void InitApdTable(void)
{
    int i;    // our name

    for (i = 0; i < 512; i++) {
        memset(&apd_table[i], 0, sizeof(APDINFO));
    }
}

/*
================
InitWorldApdRead

No actor has its texture in the main memory
================
*/
void InitWorldApdRead(void)
{
    int i;

    for (i = 511; i >= 0; i--) {
        apd_table[i].bmp_ref_cnt = 0;
    }
    fWorldApdReadBusy = 0;
}

/*
================
StopApdRead

Gives up what ReadApdStep is at, when the area changes
================
*/
void StopApdRead(void)
{
    wkReadApd.step = 999;
    apd_sema = 999;
}

/*
================
LockApdRead

Only one actor at a time may read: who wants to waits until WaitApdRead gives 0, and locks
================
*/
void LockApdRead(void)
{
    apd_sema++;
}

/*
================
UnlockApdRead
================
*/
void UnlockApdRead(void)
{
    apd_sema--;
}

/*
================
WaitApdRead

Returns TRUE as long as somebody else reads
================
*/
int WaitApdRead(void)
{
    return apd_sema != 0;
}

/*
================
InitApdSema
================
*/
void InitApdSema(void)
{
    apd_sema = 0;
}

/*
================
TrnsBitmap

Copies size bytes with DMA, through the scratchpad, in blocks of its 16 KB. The caller has to see to it that the scratchpad is free.
Both addresses and the size are multiples of 16
================
*/
void TrnsBitmap(void *pDst, void *pSrc, int size)
{
    int block;
    int amari;
    int i;
    sceDmaChan *sto;
    sceDmaChan *sfrom;

    if (size == 0) {
        return;
    }
    sto = sceDmaGetChan(SCE_DMA_toSPR);
    sfrom = sceDmaGetChan(SCE_DMA_fromSPR);

    block = size / 0x4000;
    amari = size % 0x4000;
    FlushCache(WRITEBACK_DCACHE);
    if (block) {
        for (i = 0; i < block; i++) {
            sto->sadr = (void *) 0x70000000;
            sto->qwc = 0x4000 / 16;
            sto->madr = pSrc;
            sto->chcr.STR = 1;
            sceDmaSync(sto, 0, 0);
            pSrc += 0x4000;

            sfrom->sadr = (void *) 0x70000000;
            sfrom->qwc = 0x4000 / 16;
            sfrom->madr = pDst;
            sfrom->chcr.STR = 1;
            sceDmaSync(sfrom, 0, 0);
            pDst += 0x4000;
        }
    }

    if (amari) {
        sto->sadr = (void *) 0x70000000;
        sto->qwc = amari / 16;
        sto->madr = pSrc;
        sto->chcr.STR = 1;
        sceDmaSync(sto, 0, 0);

        sfrom->sadr = (void *) 0x70000000;
        sfrom->qwc = amari / 16;
        sfrom->madr = pDst;
        sfrom->chcr.STR = 1;
        sceDmaSync(sfrom, 0, 0);
    }
}

/*
================
subSdcReadBank

The actor's sounds: which ones it has, and the order to read them
================
*/
static void subSdcReadBank(ACTOR *pActor)
{
    pActor->se_dat_no = apd_table[pActor->apd_no].se_dat_no;
    SD_Call(pActor, SD_ASE_READ);
}

/*
================
SdcReadBankMain

A task that orders the sounds of an actor as soon as the disc is free
================
*/
void SdcReadBankMain(TASK *pTask)
{
    if (pTask->mode == 0) {
        if (!fCdBusy) {
            subSdcReadBank(pTask->work);
            KillTask(pTask);
        }
    }
}

/*
================
ExSdcReadBankMain

SdcReadBankMain for an actor whose se_dat_no is set already
================
*/
void ExSdcReadBankMain(TASK *pTask)
{
    if (pTask->mode == 0) {
        if (!fCdBusy) {
            SD_Call(pTask->work, SD_ASE_READ);
            KillTask(pTask);
        }
    }
}

/*
================
ReleaseAPD

An actor no longer needs the texture in the main memory. The last one frees it. Its sounds go, too
================
*/
static void ReleaseAPD(ACTOR *pActor)
{
    apd_table[pActor->apd_no].bmp_ref_cnt--;
    if (apd_table[pActor->apd_no].bmp_ref_cnt == 0) {
        otkFree(apd_table[pActor->apd_no].apd->texture_info.addr);
        apd_table[pActor->apd_no].flg &= ~APDI_TEX_IN_MEMORY;
        SD_Call(pActor, SD_ASE_RELEASE);
    }
}

/*
================
ReadWorldActorApd

The task of a world actor that brings its texture and its sounds into the memory when the player comes near, and gives them back when it is far away.
Only one of these tasks at a time reads the texture: fWorldApdReadBusy
================
*/
void ReadWorldActorApd(TASK *pTask)
{
    ACTOR *pActor;
    u_int *pBmp;
    u_int *pDst;
    sceVu0FVECTOR v;
    APDINFO *pApdInfo;

    pActor = pTask->work;
    pApdInfo = &apd_table[pActor->apd_no];
    switch (pTask->mode) {
    case 0:
        pTask->mode = 1;
        break;

    // waits until the player is near
    case 1:
        if (!pGameWork->cam.target) {
            break;
        }
        GetVectorDistance(v, pGameWork->cam.target->pos, pActor->pos);
        if (v[0] < 1024.0f || (pActor->anm->flg & APD_SCREEN)) {
            if (!fWorldApdReadBusy) {
                fWorldApdReadBusy = 1;
                pTask->mode = 2;
            }
        }
        break;

    // the texture, unless another actor with the same pictures has brought it
    case 2:
        if (pApdInfo->bmp_ref_cnt <= 0) {
            pApdInfo->bmp_ref_cnt = 0;
            cd_read(&cr2, pApdInfo->file, (char *) READ_BUFFER);
            pApdInfo->bmp_ref_cnt++;
            pTask->mode++;
            break;
        }
        pActor->anm->bmp->addr = pApdInfo->apd->texture_info.addr;
        pApdInfo->bmp_ref_cnt++;
        pTask->mode = 5;
        break;
    case 3:
        if (cd_wait(&cr2)) {
            return;
        }
        pBmp = (u_int *) READ_BUFFER;
        pBmp = (u_int *) (((APD_HEADER *) pBmp)->apd_tex + (u_int) pBmp);
        if (pActor->anm->bmp->bitcount == 32) {
            pDst = otkMalloc(pActor->anm->bmp->width * pActor->anm->bmp->height * 4);
            ASSERT(pDst != NULL, 796);
            TrnsBitmap(pDst, pBmp, pActor->anm->bmp->width * pActor->anm->bmp->height * 4);
        } else {
            pDst = otkMalloc(pActor->anm->bmp->width * pActor->anm->bmp->height + 1024);
            ASSERT(pDst != NULL, 800);
            TrnsBitmap(pDst, pBmp, pActor->anm->bmp->width * pActor->anm->bmp->height + 1024);
        }
        pActor->anm->bmp->addr = pDst;
        pApdInfo->apd->texture_info.addr = pDst;
        pApdInfo->flg |= APDI_TEX_IN_MEMORY;
        pActor->flg |= ACTOR_TEX_IN_MEMORY;
        pTask->mode++;
        break;

    // the sounds
    case 4:
        SetTask(sub_task, SdcReadBankMain, pActor, 2);
        pTask->mode++;
        break;
    case 5:
        fWorldApdReadBusy = 0;
        pTask->mode = 6;
        // and on at once

    // waits until the player is far away
    case 6:
        sceVu0SubVector(v, pGameWork->cam.target->pos, pActor->pos);
        if (v[0] * v[0] + v[2] * v[2] > 1280.0f * 1280.0f) {
            if (!(pActor->anm->flg & APD_SCREEN)) {
                ReleaseAPD(pActor);
                pActor->flg &= ~ACTOR_TEX_IN_MEMORY;
                pTask->mode = 1;
            }
        }
        break;
    case TASK_MODE_KILL:
        ReleaseAPD(pActor);
        break;
    }
}

/*
================
InitApdRead

What ReadApdStep reads: the pictures apd_no for the actor, which begins with the animation anm_no. sw says where the texture goes (ReadApdStep)
================
*/
void InitApdRead(ACTOR *pActor, int apd_no, int anm_no, int sw)
{
    wkReadApd.pActor = pActor;
    wkReadApd.apd_no = apd_no;
    wkReadApd.anm_no = anm_no;
    wkReadApd.sw = sw;
    wkReadApd.step = 0;
}

/*
================
GetNextEeDataAddr

Where the next data of a kind go in the main memory. Type 0 is what stays for the whole game, 1 is an area's, of which there are two: sw
================
*/
u_int GetNextEeDataAddr(short type, int sw)
{
    switch (type) {
    case 0:
        return next_data_addr[0].ee;
    case 1:
        return next_data_addr[1 + sw].ee;
    }
    return 0;
}

/*
================
SetNextEeDataAddr
================
*/
void SetNextEeDataAddr(short type, int sw, u_int addr)
{
    switch (type) {
    case 0:
        next_data_addr[0].ee = addr;
        break;
    case 1:
        next_data_addr[1 + sw].ee = addr;
        break;
    }
}

/*
================
InitDataAddr
================
*/
void InitDataAddr(void)
{
    next_data_addr[0].ee = 0x110000;
    next_data_addr[1].ee = 0xC00000;
    next_data_addr[2].ee = 0xE20000;
}

/*
================
ResetAreaDataAddr
================
*/
void ResetAreaDataAddr(int sw)
{
    if (sw == 0) {
        next_data_addr[1].ee = 0xC00000;
    } else {
        next_data_addr[2].ee = 0xE20000;
    }
}

/*
================
error_check

Does nothing in this demo
================
*/
void error_check(APD_READ_WORK *pARW)
{
}

/*
================
GetReadSize

How much of an APD's file is read: for a world actor with sw 0 only the pictures' description, without the texture behind it
================
*/
int GetReadSize(APDINFO *pAI, int apd_type, int act_type)
{
    if (act_type == 0) {
        switch (apd_type) {
        case 0:
            return pAI->anm_size;
        case 1:
        case 2:
        case 3:
            return pAI->file->size;
        }
    } else {
        return pAI->file->size;
    }
    return 0;
}

/*
================
ReadApdStep

Reads what InitApdRead asked for, a step per call. Returns 1 when the actor has its pictures, 0 as long as it isn't ready, and -1 when the player has
left the actor's area meanwhile.

sw says where the texture goes. A world actor: 0 only the pictures' description is read, and ReadWorldActorApd brings the texture; 2 all is kept in
otkMalloc's memory. An actor of an area: 0 all is kept in the area's memory; 1 the texture goes to the GS, the rest into the area's memory;
3 guess: all stays in the read buffer, for a test.
================
*/
int ReadApdStep(void)
{
    static FILE_INFO fi;
    u_int apd_addr;
    APD_READ_WORK *pARW;
    ACTOR *pActor;
    int anm_size;
    APDINFO *pApdInf;

    pARW = &wkReadApd;
    pActor = pARW->pActor;
    pApdInf = &apd_table[pARW->apd_no];

    switch (pARW->step) {
    case 0:
        pActor->apd_no = pARW->apd_no;
        if (pActor->type == 1 && pActor->area_no != pGameWork->area_no) {
            pARW->step = 998;
            return -1;
        }
        if (pApdInf->flg & APDI_READ) {
            if (pActor->type == 0 && pARW->sw == 0) {
                pActor->read_bmp = SetTask(sub_task, ReadWorldActorApd, pActor, 2);
            }
            goto read;
        }
        fi.offset = pApdInf->file->offset;
        fi.size = GetReadSize(pApdInf, pARW->sw, pActor->type);
        cd_read(&cr, &fi, (char *) READ_BUFFER);
        pARW->step++;
        break;

    case 1:
        if (cd_wait(&cr)) {
            return 0;
        }
        if (cr.attr != 1) {
            break;
        }
        switch (pActor->type) {
        case 0:
            switch (pARW->sw) {
            case 0:
                anm_size = ((u_int *) READ_BUFFER)[1];    // APD_HEADER.apd_tex, the length without the texture
                apd_addr = (u_int) otkMalloc(anm_size);
                pApdInf->apd_addr = (APD_HEADER *) apd_addr;
                TrnsBitmap((void *) apd_addr, (void *) READ_BUFFER, anm_size);
                pApdInf->apd = LoadApdData(apd_addr);
                SendImage(&pApdInf->gs_tex_info, &pApdInf->apd->texture_info, 0);
                if (pApdInf->apd->texture_info.addr) {
                    pActor->read_bmp = SetTask(sub_task, ReadWorldActorApd, pActor, 2);
                }
                break;
            case 1:
                break;
            case 2:
                apd_addr = (u_int) otkMalloc(cr.size);
                pApdInf->apd_addr = (APD_HEADER *) apd_addr;
                TrnsBitmap((void *) apd_addr, (void *) READ_BUFFER, cr.size);
                pApdInf->apd = LoadApdData(apd_addr);
                SendImage(&pApdInf->gs_tex_info, &pApdInf->apd->texture_info, 0);
                subSdcReadBank(pActor);
                break;
            }
            break;

        case 1:
            switch (pARW->sw) {
            case 0:
                apd_addr = GetNextEeDataAddr(1, active_buffer);
                TrnsBitmap((void *) apd_addr, (void *) READ_BUFFER, cr.size);
                pApdInf->apd = LoadApdData(apd_addr);
                SendImage(&pApdInf->gs_tex_info, &pApdInf->apd->texture_info, 0);
                SetNextEeDataAddr(1, active_buffer, (apd_addr + cr.size + 15) / 16 * 16);
                subSdcReadBank(pActor);
                break;
            case 1:
                apd_addr = GetNextEeDataAddr(1, active_buffer);
                TrnsBitmap((void *) apd_addr, (void *) READ_BUFFER, ((u_int *) READ_BUFFER)[1]);
                pApdInf->apd = LoadApdData(apd_addr);
                pApdInf->apd->texture_info.addr = (void *) (((u_int *) READ_BUFFER)[1] + READ_BUFFER);
                SendImage(&pApdInf->gs_tex_info, &pApdInf->apd->texture_info, 1);
                apd_addr += ((APD_HEADER *) apd_addr)->apd_tex;
                SetNextEeDataAddr(1, active_buffer, apd_addr);
                subSdcReadBank(pActor);
                break;
            case 2:
                break;
            case 3:
                pApdInf->apd = LoadApdData(READ_BUFFER);
                SendImage(&pApdInf->gs_tex_info, &pApdInf->apd->texture_info, 1);
                subSdcReadBank(pActor);
                break;
            }
            break;
        }

    read:
        pApdInf->apd_ref_cnt++;
        pActor->pAnime = CreateAnime(pARW->apd_no, pARW->anm_no);
        pActor->apd = &pActor->pAnime->apd;
        pActor->anm = &pActor->pAnime->apd_work;
        pActor->anm->rot[0] = 0.0f;
        pActor->anm->rot[1] = 0.0f;
        pActor->anm->rot[2] = 0.0f;
        pActor->anm->rot[3] = 0.0f;
        pActor->anm->flg |= APD_HIDDEN;
        pActor->anm->flg |= APD_ON_GROUND;

        if (pARW->sw == 1) {
            pActor->anm->flg |= APD_TEX_SENT;
            pApdInf->flg |= APDI_TEX_SW1;
        } else if (pARW->sw == 0) {
            pActor->anm->flg &= ~APD_TEX_SENT;
            pApdInf->flg |= APDI_TEX_LATER;
        } else {
            pActor->anm->flg &= ~APD_TEX_SENT;
            pApdInf->flg |= APDI_TEX_GS;
        }

        if (pActor->type == 1) {
            if (!(pApdInf->flg & APDI_WORLD)) {
                pApdInf->flg |= APDI_AREA;
            }
        } else if (pActor->type == 0) {
            if (!(pApdInf->flg & APDI_AREA)) {
                pApdInf->flg |= APDI_WORLD;
            }
        }
        pActor->se_dat_no = pApdInf->se_dat_no;
        pApdInf->flg |= APDI_READ;
        return 1;

    case 999:
        return 0;
    }
    return 0;
}

/*
================
init_area_apd

The next area is read: what only the old area's actors used is no longer in the memory
================
*/
void init_area_apd(void)
{
    int i;

    for (i = 0; i < 512; i++) {
        if (apd_table[i].flg & APDI_AREA) {
            apd_table[i].flg = 0;
        }
    }
}

/*
================
CreateAPD

A copy of an APD's description with a packet of its own
================
*/
APD_DATA *CreateAPD(int n)
{
    APD_DATA *pAPD;

    pAPD = debug_malloc(sizeof(APD_DATA));
    *pAPD = *apd_table[n].apd;
    pAPD->texture_info.packet = make_apd_packet(&pAPD->texture_info, &apd_table[n].gs_tex_info);
    return pAPD;
}

/*
================
DeleteAPD
================
*/
void DeleteAPD(APD_DATA *apd)
{
    if (apd) {
        if (apd->texture_info.packet) {
            debug_free(apd->texture_info.packet);
        }
        debug_free(apd);
    }
}

/*
================
isKeepingTexture

Returns nonzero when the texture is in the main memory
================
*/
int isKeepingTexture(int apd_no)
{
    return apd_table[apd_no].flg & APDI_TEX_IN_MEMORY;
}

/*
================
CreateAnime

An animation for an actor: a copy of the APD's description, the texture's packet, and the state of kohji.c (APD_WORK), all in one block
================
*/
ANIME *CreateAnime(int apd_no, int anm_no)
{
    ANIME *pANIME;

    pANIME = debug_malloc(sizeof(ANIME));
    pANIME->apd = *apd_table[apd_no].apd;
    SetApdPacket(&pANIME->packet, &pANIME->apd.texture_info, &apd_table[apd_no].gs_tex_info);
    pANIME->apd.texture_info.packet = (u_long *) &pANIME->packet;
    kkInitApd(&pANIME->apd_work, &pANIME->apd, (KKBMP_INFO *) &pANIME->apd.texture_info, 1.0f);
    return pANIME;
}

/*
================
DeleteAnime
================
*/
void DeleteAnime(ANIME *pAnime)
{
    if (pAnime->apd_work.part) {
        debug_free(pAnime->apd_work.part);
    }
    debug_free(pAnime);
}
