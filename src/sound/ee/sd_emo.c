/*
====================================================================================================

    sd_emo.c -- the music that follows the player's feelings, and the jingles

    A zone has one piece of music with 16 channels. Which of them are heard depends on a level from 0
    to 9, and that comes from two feelings, Life and Manpuku (a full stomach). Suimin (sleep) slows
    the piece down. The tables of the channels are in sd_emodat.c.

    The music is a machine of steps: emo_step is the function for the present one. Emo_VTask calls it
    once for every picture.

====================================================================================================
*/

#include "common.h"

static int Step_StartWait(void);
static int Step_Idle(void);
static int Step_Play(void);
static void Emo_SeqEffect(int pOnOff);
static int Step_Pause(void);
static int Step_FadeOut(void);
static int Step_Wait_Jingle(void);
static int Step_FadeIn(void);
static int IsEmotionChange(void);
static void SetFade(int pStartVol, int pEndVol, int pTime);

#define STEP_OFF 0                // EMO_WORK.step, the number of its function in StepFunc
#define STEP_START_WAIT 1
#define STEP_IDLE 2
#define STEP_WAIT_JINGLE 3
#define STEP_FADE_IN 4
#define STEP_PLAY 5
#define STEP_FADE_OUT 6
#define STEP_PAUSE 7

#define LEVEL_SILENT 9            // gBGM_Level: no channel is heard
#define LIFE_WEAK 10.0f           // up to this much Life the music gets its effect

#define EMO_LEVEL 0x0001          // the result of IsEmotionChange
#define EMO_TEMPO 0x0010
#define EMO_EFFECT_ON 0x0100
#define EMO_EFFECT_OFF 0x1000

static void *StepFunc[8] = {
    NULL,
    Step_StartWait,
    Step_Idle,
    Step_Wait_Jingle,
    Step_FadeIn,
    Step_Play,
    Step_FadeOut,
    Step_Pause
};

// The level of the music, by the levels of Life (0 to 9) and Manpuku (0 to 3)
static u_char gEmoBgmTable[10][4] = {
    { 0 },
    { 0, 1, 1, 1 },
    { 1, 2, 2, 2 },
    { 1, 3, 3, 3 },
    { 2, 4, 4, 4 },
    { 2, 5, 5, 9 },
    { 3, 6, 6, 9 },
    { 3, 7, 7, 9 },
    { 4, 8, 8, 9 },
    { 4, 9, 9, 9 }
};

// The recording that is played when a feeling, by its number, comes up. -1: none
static int gJingleTable[24] = {
    4, 3, -1, 14, 5, 6, 7, 8, 9, 10, 11, -1, -1, 13, -1, 15, -1, -1, 17, 18, 16, 17, 12, 19
};

EMO_WORK *emo_work;
static EMO_WORK _emo_work;
static int (*emo_step)();
static int gLF_Level;
static int gMP_Level;
static int gSM_Level;
static int gBGM_Level;
static int gNext_BGM_Level;
static int gTempo;
static int gNext_Tempo;
static float gLF_OneLevel;
static float gMP_OneLevel;
static float gSM_OneLevel;
static int gFadeCount;
static float gFadeVol;
static float gSeqVol;
static int gNowJinglePlay;

/*
================
Emo_VTask

Called once for every picture. While the world stands still or the message board is open the music
pauses.
================
*/
void Emo_VTask(void)
{
    if (emo_step) {
        if ((*emo_step)() == -1) {
            return;
        }
    }

    if ((emo_work->pause_flag & (1 << EMO_PAUSE_FREEZE)) && (pGameWork->flg & GAME_WORLD_RUNS)) {
        Emo_PauseOff(EMO_PAUSE_FREEZE);
    } else if (!(emo_work->pause_flag & (1 << EMO_PAUSE_FREEZE)) && !(pGameWork->flg & GAME_WORLD_RUNS)) {
        Emo_PauseOn(EMO_PAUSE_FREEZE);
    }
    if ((emo_work->pause_flag & (1 << EMO_PAUSE_BBS)) && !(pGameWork->flg & GAME_BBS)) {
        Emo_PauseOff(EMO_PAUSE_BBS);
    } else if (!(emo_work->pause_flag & (1 << EMO_PAUSE_BBS)) && (pGameWork->flg & GAME_BBS)) {
        Emo_PauseOn(EMO_PAUSE_BBS);
    }
}

