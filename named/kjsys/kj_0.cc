// kj_0.cc -- feeling levels, effects and the five specialized updates
//
// A feeling has a value and two sensitivity terms. Each step first moves the value toward its default.
// The effects in KJ_DATA then contribute pending changes to other feelings. FlashValue applies the
// changes after all senders have run. Event applies each of its effects immediately instead.

#include "kj.h"

CLife *Life;
CManpuku *Manpuku;
CSuimin *Suimin;
CAji *Aji;
COndo *Ondo;

// Our names for the divisors and movement rates in StepIt.
static const float KJ_STEPS = 60.0f;
static const float REST_FACTOR = 0.5f;
static const float RUN_FACTOR = 3.0f;
static const float LIFE_RELIEF = 0.02f;
static const float LIFE_RUN_COST = 0.01f;

/*
================
CKanjo::CKanjo

Initialize the state shared by all feelings.
================
*/
CKanjo::CKanjo()
{
    InitMember();
}

/*
================
CKanjo::InitMember

Clear the effect masks and start with unit sensitivity.
================
*/
void CKanjo::InitMember()
{
    pmValue = 0.0f;
    kandoJ = 1.0f;
    kandoK = 0.0f;
    pmKandoJ = 1.0f;
    pmKandoK = 0.0f;
    sendFlag = 0;
    recvFlag = 0;
    pmFlag = 0;
    enabled = TRUE;
    stepEnabled = TRUE;
    level = 0;
    kjFlag = 0;
    InitLevelBorder();
}

/*
================
CKanjo::Reset

Restore the shared state after a subclass reloads its table.
================
*/
void CKanjo::Reset()
{
    InitMember();
}

/*
================
CKanjo::InitLevelBorder

Divide the positive range into thirds.
================
*/
void CKanjo::InitLevelBorder()
{
    border1 = KJ_MAX / 3.0f;
    border2 = KJ_MAX * 2.0f / 3.0f;
}

/*
================
CKanjo::CalcLevel

Find the level of a value without changing the feeling.
================
*/
int CKanjo::CalcLevel(float amount)
{
    if (amount <= 0.0f) {
        return 0;
    }
    if (amount <= border1) {
        return 1;
    }
    if (amount <= border2) {
        return 2;
    }
    return 3;
}

/*
================
CKanjo::SetLevel

Record the level corresponding to this value.
================
*/
void CKanjo::SetLevel(float amount)
{
    int result;

    if (amount <= 0.0f) {
        result = 0;
    } else if (amount <= border1) {
        result = 1;
    } else if (amount <= border2) {
        result = 2;
    } else {
        result = 3;
    }
    level = result;
}

/*
================
CKanjo::SetLost

Remove the feeling and its level.
================
*/
void CKanjo::SetLost()
{
    level = 0;
    value = 0.0f;
}

/*
================
CKanjo::ResetFlag

Enable each effect at both ends of the connection.
================
*/
void CKanjo::ResetFlag()
{
    for (int i = 0; i < data->eff_kazu; i++) {
        EFF_PARAM_HEAD *effect = (EFF_PARAM_HEAD *)data->paramlist[i];

        KJT[effect->dest_no]->RecvFlagOn(no);
        KJT[effect->dest_no]->RecvFlagOn(KJ_ALL);
        sendFlag |= 1 << effect->dest_no;
        sendFlag |= 1 << KJ_ALL;
    }
}

/*
================
CKanjo::RecvFlagOn

Accept effects from this source.
================
*/
void CKanjo::RecvFlagOn(int source)
{
    recvFlag |= 1 << source;
}

/*
================
CKanjo::RecvFlagOff

Ignore effects from this source.
================
*/
void CKanjo::RecvFlagOff(int source)
{
    recvFlag &= ~(1 << source);
}

/*
================
CKanjo::SendFlagOn

Enable effects on this destination.
================
*/
void CKanjo::SendFlagOn(int dest)
{
    sendFlag |= 1 << dest;
}

/*
================
CKanjo::SendFlagOff

Disable effects on this destination.
================
*/
void CKanjo::SendFlagOff(int dest)
{
    sendFlag &= ~(1 << dest);
}

/*
================
CKanjo::GetValue

Return the current strength of the feeling.
================
*/
float CKanjo::GetValue()
{
    return value;
}

