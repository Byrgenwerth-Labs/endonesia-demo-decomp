// core.c -- the drawing of a picture, from the camera and the light to the effects in front of everything
//
// The common structures of the drawing code stand here, too: the camera (view), the light, the fog, the shadow and the lists of what is drawn.

#include "common.h"
#include "../disp/inline.h"

#define KKMAIN_INIT 0                     // TASK.mode of kkMain
#define KKMAIN_READY 1
#define KKMAIN_RUN 2

KK_SCREEN screen = { 4096.0f, 1.0f, 0.6f, { { 0.0f } }, { 0.0f } };
KK_VIEW view;
KK_LIGHT light;
KK_LIGHT room_light;
KK_FOG_ALPHA kkfog;
sceDmaChan *dmaGIF;
KK_SHADOW kks;
KK_FIELD *kkf;
APD_WORK *apdw_buff[2048];
int apdw_max;
APD_WORK *apdw_buff2[2048];
int apdw_max2;

/*
================
otkSetScreenAnm

Puts a picture with a place on the screen into the list that kkMain draws last. The list is sorted by pos[2], the highest first: what has a low one
lies in front.
================
*/
int otkSetScreenAnm(APD_WORK *pAPD)
{
    int i;
    int j;
    APD_WORK *t;

    if (apdw_max2 >= 2048) {
        return apdw_max2;
    }
    apdw_buff2[apdw_max2] = pAPD;
    apdw_max2++;

    for (i = 1; i < apdw_max2; i++) {
        for (j = i; j > 0; j--) {
            if (apdw_buff2[j]->pos[2] < apdw_buff2[j - 1]->pos[2]) {
                break;
            }
            t = apdw_buff2[j];
            apdw_buff2[j] = apdw_buff2[j - 1];
            apdw_buff2[j - 1] = t;
        }
    }
    return apdw_max2;
}

/*
================
kkMain

The task that draws the picture. What only a menu or the message board covers isn't drawn while VIEW_COVERED is set.
================
*/
void kkMain(TASK *pTask)
{
    ACTOR *pActor;

    switch (pTask->mode) {
    case KKMAIN_INIT:
        dmaGIF = sceDmaGetChan(SCE_DMA_GIF);
        screen.scrz = 4096.0f;
        pTask->mode++;
        break;
    case KKMAIN_READY:
        kkInitLight();
        kkInitField();
        kkInitView();
        kkInitGauge();
        kkInitEmotion();
        kkInitEffect();
        kkSetShadow(&kks, 256, 256, 160);
        kkSetFog(&kkfog, 0.0f, 255.0f, 10000.0f, 20000.0f);
        kkSetAlpha(&kkfog, 128.0f, 128.0f, 500.0f, 100.0f);
        kkSetFogColor(&kkfog, 128, 128, 128);

        pGameWork->room_no = 0;
        pTask->mode++;
        break;
    case KKMAIN_RUN:
        kkRisingSun();
        kkCalcFogAlpha(&kkfog);
        kkUpdateLight();
        kkCopyMatrix(light.k, kkfog.k);
        kkCopyMatrix(room_light.k, kkfog.k);

        kkLoadParticleTex();
        kkSetCam();
        if (view.mode == VIEW_PLAYER) {
            kkExecEffect();
        }
        kkExecParticleNonBlock();
        kkExecGauge();
        kkSetVu1Env();

        if ((view.flg & VIEW_COVERED) == 0) {
            kkBackgroundMakePacet();
            kkFieldMakePacket();

            for (pActor = pGameWork->actor_list; pActor; pActor = pActor->next) {
                if (!pActor->anm) {
                    continue;
                }
                kkCopyVector(pActor->anm->pos, pActor->pos);
                if ((pActor->anm->flg & APD_PAUSED) == 0) {
                    pActor->anm->trig_code = kkApdTimer(pActor->anm);
                }
                if (pActor != pGameWork->pactPlayer) {
                    if (pActor->anm->flg & APD_SCREEN) {
                        otkSetScreenAnm(pActor->anm);
                    } else if (pActor->disp_proc) {
                        RECT rect;          // the part of the world, seen from above, that is near enough to what the camera looks at

                        if (pActor->flg & ACTOR_HIDDEN) {
                            continue;
                        }
                        if (pActor->anm->flg & APD_ON_GROUND) {
                            kkSetY(pActor->pos);
                        }
                        SetRect(&rect, (int) view.tpos[0] - pActor->disp_w / 2, -(int) view.tpos[2] - pActor->disp_h / 2, pActor->disp_w,
                                pActor->disp_h);
                        if (IsPtInRect(&rect, (int) pActor->pos[0], (int) pActor->pos[2])) {
                            if (pActor->anm->flg & APD_ON_GROUND) {
                                kkSetY(pActor->pos);
                            }
                            pActor->flg |= ACTOR_SHOWN;
                            apdw_max = disp_anime(pActor->anm, apdw_max);
                        } else {
                            pActor->flg &= ~ACTOR_SHOWN;
                        }
                    }
                } else {
                    if (pActor->disp_proc) {
                        apdw_max = disp_anime(pActor->anm, apdw_max);
                    }
                }
            }
            sceGsSyncPath(0, 0);

            kkDrawWorldParticle(9);
            if ((kkf->flg & 0x4) == 0) {    // nothing in the program sets it
                kkEmbossOff(kke.emboss, kke.emboss * 0.5f, 128.0f);
            }
            kkWetMakePacket();
            kkSeaSortPacket();
            sceGsSyncPath(0, 0);
            if (kke.flg & KKE_RAIN) {
                kkApdLineSortPacket(kkrain, APD_RAIN);
            }
            kkSortParticles();
            sceDmaSendN(dmaGIF, &kks.giftag, kks.size + 1);
            sceGsSyncPath(0, 0);
            otkApdMakePacket(apdw_buff, apdw_max);
        }
        kkDispEffect();
        {
            int i;

            for (i = 0; i < apdw_max2; i++) {
                if ((apdw_buff2[i]->flg & APD_HIDDEN) == 0) {
                    disp_2d_anime(apdw_buff2[i]);
                }
            }
        }
        kkViewMaskTop();
        break;
    case TASK_MODE_KILL:
        switch (view.mode) {
        case VIEW_MENU_START:
        case VIEW_MENU_OPEN:
        case VIEW_MENU:
        case VIEW_MENU_CLOSE:
            kkEndMenu();
            break;
        }
        kkRemoveEmotion();
        kkRemoveGauge();
        break;
    }
}
