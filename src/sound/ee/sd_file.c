/*
====================================================================================================

    sd_file.c -- the data of the sound system: which sounds are loaded, and how they get to their places

    Everything is in SOUND.BIN. Its table (SYS_DATA) says where each part starts, in sectors.
    Every sound belongs to a bank: a head, that the I/O processor needs, and a body of samples for the
    memory of the sound chip. There are 17 places for banks, and a bank plays through the port of its
    place: 0 to 13 for the actors (Ase), 14 for the sounds that are always there (Jse), 15 for those of
    the zone (Zse), 16 for the music from notes.

    An actor's banks are asked for when the actor appears, and given back when it goes. In main memory
    the last 12 are kept in a cache, so that they needn't be read again. A zone has a piece of music
    (.qgp), its instruments (.qbk) and recordings (sd_mms.c); they are read first (Read_Zone) and put
    into use when the player gets there (Change_Zone).

    Both can work in the background: File_Step calls the present step for every picture.

====================================================================================================
*/
#include "common.h"

static int SetAseCacheNo(_SBK *sbk);
static int Step_Ase_Read(void);
static int Step_Zone_Read(void);
static int Set_Bank_0(void);
static int Set_Bank_1(void);
static int File_Read2(u_int pZoneNo, int pMode);
static int IsReadEnd(void);
static void TransSPU(int bd_adrs, int spu_adrs, int size);
static void RecognizeHD(u_int port_no, u_int spu_adrs, u_int hd_adrs);
static void Debug_Print(void);

#define SOUND_FILE "\\ENDNESIA\\SOUND\\SOUND.BIN;1"

#define ASE_BANK_MAX 14           // places for banks of actors

#define BANK_TYPE_SE 0            // Set_Bank
#define BANK_TYPE_SEQ 1

#define MODE_BLOCK 0              // pMode: wait until everything is done
#define MODE_NONBLOCK 1

#define STEP_ERROR 80             // READ_WORK.file_step_no and zone_step_no
#define STEP_COMPLETE 90

#define ASE_CACHE_MAX 12
#define ASE_CACHE_ADRS 0x1040000
#define ASE_CACHE_SIZE 0x14000
#define QGP_ADRS 0x1140000        // the zone's music, and behind it its instruments
#define QGP_SIZE 0x32000
#define QBK_ADRS (QGP_ADRS + QGP_SIZE)
#define SPU_ASE_ADRS 0xD010       // in the sound chip's memory
#define SPU_ZSE_ADRS 0x1E0000
#define TRANS_SIZE 0x4B000        // so much of a body goes to the I/O processor at once

static char *gJSbkFullName = NULL;
static char *gZSbkFullName = NULL;
static char ***gAseSbkFullName = NULL;
FILE_WORK *file_work;
SYS_DATA *sys_dt;
READ_WORK *r_work;
static READ_WORK _r_work;
static SET_BANK_WORK gSBWork;
static ASE_CACHE _ase_cache[ASE_CACHE_MAX];
static ASE_CACHE *ase_cache[ASE_CACHE_MAX];             // the places in the cache, the newest first
static char dt_name[96];
static FILE_WORK _file_work;
static SYS_DATA _sys_dt;
static int ase_stack[ASE_BANK_MAX];                // the free places for banks, from cur_ase_stack on
static int *cur_ase_stack;
static int (*file_step)();
static int (*zone_step)();
static int (*set_bank_step)();

/*
================
File_Branch

The part of SD_Call for the codes 0x5nn. For the first three the sender is the actor.
================
*/
int File_Branch(u_int pFuncCode)
{
    int ret = 0;

    switch (pFuncCode) {
    case SD_ASE_READ:
        Read_AseBank(gSender->se_dat_no);
        break;
    case 0x10508:
        if (sys_dt->ac_tbl[gSender->se_dat_no].is_read) {
            ret = TRUE;
        } else {
            ret = FALSE;
        }
        break;
    case SD_ASE_RELEASE:
        if (gSender->se_dat_no == 0) {
            break;
        }
        Release_AseBank(gSender->se_dat_no);
        break;
    case 0x10503:
        if (SDCD[0] == 0) {
            break;
        }
        Read_Zone(SDCD[0], MODE_NONBLOCK);
        break;
    case 0x10504:
        if (SDCD[0] == 0) {
            break;
        }
        Change_Zone(SDCD[0], MODE_NONBLOCK);
        break;
    case 0x00505:
    case 0x00507:
        ret = zone_step == NULL;
        break;
    case 0x00506:
        Debug_Print();
        break;
    default:
        scePrintf("<SD:File_Branch(0x%08x)> ERROR Unknown FuncCode\n", pFuncCode);
        break;
    }
    return ret;
}

