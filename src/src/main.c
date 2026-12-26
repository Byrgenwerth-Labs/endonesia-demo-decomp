/*
====================================================================================================

    main.c -- starts the machine, runs the list of tasks once for each picture, and reads the
    controllers

    root_task is the first task. It starts exo_main (game.c), and that everything else.

====================================================================================================
*/
#include "common.h"

#define PAD_DIGITAL 0                     // SYSTEM_DATA.PadMode
#define PAD_ANALOG 1
#define PAD_PRESSURE 2                    // knows how hard a button is pressed

#define KEYS_RESET_READY (SCE_PADL1 | SCE_PADR1 | SCE_PADL2 | SCE_PADR2 | SCE_PADselect)
#define KEYS_RESET (KEYS_RESET_READY | SCE_PADstart)

#define GAUGE_REGS 0x444410               // the registers of the values, from the right to the left: PRIM, RGBAQ, XYZF2 four times

int peak = 0;
SYSTEM_DATA system_data;
int odev;                                 // which half of the picture's lines is on the screen
int fr;                                   // the buffer that is drawn into: 0 or 1
int timer;
sceGsDBuff db;
static u_long128 pad_dma_buf[2][16];
TASK *sys_task;
u_char rdata[32];
u_char rdata1[32];
sceDmaChan *dmaToSpr;
sceDmaChan *dmaFromSpr;
u_int ab;                                 // the same as fr, for ScreenCheck
sceGsDBuff db2;
PAD_READ_WORK pad1;
PAD_READ_WORK pad2;

/*
================
boot

Loads the programs of the I/O processor.
================
*/
void boot(void)
{
    sceSifInitRpc(0);
    scePrintf("CDINIT\n");
    sceCdInit(SCECdINIT);

    while (!sceSifRebootIop("cdrom0:\\ENDNESIA\\MODULES\\IOPRP205.IMG;1")) {
    }
    while (!sceSifSyncIop()) {
    }

    sceSifInitRpc(0);
    sceSifInitIopHeap();
    sceSifLoadFileReset();
    sceCdInit(SCECdINIT);
    sceCdMmode(SCECdDVD);
    sceFsReset();

    while (sceSifLoadModule("cdrom0:\\ENDNESIA\\MODULES\\SIO2MAN.IRX;1", 0, NULL) < 0) {
    }
    while (sceSifLoadModule("cdrom0:\\ENDNESIA\\MODULES\\PADMAN.IRX;1", 0, NULL) < 0) {
    }
    while (sceSifLoadModule("cdrom0:\\ENDNESIA\\MODULES\\MCMAN.IRX;1", 0, NULL) < 0) {
    }
    while (sceSifLoadModule("cdrom0:\\ENDNESIA\\MODULES\\MCSERV.IRX;1", 0, NULL) < 0) {
    }

    InitDeci2drv();
}

/*
================
init_system
================
*/
void init_system(void)
{
    sceDmaReset(1);
    sceGsResetPath();

    dmaToSpr = sceDmaGetChan(SCE_DMA_toSPR);
    dmaFromSpr = sceDmaGetChan(SCE_DMA_fromSPR);

    sceGsResetGraph(0, SCE_GS_INTERLACE, SCE_GS_NTSC, SCE_GS_FRAME);

    sceGsSetDefDBuff(&db, SCE_GS_PSMCT32, 512, 224, SCE_GS_ZGEQUAL, SCE_GS_PSMZ16S, SCE_GS_CLEAR);
    db.clear0.rgbaq.R = 0;
    db.clear0.rgbaq.G = 0;
    db.clear0.rgbaq.B = 0;
    db.clear1.rgbaq.R = 0;
    db.clear1.rgbaq.G = 0;
    db.clear1.rgbaq.B = 0;

    sceGsSetDefDBuff(&db2, SCE_GS_PSMCT32, 512, 224, SCE_GS_ZGREATER, SCE_GS_PSMZ24, SCE_GS_NOCLEAR);

    scePadInit(0);

    *T0_MODE = 0x83;                      // counts the lines of the screen
}

