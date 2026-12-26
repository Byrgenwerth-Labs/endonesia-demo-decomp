// sd_se.c -- sound effects: they come from a place in the world, follow it, repeat and fade

#include "common.h"

static void FixOnEx(u_int pCode, int pExp, int pPan, int pPitch);
static void FootStep(int pGridId);
static void SetFootStep(u_int pActorNo, u_int pFootNo);
static void SetParam(u_int pCode, u_int pRange, u_char pMaxvol, u_char pMinvol);
static void SetParamAll(u_int pActorNo, u_int pRange, u_char pMaxvol, u_char pMinvol);
static void Fade(u_int pCode, int pStartExp, int pEndExp, int pTime);
static void AfterExp(u_int pCode, int pExp);
static void AfterPitch(u_int pCode, int pPb);
static int AddLoop(u_int pCode, void *pPos);
static void DelLoop(u_int pCode);
static void LoopTask(u_int pCode, void *pPos);

#define ACTOR_KAZU 256            // actors in the sound data
#define FADE_KAZU 2               // sounds that can fade at the same time
#define LOOP_KAZU 10              // sounds that can go on at the same time
#define FOOT_KAZU 4               // foot_no: kinds of feet
#define FOOT_AMIGO 3

static FADE_DATA FD[FADE_KAZU];
static LOOP_DATA Loop_Tbl[LOOP_KAZU];
static int Loop_Kazu;
static u_int sd_foot_no[FOOT_KAZU][10];                // the sound of a step, by foot_no and kind of ground

/*
================
SE_Branch

The part of SD_Call for the codes 0x1nn.
================
*/
int SE_Branch(u_int pFuncCode)
{
    switch (pFuncCode) {
    case SD_FOOTSTEP:
        FootStep(SDCD[0]);
        break;
    case 0x2010F:
        AfterExp(SDCD[0], SDCD[1]);
        break;
    case SD_SE_OFF:
        SE_Off(SDCD[0]);
        break;
    case SD_SE_FIXON:
        SE_FixOn(SDCD[0]);
        break;
    case SD_SE_FIXON_EX:
        FixOnEx(SDCD[0], SDCD[1], SDCD[2], SDCD[3]);
        break;
    case 0x10105:
        SE_On(pGameWork->pactPlayer->pos, gSender->pos, SDCD[0]);
        break;
    case 0x30106:
        SE_OnEx(pGameWork->pactPlayer->pos, gSender->pos, SDCD[0], SDCD[1], SDCD[2]);
        break;
    case 0x40102:
        Fade(SDCD[0], SDCD[1], SDCD[2], SDCD[3]);
        break;
    case 0x40108:
        SetParam(SDCD[0], SDCD[1], SDCD[2], SDCD[3]);
        break;
    case 0x00109:
        SE_AllOff();
        break;
    case 0x2010A:
        AfterPitch(SDCD[0], SDCD[1]);
        break;
    case 0x4010B:
        SetParamAll(SDCD[0], SDCD[1], SDCD[2], SDCD[3]);
        break;
    case 0x2010E:
        SetFootStep(SDCD[0], SDCD[1]);
        break;
    case 0x1010C:
        gRpcHD->code = SDCD[0];
        IOP_Call(0x4000006, 0);
        break;
    case 0x0010D:
        IOP_Call(0x4000007, 0);
        break;
    default:
        scePrintf("<SE_Branch(0x%08x)> ERROR . Unknown FuncCode\n", pFuncCode);
        break;
    }
    return 0;
}

/*
================
SE_VTask

Called once for every picture. Goes on with the sounds that fade, and moves those that go on to where
their place is now.
================
*/
void SE_VTask(void)
{
    int i;

    for (i = 0; i < FADE_KAZU; i++) {
        if (FD[i].flag) {
            FADE_DATA *fd = &FD[i];                        // our name

            if (fd->timer <= 0) {
                fd->flag = FALSE;
            } else {
                fd->exp += fd->variant;
                AfterExp(fd->code, fd->exp);
                fd->timer--;
            }
        }
    }
    for (i = 0; i < LOOP_KAZU; i++) {
        if (Loop_Tbl[i].code) {
            LoopTask(Loop_Tbl[i].code, Loop_Tbl[i].pos);
        }
    }
}