/*
================
File_Init
================
*/
void File_Init(void)
{
    int i;

    file_work = &_file_work;
    sys_dt = &_sys_dt;
    r_work = &_r_work;
    for (i = 0; i < ASE_BANK_MAX; i++) {
        ase_stack[i] = i;
    }
    cur_ase_stack = ase_stack;

    for (i = 0; i < ASE_CACHE_MAX; i++) {
        _ase_cache[i].adrs = ASE_CACHE_ADRS + i * ASE_CACHE_SIZE;
    }

    {
        sceCdlFILE fp;

        if (sceCdSearchFile(&fp, SOUND_FILE) == 0) {
            scePrintf("<SD:File_Init> ERROR In sceCdSearchFile(%s)\n", SOUND_FILE);
            return;
        }
        file_work->start_sect = fp.lsn;
    }
}

static int gResetFirst = 0;

/*
================
File_Reset

Forgets all banks of the actors, and gives every sound the same volume and range. The first time it also
loads the zone 2.
================
*/
void File_Reset(void)
{
    int i;
    int j;

    file_step = NULL;
    zone_step = NULL;

    sd_work->ase_bank_kazu = 0;

    for (i = 0; i < 128; i++) {
        sys_dt->j_se[i].minvol = 0;
        sys_dt->j_se[i].maxvol = 100;
        sys_dt->j_se[i].range = 500;
    }
    for (i = 0; i < 128; i++) {
        sys_dt->z_se[i].minvol = 0;
        sys_dt->z_se[i].maxvol = 100;
        sys_dt->z_se[i].range = 500;
    }

    for (i = 0; i < 256; i++) {
        sys_dt->ac_tbl[i].is_read = FALSE;
        for (j = 0; j < 4; j++) {
            sys_dt->ac_tbl[i].sbk[j].cache_no = -1;
        }
        for (j = 0; j < 128; j++) {
            sys_dt->actor_se[i][j].minvol = 0;
            sys_dt->actor_se[i][j].maxvol = 100;
            sys_dt->actor_se[i][j].range = 500;
        }
    }

    for (i = 0; i < ASE_CACHE_MAX; i++) {
        ase_cache[i] = &_ase_cache[i];
        ase_cache[i]->sbk = NULL;
    }
    for (i = 0; i < ASE_BANK_MAX; i++) {
        ase_stack[i] = i;
    }
    cur_ase_stack = ase_stack;

    if (gResetFirst == 0) {
        Read_Zone(2, MODE_BLOCK);
        Change_Zone(2, MODE_BLOCK);
        gResetFirst = 1;
    }
}

/*
================
File_Step

Called once for every picture. A step returns 1 when all is done, -1 after an error, 0 otherwise.
================
*/
void File_Step(void)
{
    int ret;

    if (file_step) {
        ret = (*file_step)();
        if (ret == -1) {
            fCdBusy = FALSE;
            file_step = NULL;
        } else if (ret == 1) {
            file_step = NULL;
            fCdBusy = FALSE;
        }
    }
    if (zone_step) {
        ret = (*zone_step)();
        if (ret == -1) {
            fCdBusy = FALSE;
            zone_step = NULL;
        } else if (ret == 1) {
            fCdBusy = FALSE;
            zone_step = NULL;
        }
    }
}