/*
================
init_work
================
*/
void init_work(void)
{
    system_data.flg = 0;
    FntInit(512, 224);
    FieldInit();
    print_flg = 0;
}

/*
================
pad1_read

The buttons of the first controller. The left stick counts as the four direction buttons, too, but not near its middle.
================
*/
void pad1_read(PAD_READ_WORK *pad_wk)
{
    u_int paddata;
    u_int oldPadData;
    int dx;
    int dy;

    oldPadData = system_data.PadData;

    if (scePadRead(0, 0, rdata) > 0) {
        paddata = 0xFFFF ^ ((rdata[2] << 8) | rdata[3]);
    } else {
        paddata = 0;
    }

    dx = rdata[6] - 128;
    if (dx > -64 && dx < 64) {
        dx = 0;
    }
    dy = rdata[7] - 128;
    if (dy > -64 && dy < 64) {
        dy = 0;
    }

    if (dx > 0) {
        paddata |= SCE_PADLright;
    } else if (dx < 0) {
        paddata |= SCE_PADLleft;
    }
    if (dy > 0) {
        paddata |= SCE_PADLdown;
    } else if (dy < 0) {
        paddata |= SCE_PADLup;
    }

    system_data.PadStickLX = dx;
    system_data.PadStickLY = dy;
    system_data.PadPressA = rdata[13];    // how hard: the circle
    system_data.PadPressB = rdata[14];    // the cross
    system_data.PadPressC = rdata[15];    // the square
    system_data.PadPressD = rdata[12];    // the triangle
    system_data.PadData = paddata;
    system_data.PadTrig = (oldPadData ^ paddata) & paddata;

    pad_wk->term_id = rdata[1];
}

/*
================
pad2_read
================
*/
void pad2_read(PAD_READ_WORK *pad_wk)
{
    u_int paddata;
    u_int oldPadData;
    int dx;

    oldPadData = system_data.PadData2;
    if (scePadRead(1, 0, rdata1) > 0) {
        paddata = 0xFFFF ^ ((rdata1[2] << 8) | rdata1[3]);
    } else {
        paddata = 0;
    }

    dx = rdata1[6] - 128;
    if (dx >= -48 && dx <= 48) {
        dx = 0;
    }
    if (dx > 0) {
        paddata |= SCE_PADLright;
    } else if (dx < 0) {
        paddata |= SCE_PADLleft;
    }

    dx = rdata1[7] - 128;
    if (dx >= -48 && dx <= 48) {
        dx = 0;
    }
    if (dx > 0) {
        paddata |= SCE_PADLdown;
    } else if (dx < 0) {
        paddata |= SCE_PADLup;
    }

    system_data.PadData2 = paddata;
    system_data.PadTrig2 = (oldPadData ^ paddata) & paddata;

    pad_wk->term_id = rdata1[1];
}