/*
================
Emo_Start
================
*/
void Emo_Start(void)
{
    emo_work->step = STEP_START_WAIT;
    emo_step = StepFunc[STEP_START_WAIT];
}

/*
================
Step_StartWait

Waits until the world moves. A step returns -1 when Emo_VTask shall do nothing more for this picture.
================
*/
static int Step_StartWait(void)
{
    if (pGameWork->flg & GAME_WORLD_RUNS) {
        emo_work->step = STEP_IDLE;
        emo_step = StepFunc[STEP_IDLE];
        scePrintf("<SD:Emo:Next Step_Idle>\n");
        return 0;
    }
    return -1;
}

/*
================
Step_Idle

Starts the zone's music as soon as the feelings give it a level that can be heard.
================
*/
static int Step_Idle(void)
{
    if (IsEmotionChange() & EMO_LEVEL) {
        if (gBGM_Level != LEVEL_SILENT) {
            if (Emo_SetSeqCh(sd_work->zone_no, gBGM_Level) != -1) {
                emo_work->bgm_play = TRUE;
                Seq_Play_Emo(0, 70);
                emo_work->step = STEP_PLAY;
                emo_step = StepFunc[STEP_PLAY];
            }
        }
    }
    return 0;
}

/*
================
Step_Play
================
*/
static int Step_Play(void)
{
    unsigned int flag;

    flag = IsEmotionChange();
    if (gBGM_Level == LEVEL_SILENT) {
        SetFade(100, 0, 120);
        emo_work->step = STEP_FADE_OUT;
        emo_step = StepFunc[STEP_FADE_OUT];
    } else if (flag & EMO_LEVEL) {
        Emo_SetSeqCh(sd_work->zone_no, gBGM_Level);
    } else if (flag & EMO_TEMPO) {
        Emo_SetSeqCh(sd_work->zone_no, gBGM_Level);
    } else if (flag & EMO_EFFECT_ON) {
        Emo_SeqEffect(TRUE);
    } else if (flag & EMO_EFFECT_OFF) {
        Emo_SeqEffect(FALSE);
    }
    return 0;
}

/*
================
Emo_SeqEffect

guess: the reverb or a similar effect on the music, while the player has hardly any Life left.
================
*/
static void Emo_SeqEffect(int pOnOff)
{
    if (pOnOff) {
        gRpcHD->code = 1;
    } else {
        gRpcHD->code = 0;
    }
    IOP_Call(0x3000014, 0);
}

/*
================
Step_Pause

Emo_PauseOff ends it. A jingle has no other end than that its recording is over.
================
*/
static int Step_Pause(void)
{
    if (emo_work->pause_flag & (1 << EMO_PAUSE_JINGLE)) {
        if (!SD_Mms_IsPlay()) {
            Seq_SetSystemVol(200);
            Emo_PauseOff(EMO_PAUSE_JINGLE);
        }
    }
    return 0;
}

/*
================
Step_FadeOut
================
*/
static int Step_FadeOut(void)
{
    if (gFadeCount <= 0) {
        emo_work->bgm_play = FALSE;
        Seq_Stop();
        emo_work->step = STEP_IDLE;
        emo_step = StepFunc[STEP_IDLE];
    } else {
        gSeqVol += gFadeVol;
        Seq_SetVol(gSeqVol);
        gFadeCount--;
    }
    return 0;
}

/*
================
Step_Wait_Jingle

A remainder: no step leads here. The three ways out leave EMO_WORK.step as it is.
================
*/
static int Step_Wait_Jingle(void)
{
    if (!SD_Mms_IsPlay()) {
        if (sd_work->is_seq_play) {
            SetFade(30, 100, 120);
            emo_step = Step_FadeIn;
        } else if (emo_work->step == STEP_PAUSE) {
            emo_step = Step_Pause;
        } else {
            emo_step = Step_Idle;
        }
    }
    return 0;
}