/*
================
Read_SysData

Reads the table of all sounds, works out where the bodies of the banks go in the sound chip's memory, and
loads the two banks that don't belong to an actor. The names of the files are only for the reports.
================
*/
int Read_SysData(void)
{
    if (File_Read("host0:/game/exo/data/sd/sd_sys.dat", 0, (u_int) sys_dt, sizeof(SYS_DATA), MODE_BLOCK) == -1) {
        scePrintf("<SD:Read_SysData> ERROR\n");
        return -1;
    }

    {
        int i;

        for (i = 0; i < sys_dt->ase_bank_kazu; i++) {
            sd_work->spu_bank_adrs[i] = sys_dt->ase_bd_size * i + SPU_ASE_ADRS;
        }
    }
    sd_work->spu_bank_adrs[BANK_JSE] = sd_work->spu_bank_adrs[ASE_BANK_MAX - 1] + sys_dt->ase_bd_size;
    sd_work->spu_bank_adrs[BANK_SEQ] = sd_work->spu_bank_adrs[BANK_JSE] + sys_dt->jse_bd_size;
    sd_work->spu_bank_adrs[BANK_ZSE] = SPU_ZSE_ADRS;

    if (File_Read(gJSbkFullName, sys_dt->jse_sect_offset, ASE_CACHE_ADRS, sys_dt->jse_sbk_size, MODE_BLOCK) == -1) {
        return -1;
    }
    Set_Bank(BANK_TYPE_SE, sbk_work[BANK_JSE], (BANK_HEADER *) ASE_CACHE_ADRS, BANK_JSE, MODE_BLOCK);

    if (File_Read(gZSbkFullName, sys_dt->zse_sect_offset, ASE_CACHE_ADRS, sys_dt->zse_sbk_size, MODE_BLOCK) == -1) {
        return -1;
    }
    Set_Bank(BANK_TYPE_SE, sbk_work[BANK_ZSE], (BANK_HEADER *) ASE_CACHE_ADRS, BANK_ZSE, MODE_BLOCK);
    return 1;
}

/*
================
Read_Zone

Reads the music, the instruments and the recordings of a zone into main memory. Returns 1, 0 if there is
nothing to read, -1 after an error.
================
*/
int Read_Zone(int pZoneNo, int pMode)
{
    if (sd_work->zone_buf_no == pZoneNo) {
        scePrintf("<SD:Read_Zone(%d)> Already Read\n", pZoneNo);
        return 0;
    }
    if (sys_dt->z_dt[pZoneNo].qbk_size == 0) {
        scePrintf("<SD:Read_Zone(%d)> ERROR QBK is Nothing\n", pZoneNo);
        return 0;
    }
    if (sys_dt->z_dt[pZoneNo].qgp_size == 0) {
        scePrintf("<SD:Read_Zone(%d)> ERROR QGP is Nothing\n", pZoneNo);
        return 0;
    }
    scePrintf("<SD:Read_Zone(%d)> mode(%s)\n", pZoneNo, pMode == MODE_BLOCK ? "BLOCK" : "NONBLOCK");

    if (pMode == MODE_BLOCK) {
        if (File_Read(NULL, sys_dt->z_dt[pZoneNo].qgp_sect_offset, QGP_ADRS, QGP_SIZE, MODE_BLOCK) == -1) {
            return -1;
        }
        if (File_Read(NULL, sys_dt->z_dt[pZoneNo].qbk_sect_offset, QBK_ADRS, sys_dt->z_dt[pZoneNo].qbk_size, MODE_BLOCK) == -1) {
            return -1;
        }
        if (File_Read2(pZoneNo, MODE_BLOCK) != 0) {
            return -1;
        }
        sd_work->zone_buf_no = pZoneNo;
    } else {
        zone_step = Step_Zone_Read;
        r_work->cur_zone_no = pZoneNo;
        r_work->zone_step_type = 0;
        r_work->zone_step_no = 0;
    }
    return 1;
}

/*
================
Change_Zone

Puts the zone that Read_Zone has read into use. The music of the feelings pauses meanwhile.
================
*/
int Change_Zone(int pZoneNo, int pMode)
{
    if (sd_work->zone_no == pZoneNo) {
        scePrintf("<SD:Change_Zone(%d)> Already Change\n", pZoneNo);
        return 1;
    }
    if (sd_work->zone_buf_no != pZoneNo) {
        scePrintf("<SD:Change_Zone(%d)> different from zone_buf_no\n", pZoneNo);
        return -1;
    }
    scePrintf("<SD:Change_Zone(%d)>\n", pZoneNo);

    if (pMode == MODE_BLOCK) {
        Seq_Stop();
        Emo_PauseOn(EMO_PAUSE_ZONE);
        if (SetQGP(sd_work->iop_info.qgp_adrs, QGP_ADRS, QGP_SIZE) == -1) {
            return -1;
        }
        Set_Bank(BANK_TYPE_SEQ, seq_bank, (BANK_HEADER *) QBK_ADRS, BANK_SEQ, MODE_BLOCK);
        sd_work->zone_no = pZoneNo;
        gRpcHD->code = pZoneNo;
        IOP_Call(0x1000007, 0);
        Emo_PauseOff(EMO_PAUSE_ZONE);
    } else {
        Seq_Stop();
        Emo_PauseOn(EMO_PAUSE_ZONE);
        if (SetQGP(sd_work->iop_info.qgp_adrs, QGP_ADRS, QGP_SIZE) == -1) {
            return -1;
        }
        zone_step = Step_Zone_Read;
        r_work->cur_zone_no = pZoneNo;
        r_work->zone_step_type = 1;
        r_work->zone_step_no = 10;
    }
    return 1;
}