/*
================
CKanjo::GetKandoJ

Return the sensitivity multiplier.
================
*/
float CKanjo::GetKandoJ()
{
    return kandoJ;
}

/*
================
CKanjo::GetKandoK

Return the sensitivity offset.
================
*/
float CKanjo::GetKandoK()
{
    return kandoK;
}

/*
================
CKanjo::GetInfo

Copy the parameters displayed by the debug monitor.
================
*/
void CKanjo::GetInfo(void *info)
{
    INFO_DATA *out = (INFO_DATA *)info;

    out->start_value = data->start_value;
    out->def_value = data->def_value;
    out->variant = data->variant;
    out->mP[0] = data->mP0;
    out->mP[1] = data->mP1;
    out->mP[2] = data->mP2;
    out->mP[3] = data->mP3;
    out->mPE[0] = data->mPE0;
    out->mPE[1] = data->mPE1;
    out->mPE[2] = data->mPE2;
    out->mPE[3] = data->mPE3;
}

/*
================
CKanjo::GetName

Copy the name stored in the data table.
================
*/
void CKanjo::GetName(char *name)
{
    strcpy(name, data->name);
}

/*
================
CKanjo::GetRecvFlag

Return the mask of allowed sources.
================
*/
int CKanjo::GetRecvFlag()
{
    return recvFlag;
}

/*
================
CKanjo::GetSendFlag

Return the mask of allowed destinations.
================
*/
int CKanjo::GetSendFlag()
{
    return sendFlag;
}

/*
================
CKanjo::StepIt

Take one step toward the default without passing it.
================
*/
void CKanjo::StepIt()
{
    float next = value;

    if (!enabled || !stepEnabled) {
        return;
    }
    if (next < data->def_value) {
        next += variant / KJ_STEPS;
        if (next > data->def_value) {
            value = data->def_value;
        } else {
            value = next;
        }
    } else if (next > data->def_value) {
        next -= variant / KJ_STEPS;
        if (next < data->def_value) {
            value = data->def_value;
        } else {
            value = next;
        }
    }
}

/*
================
CKanjo::ResetPM

Clear the changes accumulated during the previous step.
================
*/
void CKanjo::ResetPM()
{
    pmValue = 0.0f;
    pmKandoJ = 1.0f;
    pmKandoK = 0.0f;
    pmFlag = 0;
}

/*
================
CKanjo::ResetPMValue

Clear just the pending value for an immediate event.
================
*/
void CKanjo::ResetPMValue()
{
    pmValue = 0.0f;
}

/*
================
CKanjo::AddValue

Apply a change immediately and keep the result in range.
================
*/
void CKanjo::AddValue(float change)
{
    value += change;
    if (value > KJ_MAX) {
        value = KJ_MAX;
    } else if (value < 0.0f) {
        value = 0.0f;
    }
}

/*
================
CKanjo::AddPMValue

Accumulate an allowed change and remember its source.
================
*/
void CKanjo::AddPMValue(int source, float change)
{
    if (((recvFlag >> source) & 1) && (recvFlag & (1 << KJ_ALL))) {
        pmValue += change;
        pmFlag |= 1 << source;
    }
}

/*
================
CKanjo::AddPMKandoJ

Accumulate the sensitivity factor from an allowed source.
================
*/
void CKanjo::AddPMKandoJ(int source, float factor)
{
    if (((recvFlag >> source) & 1) && (recvFlag & (1 << KJ_ALL))) {
        pmKandoJ *= factor;
    }
}

/*
================
CKanjo::AddPMKandoK

Accumulate the sensitivity offset from an allowed source.
================
*/
void CKanjo::AddPMKandoK(int source, float change)
{
    if (((recvFlag >> source) & 1) && (recvFlag & (1 << KJ_ALL))) {
        pmKandoK += change;
    }
}

/*
================
CKanjo::SleepEvent

Restore the default or apply a percentage of the usual rate during sleep.
================
*/
void CKanjo::SleepEvent(int reset, float rate, int minutes)
{
    if (reset) {
        value = data->def_value;
    } else {
        value += variant * (rate / 100.0f) * minutes;
        if (value < 0.0f) {
            value = 0.0f;
        }
        if (value > KJ_MAX) {
            value = KJ_MAX;
        }
    }
}

/*
================
CKanjo::AddSens

Shift the pending sensitivity.
================
*/
void CKanjo::AddSens(float change)
{
    pmKandoK += change;
}

