// kj_1.cc -- feelings with the standard CKanjo behavior
//
// Each class selects its own data and position in KJT. Reset restores the value and rate from the
// table before resetting the state shared by all feelings. The other virtual methods come from CKanjo.

#include "kj.h"

CKirei *Kirei;
CKakkoii *Kakkoii;
CTanoshii *Tanoshii;
CKawaiso *Kawaiso;
CHazukashii *Hazukashii;
CSabishii *Sabishii;
CKanashii *Kanashii;
CKimigawarui *Kimigawarui;
CFuan *Fuan;
CKowai *Kowai;
CIraira *Iraira;
CKuyashii *Kuyashii;
CWakaranai *Wakaranai;
CKimochiwarui *Kimochiwarui;
CKusai *Kusai;
CKayui *Kayui;
CItai *Itai;
CSamui *Samui;

/*
================
CKirei::CKirei

Start Kirei with the value and rate from its table.
================
*/
CKirei::CKirei()
{
    data = &Kirei_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_KIREI;
}

/*
================
CKirei::Reset

Reload Kirei and clear its state.
================
*/
void CKirei::Reset()
{
    data = &Kirei_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_KIREI;
}

/*
================
CKakkoii::CKakkoii

Start Kakkoii with the value and rate from its table.
================
*/
CKakkoii::CKakkoii()
{
    data = &Kakkoii_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_KAKKOII;
}

/*
================
CKakkoii::Reset

Reload Kakkoii and clear its state.
================
*/
void CKakkoii::Reset()
{
    data = &Kakkoii_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_KAKKOII;
}

/*
================
CTanoshii::CTanoshii

Start Tanoshii with the value and rate from its table.
================
*/
CTanoshii::CTanoshii()
{
    data = &Tanoshii_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_TANOSHII;
}

/*
================
CTanoshii::Reset

Reload Tanoshii and clear its state.
================
*/
void CTanoshii::Reset()
{
    data = &Tanoshii_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_TANOSHII;
}

/*
================
CKawaiso::CKawaiso

Start Kawaiso with the value and rate from its table.
================
*/
CKawaiso::CKawaiso()
{
    data = &Kawaiso_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_KAWAISO;
}

/*
================
CKawaiso::Reset

Reload Kawaiso and clear its state.
================
*/
void CKawaiso::Reset()
{
    data = &Kawaiso_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_KAWAISO;
}

/*
================
CHazukashii::CHazukashii

Start Hazukashii with the value and rate from its table.
================
*/
CHazukashii::CHazukashii()
{
    data = &Hazukashii_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_HAZUKASHII;
}

/*
================
CHazukashii::Reset

Reload Hazukashii and clear its state.
================
*/
void CHazukashii::Reset()
{
    data = &Hazukashii_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_HAZUKASHII;
}

/*
================
CSabishii::CSabishii

Start Sabishii with the value and rate from its table.
================
*/
CSabishii::CSabishii()
{
    data = &Sabishii_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_SABISHII;
}

/*
================
CSabishii::Reset

Reload Sabishii and clear its state.
================
*/
void CSabishii::Reset()
{
    data = &Sabishii_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_SABISHII;
}

/*
================
CKanashii::CKanashii

Start Kanashii with the value and rate from its table.
================
*/
CKanashii::CKanashii()
{
    data = &Kanashii_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_KANASHII;
}

/*
================
CKanashii::Reset

Reload Kanashii and clear its state.
================
*/
void CKanashii::Reset()
{
    data = &Kanashii_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_KANASHII;
}

/*
================
CKimigawarui::CKimigawarui

Start Kimigawarui with the value and rate from its table.
================
*/
CKimigawarui::CKimigawarui()
{
    data = &Kimigawarui_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_KIMIGAWARUI;
}

/*
================
CKimigawarui::Reset

Reload Kimigawarui and clear its state.
================
*/
void CKimigawarui::Reset()
{
    data = &Kimigawarui_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_KIMIGAWARUI;
}

