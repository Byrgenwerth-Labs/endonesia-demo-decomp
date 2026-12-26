// sd_util.c -- the tables of the sound effects, and how loud and from which side one is heard

#include "common.h"

/*
================
GetSETable

The entry in the bank's own table, or NULL. pCode has its number as split_no.
================
*/
SE_TABLE *GetSETable(int pPort, u_int pCode)
{
    static SE_CODE SeCode;

    SeCode.code = pCode;

    if (sbk_work[pPort]->hd.split_kazu < SeCode.F.split_no + 1) {
        return NULL;
    }
    return &sbk_work[pPort]->se[SeCode.F.split_no];
}

/*
================
GetSEParam
================
*/
SE_PARAM *GetSEParam(u_int pCode)
{
    static SE_CODE SeCode;

    SeCode.code = pCode;

    if (SeCode.F.type == 1) {
        return &sys_dt->j_se[SeCode.F.se_no];
    }
    if (SeCode.F.type == 2) {
        return &sys_dt->z_se[SeCode.F.se_no];
    }
    return &sys_dt->actor_se[SeCode.F.actor_no][SeCode.F.se_no];
}

/*
================
GetSEPort

The bank, and so the port, that has the sound. Negative when it isn't there: -1 the actor's banks
haven't been read, -2 the actor has no such bank.
================
*/
int GetSEPort(u_int pCode)
{
    static SE_CODE SeCode;
    int port;

    SeCode.code = pCode;

    if (SeCode.F.type == 1) {
        port = BANK_JSE;
    } else if (SeCode.F.type == 2) {
        port = BANK_ZSE;
    } else {
        int actor_no = SeCode.F.actor_no;
        int sbk_no = SeCode.F.sbk_no;

        if (!sys_dt->ac_tbl[actor_no].is_read) {
            return -1;
        }
        if (sys_dt->ac_tbl[actor_no].sbk_kazu - 1 < sbk_no) {
            scePrintf("<SD:GetSEPort(0x%08x)> ERROR Illegal sbk_no\n", pCode);
            return -2;
        }
        port = sys_dt->ac_tbl[actor_no].sbk[sbk_no].bank_no;
    }
    return port;
}

/*
================
GetExpPan

Volume and side of a sound at pCPos for a listener at pPPos, both a vector. Up to the distance 100 it
moves to the middle. Returns -1 when the sound has no range of volumes.
================
*/
int GetExpPan(SE_PARAM *pSep, void *pPPos, void *pCPos, SE_CALC_PARAM *pParam)
{
    static u_int dist;
    static float ang;

    if (pSep->maxvol <= pSep->minvol) {
        return -1;
    }

    {
        static float x, z;

        x = (int) (((float *) pPPos)[0] - ((float *) pCPos)[0]);
        z = (int) (((float *) pPPos)[2] - ((float *) pCPos)[2]);
        dist = sqrtf(x * x + z * z);
        ang = atan2f(z, x);
        if (ang < 0.0f) {
            ang = 0.0f - ang;
        }
    }

    {
        static float exp_f, pan_f, v_width;

        if (dist == 0) {
            pParam->exp = pSep->maxvol;
            pParam->pan = 0;
        } else if (dist > pSep->range) {
            pParam->exp = 0;
            pParam->pan = 0;
        } else {
            pan_f = ang * 40.74367f;                       // 128 / PI
            pan_f -= 64.0f;
            if (dist < 100) {
                pan_f *= dist / 100.0f;
            }
            pParam->pan = pan_f;

            v_width = pSep->maxvol - pSep->minvol;
            exp_f = (v_width + 1.0f) / (float) pSep->range * (pSep->range - dist);
            pParam->exp = pSep->minvol + ((int) exp_f & 0xFF);
        }
    }
    return 0;
}

/*
================
Get_IOP_Info

Asks the I/O processor's sound program where its buffers are.
================
*/
void Get_IOP_Info(void)
{
    int i;
    IOP_INFO *info;

    IOP_Call(0x1000001, sizeof(IOP_INFO));
    info = (IOP_INFO *) gRpcDT;

    sd_work->iop_info.bd_buf_adrs = info->bd_buf_adrs;
    for (i = 0; i < 17; i++) {
        sd_work->iop_info.hd_adrs[i] = info->hd_adrs[i];
    }
    sd_work->iop_info.qgp_adrs = info->qgp_adrs;
    sd_work->iop_info.zone_dt_adrs = info->zone_dt_adrs;
}

/*
================
SE_Off_Port

Stops a sound of the bank pPort, by its number in the bank's own table.
================
*/
void SE_Off_Port(int pPort, u_int pCode)
{
    SE_TABLE *set;
    NOTE_DATA *dt = (NOTE_DATA *) gRpcDT;
    SE_CODE code;                                          // our name

    code.code = 0;
    code.F.split_no = pCode;

    set = GetSETable(pPort, code.code);
    if (!set) {
        scePrintf("<SE_Off_Port> ERROR In GetSETable()\n");
        return;
    }
    dt->port = pPort;
    dt->prog = set->prog;
    dt->midi = set->prog;
    dt->note = set->note;
    dt->id = pCode;
    IOP_Call(0x4000002, sizeof(NOTE_DATA));
}

/*
================
SE_FixOn_Port

Plays a sound of the bank pPort in the middle and as loud as it gets, by its number in the bank's own
table. pVelo -1 takes the velocity of the table.
================
*/
void SE_FixOn_Port(int pPort, u_int pCode, int pVelo)
{
    SE_TABLE *set;
    NOTE_DATA *dt = (NOTE_DATA *) gRpcDT;
    SE_CODE code;                                          // our name

    code.code = 0;
    code.F.split_no = pCode;

    set = GetSETable(pPort, code.code);
    if (!set) {
        scePrintf("<SE_FixOn_Port> ERROR In GetSETable()\n");
        return;
    }
    dt->port = pPort;
    dt->prog = set->prog;
    dt->midi = set->prog;
    dt->note = set->note;
    if (pVelo == -1) {
        dt->velo = set->velo;
    } else {
        dt->velo = pVelo;
    }
    dt->pan = 64;
    dt->pbm = 64;
    dt->pbl = 0;
    dt->exp = 127;
    dt->id = code.F.split_no;
    IOP_Call(0x4000001, sizeof(NOTE_DATA));
}