/*
================
CKanjo::MulSens

Scale the pending sensitivity.
================
*/
void CKanjo::MulSens(float factor)
{
    pmKandoJ *= factor;
}

/*
================
CKanjo::Event

Apply an event and pass its immediate effects to the receiving feelings.
================
*/
void CKanjo::Event(float change)
{
    float amount = 0.0f;    // An unknown curve leaves the previous amount in place.

    AddValue(change * kandoJ + kandoK);
    if (!(sendFlag & (1 << KJ_ALL))) {
        return;
    }
    for (int i = 0; i < data->eff_kazu; i++) {
        EFF_PARAM_HEAD *effect = (EFF_PARAM_HEAD *)data->paramlist[i];

        if (!((sendFlag >> effect->dest_no) & 1)) {
            continue;
        }
        if (effect->mode != EFFECT_EVENT) {
            continue;
        }
        switch (effect->eff_no) {
        case CURVE_NO_PEAK:
            amount = Calc_Type_0((EFF_PARAM_0 *)effect, value);
            break;
        case CURVE_ONE_PEAK:
            amount = Calc_Type_1((EFF_PARAM_1 *)effect, value);
            break;
        case CURVE_TWO_PEAKS:
            amount = Calc_Type_2((EFF_PARAM_2 *)effect, value);
            break;
        default:
            scePrintf("<kj_0.cc> Error! Unknown eff_type no.\n");
            break;
        }

        KJT[effect->dest_no]->ResetPMValue();
        if (effect->target == TARGET_VALUE) {
            KJT[effect->dest_no]->AddPMValue(no, amount);
        } else if (effect->target == TARGET_KANDO_J) {
            KJT[effect->dest_no]->AddPMKandoJ(no, amount);
        } else {
            KJT[effect->dest_no]->AddPMKandoK(no, amount);
        }
        KJT[effect->dest_no]->FlashValue();
    }
    if (no != KJ_MANPUKU && no != KJ_SUIMIN && no != KJ_LIFE && no != KJ_AJI) {
        value = data->start_value;
        kjFlag = 0;
    }
}

/*
================
CKanjo::TestCalcOne

Evaluate one effect at a supplied value without applying it.
================
*/
float CKanjo::TestCalcOne(int index, float input)
{
    float amount = 0.0f;
    EFF_PARAM_HEAD *effect = (EFF_PARAM_HEAD *)data->paramlist[index];

    switch (effect->eff_no) {
    case CURVE_NO_PEAK:
        amount = Calc_Type_0((EFF_PARAM_0 *)effect, input);
        break;
    case CURVE_ONE_PEAK:
        amount = Calc_Type_1((EFF_PARAM_1 *)effect, input);
        break;
    case CURVE_TWO_PEAKS:
        amount = Calc_Type_2((EFF_PARAM_2 *)effect, input);
        break;
    }
    return amount;
}

/*
================
CKanjo::FlashValue

Apply pending changes, using the offset only when a source supplied a value.
================
*/
void CKanjo::FlashValue()
{
    float next = value + pmValue * pmKandoJ;

    kandoJ = pmKandoJ;
    kandoK = pmKandoK;
    if (pmFlag) {
        next += pmKandoK;
    }
    if (next <= 0.0f) {
        value = 0.0f;
    } else if (next >= KJ_MAX) {
        value = KJ_MAX;
    } else {
        value = next;
    }
}

/*
================
CKanjo::SetKJFlag

Set and clear the first flag at separate thresholds. Report its rising edge.
================
*/
int CKanjo::SetKJFlag()
{
    int changed = FALSE;

    if (value >= data->mP0) {
        if (!(kjFlag & KJ_FLAG_P0)) {
            kjFlag |= KJ_FLAG_P0;
            changed = TRUE;
        }
    } else if (value <= data->mPE0) {
        if (kjFlag & KJ_FLAG_P0) {
            kjFlag &= ~KJ_FLAG_P0;
        }
    }
    return changed;
}