/*
================
SE_Off

Stops a sound effect and removes it from the list of looping sounds if it repeats.
================
*/
void SE_Off(u_int pCode)
{
    SE_PARAM *sep;
    int port;
    NOTE_DATA *dt = (NOTE_DATA *) gRpcDT;

    sep = GetSEParam(pCode);
    if (sep->loop) {
        DelLoop(pCode);
    }
    port = GetSEPort(pCode);
    if (port < 0) {
        return;
    }

    dt->port = port;
    dt->prog = sep->prog;
    dt->midi = sep->prog;
    dt->note = sep->note;
    dt->id = pCode;
    IOP_Call(0x4000002, sizeof(NOTE_DATA));
}

/*
================
SE_FixOn

Plays a sound effect in the middle at full volume with no pitch shift.
================
*/
void SE_FixOn(u_int pCode)
{
    SE_PARAM *sep;
    NOTE_DATA *dt = (NOTE_DATA *) gRpcDT;
    int port;

    port = GetSEPort(pCode);
    if (port < 0) {
        return;
    }
    sep = GetSEParam(pCode);
    if (!sep) {
        return;
    }

    dt->port = port;
    dt->prog = sep->prog;
    dt->midi = sep->prog;
    dt->note = sep->note;
    dt->velo = sep->velo;
    dt->pan = 64;
    dt->pbm = 64;
    dt->pbl = 0;
    dt->exp = 127;
    dt->id = pCode;
    IOP_Call(0x4000001, sizeof(NOTE_DATA));
}

/*
================
FixOnEx

Plays a sound effect with fixed volume, side and pitch rather than from a position in the world.
pPan and pPitch are signed offsets from the centre 64.
================
*/
static void FixOnEx(u_int pCode, int pExp, int pPan, int pPitch)
{
    SE_PARAM *sep;
    NOTE_DATA *dt = (NOTE_DATA *) gRpcDT;
    int port;

    port = GetSEPort(pCode);
    if (port < 0) {
        return;
    }
    sep = GetSEParam(pCode);
    if (!sep) {
        return;
    }

    dt->port = port;
    dt->prog = sep->prog;
    dt->midi = sep->prog;
    dt->note = sep->note;
    dt->velo = sep->velo;
    dt->pan = pPan + 64;
    dt->pbm = pPitch + 64;
    dt->pbl = 0;
    dt->exp = pExp;
    dt->id = pCode;
    IOP_Call(0x4000001, sizeof(NOTE_DATA));
}

/*
================
SE_On

Plays a sound effect at pCPos for a listener at pPPos, both positions in the world. A looping sound
is registered so LoopTask keeps updating it; a non-looping sound out of range is skipped.
================
*/
void SE_On(void *pPPos, void *pCPos, u_int pCode)
{
    SE_PARAM *sep;
    static SE_CALC_PARAM se_param;
    int port;
    NOTE_DATA *dt = (NOTE_DATA *) gRpcDT;

    port = GetSEPort(pCode);
    if (port < 0) {
        return;
    }
    sep = GetSEParam(pCode);
    if (!sep) {
        return;
    }
    if (GetExpPan(sep, pPPos, pCPos, &se_param) == -1) {
        return;
    }
    if (sep->loop) {
        if (AddLoop(pCode, pCPos) == -1) {
            scePrintf("<SE_On(0x%08x)> ERROR In AddLoop()\n", pCode);
            return;
        }
    } else {
        if (se_param.exp <= 0) {
            return;
        }
    }

    dt->port = port;
    dt->prog = sep->prog;
    dt->midi = sep->prog;
    dt->note = sep->note;
    dt->velo = sep->velo;
    dt->pan = se_param.pan + 64;
    dt->pbm = 64;
    dt->pbl = 0;
    dt->exp = se_param.exp;
    dt->id = pCode;
    IOP_Call(0x4000001, sizeof(NOTE_DATA));
}

/*
================
SE_OnEx

Plays a sound effect at pCPos for a listener at pPPos, scaling its volume by pVolSens percent and
shifting its pitch by pPitch from the centre 64. Does not register looping sounds.
================
*/
void SE_OnEx(void *pPPos, void *pCPos, u_int pCode, u_int pVolSens, int pPitch)
{
    SE_PARAM *sep;
    static SE_CALC_PARAM se_param;
    int port;
    float _exp;
    float _vol_sens;
    NOTE_DATA *dt = (NOTE_DATA *) gRpcDT;

    port = GetSEPort(pCode);
    if (port < 0) {
        return;
    }
    sep = GetSEParam(pCode);
    if (!sep) {
        return;
    }
    if (GetExpPan(sep, pPPos, pCPos, &se_param) == -1) {
        return;
    }
    if (se_param.exp <= 0) {
        return;
    }

    dt->port = port;
    dt->prog = sep->prog;
    dt->midi = sep->prog;
    dt->note = sep->note;
    dt->velo = sep->velo;
    dt->pan = se_param.pan + 64;
    dt->pbm = pPitch + 64;
    dt->pbl = 0;
    _vol_sens = pVolSens / 100.0f;
    _exp = se_param.exp * _vol_sens;
    dt->exp = _exp;
    dt->id = pCode;
    IOP_Call(0x4000001, sizeof(NOTE_DATA));
}

