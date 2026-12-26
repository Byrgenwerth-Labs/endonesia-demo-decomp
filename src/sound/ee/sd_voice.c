// sd_voice.c -- the actors' voices: while a text is shown, random syllables of the speaker's set follow each other

#include "common.h"

static void Voice_Pitch(u_int pActorNo, u_int pSetNo, int pPitch);
static void Voice_Change(u_int pActorNo, u_int pVoiceNo);
static void Voice_On(void *pPPos, void *pCPos, u_int pActorNo, u_int pTextCode);

#define ACTOR_KAZU 256                // actors in the sound data
#define SE_NO_NONE 1000               // VoiceData.se_no: nothing has been played yet

VoiceData VoiceList[4];

/*
================
Voice_VTask

Called once for every picture. A voice whose wait is over plays its next syllable. The text's number is
the start of the random numbers, so the same text always sounds the same.
================
*/
void Voice_VTask(void)
{
    int i;
    VoiceData *vd;
    u_int rand_v;
    u_int se_no;

    for (i = 0; i < 4; i++) {
        vd = &VoiceList[i];
        if (vd->play) {
            if (vd->on_count <= 0) {
                if (vd->se_no != SE_NO_NONE) {
                    SE_Off(vd->code.code);
                }
                srand(vd->text_code++);
                rand_v = rand();

                se_no = rand_v % vd->vp->kazu + vd->vp->start_no;
                if (vd->se_no == se_no) {
                    // BUG: se_no counts from start_no, but the test and the 0 are for one that counts from 0
                    if (se_no >= vd->vp->kazu - 1) {
                        se_no = 0;
                    } else {
                        se_no++;
                    }
                }
                vd->se_no = se_no;
                vd->code.F.se_no = se_no;

                SE_OnEx(vd->p_pos, vd->c_pos, vd->code.code, 100, vd->vp->pitch);
                vd->on_count = vd->vp->min_wait + rand_v % (vd->vp->max_wait - vd->vp->min_wait);
            } else {
                vd->on_count--;
            }
        }
    }
}

/*
================
Voice_Branch

The part of SD_Call for the codes 0x3nn. The sender is the actor who speaks.
================
*/
int Voice_Branch(u_int pFuncCode)
{
    switch (pFuncCode) {
    case SD_VOICE_ON:
        if (gSender->se_dat_no == 0) {
            break;
        }
        Voice_On(pGameWork->pactPlayer->pos, gSender->pos, gSender->se_dat_no, SDCD[0]);
        break;
    case SD_VOICE_OFF:
        if (gSender->se_dat_no == 0) {
            break;
        }
        Voice_Off(gSender->se_dat_no);
        break;
    case 0x30303:
        Voice_Pitch(SDCD[0], SDCD[1], SDCD[2]);
        break;
    case 0x20304:
        Voice_Change(SDCD[0], SDCD[1]);
        break;
    default:
        scePrintf("<Voice_Branch(0x%08x)> ERROR Unknown FuncCode\n", pFuncCode);
        break;
    }
    return 0;
}

/*
================
Voice_Pitch

pPitch goes from -64 to 63.
================
*/
static void Voice_Pitch(u_int pActorNo, u_int pSetNo, int pPitch)
{
    VOICE_PARAM *vp;

    if (pActorNo >= ACTOR_KAZU) {
        scePrintf("<Voice_Pitch(%d, %d, %d)> ERROR Illegal Actor No\n", pActorNo, pSetNo, pPitch);
        return;
    }
    if (pSetNo >= 2) {
        scePrintf("<Voice_Pitch(%d, %d, %d)> ERROR Illegal Set No\n", pActorNo, pSetNo, pPitch);
        return;
    }
    if (pPitch < -64 || pPitch > 63) {
        scePrintf("<Voice_Pitch(%d, %d, %d)> ERROR Illegal Pitch\n", pActorNo, pSetNo, pPitch);
        return;
    }
    vp = &sys_dt->actor_voice[pActorNo][pSetNo];
    if (vp->kazu == 0) {
        scePrintf("<Voice_Pitch(%d, %d, %d)> ERROR Not Voice Set\n", pActorNo, pSetNo, pPitch);
        return;
    }
    vp->pitch = pPitch;
}

/*
================
Voice_Change

Chooses which of its two sets of syllables an actor speaks with.
================
*/
static void Voice_Change(u_int pActorNo, u_int pVoiceNo)
{
    if (pActorNo >= ACTOR_KAZU) {
        scePrintf("<Voice_Change(%d, %d)> ERROR Illegal Actor No\n", pActorNo, pVoiceNo);
        return;
    }
    if (pVoiceNo >= 2) {
        scePrintf("<Voice_Change(%d, %d)> ERROR Illegal VoiceNo No\n", pActorNo, pVoiceNo);
        return;
    }
    sys_dt->ac_tbl[pActorNo].select_voice = pVoiceNo;
}

/*
================
Voice_On

Gives the actor one of the four voices, if one is free and its sounds have been read. pPPos is where the
listener stands, pCPos where the actor does; both are followed while the voice speaks.
================
*/
static void Voice_On(void *pPPos, void *pCPos, u_int pActorNo, u_int pTextCode)
{
    int i;
    VoiceData *vd;                                         // our name
    int select_voice;

    if (pActorNo >= ACTOR_KAZU) {
        scePrintf("<Voice_On(%d)> ERROR Illegal Actor No\n", pActorNo);
        return;
    }
    if (!sys_dt->ac_tbl[pActorNo].is_read) {
        return;
    }
    if (sys_dt->ac_tbl[pActorNo].voice_kazu == 0) {
        scePrintf("<Voice_On> ERROR Not voice set\n");
        return;
    }
    select_voice = sys_dt->ac_tbl[pActorNo].select_voice;

    for (i = 0; i < 4; i++) {
        vd = &VoiceList[i];
        if (!vd->play) {
            vd->play = TRUE;
            vd->text_code = pTextCode;
            vd->vp = &sys_dt->actor_voice[pActorNo][select_voice];
            vd->code.F.type = 0;
            vd->code.F.sbk_no = vd->vp->sbk_no;
            vd->code.F.actor_no = pActorNo;
            vd->p_pos = pPPos;
            vd->c_pos = pCPos;
            vd->on_count = 0;
            vd->se_no = SE_NO_NONE;
            return;
        }
    }
}

/*
================
Voice_Off
================
*/
void Voice_Off(u_int pActorNo)
{
    int i;

    if (pActorNo >= ACTOR_KAZU) {
        scePrintf("<Voice_Off(%d)> ERROR Illegal Actor No\n", pActorNo);
        return;
    }
    for (i = 0; i < 4; i++) {
        if (VoiceList[i].play && VoiceList[i].code.F.actor_no == pActorNo) {
            VoiceList[i].play = FALSE;
            VoiceList[i].text_code = 0;
            VoiceList[i].on_count = 0;
        }
    }
}

/*
================
Voice_Init
================
*/
void Voice_Init(void)
{
    int i;

    for (i = 0; i < 4; i++) {
        VoiceList[i].play = FALSE;
        VoiceList[i].text_code = 0;
        VoiceList[i].on_count = 0;
    }
}

/*
================
Voice_Reset
================
*/
void Voice_Reset(void)
{
    int i;

    for (i = 0; i < 4; i++) {
        VoiceList[i].play = FALSE;
        VoiceList[i].text_code = 0;
        VoiceList[i].on_count = 0;
    }
}
