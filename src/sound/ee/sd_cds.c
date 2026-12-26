// sd_cds.c -- recordings that are played straight from the disc, from SD_CDS.BIN: the long pieces of music

#include "common.h"

static void Cds_Fade(int pStartVol, int pEndVol, int pTime);
static void Cds_ChangeVol(int pVol);
static void Cds_Play(u_int pCode);

#define CDS_FILE "\\ENDNESIA\\SOUND\\SD_CDS.BIN;1"
#define SPU_VOL_MAX 0x3FFF

CDS_WORK *cds_work;
static char _cds_data[2048];                               // the file's first sector: head and table
CDS_WORK _cds_work;
static int gFadeCount;
static float gFadeVar;
static float gFadeVol;

/*
================
Cds_Branch

The part of SD_Call for the codes 0x6nn.
================
*/
int Cds_Branch(u_int pFuncCode)
{
    int ret = 0;

    switch (pFuncCode) {
    case 0x10601:
        cds_work->rel_vol = 100;
        Cds_Play(SDCD[0]);
        break;
    case 0x00602:
        Cds_Stop();
        break;
    case 0x00603:
        ret = Cds_IsPlay();
        break;
    case 0x10605:
        Cds_ChangeVol(SDCD[0]);
        break;
    case 0x30604:
        Cds_Fade(SDCD[0], SDCD[1], SDCD[2]);
        break;
    case 0x20606:
        if (SDCD[1] < 0 || SDCD[1] > 100) {
            scePrintf("<SD_Cds_Play_Ex> ERROR vol = %d\n", SDCD[1]);
            break;
        }
        cds_work->rel_vol = SDCD[1];
        Cds_Play(SDCD[0]);
        break;
    default:
        scePrintf("<SD:Cds_Branch(0x%08x)> ERROR Unknown FuncCode\n", pFuncCode);
        break;
    }
    return ret;
}

/*
================
Cds_VTask

Called once for every picture.
================
*/
void Cds_VTask(void)
{
    if (gFadeCount > 0) {
        gFadeVol += gFadeVar;
        Cds_ChangeVol(gFadeVol);
        gFadeCount--;
    }
}

/*
================
Cds_Fade

Changes the volume evenly within pTime pictures. Cds_VTask does it.
================
*/
static void Cds_Fade(int pStartVol, int pEndVol, int pTime)
{
    float val;

    if (pStartVol > 100 || pEndVol > 100) {
        scePrintf("<SD:Cds_Fade> ERROR Illegal vol\n");
        return;
    }
    val = pEndVol - pStartVol;
    scePrintf("val = %f\n", val);
    gFadeVar = val / pTime;

    gFadeCount = pTime;
    gFadeVol = pStartVol;
    scePrintf("<SD:Cds_Fade(%d, %d, %d)\n", pStartVol, pEndVol, pTime);
    scePrintf("<SD:Cds_Fade> gFadeCount(%d) gFadeVar(%f) gFadeVol(%f)\n", gFadeCount, gFadeVar, gFadeVol);
}

/*
================
Cds_ChangeVol

pVol is in percent of the recording's own volume. A wrong one is reported, but used.
================
*/
static void Cds_ChangeVol(int pVol)
{
    int vol;                                               // our name

    if (pVol < 0 || pVol > 100) {
        scePrintf("<SD_Cds_ChangeVol> ERROR vol = %d\n", pVol);
    }
    cds_work->rel_vol = pVol;
    vol = cds_work->abs_vol * SPU_VOL_MAX / 100 * cds_work->rel_vol / 100;
    gRpcHD->code = vol;
    IOP_Call(0x5000005, 0);
}

/*
================
Cds_IsPlay
================
*/
int Cds_IsPlay(void)
{
    IOP_Call(0x5000004, 0);
    return gRpcHD->code;
}

/*
================
Cds_Stop
================
*/
void Cds_Stop(void)
{
    gFadeCount = 0;
    IOP_Call(0x5000002, 0);
}

/*
================
Cds_Play

The volume is cds_work->rel_vol, in percent of the recording's own.
================
*/
static void Cds_Play(u_int pCode)
{
    ADS_PLAY_DATA *dt = (ADS_PLAY_DATA *) gRpcDT;
    STR_TABLE *tbl;

    if (pCode >= cds_work->hd->str_kazu) {
        scePrintf("<SD:Cds_Play(0x%08x)> ERROR Illegal Code str_kazu = %d\n", pCode, cds_work->hd->str_kazu);
        return;
    }
    gFadeCount = 0;
    tbl = cds_work->tbl[pCode];

    dt->mode = 1;
    dt->type = tbl->type;
    dt->sect = cds_work->start_sect + tbl->dt_offset / 2048;
    dt->size = tbl->size;
    dt->play_size = tbl->play_size;
    dt->hz = tbl->hz;
    cds_work->abs_vol = tbl->vol;
    dt->vol = tbl->vol * SPU_VOL_MAX / 100 * cds_work->rel_vol / 100;
    dt->eff = tbl->eff;
    dt->loop = tbl->loop;
    IOP_Call(0x5000001, sizeof(ADS_PLAY_DATA));
}

/*
================
Cds_Init
================
*/
void Cds_Init(void)
{
    cds_work = &_cds_work;
    gFadeCount = 0;
    {
        int i;
        STR_TABLE *tbl;
        sceCdlFILE fp;
        sceCdRMode mode;

        mode.trycount = 0;
        mode.spindlctrl = 1;
        mode.datapattern = 0;

        if (sceCdSearchFile(&fp, CDS_FILE) == 0) {
            scePrintf("<SD:Cds_Init> ERROR In sceCdSerchFile(%s)\n", CDS_FILE);
            return;
        }
        if (sceCdRead(fp.lsn, 1, _cds_data, &mode) == 0) {
            scePrintf("<SD:Cds_Init> ERROR In sceCdRead(%s)\n", CDS_FILE);
            return;
        }
        sceCdSync(0);

        cds_work->start_sect = fp.lsn;
        cds_work->hd = (CDS_HEADER *) _cds_data;
        tbl = (STR_TABLE *) (cds_work->hd + 1);
        for (i = 0; i < 60; i++, tbl++) {
            cds_work->tbl[i] = tbl;
        }
    }
}