/*
================
FootStep

A step of the sender. The second byte of pGridId is the kind of ground, 1 to 8; the first says whose feet:
0 those of the actor, 1 those of an amigo (guess: a companion), which has a row of its own. The player's own
steps are heard in the middle, with changing volume; those of others from where they are.
================
*/
static void FootStep(int pGridId)
{
    int exp;
    int pitch;
    u_short amigo_id;
    u_short id;

    amigo_id = pGridId & 0xFF;
    id = (pGridId >> 8) & 0xFF;

    if (id < 1 || id > 8) {
        return;
    }
    exp = rand() % 80 + 40;
    pitch = rand() % 12 - 6;
    if (gSender->id == 0) {
        FixOnEx(sd_foot_no[0][id], exp, 0, pitch);
    } else {
        u_int actor_no;
        u_int foot_no;

        actor_no = gSender->se_dat_no;
        if (actor_no > ACTOR_KAZU) {                       // BUG: lets 256 through, one more than there are
            return;
        }
        if (amigo_id == 0) {
            foot_no = sys_dt->ac_tbl[actor_no].foot_no;
            if (foot_no >= FOOT_KAZU) {
                return;
            }
        } else if (amigo_id == 1) {
            foot_no = FOOT_AMIGO;
        } else {
            return;
        }
        SE_OnEx(pGameWork->pactPlayer->pos, gSender->pos, sd_foot_no[foot_no][id], 100, pitch);
    }
}

/*
================
SetFootStep
================
*/
static void SetFootStep(u_int pActorNo, u_int pFootNo)
{
    if (pActorNo > ACTOR_KAZU) {                           // BUG: lets 256 through, one more than there are
        return;
    }
    if (pFootNo >= FOOT_KAZU) {
        return;
    }
    sys_dt->ac_tbl[pActorNo].foot_no = pFootNo;
}

/*
================
SetParam

Sets how far a sound is heard, and how loud it is there and at its place.
================
*/
static void SetParam(u_int pCode, u_int pRange, u_char pMaxvol, u_char pMinvol)
{
    SE_PARAM *sep = GetSEParam(pCode);

    if (pRange < 0x1000) {
        sep->range = pRange;
    } else {
        sep->range = 0xFFF;
    }
    if (pMinvol < 127) {
        sep->minvol = pMinvol;
    } else {
        sep->minvol = 126;
    }
    if (pMaxvol < 128) {
        sep->maxvol = pMaxvol;
    } else {
        sep->maxvol = 127;
    }
}

/*
================
SetParamAll

SetParam for all sounds of an actor.
================
*/
static void SetParamAll(u_int pActorNo, u_int pRange, u_char pMaxvol, u_char pMinvol)
{
    int i;
    SE_PARAM *sep;
    u_char maxvol;
    u_char minvol;
    u_short range;

    if (pRange < 0x1000) {
        range = pRange;
    } else {
        range = 0xFFF;
    }
    if (pMinvol < 127) {
        minvol = pMinvol;
    } else {
        minvol = 126;
    }
    if (pMaxvol < 128) {
        maxvol = pMaxvol;
    } else {
        maxvol = 127;
    }

    for (i = 0; i < sys_dt->ac_tbl[pActorNo].se_kazu; i++) {
        sep = &sys_dt->actor_se[pActorNo][i];
        sep->range = range;
        sep->minvol = minvol;
        sep->maxvol = maxvol;
    }
}

/*
================
Fade

Changes the volume of a sound that is playing evenly within pTime pictures. SE_VTask does it. When two
already fade, nothing happens.
================
*/
static void Fade(u_int pCode, int pStartExp, int pEndExp, int pTime)
{
    int i;                                                 // our name
    float val;

    scePrintf("<SD:Fade> code(%d) start_exp(%d) end_exp(%d) time(%d)\n", pCode, pStartExp, pEndExp, pTime);

    for (i = 0; i < FADE_KAZU; i++) {
        if (!FD[i].flag) {
            FADE_DATA *fd = &FD[i];                        // our name

            fd->code = pCode;
            fd->timer = pTime;
            fd->flag = TRUE;
            fd->exp = pStartExp;
            if (pStartExp > pEndExp) {                     // both ways do the same
                val = pEndExp - pStartExp;
                fd->variant = val / pTime;
            } else {
                val = pEndExp - pStartExp;
                fd->variant = val / pTime;
            }
            break;
        }
    }
}