/*
================
Step_FadeIn

A remainder, like Step_Wait_Jingle: it doesn't fade, but sets the volume at once.
================
*/
static int Step_FadeIn(void)
{
    Seq_SetVol(100);
    if (sd_work->is_seq_play) {
        if (emo_work->bgm_play) {
            emo_work->step = STEP_PLAY;
            emo_step = StepFunc[STEP_PLAY];
        } else {
            emo_work->step = STEP_IDLE;
            emo_step = StepFunc[STEP_IDLE];
        }
    } else {
        emo_work->step = STEP_IDLE;
        emo_step = StepFunc[STEP_IDLE];
    }
    return 0;
}

/*
================
Step_Off

A remainder: nothing uses it.
================
*/
static int Step_Off(void)
{
    return 0;
}

/*
================
IsEmotionChange

Works out the levels of the feelings, and from them the level and the speed of the music. The result
has a bit for each thing that changed.
================
*/
static int IsEmotionChange(void)
{
    int ret_flg = 0;

    gLF_Level = pGameWork->emotion[EMO_DYING] / gLF_OneLevel;
    if (gLF_Level > 9) {
        gLF_Level = 9;
    }
    gMP_Level = pGameWork->emotion[EMO_HUNGRY] / gMP_OneLevel;
    if (gMP_Level > 3) {
        gMP_Level = 3;
    }
    gSM_Level = pGameWork->emotion[EMO_SLEEPY] / gSM_OneLevel;
    if (gSM_Level > 9) {
        gSM_Level = 9;
    }

    gNext_BGM_Level = gEmoBgmTable[gLF_Level][gMP_Level];
    if (gNext_BGM_Level != gBGM_Level) {
        ret_flg |= EMO_LEVEL;
    }
    gBGM_Level = gNext_BGM_Level;

    if (gSM_Level < 5) {
        gNext_Tempo = 0;
    } else {
        gNext_Tempo = (gSM_Level - 4) * -5;
    }
    if (gNext_Tempo != gTempo) {
        ret_flg |= EMO_TEMPO;
    }
    gTempo = gNext_Tempo;

    if (emo_work->effect && pGameWork->emotion[EMO_DYING] > LIFE_WEAK) {
        emo_work->effect = FALSE;
        ret_flg |= EMO_EFFECT_OFF;
    } else if (!emo_work->effect && pGameWork->emotion[EMO_DYING] <= LIFE_WEAK) {
        emo_work->effect = TRUE;
        ret_flg |= EMO_EFFECT_ON;
    }
    return ret_flg;
}

/*
================
Emo_PauseOn

Stops the music. pType is the reason: it goes on when Emo_PauseOff has been called for every reason that
was given.
================
*/
void Emo_PauseOn(int pType)
{
    scePrintf("<SD:Emo_PauseOn>\n");
    emo_work->pause_flag |= 1 << pType;
    switch (emo_work->step) {
    case STEP_WAIT_JINGLE:
    case STEP_FADE_IN:
    case STEP_PLAY:
    case STEP_FADE_OUT:
        emo_work->bgm_play = FALSE;
        Seq_Stop();
        break;
    }
    emo_work->step = STEP_PAUSE;
    emo_step = StepFunc[STEP_PAUSE];
}

/*
================
Emo_PauseOff
================
*/
void Emo_PauseOff(int pType)
{
    scePrintf("<SD:Emo_PauseOff>\n");
    emo_work->pause_flag &= ~(1 << pType);
    if (emo_work->step == STEP_PAUSE && emo_work->pause_flag == 0) {
        gBGM_Level = LEVEL_SILENT;                         // so that Step_Idle sees a change
        emo_work->step = STEP_IDLE;
        emo_step = StepFunc[STEP_IDLE];
    }
}

