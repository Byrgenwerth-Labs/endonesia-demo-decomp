// kj.h -- the feeling objects and the interface to the game

#ifndef KJ_H
#define KJ_H

extern "C" {
// The generated C header calls the second argument of add_actor "new".
// library.h gives the two calls below provisional C signatures.
#define new newActor
#define KJ_Init KJ_Init_C
#define KJ_Call KJ_Call_C
#include "common.h"
#undef KJ_Call
#undef KJ_Init
#undef new
}

// Our names for the slots in KJT and GAME_WORK.emotion.
enum {
    KJ_MANPUKU = EMO_HUNGRY,
    KJ_SUIMIN = EMO_SLEEPY,
    KJ_AJI,
    KJ_ONDO,
    KJ_KIREI,
    KJ_KAKKOII,
    KJ_TANOSHII,
    KJ_KAWAISO,
    KJ_HAZUKASHII,
    KJ_SABISHII,
    KJ_KANASHII,
    KJ_KIMIGAWARUI,
    KJ_FUAN,
    KJ_KOWAI,
    KJ_IRAIRA,
    KJ_KUYASHII,
    KJ_WAKARANAI,
    KJ_KIMOCHIWARUI,
    KJ_KUSAI,
    KJ_KAYUI,
    KJ_ITAI,
    KJ_LIFE = EMO_DYING,
    KJ_SAMUI,
    KJ_COUNT
};

// Our names. Bit KJ_COUNT enables all the individual send or receive bits.
enum {
    KJ_NONE = -1,
    KJ_ALL = KJ_COUNT,
    KJ_FULL = 23,               // guess, the second Manpuku flag selects this out-of-table value
    KJ_MAX = 255,
    KJ_FLAG_P0 = 0x1,
    KJ_FLAG_P1 = 0x2,
    KJ_FLAG_P2 = 0x4,
    KJ_FLAG_P3 = 0x8
};

// Our names for the script commands. The high half counts the arguments.
enum {
    KJ_STEP_ON = 0x10002,
    KJ_STEP_OFF = 0x10003,
    KJ_FEELING2 = 0x30004,
    KJ_LEVEL = 0x10005,
    KJ_ACTIVE = 6,
    KJ_ACTIVE_LEVEL = 7,
    KJ_ON = 0x10008,
    KJ_OFF = 0x10009,
    KJ_ALL_ON = 10,
    KJ_ALL_OFF = 11
};

// Our names for eff_no, mode and target in EFF_PARAM_HEAD.
enum {
    CURVE_NO_PEAK = 0,
    CURVE_ONE_PEAK = 1,
    CURVE_TWO_PEAKS = 2,
    EFFECT_STEP = 0,
    EFFECT_EVENT = 1,
    TARGET_VALUE = 0,
    TARGET_KANDO_J = 1
};

// Our name and fields, from KJ_StepIt and CLife::StepIt.
struct KJ_PLAYER {
    int active;
    int lastActive;
    int move;
    int lastMove;
};

class CKanjo {
public:
    CKanjo();

    virtual void Reset();
    virtual int SetKJFlag();
    virtual void StepIt();
    virtual void FlashValue();
    virtual void InitLevelBorder();
    virtual int CalcLevel(float amount);
    virtual void SetLevel(float amount);
    virtual void SetLost();
    virtual void SleepEvent(int reset, float rate, int minutes);

    void InitMember();
    void ResetFlag();
    void RecvFlagOn(int source);
    void RecvFlagOff(int source);
    void SendFlagOn(int dest);
    void SendFlagOff(int dest);
    float GetValue();
    float GetKandoJ();
    float GetKandoK();
    void GetInfo(void *info);
    void GetName(char *name);
    int GetRecvFlag();
    int GetSendFlag();
    void ResetPM();
    void ResetPMValue();
    void AddValue(float change);
    void AddPMValue(int source, float change);
    void AddPMKandoJ(int source, float factor);
    void AddPMKandoK(int source, float change);
    void AddSens(float change);
    void MulSens(float factor);
    void Event(float change);
    float TestCalcOne(int index, float input);
    void Calc();
    void SetVariant(float step);

    // Our field names. The compiler puts the virtual table pointer at 0x48.
    int no;
    float pmValue;
    float pmKandoJ;
    float pmKandoK;
    KJ_DATA *data;
    int sendFlag;
    int recvFlag;
    int pmFlag;             // sources that contributed to pmValue
    float value;
    float variant;
    float kandoJ;           // multiplier
    float kandoK;           // offset
    int enabled;
    int stepEnabled;
    int level;
    u_short kjFlag;
    float border1;
    float border2;
};

