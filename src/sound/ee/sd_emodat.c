// sd_emodat.c -- which channels of a zone's music are heard, by how the player feels

#include "common.h"

/*
A zone's music has 16 channels, and Emo_SetSeqCh lets those sound that have a 1 here. There is a table for each zone (1 to 9)
and for each level: the worst, lv_5, comes first, the best, lv4, last, and there is no level 0. Places 9 to 13 are free.
*/

static unsigned char _ent_lv4[16] = { 1, 1, 1, 1, 1, 1, 1 };
static unsigned char _ent_lv3[16] = { 0, 0, 0, 1, 1, 1, 1 };
static unsigned char _ent_lv2[16] = { 0, 0, 0, 0, 0, 1, 1 };
static unsigned char _ent_lv1[16] = { 0, 0, 0, 0, 0, 0, 0, 1 };
static unsigned char _ent_lv_1[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1 };
static unsigned char _ent_lv_2[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1 };
static unsigned char _ent_lv_3[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1 };
static unsigned char _ent_lv_4[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 1, 1 };
static unsigned char _ent_lv_5[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1 };
static unsigned char *_ent[14] =
        { _ent_lv_5, _ent_lv_4, _ent_lv_3, _ent_lv_2, _ent_lv_1, _ent_lv1, _ent_lv2, _ent_lv3, _ent_lv4 };
static unsigned char _iseki_lv4[16] = { 1, 1, 1, 1, 0, 1 };
static unsigned char _iseki_lv3[16] = { 0, 0, 1, 1, 0, 1 };
static unsigned char _iseki_lv2[16] = { 0, 0, 0, 0, 1, 1 };
static unsigned char _iseki_lv1[16] = { 0, 0, 0, 0, 0, 1 };
static unsigned char _iseki_lv_1[16] = { 0, 0, 0, 0, 0, 0, 1 };
static unsigned char _iseki_lv_2[16] = { 0, 0, 0, 0, 0, 0, 1, 1 };
static unsigned char _iseki_lv_3[16] = { 0, 0, 0, 0, 0, 0, 1, 0, 1, 1 };
static unsigned char _iseki_lv_4[16] = { 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 1, 1 };
static unsigned char _iseki_lv_5[16] = { 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 1, 1, 1, 1 };
static unsigned char *_iseki[14] = {
    _iseki_lv_5, _iseki_lv_4, _iseki_lv_3, _iseki_lv_2, _iseki_lv_1, _iseki_lv1, _iseki_lv2, _iseki_lv3,
    _iseki_lv4
};
static unsigned char _fancy_lv4[16] = { 0, 1, 1, 1, 1, 1, 1 };
static unsigned char _fancy_lv3[16] = { 0, 1, 1, 1 };
static unsigned char _fancy_lv2[16] = { 0, 1, 1 };
static unsigned char _fancy_lv1[16] = { 1 };
static unsigned char _fancy_lv_1[16] = { 0, 0, 0, 0, 0, 0, 0, 1 };
static unsigned char _fancy_lv_2[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1 };
static unsigned char _fancy_lv_3[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1 };
static unsigned char _fancy_lv_4[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 1, 1 };
static unsigned char _fancy_lv_5[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 1, 1, 1 };
static unsigned char *_fancy[14] = {
    _fancy_lv_5, _fancy_lv_4, _fancy_lv_3, _fancy_lv_2, _fancy_lv_1, _fancy_lv1, _fancy_lv2, _fancy_lv3,
    _fancy_lv4
};
static unsigned char _mori_lv4[16] = { 0, 0, 1, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 1 };
static unsigned char _mori_lv3[16] = { 0, 0, 1, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1 };
static unsigned char _mori_lv2[16] = { 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 };
static unsigned char _mori_lv1[16] = { 0, 0, 0, 1 };
static unsigned char _mori_lv_1[16] = { 0, 1 };
static unsigned char _mori_lv_2[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1 };
static unsigned char _mori_lv_3[16] = { 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1 };
static unsigned char _mori_lv_4[16] = { 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 1 };
static unsigned char _mori_lv_5[16] = { 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 0, 1 };
static unsigned char *_mori[14] =
        { _mori_lv_5, _mori_lv_4, _mori_lv_3, _mori_lv_2, _mori_lv_1, _mori_lv1, _mori_lv2, _mori_lv3, _mori_lv4 };
