/*
====================================================================================================

    sd_mms.c -- recordings that lie in memory as a whole: jingles and short pieces of music

    SD_MMS.BIN has a part that is always in memory, MMS_COMMON_SECT sectors at MMS_ADRS, and behind it a
    part for each of 20 zones. File_Read2 loads that of the present zone behind the first one. The first
    sector of each zone's part, its table, goes to the I/O processor once for all zones.

====================================================================================================
*/
#include "common.h"

static void Mms_ChangeVol(int pVol);

#define MMS_FILE "\\ENDNESIA\\SOUND\\SD_MMS.BIN;1"
#define MMS_ZONE_KAZU 20

#define MMS_TYPE_COMMON 0                                  // SD_Mms_Play
#define MMS_TYPE_ZONE 1

#define SPU_VOL_MAX 0x3FFF

MMS_WORK *mms_work;
MMS_WORK _mms_work;

/*
================
Mms_Branch

The part of SD_Call for the codes 0x4nn.
================
*/
int Mms_Branch(u_int pFuncCode)
{
    int ret = 0;

    switch (pFuncCode) {
    case 0x10401:
        mms_work->rel_vol = 100;
        SD_Mms_Play(SDCD[0], MMS_TYPE_COMMON);
        break;
    case 0x00402:
        SD_Mms_Stop();
        break;
    case 0x00403:
        ret = SD_Mms_IsPlay();
        break;
    case 0x20404:
        if (SDCD[1] < 0 || SDCD[1] > 100) {
            scePrintf("<SD_Mms_Play> ERROR vol = %d\n", SDCD[1]);
            break;
        }
        mms_work->rel_vol = SDCD[1];
        SD_Mms_Play(SDCD[0], MMS_TYPE_COMMON);
        break;
    case 0x10405:
        Mms_ChangeVol(SDCD[0]);
        break;
    case SD_BBS_ON:
        mms_work->bbs_step = 0;
        mms_work->bbs_on = TRUE;
        mms_work->bbs_play_count = 0;
        break;
    case SD_BBS_OFF:
        mms_work->bbs_on = FALSE;
        SD_Mms_Stop();
        break;
    case 0x10408:
        mms_work->rel_vol = 100;
        SD_Mms_Play(SDCD[0], MMS_TYPE_ZONE);
        break;
    case 0x20409:
        if (SDCD[1] < 0 || SDCD[1] > 100) {
            scePrintf("<SD_Mms_ZPlay> ERROR vol = %d\n", SDCD[1]);
            break;
        }
        mms_work->rel_vol = SDCD[1];
        SD_Mms_Play(SDCD[0], MMS_TYPE_ZONE);
        break;
    default:
        scePrintf("<SD:Mms_Branch(0x%08x)> ERROR Unknown FuncCode\n", pFuncCode);
        break;
    }
    return ret;
}

/*
================
Mms_VTask

Called once for every picture. The music of the message board: three times the recording 1, then once 2.
================
*/
void Mms_VTask(void)
{
    if (mms_work->bbs_on == TRUE) {
        if (!SD_Mms_IsPlay()) {
            mms_work->rel_vol = 100;
            if (mms_work->bbs_play_count < 3) {
                mms_work->bbs_play_count++;
                SD_Mms_Play(1, MMS_TYPE_COMMON);
            } else {
                mms_work->bbs_play_count = 0;
                SD_Mms_Play(2, MMS_TYPE_COMMON);
            }
        }
    }
}

/*
================
Mms_ChangeVol

pVol is in percent of the recording's own volume. A wrong one is reported, but used.
================
*/
static void Mms_ChangeVol(int pVol)
{
    int vol;                                               // our name

    if (pVol < 0 || pVol > 100) {
        scePrintf("<SD_Mms_ChangeVol> ERROR vol = %d\n", pVol);
    }
    mms_work->rel_vol = pVol;
    vol = mms_work->abs_vol * SPU_VOL_MAX / 100 * mms_work->rel_vol / 100;
    gRpcHD->code = vol;
    IOP_Call(0x5000005, 0);
}

