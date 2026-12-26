/*
====================================================================================================

    kj_calc.c -- the curves by which one feeling changes another

    An effect (EFF_PARAM_0 to 2, tables in kj_dat.c) says for a value from 0 to 255 how large the change
    is: adj0 at 0, adj255 at 255, and adjpeek at up to two places between, peek. From one such point to
    the next goes a piece of a parabola of the order hari * 2 + 2 (hari, guess: how tight the bow is).
    It is flat at the one end or at the other: type says at which.

====================================================================================================
*/
#include "common.h"

static long double a;

/*
================
Calc_Type_0

A curve without a peak. It is flat at 0 with the type 0, and at 255 with the type 1.
================
*/
float Calc_Type_0(EFF_PARAM_0 *pPm, float pValue)
{
    float result = 0;
    int hari;

    hari = pPm->hari * 2 + 2;
    switch (pPm->type) {
    case 0:
        a = (pPm->adj255 - pPm->adj0) / pow(255.0, hari);
        result = a * pow(pValue, hari) + pPm->adj0;
        break;
    case 1:
        a = -((pPm->adj255 - pPm->adj0) / pow(-255.0, hari));
        result = a * pow(pValue - 255.0f, hari) + pPm->adj255;
        break;
    }
    return result;
}

/*
================
Calc_Type_1

A curve with one peak. With the type 0 it is flat at both ends, with the type 1 at the peak.
================
*/
float Calc_Type_1(EFF_PARAM_1 *pPm, float pValue)
{
    float result = 0;
    int hari;

    hari = pPm->hari * 2 + 2;
    switch (pPm->type) {
    case 0:
        if (pValue >= pPm->peek) {
            a = (pPm->adjpeek - pPm->adj255) / pow(255.0f - pPm->peek, hari);
            result = a * pow(pValue - 255.0f, hari) + pPm->adj255;
        } else {
            a = (pPm->adjpeek - pPm->adj0) / pow(pPm->peek, hari);
            result = a * pow(pValue, hari) + pPm->adj0;
        }
        break;
    case 1:
        if (pValue >= pPm->peek) {
            a = (pPm->adjpeek - pPm->adj255) / pow(pPm->peek - 255.0f, hari);
            result = -a * pow(pValue - pPm->peek, hari) + pPm->adjpeek;
        } else {
            a = (pPm->adjpeek - pPm->adj0) / pow(pPm->peek, hari);
            result = -a * pow(pValue - pPm->peek, hari) + pPm->adjpeek;
        }
        break;
    }
    return result;
}

/*
================
Calc_Type_2

A curve with two peaks and a straight line between them. With the type 0 it is flat at both ends, with the
type 1 at the peaks.
================
*/
float Calc_Type_2(EFF_PARAM_2 *pPm, float pValue)
{
    float result = 0;
    int hari;

    hari = pPm->hari * 2 + 2;
    switch (pPm->type) {
    case 0:
        if (pValue >= pPm->peek1) {
            a = (pPm->adjpeek1 - pPm->adj255) / pow(255.0f - pPm->peek1, hari);
            result = a * pow(pValue - 255.0f, hari) + pPm->adj255;
        } else if (pValue >= pPm->peek0) {
            a = (pPm->adjpeek1 - pPm->adjpeek0) / (pPm->peek1 - pPm->peek0);
            result = a * pValue + (pPm->adjpeek1 - a * pPm->peek1);
        } else {
            a = (pPm->adjpeek0 - pPm->adj0) / pow(pPm->peek0, hari);
            result = a * pow(pValue, hari) + pPm->adj0;
        }
        break;
    case 1:
        if (pValue >= pPm->peek1) {
            a = (pPm->adjpeek1 - pPm->adj255) / pow(pPm->peek1 - 255.0f, hari);
            result = -a * pow(pValue - pPm->peek1, hari) + pPm->adjpeek1;
        } else if (pValue >= pPm->peek0) {
            a = (pPm->adjpeek1 - pPm->adjpeek0) / (pPm->peek1 - pPm->peek0);
            result = a * pValue + (pPm->adjpeek1 - a * pPm->peek1);
        } else {
            a = (pPm->adjpeek0 - pPm->adj0) / pow(pPm->peek0, hari);
            result = -a * pow(pValue - pPm->peek0, hari) + pPm->adjpeek0;
        }
        break;
    }
    return result;
}
