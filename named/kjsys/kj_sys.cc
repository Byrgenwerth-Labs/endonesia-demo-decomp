// kj_sys.cc -- update the player's feelings and handle script commands
//
// KJT follows the order of GAME_WORK.emotion. Each object must exist before ResetFlag can connect
// senders and receivers. The script interface takes integer arguments, even for a change in strength.

#include "kj.h"

CKanjo *KJT[KJ_COUNT];
KJ_PLAYER *gPL;
int gCurEmotion;

static int KJCD[4];      // guess, 16 bytes up to _gPL
static KJ_PLAYER _gPL;

static const int EFFECT_FEELING = 42;   // our name for the kkEffectOn case that calls kkSetEmoDemo

static void Set_Emotion2(int index, float change, int mode);
static void KJ_On(int index);
static void KJ_Off(int index);
static void KJ_All_On();
static void KJ_All_Off();

/*
================
KJ_Init

Construct the feelings before connecting the effects between them.
================
*/
int KJ_Init()
{
    int i;

    Manpuku = new CManpuku;
    KJT[KJ_MANPUKU] = Manpuku;
    Suimin = new CSuimin;
    KJT[KJ_SUIMIN] = Suimin;
    Aji = new CAji;
    KJT[KJ_AJI] = Aji;
    Ondo = new COndo;
    KJT[KJ_ONDO] = Ondo;
    Kirei = new CKirei;
    KJT[KJ_KIREI] = Kirei;
    Kakkoii = new CKakkoii;
    KJT[KJ_KAKKOII] = Kakkoii;
    Tanoshii = new CTanoshii;
    KJT[KJ_TANOSHII] = Tanoshii;
    Kawaiso = new CKawaiso;
    KJT[KJ_KAWAISO] = Kawaiso;
    Hazukashii = new CHazukashii;
    KJT[KJ_HAZUKASHII] = Hazukashii;
    Sabishii = new CSabishii;
    KJT[KJ_SABISHII] = Sabishii;
    Kanashii = new CKanashii;
    KJT[KJ_KANASHII] = Kanashii;
    Kimigawarui = new CKimigawarui;
    KJT[KJ_KIMIGAWARUI] = Kimigawarui;
    Fuan = new CFuan;
    KJT[KJ_FUAN] = Fuan;
    Kowai = new CKowai;
    KJT[KJ_KOWAI] = Kowai;
    Iraira = new CIraira;
    KJT[KJ_IRAIRA] = Iraira;
    Kuyashii = new CKuyashii;
    KJT[KJ_KUYASHII] = Kuyashii;
    Wakaranai = new CWakaranai;
    KJT[KJ_WAKARANAI] = Wakaranai;
    Kimochiwarui = new CKimochiwarui;
    KJT[KJ_KIMOCHIWARUI] = Kimochiwarui;
    Kusai = new CKusai;
    KJT[KJ_KUSAI] = Kusai;
    Kayui = new CKayui;
    KJT[KJ_KAYUI] = Kayui;
    Itai = new CItai;
    KJT[KJ_ITAI] = Itai;
    Life = new CLife;
    KJT[KJ_LIFE] = Life;
    Samui = new CSamui;
    KJT[KJ_SAMUI] = Samui;

    for (i = 0; i < KJ_COUNT; i++) {
        KJT[i]->ResetFlag();
    }

    gPL = &_gPL;
    gPL->lastActive = 0;
    gPL->active = 0;
    gPL->lastMove = 0;
    gPL->move = 0;
    gCurEmotion = KJ_NONE;
    return 0;
}

/*
================
KJ_Reset

Reset the objects, reconnect their effects and refresh the game state.
================
*/
void KJ_Reset()
{
    int i;

    scePrintf("\033[33m<KJ_Reset>\033[0m\n");
    for (i = 0; i < KJ_COUNT; i++) {
        KJT[i]->Reset();
    }
    for (i = 0; i < KJ_COUNT; i++) {
        KJT[i]->ResetFlag();
    }
    gPL->lastActive = 0;
    gPL->active = 0;
    gPL->lastMove = 0;
    gPL->move = 0;
    for (i = 0; i < KJ_COUNT; i++) {
        pGameWork->emotion[i] = KJT[i]->GetValue();
        pGameWork->emo_flg[i] = 0;
    }
    gCurEmotion = KJ_NONE;
}

/*
================
KJ_SetValue

Set both copies of a value without sending any effects.
================
*/
void KJ_SetValue(int index, float value)
{
    KJT[index]->value = value;
    pGameWork->emotion[index] = value;
}