/*
================
CFuan::CFuan

Start Fuan with the value and rate from its table.
================
*/
CFuan::CFuan()
{
    data = &Fuan_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_FUAN;
}

/*
================
CFuan::Reset

Reload Fuan and clear its state.
================
*/
void CFuan::Reset()
{
    data = &Fuan_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_FUAN;
}

/*
================
CKowai::CKowai

Start Kowai with the value and rate from its table.
================
*/
CKowai::CKowai()
{
    data = &Kowai_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_KOWAI;
}

/*
================
CKowai::Reset

Reload Kowai and clear its state.
================
*/
void CKowai::Reset()
{
    data = &Kowai_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_KOWAI;
}

/*
================
CIraira::CIraira

Start Iraira with the value and rate from its table.
================
*/
CIraira::CIraira()
{
    data = &Iraira_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_IRAIRA;
}

/*
================
CIraira::Reset

Reload Iraira and clear its state.
================
*/
void CIraira::Reset()
{
    data = &Iraira_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_IRAIRA;
}

/*
================
CKuyashii::CKuyashii

Start Kuyashii with the value and rate from its table.
================
*/
CKuyashii::CKuyashii()
{
    data = &Kuyashii_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_KUYASHII;
}

/*
================
CKuyashii::Reset

Reload Kuyashii and clear its state.
================
*/
void CKuyashii::Reset()
{
    data = &Kuyashii_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_KUYASHII;
}

/*
================
CWakaranai::CWakaranai

Start Wakaranai with the value and rate from its table.
================
*/
CWakaranai::CWakaranai()
{
    data = &Wakaranai_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_WAKARANAI;
}

/*
================
CWakaranai::Reset

Reload Wakaranai and clear its state.
================
*/
void CWakaranai::Reset()
{
    data = &Wakaranai_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_WAKARANAI;
}

/*
================
CKimochiwarui::CKimochiwarui

Start Kimochiwarui with the value and rate from its table.
================
*/
CKimochiwarui::CKimochiwarui()
{
    data = &Kimochiwarui_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_KIMOCHIWARUI;
}

/*
================
CKimochiwarui::Reset

Reload Kimochiwarui and clear its state.
================
*/
void CKimochiwarui::Reset()
{
    data = &Kimochiwarui_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_KIMOCHIWARUI;
}

/*
================
CKusai::CKusai

Start Kusai with the value and rate from its table.
================
*/
CKusai::CKusai()
{
    data = &Kusai_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_KUSAI;
}

/*
================
CKusai::Reset

Reload Kusai and clear its state.
================
*/
void CKusai::Reset()
{
    data = &Kusai_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_KUSAI;
}

/*
================
CKayui::CKayui

Start Kayui with the value and rate from its table.
================
*/
CKayui::CKayui()
{
    data = &Kayui_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_KAYUI;
}

/*
================
CKayui::Reset

Reload Kayui and clear its state.
================
*/
void CKayui::Reset()
{
    data = &Kayui_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_KAYUI;
}

/*
================
CItai::CItai

Start Itai with the value and rate from its table.
================
*/
CItai::CItai()
{
    data = &Itai_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_ITAI;
}

/*
================
CItai::Reset

Reload Itai and clear its state.
================
*/
void CItai::Reset()
{
    data = &Itai_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_ITAI;
}

/*
================
CSamui::CSamui

Start Samui with the value and rate from its table.
================
*/
CSamui::CSamui()
{
    data = &Samui_Data;
    value = data->start_value;
    variant = data->variant;
    no = KJ_SAMUI;
}

/*
================
CSamui::Reset

Reload Samui and clear its state.
================
*/
void CSamui::Reset()
{
    data = &Samui_Data;
    value = data->start_value;
    variant = data->variant;
    CKanjo::Reset();
    no = KJ_SAMUI;
}