/*
================
AfterExp

Changes the volume of a sound effect that is already playing.
================
*/
static void AfterExp(u_int pCode, int pExp)
{
    SE_PARAM *sep;
    int port;
    NOTE_DATA *dt = (NOTE_DATA *) gRpcDT;

    port = GetSEPort(pCode);
    if (port < 0) {
        scePrintf("<AfterExp(0x%08x)> ERROR In GetSEPort()\n", pCode);
        return;
    }
    sep = GetSEParam(pCode);
    if (!sep) {
        scePrintf("<AfterExp(0x%08x)> Error In GetSEParam()\n", pCode);
        return;
    }

    dt->port = port;
    dt->prog = sep->prog;
    dt->midi = sep->prog;
    dt->note = sep->note;
    dt->id = pCode;
    dt->exp = pExp;
    IOP_Call(0x4000005, sizeof(NOTE_DATA));
}

/*
================
SE_PortOff

Stops all sounds of a port, which is a bank.
================
*/
void SE_PortOff(u_int pPortNo)
{
    if (pPortNo < 16) {
        gRpcHD->code = pPortNo;
        IOP_Call(0x2000003, 0);
    }
}

/*
================
SE_AllOff
================
*/
void SE_AllOff(void)
{
    int i;

    for (i = 0; i < 16; i++) {
        SE_PortOff(i);
    }
}

/*
================
AfterPitch

Changes the pitch bend of a sound effect that is already playing. pPb is a signed offset from the
centre 64.
================
*/
static void AfterPitch(u_int pCode, int pPb)
{
    SE_PARAM *sep;
    int port;
    NOTE_DATA *dt = (NOTE_DATA *) gRpcDT;

    port = GetSEPort(pCode);
    if (port < 0) {
        scePrintf("<SD:SE_AfterPitch> Error: GetSEPort()\n");
        return;
    }
    sep = GetSEParam(pCode);
    if (!sep) {
        scePrintf("<SD:SE_AfterPitch> Error: GetSEParam()\n");
        return;
    }

    dt->port = port;
    dt->prog = sep->prog;
    dt->midi = sep->prog;
    dt->note = sep->note;
    dt->id = pCode;
    dt->pbl = 0;
    dt->pbm = pPb + 64;
    IOP_Call(0x4000004, sizeof(NOTE_DATA));
}