/*
================
CKanjo::Calc

Send continuous effects for one step. Only the multiplier is independent of time.
================
*/
void CKanjo::Calc()
{
    float amount = 0.0f;

    if (!(sendFlag & (1 << KJ_ALL))) {
        return;
    }
    for (int i = 0; i < data->eff_kazu; i++) {
        EFF_PARAM_HEAD *effect = (EFF_PARAM_HEAD *)data->paramlist[i];

        if (!((sendFlag >> effect->dest_no) & 1)) {
            continue;
        }
        if (effect->mode != EFFECT_STEP) {
            continue;
        }
        switch (effect->eff_no) {
        case CURVE_NO_PEAK:
            amount = Calc_Type_0((EFF_PARAM_0 *)effect, value);
            break;
        case CURVE_ONE_PEAK:
            amount = Calc_Type_1((EFF_PARAM_1 *)effect, value);
            break;
        case CURVE_TWO_PEAKS:
            amount = Calc_Type_2((EFF_PARAM_2 *)effect, value);
            break;
        default:
            scePrintf("<kj_0.cc> Error! Unknown eff_type no.\n");
            break;
        }

        if (effect->target == TARGET_VALUE) {
            KJT[effect->dest_no]->AddPMValue(no, amount / KJ_STEPS);
        } else if (effect->target == TARGET_KANDO_J) {
            KJT[effect->dest_no]->AddPMKandoJ(no, amount);
        } else {
            KJT[effect->dest_no]->AddPMKandoK(no, amount / KJ_STEPS);
        }
    }
}

/*
================
CKanjo::SetVariant

Convert one increment to the rate used by StepIt.
================
*/
void CKanjo::SetVariant(float step)
{
    variant = step * KJ_STEPS;
}

/*
================
CManpuku::CManpuku

Start Manpuku with the value and rate from its table.
================
*/
CManpuku::CManpuku()
{
    data = &Manpuku_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_MANPUKU;
}

/*
================
CManpuku::Reset

Reload Manpuku and clear its state.
================
*/
void CManpuku::Reset()
{
    data = &Manpuku_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_MANPUKU;
}

/*
================
CManpuku::StepIt

Use the player's movement to adjust the rate at which the stomach empties.
================
*/
void CManpuku::StepIt()
{
    float next = value;

    if (!enabled || !stepEnabled) {
        return;
    }
    if (next < data->def_value) {
        next += variant / KJ_STEPS;
        if (next > data->def_value) {
            value = data->def_value;
        } else {
            value = next;
        }
    } else if (next > data->def_value) {
        float factor = 1.0f;

        if (!gPL->active) {
            factor = REST_FACTOR;
        } else if (gPL->move) {
            factor = RUN_FACTOR;
        }
        next -= variant * factor / KJ_STEPS;
        if (next < data->def_value) {
            value = data->def_value;
        } else {
            value = next;
        }
    }
}

/*
================
CManpuku::SleepEvent

Reset Manpuku or apply its sleep rate per minute.
================
*/
void CManpuku::SleepEvent(int reset, float rate, int minutes)
{
    if (reset) {
        value = data->def_value;
    } else {
        value += rate * minutes;
        if (value < 0.0f) {
            value = 0.0f;
        }
        if (value > KJ_MAX) {
            value = KJ_MAX;
        }
    }
}

/*
================
CManpuku::SetKJFlag

Report the onset of hunger and clear it at the higher threshold.
================
*/
int CManpuku::SetKJFlag()
{
    int changed = FALSE;

    if (value <= data->mP0) {
        if (!(kjFlag & KJ_FLAG_P0)) {
            kjFlag |= KJ_FLAG_P0;
            changed = TRUE;
        }
    } else if (value >= data->mPE0) {
        if (kjFlag & KJ_FLAG_P0) {
            kjFlag &= ~KJ_FLAG_P0;
        }
    }
    return changed;
}

/*
================
CManpuku::SetLost

Keep Manpuku when a feeling is lost.
================
*/
void CManpuku::SetLost()
{
}

/*
================
CSuimin::CSuimin

Start Suimin with the value and rate from its table.
================
*/
CSuimin::CSuimin()
{
    data = &Suimin_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_SUIMIN;
}

/*
================
CSuimin::Reset

Reload Suimin and clear its state.
================
*/
void CSuimin::Reset()
{
    data = &Suimin_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_SUIMIN;
}

/*
================
CSuimin::SleepEvent

Reset Suimin or apply its sleep rate per minute.
================
*/
void CSuimin::SleepEvent(int reset, float rate, int minutes)
{
    if (reset) {
        value = data->def_value;
    } else {
        value += rate * minutes;
        if (value < 0.0f) {
            value = 0.0f;
        }
        if (value > KJ_MAX) {
            value = KJ_MAX;
        }
    }
}