/*
================
exoPadRead

Finds out what kind of controller is there and switches it to its best mode, a step for each picture. From phase 99 on it reads the buttons.
================
*/
void exoPadRead(PAD_READ_WORK *pad_wk)
{
    pad_wk->state = scePadGetState(pad_wk->port, pad_wk->slot);
    if (pad_wk->state == scePadStateDiscon) {
        pad_wk->phase = 0;
    }

    switch (pad_wk->phase) {
    case 0:
        if (pad_wk->state != scePadStateStable && pad_wk->state != scePadStateFindCTP1) {
            break;
        }
        pad_wk->id = scePadInfoMode(pad_wk->port, pad_wk->slot, InfoModeCurID, 0);
        if (pad_wk->id == 0) {
            break;
        }
        pad_wk->exid = scePadInfoMode(pad_wk->port, pad_wk->slot, InfoModeCurExID, 0);
        if (pad_wk->exid > 0) {
            pad_wk->id = pad_wk->exid;
        }
        switch (pad_wk->id) {
        case 4:                           // a digital one, or one that can do more
            pad_wk->phase = 40;
            break;
        case 7:                           // an analog one
            pad_wk->phase = 70;
            break;
        default:
            system_data.PadMode = PAD_DIGITAL;
            pad_wk->phase = 99;
            break;
        }
        break;

    case 40:
        if (scePadInfoMode(pad_wk->port, pad_wk->slot, InfoModeIdTable, -1) == 0) {
            system_data.PadMode = PAD_DIGITAL;
            pad_wk->phase = 99;
            break;
        }
        pad_wk->phase++;
        // falls through
    case 41:
        if (scePadSetMainMode(pad_wk->port, pad_wk->slot, 1, 3) == 1) {
            pad_wk->phase++;
        }
        break;
    case 42:
        if (scePadGetReqState(pad_wk->port, pad_wk->slot) == scePadReqStateFaild) {
            pad_wk->phase--;
        }
        if (scePadGetReqState(pad_wk->port, pad_wk->slot) == scePadReqStateComplete) {
            pad_wk->phase = 0;
        }
        break;

    case 70:
        if (scePadInfoPressMode(pad_wk->port, pad_wk->slot) == 1) {
            pad_wk->phase = 76;
            break;
        }
        system_data.PadMode = PAD_ANALOG;
        pad_wk->phase = 99;
        break;
    case 76:
        if (scePadEnterPressMode(pad_wk->port, pad_wk->slot) == 1) {
            pad_wk->phase++;
        }
        break;
    case 77:
        if (scePadGetReqState(pad_wk->port, pad_wk->slot) == scePadReqStateFaild) {
            pad_wk->phase--;
        }
        if (scePadGetReqState(pad_wk->port, pad_wk->slot) == scePadReqStateComplete) {
            system_data.PadMode = PAD_PRESSURE;
            pad_wk->phase = 99;
        }
        break;

    default:
        if (pad_wk->state == scePadStateStable || pad_wk->state == scePadStateFindCTP1) {
            if (pad_wk->port == 0) {
                pad1_read(pad_wk);
            } else {
                pad2_read(pad_wk);
            }
            if (pad_wk->rterm_id != 0 && pad_wk->term_id != pad_wk->rterm_id) {    // another controller
                pad_wk->rterm_id = 0;
                pad_wk->phase = 0;
            }
            pad_wk->rterm_id = pad_wk->term_id;
        }
        break;
    }
}

/*
================
root_task
================
*/
void root_task(TASK *pTask)
{
    switch (pTask->mode) {
    case 0:
        if (system_data.flg & SYSTEM_READY) {
            pTask->mode = 1;
        }
        return;
    case 1:
        SetTask(sys_task, exo_main, NULL, 1);
        pTask->mode++;
        break;
    case 2:
        pad1.port = 0;
        pad1.slot = 0;
        pad1.term_id = 0;
        pad1.rterm_id = 0;
        pad1.phase = 0;

        pad2.port = 1;
        pad2.slot = 0;
        pad2.term_id = 0;
        pad2.rterm_id = 0;
        pad2.phase = 0;
        pTask->mode++;
        break;
    case 3:
        FlushCache(WRITEBACK_DCACHE);
        exoPadRead(&pad1);
        exoPadRead(&pad2);
        break;
    }
}

/*
================
key_check_task

Ends the demo when the player holds the four upper buttons and SELECT, and then presses START, too.
================
*/
void key_check_task(TASK *pTask)
{
    static int cnt;    // nothing uses it
    u_long paddata;

    paddata = system_data.PadData;
    switch (pTask->mode) {
    case 0:
        if (paddata == KEYS_RESET_READY) {
            pTask->mode = 1;
        }
        break;
    case 1:
        FntPrint("reset rady\n");
        if (paddata == KEYS_RESET) {
            system_data.flg |= SYSTEM_RESET;
            pTask->mode = 0;
        } else if (paddata != KEYS_RESET_READY) {
            pTask->mode = 0;
        }
        break;
    }
}