/*
================
KJ_StepIt

Run the update passes, publish the results and choose the active feeling.
================
*/
void KJ_StepIt(int active, int move)
{
    int i;
    int changed;

    if (active) {
        gPL->active = TRUE;
    } else {
        gPL->active = FALSE;
    }
    gPL->move = move;

    for (i = 0; i < KJ_COUNT; i++) {
        KJT[i]->StepIt();
    }
    for (i = 0; i < KJ_COUNT; i++) {
        KJT[i]->ResetPM();
    }
    for (i = 0; i < KJ_COUNT; i++) {
        KJT[i]->Calc();
    }
    for (i = 0; i < KJ_COUNT; i++) {
        KJT[i]->FlashValue();
    }
    changed = KJ_NONE;
    for (i = 0; i < KJ_COUNT; i++) {
        pGameWork->emotion[i] = KJT[i]->GetValue();
        if (KJT[i]->SetKJFlag()) {
            changed = i;
        }
        pGameWork->emo_flg[i] = KJT[i]->kjFlag;
    }

    if (changed != KJ_NONE) {
        switch (changed) {
        case KJ_LIFE:
            kkEffectOn(EFFECT_FEELING, KJ_LIFE, 0, 0, 0);
            break;
        case KJ_MANPUKU:
            if (Manpuku->kjFlag & KJ_FLAG_P0) {
                kkEffectOn(EFFECT_FEELING, KJ_MANPUKU, 0, 0, 0);
            }
            break;
        case KJ_SUIMIN:
            kkEffectOn(EFFECT_FEELING, KJ_SUIMIN, 0, 0, 0);
            break;
        }
    }

    // Low life takes priority. For hunger and sleepiness compare distances from their extremes.
    if (pGameWork->emo_flg[KJ_LIFE]) {
        gCurEmotion = KJ_LIFE;
    } else if (pGameWork->emo_flg[KJ_MANPUKU] & KJ_FLAG_P1) {
        gCurEmotion = KJ_FULL;
    } else if (pGameWork->emo_flg[KJ_MANPUKU] & KJ_FLAG_P0) {
        if (pGameWork->emo_flg[KJ_SUIMIN] & KJ_FLAG_P0) {
            if (KJ_MAX - (int)pGameWork->emotion[KJ_SUIMIN] < (int)pGameWork->emotion[KJ_MANPUKU]) {
                gCurEmotion = KJ_SUIMIN;
            } else {
                gCurEmotion = KJ_MANPUKU;
            }
        } else {
            gCurEmotion = KJ_MANPUKU;
        }
    } else if (pGameWork->emo_flg[KJ_SUIMIN] & KJ_FLAG_P0) {
        gCurEmotion = KJ_SUIMIN;
    } else {
        gCurEmotion = KJ_NONE;
    }

    FntPrint("EMO[%d](L:%d M:%d S:%d)\n", gCurEmotion, (u_int)pGameWork->emotion[KJ_LIFE],
             (u_int)pGameWork->emotion[KJ_MANPUKU], (u_int)pGameWork->emotion[KJ_SUIMIN]);
}

/*
================
KJ_Call

Read the integer arguments specified by the command and dispatch it.
================
*/
int KJ_Call(unsigned int event, ...)
{
    char *args;
    int count = event >> 16;
    int result;

    // C++ form of library.h's EABI va_start. The fixed argument takes one of eight slots.
    args = (char *)__builtin_next_arg(event) - (8 - __builtin_args_info(2)) * 8;
    for (int i = 0; i < count; i++) {
        KJCD[i] = va_arg(args, int);
    }
    va_end(args);
    result = 0;
    switch (event) {
    case KJ_FEELING:
        Set_Emotion(KJCD[0], KJCD[1]);
        break;
    case KJ_FEELING2:
        Set_Emotion2(KJCD[0], KJCD[1], KJCD[2]);
        break;
    case KJ_STEP_ON:
        KJT[KJCD[0]]->stepEnabled = TRUE;
        break;
    case KJ_STEP_OFF:
        KJT[KJCD[0]]->stepEnabled = FALSE;
        break;
    case KJ_LEVEL:
        result = KJT[KJCD[0]]->level;
        break;
    case KJ_ACTIVE:
        result = gCurEmotion;
        break;
    case KJ_ACTIVE_LEVEL:
        if (gCurEmotion != KJ_NONE) {
            result = KJT[gCurEmotion]->level;
        }
        break;
    case KJ_ON:
        KJ_On(KJCD[0]);
        break;
    case KJ_OFF:
        KJ_Off(KJCD[0]);
        break;
    case KJ_ALL_ON:
        KJ_All_On();
        break;
    case KJ_ALL_OFF:
        KJ_All_Off();
        break;
    default:
        scePrintf("<KJ_Call> Error -- Unknown Code\n");
        break;
    }
    return result;
}