/*
================
Read_AseBank

Begins to load the sounds of an actor. Step_Ase_Read does the rest. Returns 1, or 0 if there is nothing to
load or no place.
================
*/
int Read_AseBank(int pCode)
{
    int i;
    int ee_adrs;

    if (pCode == 0) {
        scePrintf("<SE Data Read(0)> not read\n");
        return 0;
    }
    if (sys_dt->ac_tbl[pCode].is_read) {
        scePrintf("< SD Data Read(%d) already read\n", pCode);
        return 0;
    }
    if (sd_work->ase_bank_kazu + sys_dt->ac_tbl[pCode].sbk_kazu > ASE_BANK_MAX) {
        scePrintf("\e[31m<SE Data Read(%d)> ERROR  Bank is full\e[0m\n", pCode);
        return 0;
    }
    if (sys_dt->ac_tbl[pCode].sbk_kazu == 0) {
        scePrintf("<SE Data Read(%d)> ERROR Bankdata is nothing\n", pCode);
        return 0;
    }

    for (i = 0; i < sys_dt->ac_tbl[pCode].sbk_kazu; i++) {
        sys_dt->ac_tbl[pCode].sbk[i].bank_no = *cur_ase_stack;
        cur_ase_stack++;
    }
    r_work->ase_sbk = &sys_dt->ac_tbl[pCode];
    sd_work->ase_bank_kazu += sys_dt->ac_tbl[pCode].sbk_kazu;
    scePrintf("<SE Data Read(%d)> kazu(%d) total(%d) ", pCode, r_work->ase_sbk->sbk_kazu, sd_work->ase_bank_kazu);

    if (fCdBusy == TRUE) {
        file_step = Step_Ase_Read;
        r_work->file_step_no = -1;
    } else {
        fCdBusy = TRUE;
        if (r_work->ase_sbk->sbk[0].cache_no == -1) {
            ee_adrs = SetAseCacheNo(&r_work->ase_sbk->sbk[0]);
            if (File_Read(dt_name, r_work->ase_sbk->sbk[0].sect_offset, ee_adrs, r_work->ase_sbk->sbk[0].size, MODE_NONBLOCK) == -1) {
                scePrintf("\e[16m<SE Data Read(%d)> ERROR in File_Read()\e[0m\n", pCode);
                return 0;
            }
            file_step = Step_Ase_Read;
            r_work->cur_ee_adrs = ee_adrs;
            r_work->file_step_no = 0;
            r_work->cur_bank_no = 0;
        } else {
            ee_adrs = ase_cache[r_work->ase_sbk->sbk[0].cache_no]->adrs;
            if (Set_Bank(BANK_TYPE_SE, sbk_work[r_work->ase_sbk->sbk[0].bank_no], (BANK_HEADER *) ee_adrs, r_work->ase_sbk->sbk[0].bank_no,
                        MODE_NONBLOCK) == -1) {
                scePrintf("\e[16m<SE Data Read(%d)> ERROR in File_Read()\e[0m\n", pCode);
                return 0;
            }
            file_step = Step_Ase_Read;
            r_work->cur_ee_adrs = ee_adrs;
            r_work->file_step_no = 1;
            r_work->cur_bank_no = 0;
            set_bank_step = Set_Bank_0;
        }
    }
    return 1;
}

/*
================
SetAseCacheNo

Gives a bank the place in the cache that has been there longest, and returns its address. The cache_no of
a bank counts how many came after it, so all the others move up by one.
================
*/
static int SetAseCacheNo(_SBK *sbk)
{
    int i;
    int last = ASE_CACHE_MAX - 1;                          // our name

    if (ase_cache[last]->sbk) {
        ase_cache[last]->sbk->cache_no = -1;
        ase_cache[last]->sbk = NULL;
    }
    for (i = 0; i < ASE_CACHE_MAX; i++) {
        if (ase_cache[i]->sbk) {
            ase_cache[i]->sbk->cache_no++;
        }
        if (ase_cache[i] == &_ase_cache[0]) {
            ase_cache[i] = &_ase_cache[last];
        } else {
            ase_cache[i]--;
        }
    }
    sbk->cache_no = 0;
    ase_cache[0]->sbk = sbk;
    return ase_cache[0]->adrs;
}