/*
================
SD_JinglePlay

Plays the jingle of a feeling over the music, which goes on more quietly if it isn't that of the feelings.
Returns FALSE if there is none.
================
*/
int SD_JinglePlay(int pEmoNo)
{
    scePrintf("<SD_JinglePlay(%d)\n", pEmoNo);
    if (pEmoNo < 0 || pEmoNo >= 24) {
        scePrintf("<SD_JinglePlay(%d)> ERROR Illegal Emotion No\n", pEmoNo);
        return FALSE;
    }
    if (gJingleTable[pEmoNo] == -1) {
        return FALSE;
    }
    if (emo_work->step == STEP_WAIT_JINGLE) {
        scePrintf("<SD_JinglePlay(%d)> ERROR Now On Jingle\n", pEmoNo);
        return FALSE;
    }
    Emo_PauseOn(EMO_PAUSE_JINGLE);
    Seq_SetSystemVol(50);
    SD_Mms_Play(gJingleTable[pEmoNo], 0);
    return TRUE;
}

/*
================
Emo_SetSeqCh

Tells the I/O processor which of the 16 channels are heard, and the speed. Returns -1 for a zone without
music.
================
*/
int Emo_SetSeqCh(int pZoneNo, int pBgmLevel)
{
    int i;
    u_int ch_status;
    u_char *bgm_ch;
    SEQ_EMOCH_DATA *dt = (SEQ_EMOCH_DATA *) gRpcDT;

    scePrintf("<Emo_SetSeqCh(%d, %d)>", pZoneNo, pBgmLevel);
    if (pZoneNo < 1 || pZoneNo > 9) {
        scePrintf("<Emo_SetSeqCh(%d,%d)> ERROR Illegal ZoneNo\n", pZoneNo, pBgmLevel);
        return -1;
    }
    if (pBgmLevel < 0 || pBgmLevel > 9) {
        scePrintf("<Emo_SetSeqCh(%d,%d)> ERROR Illegal LifeLevel\n", pZoneNo, pBgmLevel);
        return -1;
    }

    bgm_ch = emo_ch[pZoneNo][pBgmLevel];
    ch_status = 0;
    scePrintf("CH(");
    for (i = 0; i < 16; i++, bgm_ch++) {
        if (*bgm_ch) {
            scePrintf("%d, ", i + 1);
            ch_status |= 1 << i;
        }
    }
    scePrintf(")");

    dt->ch_status = ch_status;
    dt->tempo = gTempo;
    scePrintf(" Tempo(%d)\n", dt->tempo);
    IOP_Call(0x300000F, sizeof(SEQ_EMOCH_DATA));
    return 0;
}

/*
================
SetFade
================
*/
static void SetFade(int pStartVol, int pEndVol, int pTime)
{
    if (pEndVol == pStartVol) {
        scePrintf("<SD_Emo:SetFade> Error \n");
        return;
    }
    gFadeCount = pTime;
    gSeqVol = pStartVol;
    gFadeVol = (float) (pEndVol - pStartVol) / pTime;
}

/*
================
Emo_Init
================
*/
void Emo_Init(void)
{
    emo_work = &_emo_work;
    emo_step = NULL;
    emo_work->pause_flag = 0;
    emo_work->bgm_play = FALSE;
    emo_work->effect = FALSE;
    gFadeCount = 0;
    gFadeVol = 0.0f;
    gLF_OneLevel = 255.0f / 10;
    gMP_OneLevel = 255.0f / 4;
    gSM_OneLevel = 255.0f / 10;

    gBGM_Level = gNext_BGM_Level = LEVEL_SILENT;
    gLF_Level = 9;
    gMP_Level = 1;
    gSM_Level = 0;

    gNowJinglePlay = FALSE;
}

/*
================
Emo_Reset
================
*/
void Emo_Reset(void)
{
    emo_work->step = STEP_OFF;
    emo_step = StepFunc[STEP_OFF];
    emo_work->pause_flag = 0;
    gFadeCount = 0;
    emo_work->bgm_play = FALSE;
    emo_work->effect = FALSE;
    emo_work->emo_on = TRUE;

    gBGM_Level = gNext_BGM_Level = LEVEL_SILENT;
    gLF_Level = 9;
    gMP_Level = 1;
    gSM_Level = 0;

    gNowJinglePlay = FALSE;
}