/*
================
Set_Emotion

Apply a single event and show the corresponding hunger, sleep or taste effect.
================
*/
void Set_Emotion(int index, float change)
{
    int changed;

    scePrintf("<Set_Emotion(%d,%d)>\n", index, (int)change);
    // The original diagnoses a bad index and continues.
    if (index < 0 || index >= KJ_COUNT) {
        scePrintf("<set_emotion> Error --- Illegal Emotion No(%d)\n", index);
    }

    KJT[index]->Event(change);
    pGameWork->emotion[index] = KJT[index]->GetValue();
    changed = KJT[index]->SetKJFlag();
    // The second Manpuku flag suppresses the demo even if the first is also set.
    if (!(changed == TRUE && index == KJ_MANPUKU && (KJT[KJ_MANPUKU]->kjFlag & KJ_FLAG_P1))) {
        if (changed == TRUE && index == KJ_MANPUKU && (KJT[KJ_MANPUKU]->kjFlag & KJ_FLAG_P0)) {
            kkEffectOn(EFFECT_FEELING, KJ_MANPUKU, 0, 0, 0);
        } else if (changed == TRUE && index == KJ_SUIMIN && (KJT[KJ_SUIMIN]->kjFlag & KJ_FLAG_P0)) {
            kkEffectOn(EFFECT_FEELING, KJ_SUIMIN, 0, 0, 0);
        } else if (changed == TRUE && index == KJ_AJI) {
            kkStartFlavorDemo(KJT[KJ_AJI]->kjFlag);
            scePrintf("KJ Set_Emotion> kkStartFlavorDemo(0x%08x)\n", KJT[KJ_AJI]->kjFlag);
            KJT[KJ_AJI]->kjFlag = 0;
        }
    }
    pGameWork->emo_flg[index] = KJT[index]->kjFlag;
}

/*
================
Set_Emotion2

The second event command has no effect in this build.
================
*/
static void Set_Emotion2(int index, float change, int mode)
{
}

/*
================
KJ_GetActive

Return the feeling that determines the player's movement.
================
*/
int KJ_GetActive()
{
    return gCurEmotion;
}

/*
================
KJ_SleepEvent

Apply the sleep table for this kind of rest to all feelings.
================
*/
void KJ_SleepEvent(int type, int minutes)
{
    SLEEP_EVT_DATA *sleep = Sleep_Data[type];

    for (int i = 0; i < KJ_COUNT; i++) {
        KJT[i]->SleepEvent(sleep->reset[i], sleep->value[i], minutes);
    }
}

/*
================
KJ_On

Enable sending, receiving and stepping for one feeling.
================
*/
static void KJ_On(int index)
{
    KJT[index]->RecvFlagOn(KJ_ALL);
    KJT[index]->SendFlagOn(KJ_ALL);
    KJT[index]->enabled = TRUE;
}

/*
================
KJ_Off

Disable sending, receiving and stepping for one feeling.
================
*/
static void KJ_Off(int index)
{
    KJT[index]->RecvFlagOff(KJ_ALL);
    KJT[index]->SendFlagOff(KJ_ALL);
    KJT[index]->enabled = FALSE;
}

/*
================
KJ_All_On

Enable every feeling for the script command.
================
*/
static void KJ_All_On()
{
    scePrintf("<KJ All_On>\n");
    for (int i = 0; i < KJ_COUNT; i++) {
        KJ_On(i);
    }
}

/*
================
KJ_All_Off

Disable every feeling for the script command.
================
*/
static void KJ_All_Off()
{
    scePrintf("<KJ All_Off>\n");
    for (int i = 0; i < KJ_COUNT; i++) {
        KJ_Off(i);
    }
}

/*
================
KJ_AllOn

The C entry point does nothing in this build.
================
*/
void KJ_AllOn(int index)
{
}

/*
================
KJ_AllOff

The C entry point does nothing in this build.
================
*/
void KJ_AllOff(int index)
{
}

/*
================
KJ_GetValue

Read a feeling's strength.
================
*/
float KJ_GetValue(int index)
{
    return KJT[index]->GetValue();
}

/*
================
KJ_GetKandoJ

Read its sensitivity multiplier.
================
*/
float KJ_GetKandoJ(int index)
{
    return KJT[index]->GetKandoJ();
}

/*
================
KJ_GetKandoK

Read its sensitivity offset.
================
*/
float KJ_GetKandoK(int index)
{
    return KJT[index]->GetKandoK();
}

/*
================
KJ_GetInfo

Supply the debug monitor with one feeling's parameters.
================
*/
void KJ_GetInfo(int index, void *info)
{
    KJT[index]->GetInfo(info);
}

/*
================
KJ_GetSendFlag

Read the mask of effect destinations.
================
*/
int KJ_GetSendFlag(int index)
{
    return KJT[index]->GetSendFlag();
}

/*
================
KJ_GetRecvFlag

Read the mask of effect sources.
================
*/
int KJ_GetRecvFlag(int index)
{
    return KJT[index]->GetRecvFlag();
}

/*
================
KJ_GetName

Copy the name of one feeling.
================
*/
void KJ_GetName(int index, char *name)
{
    KJT[index]->GetName(name);
}

/*
================
KJ_TestCalcOne

Sample one effect without sending it.
================
*/
float KJ_TestCalcOne(int index, int effect, float value)
{
    return KJT[index]->TestCalcOne(effect, value);
}

/*
================
KJ_Event

Pass a change from the game to the event handler.
================
*/
void KJ_Event(int index, float value)
{
    Set_Emotion(index, value);
}