static unsigned char _jangle_lv4[16] = { 1, 1, 1, 1, 1, 1, 1 };
static unsigned char _jangle_lv3[16] = { 1, 0, 0, 1, 1, 1, 1 };
static unsigned char _jangle_lv2[16] = { 1, 0, 0, 1, 0, 0, 1 };
static unsigned char _jangle_lv1[16] = { 0, 0, 0, 0, 0, 0, 0, 1 };
static unsigned char _jangle_lv_1[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 };
static unsigned char _jangle_lv_2[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1 };
static unsigned char _jangle_lv_3[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 1, 1, 1 };
static unsigned char _jangle_lv_4[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 1, 1, 1 };
static unsigned char _jangle_lv_5[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1 };
static unsigned char *_jangle[14] = {
    _jangle_lv_5, _jangle_lv_4, _jangle_lv_3, _jangle_lv_2, _jangle_lv_1, _jangle_lv1, _jangle_lv2, _jangle_lv3,
    _jangle_lv4
};
static unsigned char _arechi_lv4[16] = { 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 1, 1, 1 };
static unsigned char _arechi_lv3[16] = { 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 1 };
static unsigned char _arechi_lv2[16] = { 0, 0, 0, 0, 0, 0, 0, 1, 1 };
static unsigned char _arechi_lv1[16] = { 0, 0, 0, 0, 0, 0, 1 };
static unsigned char _arechi_lv_1[16] = { 0, 0, 0, 0, 0, 1 };
static unsigned char _arechi_lv_2[16] = { 1, 1 };
static unsigned char _arechi_lv_3[16] = { 1, 1, 1 };
static unsigned char _arechi_lv_4[16] = { 1, 1, 1, 1, 0, 0, 1 };
static unsigned char _arechi_lv_5[16] = { 1, 1, 1, 1, 1 };
static unsigned char *_arechi[14] = {
    _arechi_lv_5, _arechi_lv_4, _arechi_lv_3, _arechi_lv_2, _arechi_lv_1, _arechi_lv1, _arechi_lv2, _arechi_lv3,
    _arechi_lv4
};
static unsigned char _lonly_lv4[16] = { 1, 1, 1, 1, 1, 1, 1 };
static unsigned char _lonly_lv3[16] = { 1, 1, 1, 1, 1 };
static unsigned char _lonly_lv2[16] = { 1, 0, 0, 1, 1 };
static unsigned char _lonly_lv1[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 };
static unsigned char _lonly_lv_1[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 };
static unsigned char _lonly_lv_2[16] = { 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 1 };
static unsigned char _lonly_lv_3[16] = { 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 1, 1 };
static unsigned char _lonly_lv_4[16] = { 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 1, 1, 1 };
static unsigned char _lonly_lv_5[16] = { 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 1, 1, 1, 1, 1 };
static unsigned char *_lonly[14] = {
    _lonly_lv_5, _lonly_lv_4, _lonly_lv_3, _lonly_lv_2, _lonly_lv_1, _lonly_lv1, _lonly_lv2, _lonly_lv3,
    _lonly_lv4
};
static unsigned char _yama_lv4[16] = { 1, 1, 1, 1, 1, 1, 1 };
static unsigned char _yama_lv3[16] = { 1, 1, 1, 1, 0, 0, 1 };
static unsigned char _yama_lv2[16] = { 0, 1, 0, 1, 0, 0, 1 };
static unsigned char _yama_lv1[16] = { 0, 0, 0, 1, 0, 0, 0, 1 };
static unsigned char _yama_lv_1[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1 };
static unsigned char _yama_lv_2[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 1 };
static unsigned char _yama_lv_3[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 1, 0, 1 };
static unsigned char _yama_lv_4[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 1, 1, 0, 1 };
static unsigned char _yama_lv_5[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 1 };
static unsigned char *_yama[14] =
        { _yama_lv_5, _yama_lv_4, _yama_lv_3, _yama_lv_2, _yama_lv_1, _yama_lv1, _yama_lv2, _yama_lv3, _yama_lv4 };
static unsigned char _more_lv4[16] = { 1, 1, 1, 1, 0, 1 };
static unsigned char _more_lv3[16] = { 0, 0, 1, 1, 0, 1 };
static unsigned char _more_lv2[16] = { 0, 0, 0, 0, 1, 1 };
static unsigned char _more_lv1[16] = { 0, 0, 0, 0, 0, 1 };
static unsigned char _more_lv_1[16] = { 0, 0, 0, 0, 0, 0, 1 };
static unsigned char _more_lv_2[16] = { 0, 0, 0, 0, 0, 0, 1, 1 };
static unsigned char _more_lv_3[16] = { 0, 0, 0, 0, 0, 0, 1, 0, 1, 1 };
static unsigned char _more_lv_4[16] = { 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 1, 1 };
static unsigned char _more_lv_5[16] = { 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 1, 1, 1, 1 };
static unsigned char *_more[14] =
        { _more_lv_5, _more_lv_4, _more_lv_3, _more_lv_2, _more_lv_1, _more_lv1, _more_lv2, _more_lv3, _more_lv4 };
unsigned char **emo_ch[11] = { NULL, _ent, _iseki, _fancy, _mori, _jangle, _arechi, _lonly, _yama, _more, NULL };