/*
================
SD_Mms_Play

Plays a recording, by its number in the common part or in that of the zone. The volume is
mms_work->rel_vol, in percent of the recording's own.
================
*/
void SD_Mms_Play(u_int pCode, int pType)
{
    ADS_PLAY_DATA *dt = (ADS_PLAY_DATA *) gRpcDT;

    scePrintf("<SD:MMS_Play(%d, %d)\n", pCode, pType);
    SD_Mms_Stop();
    if (pType == MMS_TYPE_COMMON) {
        MMS_HEADER *mms_hd = (MMS_HEADER *) MMS_ADRS;
        STR_TABLE *str_tbl = (STR_TABLE *) (mms_hd + 1);

        if (pCode > mms_hd->str_kazu - 1) {
            scePrintf("<SD:MMS_Play(%d,%d)> Illegal Code\n", pCode, pType);
            return;
        }
        str_tbl = &str_tbl[pCode];

        dt->mode = 0;
        dt->type = str_tbl->type;
        dt->adrs = str_tbl->dt_offset + (int) mms_hd;
        dt->size = str_tbl->size;
        dt->play_size = str_tbl->play_size;
        dt->hz = str_tbl->hz;
        mms_work->abs_vol = str_tbl->vol;
        dt->vol = str_tbl->vol * SPU_VOL_MAX / 100 * mms_work->rel_vol / 100;
        dt->eff = str_tbl->eff;
        dt->loop = str_tbl->loop;
        IOP_Call(0x5000001, sizeof(ADS_PLAY_DATA));
    } else if (pType == MMS_TYPE_ZONE) {
        gRpcHD->code = pCode;
        IOP_Call(0x5000007, 0);
        mms_work->abs_vol = gRpcHD->opt0;
        dt->vol = mms_work->abs_vol * SPU_VOL_MAX / 100 * mms_work->rel_vol / 100;
        IOP_Call(0x5000006, sizeof(ADS_PLAY_DATA));
    }
}

/*
================
SD_Mms_IsPlay
================
*/
int SD_Mms_IsPlay(void)
{
    IOP_Call(0x5000004, 0);
    return gRpcHD->code;
}

/*
================
SD_Mms_Stop
================
*/
void SD_Mms_Stop(void)
{
    IOP_Call(0x5000002, 0);
}

/*
================
SD_Ads_Play

Plays a recording that isn't in SD_MMS.BIN. vol goes up to 0x3FFF.
================
*/
void SD_Ads_Play(int type, int adrs, int size, int vol)
{
    ADS_PLAY_DATA *dt;

    dt = (ADS_PLAY_DATA *) gRpcDT;
    dt->type = type;
    dt->adrs = adrs;
    dt->size = size;
    dt->vol = vol;
    IOP_Call(0x5000001, sizeof(ADS_PLAY_DATA));
}

/*
================
SD_Ads_GetStatus

The result is an ADS_STATUS, and good until the next IOP_Call.
================
*/
void *SD_Ads_GetStatus(void)
{
    IOP_Call(0x5000003, sizeof(ADS_STATUS));
    return gRpcDT;
}

/*
================
SD_Mms_Init
================
*/
void SD_Mms_Init(void)
{
    mms_work = &_mms_work;
    {
        unsigned int start_sect;
        unsigned int ee_adrs;
        int i;
        sceCdlFILE fp;
        sceCdRMode mode;

        mode.trycount = 0;
        mode.spindlctrl = 1;
        mode.datapattern = 0;

        if (sceCdSearchFile(&fp, MMS_FILE) == 0) {
            scePrintf("<SD:Mms_Init> ERROR In sceCdSerchFile(%s)\n", MMS_FILE);
            return;
        }
        mms_work->start_sect = fp.lsn;

        if (sceCdRead(mms_work->start_sect, MMS_COMMON_SECT, (void *) MMS_ADRS, &mode) == 0) {
            scePrintf("<SD:Mms_Init> ERROR In sceCdRead(%s)\n", MMS_FILE);
            return;
        }
        sceCdSync(0);

        start_sect = mms_work->start_sect + MMS_COMMON_SECT;
        ee_adrs = MMS_ZONE_ADRS;
        for (i = 0; i < MMS_ZONE_KAZU; i++, ee_adrs += 2048) {
            if (sceCdRead(start_sect, 1, (void *) ee_adrs, &mode) == 0) {
                scePrintf("<SD:Mms_Init> ERROR In sceCdRead()\n");
                return;
            }
            sceCdSync(0);
            start_sect += MMS_ZONE_SECT;
        }

        if (sceSdTransToIOP((void *) MMS_ZONE_ADRS, sd_work->iop_info.zone_dt_adrs, MMS_ZONE_KAZU * 2048, 1) == -1) {
            scePrintf("<SD:Mms_Init> ERROR In sceSdTransToIOP()\n");
        }
    }
}

/*
================
Mms_Reset
================
*/
void Mms_Reset(void)
{
    mms_work->bbs_on = FALSE;
    mms_work->bbs_play_count = 0;
    mms_work->bbs_step = 0;
    IOP_Call(0x5000002, 0);
}