/*
================
Release_AseBank

Stops an actor's sounds and gives the places of its banks back.
================
*/
int Release_AseBank(int pCode)
{
    if (sys_dt->ac_tbl[pCode].is_read) {
        int i;

        scePrintf("<SE Data Release(%d)> bank_kazu = %d\n", pCode, sys_dt->ac_tbl[pCode].sbk_kazu);
        for (i = 0; i < sys_dt->ac_tbl[pCode].sbk_kazu; i++) {
            SE_DelLoop_FromAseNo(pCode);
            SE_PortOff(sys_dt->ac_tbl[pCode].sbk[i].bank_no);
            cur_ase_stack--;
            *cur_ase_stack = sys_dt->ac_tbl[pCode].sbk[i].bank_no;
            sd_work->ase_bank_kazu--;
        }
        sys_dt->ac_tbl[pCode].is_read = FALSE;
    }
    return 1;
}

/*
================
Flash_AseBank

Forgets the banks of all actors.
================
*/
void Flash_AseBank(void)
{
    int i;

    for (i = 0; i < 256; i++) {
        sys_dt->ac_tbl[i].is_read = FALSE;
    }
    for (i = 0; i < ASE_BANK_MAX; i++) {
        ase_stack[i] = i;
    }
    cur_ase_stack = ase_stack;
}

/*
================
Step_Ase_Read

Loads an actor's banks one after the other: reads one from the disc if the cache hasn't got it, and
sends it to the sound chip.
================
*/
static int Step_Ase_Read(void)
{
    switch (r_work->file_step_no) {
    case -1:                                               // the disc drive was busy
        if (fCdBusy) {
            break;
        }
        {
            int cache_no;
            int ee_adrs;

            fCdBusy = TRUE;
            cache_no = r_work->ase_sbk->sbk[0].cache_no;
            if (cache_no == -1) {
                ee_adrs = SetAseCacheNo(&r_work->ase_sbk->sbk[0]);
                if (File_Read(dt_name, r_work->ase_sbk->sbk[0].sect_offset, ee_adrs, r_work->ase_sbk->sbk[0].size, MODE_NONBLOCK) == -1) {
                    r_work->file_step_no = STEP_ERROR;
                    break;
                }
                r_work->cur_ee_adrs = ee_adrs;
                r_work->file_step_no = 0;
                break;
            } else {
                ee_adrs = ase_cache[cache_no]->adrs;
                if (Set_Bank(BANK_TYPE_SE, sbk_work[r_work->ase_sbk->sbk[0].bank_no], (BANK_HEADER *) ee_adrs, r_work->ase_sbk->sbk[0].bank_no,
                            MODE_NONBLOCK) == -1) {
                    r_work->file_step_no = STEP_ERROR;
                    break;
                }
                r_work->cur_ee_adrs = ee_adrs;
                r_work->file_step_no = 1;
                set_bank_step = Set_Bank_0;
            }
        }
        break;

    case 0:                                                // the disc is reading
        if (IsReadEnd()) {
            int no = r_work->cur_bank_no;

            if (Set_Bank(BANK_TYPE_SE, sbk_work[r_work->ase_sbk->sbk[no].bank_no], (BANK_HEADER *) r_work->cur_ee_adrs,
                        r_work->ase_sbk->sbk[no].bank_no, MODE_NONBLOCK) == -1) {
                r_work->file_step_no = STEP_ERROR;
                break;
            }
            set_bank_step = Set_Bank_0;
            r_work->file_step_no = 1;
        }
        break;

    case 1: {                                              // the bank is on its way
        int ret;

        ret = (*set_bank_step)();
        if (ret == -1) {
            set_bank_step = NULL;
            r_work->file_step_no = STEP_ERROR;
        } else if (ret == 1) {
            if (r_work->cur_bank_no >= r_work->ase_sbk->sbk_kazu - 1) {
                r_work->file_step_no = STEP_COMPLETE;
            } else {
                int cache_no;
                int ee_adrs;

                r_work->cur_bank_no++;
                cache_no = r_work->ase_sbk->sbk[r_work->cur_bank_no].cache_no;
                if (cache_no == -1) {
                    ee_adrs = SetAseCacheNo(&r_work->ase_sbk->sbk[r_work->cur_bank_no]);
                    if (File_Read(dt_name, r_work->ase_sbk->sbk[r_work->cur_bank_no].sect_offset, ee_adrs,
                                r_work->ase_sbk->sbk[r_work->cur_bank_no].size, MODE_NONBLOCK) == -1) {
                        r_work->file_step_no = STEP_ERROR;
                        break;
                    }
                    r_work->cur_ee_adrs = ee_adrs;
                    r_work->file_step_no = 0;
                } else {
                    ee_adrs = ase_cache[cache_no]->adrs;
                    if (Set_Bank(BANK_TYPE_SE, sbk_work[r_work->ase_sbk->sbk[r_work->cur_bank_no].bank_no], (BANK_HEADER *) ee_adrs,
                                r_work->ase_sbk->sbk[r_work->cur_bank_no].bank_no, MODE_NONBLOCK) == -1) {
                        r_work->file_step_no = STEP_ERROR;
                        break;
                    }
                    file_step = Step_Ase_Read;
                    r_work->cur_ee_adrs = ee_adrs;
                    r_work->file_step_no = 1;
                    set_bank_step = Set_Bank_0;
                }
            }
        }
        break;
    }

    case STEP_ERROR:
        r_work->ase_sbk->is_read = FALSE;
        sd_work->ase_bank_kazu--;                          // BUG: Read_AseBank has added all of the actor's banks
        scePrintf("------>ERROR\n");
        return -1;

    case STEP_COMPLETE:
        r_work->ase_sbk->is_read = TRUE;
        scePrintf("----->Complete!\n");
        return 1;
    }
    return 0;
}