/*
================
SD_SE_FixOn_Port

The same as SE_FixOn_Port in sd_util.c.
================
*/
void SD_SE_FixOn_Port(int pPort, u_int pCode, int pVelo)
{
    SE_TABLE *set;
    NOTE_DATA *dt = (NOTE_DATA *) gRpcDT;
    SE_CODE code;                                          // our name

    code.code = 0;
    code.F.split_no = pCode;

    set = GetSETable(pPort, code.code);
    if (!set) {
        scePrintf("<SD:SD_SE_FixOn> ERROR In GetSETable()\n");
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

/*
================
AddLoop

From now on SE_VTask moves the sound with pPos. Returns -1 if there are too many already.
================
*/
static int AddLoop(u_int pCode, void *pPos)
{
    int i;

    if (Loop_Kazu + 1 > LOOP_KAZU) {
        return -1;
    }
    for (i = 0; i < LOOP_KAZU; i++) {
        if (Loop_Tbl[i].code == 0) {
            Loop_Tbl[i].code = pCode;
            Loop_Tbl[i].pos = pPos;
            Loop_Kazu++;
            break;
        }
    }
    return 0;
}

/*
================
DelLoop
================
*/
static void DelLoop(u_int pCode)
{
    int i;

    for (i = 0; i < LOOP_KAZU; i++) {
        if (Loop_Tbl[i].code == pCode) {
            Loop_Tbl[i].code = 0;
            Loop_Kazu--;
            break;
        }
    }
}

/*
================
SE_DelLoop_FromAseNo

Should take the sounds of an actor out of the list, when its bank is released.
================
*/
void SE_DelLoop_FromAseNo(u_int pAseNo)
{
    int i;                                                 // our name

    for (i = 0; i < LOOP_KAZU; i++) {
        // BUG: the right side is always 0; guess: meant was << 8, the actor's number in the code. So it takes out
        // the sounds of actor 0 and the common ones instead, and counts the free entries down as well.
        // How the original spells the 0 is a guess, too: `(u_char) pAseNo >> 8` and `((pAseNo & 0xFF) >> 8) & 0xFF`
        // give the same code
        if ((Loop_Tbl[i].code & 0xFF00) == ((pAseNo & 0xFF) >> 8)) {
            Loop_Tbl[i].code = 0;
            Loop_Kazu--;
        }
    }
}

/*
================
LoopTask

Updates the volume and side of one looping sound effect at pPos from where the player now stands.
================
*/
static void LoopTask(u_int pCode, void *pPos)
{
    SE_PARAM *sep;
    static SE_CALC_PARAM se_param;
    int port;
    NOTE_DATA *dt = (NOTE_DATA *) gRpcDT;

    port = GetSEPort(pCode);
    if (port < 0) {
        return;
    }
    sep = GetSEParam(pCode);
    if (!sep) {
        return;
    }
    if (GetExpPan(sep, pGameWork->pactPlayer->pos, pPos, &se_param) == -1) {
        scePrintf("<SD:LoopTask> ERROR In GetExpPan()\n");
        return;
    }

    dt->port = port;
    dt->prog = sep->prog;
    dt->midi = sep->prog;
    dt->note = sep->note;
    dt->id = pCode;
    dt->exp = se_param.exp;
    dt->pan = se_param.pan + 64;
    IOP_Call(0x4000005, sizeof(NOTE_DATA));
    IOP_Call(0x4000003, sizeof(NOTE_DATA));
}

/*
================
SE_Init

Forgets all sounds that fade or go on, and sets the table of the steps: a sound for each foot_no and each
kind of ground.
================
*/
void SE_Init(void)
{
    int i;

    for (i = 0; i < FADE_KAZU; i++) {
        FD[i].flag = FALSE;
    }
    Loop_Kazu = 0;
    for (i = 0; i < LOOP_KAZU; i++) {
        Loop_Tbl[i].code = 0;
    }

    sd_foot_no[0][0] = 0x20000006;
    sd_foot_no[0][1] = 0x20000001;
    sd_foot_no[0][2] = 0x20000002;
    sd_foot_no[0][3] = 0x20000003;
    sd_foot_no[0][4] = 0x20000004;
    sd_foot_no[0][5] = 0x20000005;
    sd_foot_no[0][6] = 0x20000006;
    sd_foot_no[0][7] = 0x20000007;
    sd_foot_no[0][8] = 0x20000008;
    sd_foot_no[0][9] = 0x20000011;

    sd_foot_no[1][0] = 0x20000009;
    sd_foot_no[1][1] = 0x20000009;
    sd_foot_no[1][2] = 0x20000009;
    sd_foot_no[1][3] = 0x2000000A;
    sd_foot_no[1][4] = 0x2000000B;
    sd_foot_no[1][5] = 0x2000000C;
    sd_foot_no[1][6] = 0x20000006;
    sd_foot_no[1][7] = 0x2000000D;
    sd_foot_no[1][8] = 0x2000000E;
    sd_foot_no[1][9] = 0x20000011;

    sd_foot_no[2][0] = 0x2000000F;
    sd_foot_no[2][1] = 0x2000000F;
    sd_foot_no[2][2] = 0x2000000F;
    sd_foot_no[2][3] = 0x20000012;
    sd_foot_no[2][4] = 0x20000010;
    sd_foot_no[2][5] = 0x20000013;
    sd_foot_no[2][6] = 0x20000011;
    sd_foot_no[2][7] = 0x20000014;
    sd_foot_no[2][8] = 0x20000015;
    sd_foot_no[2][9] = 0x20000011;

    sd_foot_no[3][0] = 0x01022611;                         // on every ground the same sound of actor 38 (0x26)
    sd_foot_no[3][1] = 0x01022611;
    sd_foot_no[3][2] = 0x01022611;
    sd_foot_no[3][3] = 0x01022611;
    sd_foot_no[3][4] = 0x01022611;
    sd_foot_no[3][5] = 0x01022611;
    sd_foot_no[3][6] = 0x01022611;
    sd_foot_no[3][7] = 0x01022611;
    sd_foot_no[3][8] = 0x01022611;
    sd_foot_no[3][9] = 0x01022611;
}
