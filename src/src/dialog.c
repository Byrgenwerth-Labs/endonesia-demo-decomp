// dialog.c -- lets the player choose one of the texts that act_menu_dialog has put on the screen

#include "common.h"

#define DIALOG_CHOOSE 30                  // dialog_mode, which counts the pictures before the choice and after it
#define DIALOG_END 61

static int dialog_mode;

/*
================
InitDialog
================
*/
void InitDialog(void)
{
    dialog_mode = 0;
}

/*
================
dialog_proc

Is called once for each picture. TRUE: the player has chosen, half a second ago, and pDialog->nSelected is the text.
================
*/
int dialog_proc(DIALOG *pDialog)
{
    int i;

    switch (dialog_mode) {
    case DIALOG_CHOOSE:
        if (system_data.PadTrig & SCE_PADLup) {
            pDialog->nSelected--;
            if (pDialog->nSelected < 0) {
                pDialog->nSelected = 0;
            }
        } else if (system_data.PadTrig & SCE_PADLdown) {
            pDialog->nSelected++;
            if (pDialog->nSelected >= pDialog->nItem) {
                pDialog->nSelected = pDialog->nItem - 1;
            }
        } else if (system_data.PadTrig & SCE_PADRright) {
            dialog_mode = DIALOG_CHOOSE + 1;
        }
        break;
    case DIALOG_END:
        return TRUE;
    default:
        dialog_mode++;
        break;
    }

    for (i = 0; i < pDialog->nItem; i++) {
        TEXT2 *pText = &pDialog->text[i];

        if (i == pDialog->nSelected) {
            pText->anm->rgba[3] = 128.0f;
        } else {
            pText->anm->rgba[3] = 32.0f;
        }
        otkSetScreenAnm(pDialog->text[i].anm);
    }
    return FALSE;
}