/*
================
CSuimin::StepIt

Move Suimin toward its default by one step.
================
*/
void CSuimin::StepIt()
{
    float next = value;

    if (!enabled || !stepEnabled) {
        return;
    }
    if (next < data->def_value) {
        next += variant / KJ_STEPS;
        if (next > data->def_value) {
            value = data->def_value;
        } else {
            value = next;
        }
    } else if (next > data->def_value) {
        next -= variant / KJ_STEPS;
        if (next < data->def_value) {
            value = data->def_value;
        } else {
            value = next;
        }
    }
}

/*
================
CSuimin::SetKJFlag

Report the onset of sleepiness and clear it at the lower threshold.
================
*/
int CSuimin::SetKJFlag()
{
    int changed = FALSE;

    if (value >= data->mP0) {
        if (!(kjFlag & KJ_FLAG_P0)) {
            kjFlag |= KJ_FLAG_P0;
            changed = TRUE;
        }
    } else if (value <= data->mPE0) {
        if (kjFlag & KJ_FLAG_P0) {
            kjFlag &= ~KJ_FLAG_P0;
        }
    }
    return changed;
}

/*
================
CSuimin::SetLost

Keep Suimin when a feeling is lost.
================
*/
void CSuimin::SetLost()
{
}

/*
================
CAji::CAji

Start Aji with the value and rate from its table.
================
*/
CAji::CAji()
{
    data = &Aji_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_AJI;
}

/*
================
CAji::Reset

Reload Aji and clear its state.
================
*/
void CAji::Reset()
{
    data = &Aji_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_AJI;
}

/*
================
CAji::SleepEvent

Sleep leaves Aji alone.
================
*/
void CAji::SleepEvent(int reset, float rate, int minutes)
{
}

/*
================
CAji::SetKJFlag

Select a taste flag on either side of the neutral range.
================
*/
int CAji::SetKJFlag()
{
    int changed = FALSE;

    if (value <= data->mP0) {
        kjFlag |= KJ_FLAG_P0;
        changed = TRUE;
    } else if (value <= data->mP1) {
        kjFlag |= KJ_FLAG_P1;
        changed = TRUE;
    } else if (value >= data->mP3) {
        kjFlag |= KJ_FLAG_P3;
        changed = TRUE;
    } else if (value >= data->mP2) {
        kjFlag |= KJ_FLAG_P2;
        changed = TRUE;
    } else {
        kjFlag = 0;
    }
    return changed;
}

/*
================
CAji::StepIt

Move Aji toward its default by one step.
================
*/
void CAji::StepIt()
{
    float next = value;

    if (!enabled || !stepEnabled) {
        return;
    }
    if (next < data->def_value) {
        next += variant / KJ_STEPS;
        if (next > data->def_value) {
            value = data->def_value;
        } else {
            value = next;
        }
    } else if (next > data->def_value) {
        next -= variant / KJ_STEPS;
        if (next < data->def_value) {
            value = data->def_value;
        } else {
            value = next;
        }
    }
}

/*
================
CAji::SetLost

Keep Aji when a feeling is lost.
================
*/
void CAji::SetLost()
{
}

/*
================
COndo::COndo

Start Ondo with the value and rate from its table.
================
*/
COndo::COndo()
{
    data = &Ondo_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_ONDO;
}

/*
================
COndo::Reset

Reload Ondo and clear its state.
================
*/
void COndo::Reset()
{
    data = &Ondo_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_ONDO;
}

/*
================
COndo::SleepEvent

Sleep leaves Ondo alone.
================
*/
void COndo::SleepEvent(int reset, float rate, int minutes)
{
}

/*
================
COndo::SetKJFlag

Raise the temperature flag when clear and test its end threshold otherwise.
================
*/
int COndo::SetKJFlag()
{
    int changed = FALSE;

    if (!(kjFlag & KJ_FLAG_P0)) {
        kjFlag |= KJ_FLAG_P0;
        changed = TRUE;
    } else if (value <= data->mPE0) {
        if (kjFlag & KJ_FLAG_P0) {
            kjFlag &= ~KJ_FLAG_P0;
        }
    }
    return changed;
}