/*
================
Step_Zone_Read

The steps 0 to 3 read a zone for Read_Zone, 10 and 11 put it into use for Change_Zone.
================
*/
static int Step_Zone_Read(void)
{
    switch (r_work->zone_step_no) {
    case 0:                                                // the music
        if (!fCdBusy) {
            int zone_no = r_work->cur_zone_no;

            if (File_Read(NULL, sys_dt->z_dt[zone_no].qgp_sect_offset, QGP_ADRS, QGP_SIZE, MODE_NONBLOCK) == -1) {
                r_work->zone_step_no = STEP_ERROR;
                break;
            }
            fCdBusy = TRUE;
            r_work->zone_step_no = 1;
        }
        break;

    case 1:                                                // its instruments
        if (IsReadEnd()) {
            int zone_no = r_work->cur_zone_no;

            if (File_Read(NULL, sys_dt->z_dt[zone_no].qbk_sect_offset, QBK_ADRS, sys_dt->z_dt[zone_no].qbk_size, MODE_NONBLOCK) == -1) {
                r_work->zone_step_no = STEP_ERROR;
                break;
            }
            r_work->zone_step_no = 2;
        }
        break;

    case 2:                                                // the recordings
        if (IsReadEnd()) {
            if (File_Read2(r_work->cur_zone_no, MODE_NONBLOCK) == -1) {
                r_work->zone_step_no = STEP_ERROR;
                break;
            }
            r_work->zone_step_no = 3;
        }
        break;

    case 3:
        if (IsReadEnd()) {
            r_work->zone_step_no = STEP_COMPLETE;
        }
        break;

    case 10:
        if (!fCdBusy) {
            Set_Bank(BANK_TYPE_SEQ, seq_bank, (BANK_HEADER *) QBK_ADRS, BANK_SEQ, MODE_NONBLOCK);
            set_bank_step = Set_Bank_0;
            fCdBusy = TRUE;
            r_work->zone_step_no = 11;
        }
        break;

    case 11: {
        int ret;

        ret = (*set_bank_step)();
        if (ret == -1) {
            set_bank_step = NULL;
            r_work->zone_step_no = STEP_ERROR;
        } else if (ret == 1) {
            r_work->zone_step_no = STEP_COMPLETE;
        }
        break;
    }

    case STEP_ERROR:
        scePrintf("<SD:Step_Zone_Read> ERROR zone_step_no(%d)\n", r_work->zone_step_no);
        Emo_PauseOff(EMO_PAUSE_ZONE);
        return -1;

    case STEP_COMPLETE:
        if (r_work->zone_step_type == 0) {
            sd_work->zone_buf_no = r_work->cur_zone_no;
            scePrintf("<SD:Read_Zone> Complete!\n");
        } else {
            sd_work->zone_no = r_work->cur_zone_no;
            gRpcHD->code = sd_work->zone_no;
            IOP_Call(0x1000007, 0);
            scePrintf("<SD:Change_Zone> Complete!\n");
        }
        Emo_PauseOff(EMO_PAUSE_ZONE);
        return 1;
    }
    return 0;
}

