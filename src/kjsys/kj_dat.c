/*
====================================================================================================

    kj_dat.c -- the characters' feelings: borders, values at the start, and what each does to others

    A feeling has a value from 0 to 255. Its KJ_DATA has the borders of its stages (mP0 to mP3, and
    mPE0 to mPE3 for their ends: guess), the value at the start, the one it goes back to, how fast it
    does (variant), and the list of its effects. An effect says in its head which feeling it changes
    and how. EFF_PARAM_0 has one straight or bent line from adj0 to adj255, EFF_PARAM_1 a peak in
    between, EFF_PARAM_2 two; Calc_Type_0 to Calc_Type_2 in kj_calc.c work them out.

    The names are Japanese: Manpuku is a full stomach, Suimin sleep, Aji taste, Ondo warmth, Kirei
    cleanliness, Kakkoii looks, Tanoshii joy, Kanashii sorrow, Kowai fear, Itai pain.

====================================================================================================
*/
#include "common.h"

const char kj_data_name[] = { "1107.dat" };

static EFF_PARAM_2 Manpuku_Eff_0 = { { 2, 2, 0, 2 }, 0, 64.0f, 192.0f, 64.0f, 0.0f, 0.0f, -96.0f, 0 };
static EFF_PARAM_1 Manpuku_Eff_1 = { { 1, 21, 0, 0 }, 0, 1.0f, -0.8f, 0.0f, 0.0f, 0 };
static void *Manpuku_Eff_Tbl[] = { &Manpuku_Eff_0, &Manpuku_Eff_1 };
KJ_DATA Manpuku_Data = { "Manpuku", 2, 1, 255, 0, 0, 2, 240, 0, 0, 128, 0, 0.4f, Manpuku_Eff_Tbl };

static EFF_PARAM_1 Suimin_Eff_0 = { { 1, 21, 0, 0 }, 0, 254.0f, 0.0f, 0.0f, -0.8f, 0 };
static void *Suimin_Eff_Tbl[] = { &Suimin_Eff_0 };
KJ_DATA Suimin_Data = { "Suimin", 1, 254, 0, 0, 0, 253, 0, 0, 0, 0, 255, 0.4703f, Suimin_Eff_Tbl };

static EFF_PARAM_2 Aji_Eff_0 = { { 2, 21, 1, 0 }, 0, 112.0f, 144.0f, -48.0f, 0.0f, 0.0f, 64.0f, 0 };
static void *Aji_Eff_Tbl[] = { &Aji_Eff_0 };
KJ_DATA Aji_Data = { "Aji", 1, 32, 96, 160, 224, 0, 0, 0, 0, 128, 128, 128.0f, Aji_Eff_Tbl };

static void *Ondo_Eff_Tbl[] = { };
KJ_DATA Ondo_Data = { "Ondo", 0, 24, 48, 208, 232, 0, 0, 0, 0, 128, 128, 0.0f, Ondo_Eff_Tbl };

static void *Kirei_Eff_Tbl[] = { };
KJ_DATA Kirei_Data = { "Kirei", 0, 128, 0, 0, 0, 72, 0, 0, 0, 0, 0, 0.35f, Kirei_Eff_Tbl };

static EFF_PARAM_0 Kakkoii_Eff_0 = { { 0, 21, 0, 0 }, 0, 0.0f, 64.0f, 0 };
static void *Kakkoii_Eff_Tbl[] = { &Kakkoii_Eff_0 };
KJ_DATA Kakkoii_Data = { "Kakkoii", 1, 128, 100, 150, 200, 72, 100, 150, 200, 0, 0, 0.35f, Kakkoii_Eff_Tbl };

static EFF_PARAM_0 Tanoshii_Eff_0 = { { 0, 21, 1, 0 }, 0, 0.0f, 64.0f, 0 };
static void *Tanoshii_Eff_Tbl[] = { &Tanoshii_Eff_0 };
KJ_DATA Tanoshii_Data = { "Tanoshii", 1, 128, 100, 150, 200, 72, 100, 150, 200, 0, 0, 0.35f, Tanoshii_Eff_Tbl };

static void *Kawaiso_Eff_Tbl[] = { };
KJ_DATA Kawaiso_Data = { "Kawaiso", 0, 128, 100, 150, 200, 72, 100, 150, 200, 0, 0, 0.35f, Kawaiso_Eff_Tbl };