class CLife : public CKanjo {
public:
    CLife();
    virtual void Reset();
    virtual int SetKJFlag();
    virtual void StepIt();
    virtual void FlashValue();
    virtual void SetLost();
    virtual void SleepEvent(int reset, float rate, int minutes);
};

class CManpuku : public CKanjo {
public:
    CManpuku();
    virtual void Reset();
    virtual int SetKJFlag();
    virtual void StepIt();
    virtual void SetLost();
    virtual void SleepEvent(int reset, float rate, int minutes);
};

class CSuimin : public CKanjo {
public:
    CSuimin();
    virtual void Reset();
    virtual int SetKJFlag();
    virtual void StepIt();
    virtual void SetLost();
    virtual void SleepEvent(int reset, float rate, int minutes);
};

class CAji : public CKanjo {
public:
    CAji();
    virtual void Reset();
    virtual int SetKJFlag();
    virtual void StepIt();
    virtual void SetLost();
    virtual void SleepEvent(int reset, float rate, int minutes);
};

class COndo : public CKanjo {
public:
    COndo();
    virtual void Reset();
    virtual int SetKJFlag();
    virtual void StepIt();
    virtual void SleepEvent(int reset, float rate, int minutes);
};

class CKirei : public CKanjo {
public:
    CKirei();
    virtual void Reset();
};

class CKakkoii : public CKanjo {
public:
    CKakkoii();
    virtual void Reset();
};

class CTanoshii : public CKanjo {
public:
    CTanoshii();
    virtual void Reset();
};

class CKawaiso : public CKanjo {
public:
    CKawaiso();
    virtual void Reset();
};

class CHazukashii : public CKanjo {
public:
    CHazukashii();
    virtual void Reset();
};

class CSabishii : public CKanjo {
public:
    CSabishii();
    virtual void Reset();
};

class CKanashii : public CKanjo {
public:
    CKanashii();
    virtual void Reset();
};

class CKimigawarui : public CKanjo {
public:
    CKimigawarui();
    virtual void Reset();
};

class CFuan : public CKanjo {
public:
    CFuan();
    virtual void Reset();
};

class CKowai : public CKanjo {
public:
    CKowai();
    virtual void Reset();
};

class CIraira : public CKanjo {
public:
    CIraira();
    virtual void Reset();
};

class CKuyashii : public CKanjo {
public:
    CKuyashii();
    virtual void Reset();
};

class CWakaranai : public CKanjo {
public:
    CWakaranai();
    virtual void Reset();
};

class CKimochiwarui : public CKanjo {
public:
    CKimochiwarui();
    virtual void Reset();
};

class CKusai : public CKanjo {
public:
    CKusai();
    virtual void Reset();
};

class CKayui : public CKanjo {
public:
    CKayui();
    virtual void Reset();
};

class CItai : public CKanjo {
public:
    CItai();
    virtual void Reset();
};

class CSamui : public CKanjo {
public:
    CSamui();
    virtual void Reset();
};

extern KJ_PLAYER *gPL;
extern int gCurEmotion;
extern CKanjo *KJT[KJ_COUNT];
extern CLife *Life;
extern CManpuku *Manpuku;
extern CSuimin *Suimin;
extern CAji *Aji;
extern COndo *Ondo;
extern CKirei *Kirei;
extern CKakkoii *Kakkoii;
extern CTanoshii *Tanoshii;
extern CKawaiso *Kawaiso;
extern CHazukashii *Hazukashii;
extern CSabishii *Sabishii;
extern CKanashii *Kanashii;
extern CKimigawarui *Kimigawarui;
extern CFuan *Fuan;
extern CKowai *Kowai;
extern CIraira *Iraira;
extern CKuyashii *Kuyashii;
extern CWakaranai *Wakaranai;
extern CKimochiwarui *Kimochiwarui;
extern CKusai *Kusai;
extern CKayui *Kayui;
extern CItai *Itai;
extern CSamui *Samui;

void Set_Emotion(int index, float change);

extern "C" {
int KJ_Init(void);
int KJ_Call(unsigned int event, ...);
float KJ_GetValue(int index);
float KJ_GetKandoJ(int index);
float KJ_GetKandoK(int index);
void KJ_GetName(int index, char *name);
float KJ_TestCalcOne(int index, int effect, float value);
}

#endif