/*
================
SetQGP

Sends the zone's music to the I/O processor.
================
*/
int SetQGP(int pDstAdrs, int pSrcAdrs, int pSize)
{
    if (sceSdTransToIOP((void *) pSrcAdrs, pDstAdrs, pSize, 1) == -1) {
        scePrintf("<SD:SetQGP> ERROR In sceSdTransToIOP()\n");
        return -1;
    }
    IOP_Call(0x3000004, 0);
    return 0;
}

/*
================
Set_Bank

Puts a bank that lies in main memory at pSrcBankHD into its place. pDstBank gets a copy of its table, the
I/O processor the head, the sound chip the body. The body goes through a buffer of the I/O processor, so
it takes several steps: with MODE_NONBLOCK the caller has to go on with Set_Bank_0. Returns 1 when all is
done, 0 when that is left, -1 after an error.
================
*/
int Set_Bank(int pBankType, void *pDstBank, BANK_HEADER *pSrcBankHD, int pBankNo, int pMode)
{
    int size;
    SET_BANK_WORK *work = &gSBWork;

    work->bank_type = pBankType;
    work->src_hd = pSrcBankHD;
    work->bank_no = pBankNo;
    if (pBankType == BANK_TYPE_SE) {
        work->dst_se_bank = pDstBank;
        size = sizeof(SBK_WORK);
    } else {
        work->dst_seq_bank = pDstBank;
        size = sizeof(SEQ_BANK);
    }
    memcpy(pDstBank, pSrcBankHD, size);

    work->hd_adrs = (int) pSrcBankHD + size;
    if (sceSdTransToIOP((void *) work->hd_adrs, sd_work->iop_info.hd_adrs[work->bank_no], work->src_hd->hd_size, 1) == -1) {
        scePrintf("<SD:Set_Bank> ERROR In sceSdTransToIOP(.hd)\n");
        return -1;
    }
    work->bd_adrs = work->hd_adrs + work->src_hd->hd_size;
    work->trans_size = 0;

    if (pMode == MODE_BLOCK) {
        while (work->trans_size < work->src_hd->bd_size) {
            int trans_size;

            if (work->src_hd->bd_size - work->trans_size < TRANS_SIZE) {
                trans_size = work->src_hd->bd_size - work->trans_size;
            } else {
                trans_size = TRANS_SIZE;
            }
            if (sceSdTransToIOP((void *) (work->bd_adrs + work->trans_size), sd_work->iop_info.bd_buf_adrs, trans_size, 1) == -1) {
                scePrintf("<SD:Set_Bank_0> ERROR In sceSdTransToIOP(.bd)\n");
                return -1;
            }
            TransSPU(sd_work->iop_info.bd_buf_adrs, sd_work->spu_bank_adrs[work->bank_no] + work->trans_size, trans_size);
            do {
                IOP_Call(0x1000003, 0);
            } while (gRpcHD->opt0 != 1);
            work->trans_size += trans_size;
        }
        RecognizeHD(work->bank_no, sd_work->spu_bank_adrs[work->bank_no], sd_work->iop_info.hd_adrs[work->bank_no]);
        set_bank_step = NULL;
        return 1;
    }
    return 0;
}

/*
================
Set_Bank_0

Sends the next part of a body on its way, or, after the last one, tells the I/O processor to use the bank.
================
*/
static int Set_Bank_0(void)
{
    SET_BANK_WORK *work = &gSBWork;

    if (work->trans_size < work->src_hd->bd_size) {
        int trans_size;

        if (work->src_hd->bd_size - work->trans_size < TRANS_SIZE) {
            trans_size = work->src_hd->bd_size - work->trans_size;
        } else {
            trans_size = TRANS_SIZE;
        }
        if (sceSdTransToIOP((void *) (work->bd_adrs + work->trans_size), sd_work->iop_info.bd_buf_adrs, trans_size, 1) == -1) {
            scePrintf("<SD:Set_Bank_0> ERROR In sceSdTransToIOP(.bd)\n");
            return -1;
        }
        TransSPU(sd_work->iop_info.bd_buf_adrs, sd_work->spu_bank_adrs[work->bank_no] + work->trans_size, trans_size);
        work->trans_size += trans_size;
    } else {
        RecognizeHD(work->bank_no, sd_work->spu_bank_adrs[work->bank_no], sd_work->iop_info.hd_adrs[work->bank_no]);
        set_bank_step = NULL;
        return 1;
    }
    set_bank_step = Set_Bank_1;
    return 0;
}