static void *Hazukashii_Eff_Tbl[] = { };
KJ_DATA Hazukashii_Data = { "Hazukashii", 0, 128, 100, 150, 200, 72, 100, 150, 200, 0, 0, 0.35f, Hazukashii_Eff_Tbl };

static void *Sabishii_Eff_Tbl[] = { };
KJ_DATA Sabishii_Data = { "Sabishii", 0, 128, 100, 150, 200, 72, 100, 150, 200, 0, 0, 0.35f, Sabishii_Eff_Tbl };

static EFF_PARAM_0 Kanashii_Eff_0 = { { 0, 21, 1, 0 }, 0, 0.0f, -64.0f, 0 };
static void *Kanashii_Eff_Tbl[] = { &Kanashii_Eff_0 };
KJ_DATA Kanashii_Data = { "Kanashii", 1, 128, 100, 150, 200, 72, 100, 150, 200, 0, 0, 0.35f, Kanashii_Eff_Tbl };

static void *Kimigawarui_Eff_Tbl[] = { };
KJ_DATA Kimigawarui_Data = { "Kimigawarui", 0, 128, 100, 150, 200, 72, 100, 150, 200, 0, 0, 0.35f, Kimigawarui_Eff_Tbl };

static void *Fuan_Eff_Tbl[] = { };
KJ_DATA Fuan_Data = { "Fuan", 0, 128, 100, 150, 200, 72, 100, 150, 200, 0, 0, 0.35f, Fuan_Eff_Tbl };

static void *Kowai_Eff_Tbl[] = { };
KJ_DATA Kowai_Data = { "Kowai", 0, 128, 100, 150, 200, 72, 100, 150, 200, 0, 0, 0.35f, Kowai_Eff_Tbl };

static void *Iraira_Eff_Tbl[] = { };
KJ_DATA Iraira_Data = { "Iraira", 0, 128, 100, 150, 200, 72, 100, 150, 200, 0, 0, 0.35f, Iraira_Eff_Tbl };

static void *Kuyashii_Eff_Tbl[] = { };
KJ_DATA Kuyashii_Data = { "Kuyashii", 0, 128, 100, 150, 200, 72, 100, 150, 200, 0, 0, 0.35f, Kuyashii_Eff_Tbl };

static void *Wakaranai_Eff_Tbl[] = { };
KJ_DATA Wakaranai_Data = { "Wakaranai", 0, 128, 100, 150, 200, 72, 100, 150, 200, 0, 0, 0.35f, Wakaranai_Eff_Tbl };

static EFF_PARAM_0 Kimochiwarui_Eff_0 = { { 0, 21, 1, 0 }, 0, 0.0f, -64.0f, 0 };
static void *Kimochiwarui_Eff_Tbl[] = { &Kimochiwarui_Eff_0 };
KJ_DATA Kimochiwarui_Data = { "Kimochiwarui", 1, 128, 100, 150, 200, 72, 100, 150, 200, 0, 0, 0.5f, Kimochiwarui_Eff_Tbl };

static void *Kusai_Eff_Tbl[] = { };
KJ_DATA Kusai_Data = { "Kusai", 0, 128, 100, 150, 200, 72, 100, 150, 200, 0, 0, 0.0f, Kusai_Eff_Tbl };

static void *Kayui_Eff_Tbl[] = { };
KJ_DATA Kayui_Data = { "Kayui", 0, 128, 100, 150, 200, 72, 100, 150, 200, 0, 0, 0.5f, Kayui_Eff_Tbl };

static void *Itai_Eff_Tbl[] = { };
KJ_DATA Itai_Data = { "Itai", 0, 128, 100, 150, 200, 72, 100, 150, 200, 0, 0, 3.0f, Itai_Eff_Tbl };

static void *Life_Eff_Tbl[] = { };
KJ_DATA Life_Data = { "Life", 0, 48, 256, 0, 0, 49, 256, 0, 0, 255, 0, 0.0f, Life_Eff_Tbl };

static void *Samui_Eff_Tbl[] = { };
KJ_DATA Samui_Data = { "Samui", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, Samui_Eff_Tbl };
