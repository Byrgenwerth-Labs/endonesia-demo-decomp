/*
====================================================================================================

    sd_main.c -- the way into the sound system, and its link to the I/O processor

    The rest of the game talks to the sound through one function, SD_Call. Its code says it all: bits 16
    to 23 are the number of values behind it, bits 8 to 11 the part of the system, the rest a function
    of that part. 0x10103 with one value is the function 3 of the sound effects.

    The I/O processor plays everything. IOP_Call hands it a code of the same kind, whose upper byte is
    the part, and up to 240 bytes of data, which lie at gRpcDT. Both processors use the same buffer:
    what IOP_Call returns lies there, too.

====================================================================================================
*/
#include "common.h"

static void ResetIop(void);
static void LoadModules(void);

SBK_WORK *sbk_work[16];
SEQ_BANK *seq_bank;
SD_WORK *sd_work;
RPC_CALL_HEAD *gRpcHD;
RPC_CALL_DATA *gRpcDT;
int SDCD[8];
ACTOR *gSender;
static RPC_CALL_DATA _gRpcData;
static SBK_WORK _sbk_work[16];
static SD_WORK _sd_work;
static SEQ_BANK _seq_bank;
static sceSifClientData cd;
int gConsol;

/*
================
IOP_Call

Calls the sound program of the I/O processor and waits for it. pSize is the size of the data at gRpcDT.
Returns the buffer with the answer, or NULL.
================
*/
void *IOP_Call(u_int pCode, u_int pSize)
{
    u_int size = pSize + sizeof(RPC_CALL_HEAD);
    int ret;                                               // our name

    if (size > sizeof(RPC_CALL_DATA)) {
        scePrintf("\e[33m<SD:IOP_Call> \e[7mERROR\e[0m PRC Call Data size over\n");
        return NULL;
    }
    _gRpcData.hd.result = 0;
    ret = sceSifCallRpc(&cd, pCode, 0, &_gRpcData, size, &_gRpcData, size, NULL, NULL);
    if (ret < 0) {
        scePrintf("\e[33m<SD:IOP_Call> \e[7mERROR\e[0m\n");
    }
    if (_gRpcData.hd.result != 0) {
        scePrintf("\e[33m<SD:IOP_Call> \e[7mERROR\e[0m Func error\n");
    }
    return &_gRpcData;
}

/*
================
RPC_Init

Waits until the I/O processor's sound program answers.
================
*/
void RPC_Init(void)
{
    int i;

    sceSifInitRpc(0);
    while (TRUE) {
        if (sceSifBindRpc(&cd, 17, 0) < 0) {
            scePrintf("\e[33m<SD:IOP_Call> \e[7mERROR\e[0m bind errr\n");
            return;
        }
        if (cd.serve) {
            break;
        }
        i = 0x10000;
        while (i--) {
            ;
        }
    }
}

/*
================
SD_Init
================
*/
int SD_Init(void)
{
    int i;

    scePrintf("\e[36m<SD_Init>\e[0m\n");
    LoadModules();

    gRpcHD = &_gRpcData.hd;
    gRpcDT = (RPC_CALL_DATA *) _gRpcData.dt;

    sd_work = &_sd_work;
    sd_work->zone_no = 0;
    sd_work->zone_buf_no = 0;
    for (i = 0; i < 16; i++) {
        sbk_work[i] = &_sbk_work[i];
    }
    seq_bank = &_seq_bank;

    RPC_Init();
    Get_IOP_Info();
    File_Init();
    SD_Mms_Init();
    Cds_Init();
    Voice_Init();
    Emo_Init();
    Read_SysData();
    return 0;
}

/*
================
SD_Reset
================
*/
void SD_Reset(void)
{
    scePrintf("\e[36m<SD_Reset>\e[0m\n");
    Emo_Reset();
    Seq_Stop();
    Seq_Reset();
    SE_AllOff();
    Mms_Reset();
    ResetIop();
    sd_work->se_bank_kazu = 0;
    sd_work->seq_bank_kazu = 0;
    sd_work->seq_kazu = 0;
    sd_work->flag = 0;
    sd_work->is_seq_play = FALSE;
    sd_work->ase_read_flag = 0;
    sd_work->ase_bank_kazu = 0;
    File_Reset();
    Voice_Reset();
    SE_Init();
}

/*
================
SD_Call

pSender is the actor from whom the sound comes, where the function needs one. The file's banner explains
pFuncCode.
================
*/
int SD_Call(void *pSender, u_int pFuncCode, ...)
{
    int argc;
    int i;
    int ret;
    va_list marker;

    gSender = pSender;
    argc = (pFuncCode >> 16) & 0xFF;
    va_start(marker, pFuncCode);
    for (i = 0; i < argc; i++) {
        SDCD[i] = va_arg(marker, int);
    }

    ret = 0;
    switch (pFuncCode & 0xFF00) {
    case 0x0500:
        ret = File_Branch(pFuncCode);
        break;
    case 0x0100:
        ret = SE_Branch(pFuncCode);
        break;
    case 0x0200:
        ret = Seq_Branch(pFuncCode);
        break;
    case 0x0300:
        ret = Voice_Branch(pFuncCode);
        break;
    case 0x30000:                                          // never: the bits above 0xFF00 are gone
        break;
    case 0x0400:
        ret = Mms_Branch(pFuncCode);
        break;
    case 0x0600:
        ret = Cds_Branch(pFuncCode);
        break;
    case 0x0F00:
        ret = Sys_Branch(pFuncCode);
        break;
    default:
        scePrintf("\e[33m<SD_Call(0x%08x)> \e[7mERROR\e[0m -- Unknown Code\n", pFuncCode);
        break;
    }
    return ret;
}

/*
================
ResetIop
================
*/
static void ResetIop(void)
{
    IOP_Call(0x1000004, 0);
}

/*
================
SD_Print

Does nothing in this version.
================
*/
void SD_Print(void)
{
}

/*
================
SD_VTask

The work of the whole sound system for one picture.
================
*/
void SD_VTask(void)
{
    File_Step();
    Voice_VTask();
    Seq_VTask();
    Emo_VTask();
    SE_VTask();
    Mms_VTask();
    Cds_VTask();
    FntPrint("ACTOR SE BANK = %d\n", sd_work->ase_bank_kazu);
}

/*
================
LoadModules

Loads the I/O processor's programs for the sound, each one until it works.
================
*/
static void LoadModules(void)
{
    while (sceSifLoadModule("cdrom0:\\ENDNESIA\\MODULES\\LIBSD.IRX;1", 0, NULL) < 0) {
        ;
    }
    while (sceSifLoadModule("cdrom0:\\ENDNESIA\\MODULES\\SDRDRV.IRX;1", 0, NULL) < 0) {
        ;
    }
    while (sceSifLoadModule("cdrom0:\\ENDNESIA\\MODULES\\MODMIDI.IRX;1", 0, NULL) < 0) {
        ;
    }
    while (sceSifLoadModule("cdrom0:\\ENDNESIA\\MODULES\\MODHSYN.IRX;1", 0, NULL) < 0) {
        ;
    }
    while (sceSifLoadModule("cdrom0:\\ENDNESIA\\MODULES\\MODMSIN.IRX;1", 0, NULL) < 0) {
        ;
    }
    while (sceSifLoadModule("cdrom0:\\ENDNESIA\\MODULES\\SD_IMAIN.IRX;1", 0, NULL) < 0) {
        ;
    }
}