/*
================
Set_Bank_1

Waits until the part has arrived in the sound chip's memory.
================
*/
static int Set_Bank_1(void)
{
    IOP_Call(0x1000003, 0);
    if (gRpcHD->opt0 == 1) {
        set_bank_step = Set_Bank_0;
    }
    return 0;
}

/*
================
File_Read

Reads from SOUND.BIN: pSectOfs is counted from its start. pName is only for the report of an error. With
MODE_NONBLOCK IsReadEnd says when the data are there.
================
*/
int File_Read(char *pName, u_int pSectOfs, u_int pAdrs, u_int pSize, int pMode)
{
    sceCdRMode mode;
    u_int sect_size;                                       // our name, after File_Read2

    mode.trycount = 0;
    mode.spindlctrl = 1;
    mode.datapattern = 0;
    sect_size = (pSize + 2047) / 2048;

    if (sceCdRead(file_work->start_sect + pSectOfs, sect_size, (void *) pAdrs, &mode) == 0) {
        scePrintf("<SD:File_Read> ERROR In sceCdRead Error(%s)\n", pName);
        return -1;
    }
    if (pMode == MODE_BLOCK) {
        sceCdSync(0);
    }
    return 0;
}

/*
================
File_Read2

Reads the recordings of a zone from SD_MMS.BIN.
================
*/
static int File_Read2(u_int pZoneNo, int pMode)
{
    int sect_size;
    sceCdRMode mode;

    mode.trycount = 0;
    mode.spindlctrl = 1;
    mode.datapattern = 0;
    sect_size = MMS_ZONE_SECT;

    if (sceCdRead(mms_work->start_sect + MMS_COMMON_SECT + pZoneNo * sect_size, sect_size, (void *) MMS_ZONE_ADRS, &mode) == 0) {
        scePrintf("<SD:File_Read2> ERROR In sceCdRead Error\n");
        return -1;
    }
    if (pMode == MODE_BLOCK) {
        sceCdSync(0);
    }
    return 0;
}

/*
================
IsReadEnd
================
*/
static int IsReadEnd(void)
{
    return sceCdSync(1) == 0;
}

/*
================
TransSPU

The I/O processor begins to send a part of its memory to the sound chip.
================
*/
static void TransSPU(int bd_adrs, int spu_adrs, int size)
{
    TRANS_DATA *t_dt;

    t_dt = (TRANS_DATA *) gRpcDT;
    t_dt->bd_adrs = bd_adrs;
    t_dt->spu_adrs = spu_adrs;
    t_dt->size = size;
    IOP_Call(0x1000002, sizeof(TRANS_DATA));
}

/*
================
RecognizeHD

The I/O processor begins to use a bank whose head and body are in their places.
================
*/
static void RecognizeHD(u_int port_no, u_int spu_adrs, u_int hd_adrs)
{
    DATA *dt;

    dt = (DATA *) gRpcDT;
    dt->port_no = port_no;
    dt->spu_adrs = spu_adrs;
    dt->hd_adrs = hd_adrs;
    IOP_Call(0x2000002, sizeof(DATA));
}

/*
================
File_BranchFunc

A remainder: nothing calls it. It reports a transfer that the I/O processor asks for.
================
*/
void File_BranchFunc(u_int pCode, void *pData)
{
    if (pCode == 0x2000001) {
        T_DATA *dt;

        dt = (T_DATA *) ((RPC_CALL_DATA *) pData)->dt;
        scePrintf("iop = %d ee = %d size = %d\n", dt->iop_adrs, dt->ee_adrs, dt->size);
    }
}

/*
================
Debug_Print

Shows in the scripts' global variables how many banks are in use (669), and by which actors (from 700).
================
*/
static void Debug_Print(void)
{
    int i;
    int j;                                                 // our name

    pGameWork->var_array[669].v.i = sd_work->ase_bank_kazu;
    for (i = 0; i < 14; i++) {
        pGameWork->var_array[700 + i].v.i = 0;
    }
    j = 0;
    for (i = 0; i < 256; i++) {
        if (sys_dt->ac_tbl[i].is_read) {
            pGameWork->var_array[700 + j].v.i = i;
            scePrintf("<SD:Debug_Print> -----(%d) read\n", i);
            j++;
        }
    }
}