/*
================
main

The disc's menu starts the demo, and gets the control back at its end.
================
*/
int main(int argc, char **argv)
{
    static unsigned short lang;
    static unsigned short aspect;
    static unsigned short playmode;
    static unsigned short to_inactive;
    static unsigned short to_gameplay;
    static unsigned short mediatype;

    sceDemoStart(argc, argv, &lang, &aspect, &playmode, &to_inactive, &to_gameplay, &mediatype);

    boot();
    init_system();
    init_work();
    KJ_Init();
    SD_Init();

    sceSifInitRpc(0);
    sceSifInitIopHeap();
    sceSifLoadFileReset();

    KJ_Reset();
    SD_Reset();

    srand(0);
    sys_task = InitTask(NULL);

    scePadPortOpen(0, 0, pad_dma_buf[0]);
    scePadPortOpen(1, 0, pad_dma_buf[1]);

    SetTask(sys_task, root_task, NULL, 1);
    SetTask(sys_task, key_check_task, NULL, 1);
    FlushCache(WRITEBACK_DCACHE);

    fr = 0;
    odev = !sceGsSyncV(0);

    while (1) {
        sceGsSyncPath(0, 0);
        odev = !sceGsSyncV(0);
        sceGsSetHalfOffset((fr & 1) ? &db.draw1 : &db.draw0, 2048, 2048, odev);
        FlushCache(WRITEBACK_DCACHE);
        sceGsSwapDBuff(&db, fr);

        system_data.flg |= SYSTEM_READY;
        *T0_COUNT = 0;
        FntReset();
        ExecTask(sys_task);
        SD_VTask();

        if (system_data.flg & SYSTEM_RESET) {
            SD_Reset();
            scePadPortClose(0, 0);
            scePadPortClose(1, 0);
            KillAllTask(sys_task);
            memset(&system_data, 0, sizeof(system_data));
            break;
        }

        FntFlush();
        fr = 1 - fr;
    }

    print_flg = 1;
    sceSifExitCmd();
    sceDemoEnd(SCE_DEMO_ENDREASON_PLAYABLE_QUIT);
    return 0;
}

/*
================
ScreenCheck

For programmers: moves the picture on the screen with the direction buttons, until START. Nothing calls it.
================
*/
void ScreenCheck(void)
{
    int oy = 0;
    int ox = 0;
    int fbp = 0;    // our name: where the picture begins in the GS's memory. It never changes
    u_long paddata;

    pad1.phase = 0;
    system_data.PadTrig = 0;
    while (!sceGsSyncV(0)) {
    }

    while (1) {
        FlushCache(WRITEBACK_DCACHE);
        exoPadRead(&pad1);
        paddata = system_data.PadData;
        db2.disp[0].dispfb.FBP = db2.disp[1].dispfb.FBP = fbp;
        db2.disp[0].dispfb.DBY = db2.disp[1].dispfb.DBY = oy;
        db2.disp[0].dispfb.DBX = db2.disp[1].dispfb.DBX = ox;

        FlushCache(WRITEBACK_DCACHE);
        sceGsSwapDBuff(&db2, ab);
        sceGsSyncPath(0, 0);

        if (paddata & SCE_PADLdown) {
            oy += 4;
        }
        if (paddata & SCE_PADLup) {
            oy -= 4;
        }
        if (paddata & SCE_PADLright) {
            ox += 4;
        }
        if (paddata & SCE_PADLleft) {
            ox -= 4;
        }

        paddata = system_data.PadTrig;
        if (paddata & SCE_PADstart) {
            break;
        }

        sceGsSetHalfOffset((ab & 1) ? &db2.draw1 : &db2.draw0, 2048, 2048, odev);
        ab++;
        odev = !sceGsSyncV(0);
    }
    system_data.flg &= ~SYSTEM_SCREEN_CHECK;
}