/*
================
COndo::StepIt

Move Ondo toward its default by one step.
================
*/
void COndo::StepIt()
{
    float next = value;

    if (!enabled || !stepEnabled) {
        return;
    }
    if (next < data->def_value) {
        next += variant / KJ_STEPS;
        if (next > data->def_value) {
            value = data->def_value;
        } else {
            value = next;
        }
    } else if (next > data->def_value) {
        next -= variant / KJ_STEPS;
        if (next < data->def_value) {
            value = data->def_value;
        } else {
            value = next;
        }
    }
}

/*
================
CLife::CLife

Start Life with the value and rate from its table.
================
*/
CLife::CLife()
{
    data = &Life_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_LIFE;
}

/*
================
CLife::Reset

Reload Life and clear its state.
================
*/
void CLife::Reset()
{
    data = &Life_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_LIFE;
}

/*
================
CLife::FlashValue

Commit pending changes to life and limit it to the normal range.
================
*/
void CLife::FlashValue()
{
    float next = value + pmValue * pmKandoJ;

    kandoJ = pmKandoJ;
    kandoK = pmKandoK;
    if (pmFlag) {
        next += pmKandoK;
    }
    if (next <= 0.0f) {
        value = 0.0f;
    } else if (next >= KJ_MAX) {
        value = KJ_MAX;
    } else {
        value = next;
    }
}

/*
================
CLife::SleepEvent

Negative sleep rates stop at the default. Positive rates stop at the maximum.
================
*/
void CLife::SleepEvent(int reset, float rate, int minutes)
{
    if (reset) {
        value = data->def_value;
    } else {
        float change = rate * minutes;

        value += change;
        if (change < 0.0f) {
            if (value < data->def_value) {
                value = data->def_value;
            }
        } else if (change >= 0.0f) {
            if (value > KJ_MAX) {
                value = KJ_MAX;
            }
        }
    }
}

/*
================
CLife::SetKJFlag

Track both life thresholds and report only the onset of low life.
================
*/
int CLife::SetKJFlag()
{
    int changed = FALSE;

    if (value <= data->mP0) {
        if (!(kjFlag & KJ_FLAG_P0)) {
            kjFlag |= KJ_FLAG_P0;
            changed = TRUE;
        }
    } else if (value >= data->mPE0) {
        if (kjFlag & KJ_FLAG_P0) {
            kjFlag &= ~KJ_FLAG_P0;
        }
    }
    if (value >= data->mP1) {
        if (!(kjFlag & KJ_FLAG_P1)) {
            kjFlag |= KJ_FLAG_P1;
        }
    } else if (value <= data->mPE1) {
        if (kjFlag & KJ_FLAG_P1) {
            kjFlag &= ~KJ_FLAG_P1;
        }
    }
    return changed;
}

/*
================
CLife::StepIt

Reduce the movement penalty at rest and remember the last movement state.
================
*/
void CLife::StepIt()
{
    static float v_val = 0.0f;  // The demo only reduces this value or clears it.
    float next = value;

    if (!enabled || !stepEnabled) {
        return;
    }
    if (!gPL->active) {
        if (next < data->def_value) {
            next += variant / KJ_STEPS;
            if (next > data->def_value) {
                value = data->def_value;
            } else {
                value = next;
            }
        } else if (next > data->def_value) {
            next -= variant / KJ_STEPS;
            if (next < data->def_value) {
                value = data->def_value;
            } else {
                value = next;
            }
        }
        if (v_val <= 0.0f) {
            v_val = 0.0f;
        } else {
            v_val -= LIFE_RELIEF / KJ_STEPS;
        }
        value -= v_val;
    } else if (!gPL->move) {
        if (v_val <= 0.0f) {
            v_val = 0.0f;
        } else {
            v_val -= LIFE_RELIEF / KJ_STEPS;
        }
        value -= v_val;
    } else {
        if (next < data->def_value) {
            next += variant / KJ_STEPS;
            if (next > data->def_value) {
                value = data->def_value;
            } else {
                value = next;
            }
        } else if (next > data->def_value) {
            next -= variant / KJ_STEPS;
            if (next < data->def_value) {
                value = data->def_value;
            } else {
                value = next;
            }
        }
        value -= v_val + LIFE_RUN_COST;
    }
    gPL->lastActive = gPL->active;
    gPL->lastMove = gPL->move;
}

/*
================
CLife::SetLost

Keep Life when a feeling is lost.
================
*/
void CLife::SetLost()
{
}