/*
================
StressGauge

For programmers: how many lines of the screen have gone by when a picture is ready, as two bars at the right edge, for now and for the most so far.
From 200 on they are yellow at the top, and from 256 on red: then the time isn't enough.
================
*/
void StressGauge(int stress, int peak)
{
    u_long *pkt;
    int r_len;
    int y_len;
    int b_len;
    int cnt;

    if (stress > 256) {
        r_len = stress - 256;
        y_len = 56;
        b_len = 200;
    } else if (stress > 200) {
        r_len = 0;
        y_len = stress - 200;
        b_len = 200;
    } else {
        r_len = 0;
        y_len = 0;
        b_len = stress;
    }

    cnt = 0;
    pkt = (u_long *) 0x70000000;
    if (r_len > 0) {
        *pkt++ = SCE_GIF_SET_TAG(1, 0, 0, 0, 1, 6);
        *pkt++ = GAUGE_REGS;
        *pkt++ = SCE_GS_SET_PRIM(4, 0, 0, 0, 1, 0, 0, 0, 0);
        *pkt++ = SCE_GS_SET_RGBAQ(0x80, 0, 0, 0x80, 0);
        *pkt++ = SCE_GS_SET_XYZ((2048 + 244) << 4, (2048 - 30) << 4, 0x1000);
        *pkt++ = SCE_GS_SET_XYZ((2048 + 244) << 4, (2048 - 30 - r_len / 2) << 4, 0x1000);
        *pkt++ = SCE_GS_SET_XYZ((2048 + 247) << 4, (2048 - 30) << 4, 0x1000);
        *pkt++ = SCE_GS_SET_XYZ((2048 + 247) << 4, (2048 - 30 - r_len / 2) << 4, 0x1000);
        cnt += 4;
    }
    if (y_len > 0) {
        *pkt++ = SCE_GIF_SET_TAG(1, 0, 0, 0, 1, 6);
        *pkt++ = GAUGE_REGS;
        *pkt++ = SCE_GS_SET_PRIM(4, 0, 0, 0, 1, 0, 0, 0, 0);
        *pkt++ = SCE_GS_SET_RGBAQ(0x80, 0x80, 0, 0x80, 0);
        *pkt++ = SCE_GS_SET_XYZ((2048 + 244) << 4, (2048 - 2) << 4, 0x1000);
        *pkt++ = SCE_GS_SET_XYZ((2048 + 244) << 4, (2048 - 2 - y_len / 2) << 4, 0x1000);
        *pkt++ = SCE_GS_SET_XYZ((2048 + 247) << 4, (2048 - 2) << 4, 0x1000);
        *pkt++ = SCE_GS_SET_XYZ((2048 + 247) << 4, (2048 - 2 - y_len / 2) << 4, 0x1000);
        cnt += 4;
    }
    *pkt++ = SCE_GIF_SET_TAG(1, 1, 0, 0, 1, 6);
    *pkt++ = GAUGE_REGS;
    *pkt++ = SCE_GS_SET_PRIM(4, 0, 0, 0, 1, 0, 0, 0, 0);
    *pkt++ = SCE_GS_SET_RGBAQ(0, 0, 0x80, 0x80, 0);
    *pkt++ = SCE_GS_SET_XYZ((2048 + 244) << 4, (2048 + 98) << 4, 0x1000);
    *pkt++ = SCE_GS_SET_XYZ((2048 + 244) << 4, (2048 + 98 - b_len / 2) << 4, 0x1000);
    *pkt++ = SCE_GS_SET_XYZ((2048 + 247) << 4, (2048 + 98) << 4, 0x1000);
    *pkt++ = SCE_GS_SET_XYZ((2048 + 247) << 4, (2048 + 98 - b_len / 2) << 4, 0x1000);
    cnt += 4;

    *D2_MADR = (u_int) 0x70000000 | DMA_SPR;
    *D2_QWC = cnt;
    *D_PCR = 1 << SCE_DMA_GIF;
    *D_STAT = 1 << SCE_DMA_GIF;
    *D2_CHCR = DMA_START;
    SYNC_P();
    sceGsSyncPath(0, 0);

    if (peak > 256) {
        r_len = peak - 256;
        y_len = 56;
        b_len = 200;
    } else if (peak > 200) {
        r_len = 0;
        y_len = peak - 200;
        b_len = 200;
    } else {
        r_len = 0;
        y_len = 0;
        b_len = peak;
    }

    cnt = 0;
    pkt = (u_long *) 0x70000000;
    if (r_len > 0) {
        *pkt++ = SCE_GIF_SET_TAG(1, 0, 0, 0, 1, 6);
        *pkt++ = GAUGE_REGS;
        *pkt++ = SCE_GS_SET_PRIM(4, 0, 0, 0, 1, 0, 0, 0, 0);
        *pkt++ = SCE_GS_SET_RGBAQ(0x80, 0, 0, 0x80, 0);
        *pkt++ = SCE_GS_SET_XYZ((2048 + 248) << 4, (2048 - 30) << 4, 0x1000);
        *pkt++ = SCE_GS_SET_XYZ((2048 + 248) << 4, (2048 - 30 - r_len / 2) << 4, 0x1000);
        *pkt++ = SCE_GS_SET_XYZ((2048 + 251) << 4, (2048 - 30) << 4, 0x1000);
        *pkt++ = SCE_GS_SET_XYZ((2048 + 251) << 4, (2048 - 30 - r_len / 2) << 4, 0x1000);
        cnt += 4;
    }
    if (y_len > 0) {
        *pkt++ = SCE_GIF_SET_TAG(1, 0, 0, 0, 1, 6);
        *pkt++ = GAUGE_REGS;
        *pkt++ = SCE_GS_SET_PRIM(4, 0, 0, 0, 1, 0, 0, 0, 0);
        *pkt++ = SCE_GS_SET_RGBAQ(0x80, 0x80, 0, 0x80, 0);
        *pkt++ = SCE_GS_SET_XYZ((2048 + 248) << 4, (2048 - 2) << 4, 0x1000);
        *pkt++ = SCE_GS_SET_XYZ((2048 + 248) << 4, (2048 - 2 - y_len / 2) << 4, 0x1000);
        *pkt++ = SCE_GS_SET_XYZ((2048 + 251) << 4, (2048 - 2) << 4, 0x1000);
        *pkt++ = SCE_GS_SET_XYZ((2048 + 251) << 4, (2048 - 2 - y_len / 2) << 4, 0x1000);
        cnt += 4;
    }
    *pkt++ = SCE_GIF_SET_TAG(1, 1, 0, 0, 1, 6);
    *pkt++ = GAUGE_REGS;
    *pkt++ = SCE_GS_SET_PRIM(4, 0, 0, 0, 1, 0, 0, 0, 0);
    *pkt++ = SCE_GS_SET_RGBAQ(0, 0, 0x80, 0x80, 0);
    *pkt++ = SCE_GS_SET_XYZ((2048 + 248) << 4, (2048 + 98) << 4, 0x1000);
    *pkt++ = SCE_GS_SET_XYZ((2048 + 248) << 4, (2048 + 98 - b_len / 2) << 4, 0x1000);
    *pkt++ = SCE_GS_SET_XYZ((2048 + 251) << 4, (2048 + 98) << 4, 0x1000);
    *pkt++ = SCE_GS_SET_XYZ((2048 + 251) << 4, (2048 + 98 - b_len / 2) << 4, 0x1000);
    cnt += 4;

    *D2_MADR = (u_int) 0x70000000 | DMA_SPR;
    *D2_QWC = cnt;
    *D_PCR = 1 << SCE_DMA_GIF;
    *D_STAT = 1 << SCE_DMA_GIF;
    *D2_CHCR = DMA_START;
    SYNC_P();
    sceGsSyncPath(0, 0);
}
