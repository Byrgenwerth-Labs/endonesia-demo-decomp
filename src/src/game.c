/*
====================================================================================================

    game.c -- the course of the program: start, title, and the game itself

    exo_main is the task that does one after the other. init(), title() and game() are called once for
    each picture, and give 999 as long as they want to be called again. `mode` is the step that they
    are at.

====================================================================================================
*/
#include "common.h"

#define NOT_READY 999                     // the result of init(), title() and game(), and exo_main's mode as long as they give it
#define ANM_DIE 79                        // guess: the player's animation, where it falls

// `mode` in game(). Those that only follow another one have no name
#define STEP_START 0
#define STEP_READ_ACTORS 3
#define STEP_READ_PICTURES 7
#define STEP_BEGIN 100
#define STEP_RUN 110
#define STEP_BED 120
#define STEP_SAVE 123
#define STEP_NEXT_DAY 124
#define STEP_MENU 130
#define STEP_SHOW 140
#define STEP_DIALOG 150
#define STEP_DEAD 160
#define STEP_PAUSE 170
#define STEP_BBS 190
#define STEP_LOAD 200
#define STEP_BED_MENU 210
#define STEP_OVER 220
#define STEP_DEBUG 1000
#define STEP_LEAVE (-1)

// actor_debug_mode: 1 is the menu itself
#define DEBUG_ACTORS 100
#define DEBUG_AREA 200
#define DEBUG_RANGE 300
#define DEBUG_CLOCK 400
#define DEBUG_FLAGS 500
#define DEBUG_MCARD 600

#define CLOCK_MORNING (6 * CLOCK_HOUR)    // when the game begins, and each new life
#define CLOCK_DEMO_END (9 * CLOCK_DAY + 18 * CLOCK_HOUR)
#define BED_OF_DEATH 7                    // guess: who sleeps here doesn't wake up (GV_BED)

GAME_WORK *pGameWork = &_game_work;
TEXTURE_INFO font_tex = { font2424_tex, 16, 16, 4, NULL, 0, NULL, 0 };
u_int local_buffer[2] = { 0xC00000, 0xE20000 };
static int mode;
static int actor_debug_mode;
static int fScreenPause;
int actor_debug_flg;
int reset_start;                          // the game begins again: the actors of the world are in the memory already
BOOL bSaveFlg;                            // the memory card has a saved game
GAME_WORK _game_work;
TASK *now_loading_task;
sceDmaChan *dmaGif;
TASK *sub_task;                           // a list of tasks of its own, which stands still while a menu is open
TASK *area_change_task;                   // read_area
static int cursor;

/*
================
disp_game_info
================
*/
void disp_game_info(void)
{
    FntPrint("sce_heap-%x\n", sce_heap_top);
    FntPrint("game_heap-%x\n", otk_heap);
    FntPrint("world_ee-%x\n", GetNextEeDataAddr(0, 0));
    FntPrint("area_gs-%x\n", get_tex_adrs());
    FntPrint("game-%d:%d:%d\n", pGameWork->clock / CLOCK_DAY + 1, pGameWork->clock % CLOCK_DAY / CLOCK_HOUR,
            pGameWork->clock % CLOCK_HOUR / CLOCK_MINUTE);
    if (pGameWork->pactPlayer) {
        FntPrint("loc-%d,%d\n", (int) pGameWork->pactPlayer->pos[0], (int) pGameWork->pactPlayer->pos[2]);
    }
    FntPrint("area-%d,%d\n", pGameWork->area_x, pGameWork->area_z);
}

/*
================
actor_debug_init
================
*/
void actor_debug_init(void)
{
    actor_debug_mode = 0;
}

static DEBUG_ITEM item0[] = {
    { "disp_info", DEBUG_ACTORS },
    { "set player area", DEBUG_AREA },
    { "disp range", DEBUG_RANGE },
    { "set day/time/bed", DEBUG_CLOCK },
    { "flg", DEBUG_FLAGS },
    { "mcard", DEBUG_MCARD }
};
static DEBUG_MENU menu0 = { 6, item0 };

/*
================
put_cursor
================
*/
void put_cursor(int idx)
{
    if (cursor == idx) {
        FntPrint("->");
    } else {
        FntPrint("  ");
    }
}

/*
================
actor_debug

The programmers' menu: shows the data of the actors, takes the player to another area, sets the clock, tries the memory card.
================
*/
void actor_debug(void)
{
    static ACTOR *pActor;
    static int x;
    static int z;
    ACTOR_TASK *at;
    int i;
    DEBUG_ITEM *item;

    peak = 0;
    switch (actor_debug_mode) {
    case 0:
        cursor = 0;
        pActor = pGameWork->actor_list;
        actor_debug_mode = 1;
        // falls through
    case 1:
        for (i = 0; i < menu0.num; i++) {
            item = &menu0.item[i];
            if (i == cursor) {
                FntPrint("->");
            } else {
                FntPrint("  ");
            }
            FntPrint("%s\n", item->str);
        }
        if (system_data.PadTrig & SCE_PADLup) {
            cursor--;
            if (cursor < 0) {
                cursor = 0;
            }
        }
        if (system_data.PadTrig & SCE_PADLdown) {
            cursor++;
            if (cursor >= menu0.num) {
                cursor = menu0.num - 1;
            }
        }
        if (system_data.PadTrig & SCE_PADRright) {
            actor_debug_mode = menu0.item[cursor].mode;
            cursor = 0;
            x = pGameWork->pactPlayer->pos[0] / AREA_SIZE;
            z = pGameWork->pactPlayer->pos[2] / AREA_SIZE;
        }
        break;
    case 2:
        break;

    case DEBUG_ACTORS:                    // R1 and L1 go to the next actor and back, with the cross ten at a time
        if (system_data.PadData & SCE_PADRdown) {
            if (system_data.PadTrig & SCE_PADR1) {
                for (i = 0; i < 10; i++) {
                    if (pActor->next == NULL) {
                        break;
                    }
                    pActor = pActor->next;
                }
            }
            if (system_data.PadTrig & SCE_PADL1) {
                for (i = 0; i < 10; i++) {
                    if (pActor->prev == NULL) {
                        break;
                    }
                    pActor = pActor->prev;
                }
            }
        } else {
            if (system_data.PadTrig & SCE_PADR1) {
                if (pActor->next) {
                    pActor = pActor->next;
                }
            }
            if (system_data.PadTrig & SCE_PADL1) {
                if (pActor->prev) {
                    pActor = pActor->prev;
                }
            }
        }

        FntPrint("game flg=%08xh\n", pGameWork->flg);
        for (i = 0; i < 8; i++) {
            FntPrint("(%d,%d,%d)", pActor->post[i].flg, pActor->post[i].msg.sender, pActor->post[i].msg.content);
            if ((i + 1) % 4 == 0) {
                FntPrint("\n");
            }
        }
        FntPrint("\n");
        FntPrint("id=%d:flg=%xh:area=%d:type=%d:serial=%d,aid=%d\n", pActor->id, pActor->flg, pActor->area_no, pActor->type, pActor->serial_no,
                pActor->aid);
        FntPrint("pos = %d,%d,%d wd = %d,%d\n", (int) pActor->pos[0], (int) pActor->pos[1], (int) pActor->pos[2], pActor->disp_w, pActor->disp_h);
        if (pActor->anm) {
            FntPrint("apd %d:flg %xh\n", pActor->apd_no, apd_table[pActor->apd_no].flg);
            FntPrint("anime_flg = %xh\n", pActor->anm->flg);
        }
        if (pActor->flg & ACTOR_FROZEN) {
            FntPrint("now freeze\n");
            return;
        }
        at = pActor->at_list;
        while (at) {
            switch (at->mode) {
            case AT_MODE_NONE:
                FntPrint("pid=%d:mode = AT_MODE_NONE\n", at->pid);
                break;
            case AT_MODE_RUNNING:
                FntPrint("pid=%d:mode = AT_MODE_RUNNING\n", at->pid);
                break;
            case AT_MODE_SLEEP:
                FntPrint("mode = AT_MODE_SLEEP: sender = %d, msg = %d\n", at->wakeup.sender, at->wakeup.content);
                break;
            case AT_MODE_END:
                FntPrint("pid=%d:mode = AT_MODE_END\n", at->pid);
                break;
            case AT_MODE_TIMER:
                FntPrint("pid=%d:mode = AT_MODE_TIMER\n", at->pid);
                break;
            }
            FntPrint("proc = %x\n", at->proc);
            at = at->next;
        }
        break;

    case DEBUG_AREA:                      // the area where the player goes
        if (cursor == 0) {
            FntPrint("->");
        } else {
            FntPrint("  ");
        }
        FntPrint("x = %d\n", x);
        if (cursor == 1) {
            FntPrint("->");
        } else {
            FntPrint("  ");
        }
        FntPrint("z = %d\n", z);
        if (system_data.PadTrig & SCE_PADLup) {
            cursor--;
            if (cursor < 0) {
                cursor = 0;
            }
        }
        if (system_data.PadTrig & SCE_PADLdown) {
            cursor++;
            if (cursor >= 2) {
                cursor = 1;
            }
        }
        if (system_data.PadTrig & (SCE_PADLleft | SCE_PADRup)) {
            if (cursor == 0) {
                x--;
            } else {
                z--;
            }
        }
        if (system_data.PadTrig & (SCE_PADLright | SCE_PADRdown)) {
            if (cursor == 0) {
                x++;
            } else {
                z++;
            }
        }
        if (system_data.PadTrig & SCE_PADRright) {
            pGameWork->pactPlayer->pos[0] = x * AREA_SIZE + AREA_SIZE / 2;
            pGameWork->pactPlayer->pos[2] = z * AREA_SIZE + AREA_SIZE / 2;
            actor_debug_mode = 0;
        }
        break;

    case DEBUG_RANGE: {
        static int sw;

        FntPrint("disp range %d\n", sw);
        if (system_data.PadTrig & SCE_PADLleft) {
            sw = 1 - sw;
        }
        if (system_data.PadTrig & SCE_PADLright) {
            sw = 1 - sw;
        }
        if (system_data.PadTrig & SCE_PADRright) {
            if (sw) {
                pGameWork->flg |= GAME_SHOW_RANGE;
            } else {
                pGameWork->flg &= ~GAME_SHOW_RANGE;
            }
            actor_debug_mode = 0;
        }
        break;
    }

    case DEBUG_CLOCK: {
        int day;
        int hour;

        day = pGameWork->clock / CLOCK_DAY;
        hour = pGameWork->clock % CLOCK_DAY / CLOCK_HOUR;
        if (cursor == 0) {
            FntPrint("->");
        } else {
            FntPrint("  ");
        }
        FntPrint("day  %d\n", pGameWork->clock / CLOCK_DAY + 1);
        if (cursor == 1) {
            FntPrint("->");
        } else {
            FntPrint("  ");
        }
        FntPrint("hour %d\n", pGameWork->clock % CLOCK_DAY / CLOCK_HOUR);
        if (system_data.PadTrig & SCE_PADLup) {
            cursor--;
            if (cursor < 0) {
                cursor = 0;
            }
        }
        if (system_data.PadTrig & SCE_PADLdown) {
            cursor++;
            if (cursor >= 2) {
                cursor = 1;
            }
        }
        if (system_data.PadTrig & (SCE_PADLleft | SCE_PADRup)) {
            if (cursor == 0) {
                day--;
            } else {
                hour--;
            }
        }
        if (system_data.PadTrig & (SCE_PADLright | SCE_PADRdown)) {
            if (cursor == 0) {
                day++;
            } else {
                hour++;
            }
        }
        pGameWork->clock = day * CLOCK_DAY + hour * CLOCK_HOUR;
        if (system_data.PadTrig & SCE_PADRright) {
            delete_all_actor(2);
            KillTaskByPri(sys_task, 3);
            KillAllTask(sub_task);
            pGameWork->area_no = -1;
            pGameWork->area_name[0] = 0;
            SD_Game_ReStart();
            SetGV(GV_RESTART, 1);
            reset_start = 1;
            mode = STEP_START;
        }
        break;
    }

    case DEBUG_FLAGS: {                   // the scripts' flags. The last two rows are area_name already
        int i;
        int j;

        for (i = 0; i < 20; i++) {
            for (j = 0; j < 16; j++) {
                FntPrint("%02x ", pGameWork->flg_array[i * 16 + j]);
            }
            FntPrint("\n");
        }
        break;
    }

    case DEBUG_MCARD:
        put_cursor(0);
        FntPrint("load\n");
        put_cursor(1);
        FntPrint("save\n");
        put_cursor(2);
        FntPrint("create\n");
        if (system_data.PadTrig & SCE_PADLup) {
            cursor--;
            if (cursor < 0) {
                cursor = 0;
            }
        }
        if (system_data.PadTrig & SCE_PADLdown) {
            cursor++;
            if (cursor >= 3) {
                cursor = 2;
            }
        }
        if (system_data.PadTrig & SCE_PADRright) {
            switch (cursor) {
            case 0:
                init_card_read();
                actor_debug_mode = DEBUG_MCARD + 3;
                break;
            case 1:
                InitSaveStep();
                actor_debug_mode = DEBUG_MCARD + 2;
                break;
            case 2:
                init_card_debug();
                actor_debug_mode = DEBUG_MCARD + 1;
                break;
            }
        }
        break;
    case DEBUG_MCARD + 1:
        FntPrint("---------------CREATE FILE-------------\n");
        if (card_debug()) {
            actor_debug_mode = 0;
        }
        break;
    case DEBUG_MCARD + 2:
        FntPrint("---------------SAVE FILE-------------\n");
        if (WaitSaveStep()) {
            actor_debug_mode = 0;
        }
        break;
    case DEBUG_MCARD + 3:
        FntPrint("---------------LOAD FILE-------------\n");
        if (card_read_step()) {
            delete_all_actor(2);
            KillTaskByPri(sys_task, 3);
            KillAllTask(sub_task);
            memcpy(pGameWork, (void *) READ_BUFFER, sizeof(GAME_WORK));
            RestoreMasterEmotion();
            pGameWork->area_no = -1;
            pGameWork->area_name[0] = 0;
            SD_Game_ReStart();
            SetGV(GV_RESTART, 1);
            reset_start = 1;
            mode = STEP_START;
        }
        break;
    }
}

/*
================
init
================
*/
static int init(void)
{
    int i;

    dmaGif = sceDmaGetChan(SCE_DMA_GIF);
    peak = 0;
    memset(pGameWork, 0, sizeof(GAME_WORK));

    pGameWork->ver = 1;
    pGameWork->flg = 0;
    pGameWork->clock = CLOCK_MORNING;
    pGameWork->area_name[0] = 0;
    pGameWork->area_no = -1;
    pGameWork->local_buffer_sw = 0;
    pGameWork->sleep_sec = 0;
    for (i = 0; i < 32; i++) {
        pGameWork->item_slot[i].no = ITEM_NONE;
    }
    pGameWork->reg_no = 0;
    strcpy(pGameWork->name, "にんにく");     // the player's name: "Garlic"
    init_cd_read();
    init_mcard();
    InitBBS(pGameWork->bbs_array);

    fScreenPause = 0;
    reset_start = 0;
    fCdBusy = 0;
    return 1;
}

/*
================
title

Reads the names of the actors' files, then the title picture, and shows it (DispTitle). The search for a saved game is still here, steps 3, 4, 10 and
20, but the demo leaves it out: 2 goes on with 5.
================
*/
static int title(void)
{
    static int timer;
    static TASK *task;
    static TEXT_MESSAGE *text;
    static TEXT_MESSAGE *yn;
    static TEXT_MESSAGE *caution;
    static _cd_read cr;
    static int select;
    int result;

    FntPrint("title=%d\n", mode);
    switch (mode) {
    case 0:
        bSaveFlg = FALSE;
        task = SetTask(sys_task, load_chr_def, NULL, 2);
        mode++;
        break;
    case 1:
        if (task->mode != TASK_MODE_DONE) {
            FntPrint("busy\n");
            return NOT_READY;
        }
        KillTask(task);
        mode++;
        break;
    case 2:
        if (fCdBusy) {
            return NOT_READY;
        }
        mode = 5;
        break;

    case 3:                               // what is in the slot?
        DispTextMessage(caution);         // BUG: nothing has made this text
        if (get_mcard(1) == -1) {
            return NOT_READY;
        }
        if (get_mcard(0) == 0) {          // no card
            text = CreateTextMessage(mcard_msg00, 256, 84, 0.75f);
            yn = CreateTextMessage(mcard_msg01, 256, 154, 0.75f);
            select = 1;
            mode = 10;
            break;
        }
        if (get_mcard(0) != 2) {          // not one for the PlayStation 2
            text = CreateTextMessage(mcard_msg04, 256, 84, 0.75f);
            yn = CreateTextMessage(mcard_msg01, 256, 154, 0.75f);
            select = 1;
            mode = 20;
            break;
        }
        if (get_mcard(3) == 0) {          // it isn't formatted
            bSaveFlg = FALSE;
            mode = 5;
            break;
        }
        if (get_mcard(2) < 1000) {        // not enough room, in kilobytes
            text = CreateTextMessage(mcard_msg03, 256, 84, 0.75f);
            yn = CreateTextMessage(mcard_msg01, 256, 154, 0.75f);
            select = 1;
            mode = 10;
            break;
        }
        init_check_mcard();
        mode++;
        break;
    case 4:
        result = check_mcard();
        if (result == 0) {
            break;
        }
        if (result == -1) {
            bSaveFlg = FALSE;
            mode++;
        } else {
            bSaveFlg = TRUE;
            mode = 7;
        }
        break;
    case 5:
    case 6:
        mode++;
        break;

    case 7:
        cd_read(&cr, apd_table[65].file, (char *) READ_BUFFER);    // the title picture
        mode++;
        break;
    case 8:
        if (cd_wait(&cr)) {
            return NOT_READY;
        }
        InitTitle(READ_BUFFER);
        SetTask(sys_task, DispTitle, NULL, 6);
        timer = 50;
        mode++;
        break;
    case 9:
        if (timer-- < 0) {
            return 2;
        }
        break;

    case 10:                              // go on without a card, or look again?
        if (get_mcard(0) != 0) {
            DeleteTextMessage(text);
            DeleteTextMessage(yn);
            mode = 3;
            break;
        }
        if (system_data.PadTrig & SCE_PADLup) {
            select = 1 - select;
        } else if (system_data.PadTrig & SCE_PADLdown) {
            select = 1 - select;
        } else if (system_data.PadTrig & SCE_PADRright) {
            DeleteTextMessage(text);
            DeleteTextMessage(yn);
            if (select == 0) {
                mode = 5;
            } else {
                mode = 3;
            }
            break;
        }
        yn->rows[select].anm->rgba[3] = 128.0f;
        yn->rows[1 - select].anm->rgba[3] = 64.0f;
        DispTextMessage(text);
        DispTextMessage(yn);
        return NOT_READY;

    case 20:                              // the same, for the wrong kind of card
        if (get_mcard(0) == 0) {
            DeleteTextMessage(text);
            DeleteTextMessage(yn);
            mode = 3;
            break;
        }
        if (system_data.PadTrig & SCE_PADLup) {
            select = 1 - select;
        } else if (system_data.PadTrig & SCE_PADLdown) {
            select = 1 - select;
        } else if (system_data.PadTrig & SCE_PADRright) {
            DeleteTextMessage(text);
            DeleteTextMessage(yn);
            if (select == 0) {
                mode = 5;
            } else {
                mode = 3;
            }
            break;
        }
        yn->rows[select].anm->rgba[3] = 128.0f;
        yn->rows[1 - select].anm->rgba[3] = 64.0f;
        DispTextMessage(text);
        DispTextMessage(yn);
        break;
    }
    return NOT_READY;
}

/*
================
InitGFlg
================
*/
void InitGFlg(void)
{
    int i;

    for (i = 0; i < 256; i++) {
        pGameWork->flg_array[i] = 0;
    }
}

/*
================
InitGVarray

The scripts' global variables. The first ten belong to the program.
================
*/
void InitGVarray(void)
{
    memset(&pGameWork->var_array[10], 0, sizeof(VAR) * (1024 - 10));
}

/*
================
InitLoopStart

After the player's death: the scripts forget everything.
================
*/
void InitLoopStart(void)
{
    memset(pGameWork->flg_array, 0, 256);
    memset(&pGameWork->var_array[10], 0, sizeof(VAR) * (1024 - 10));
    memset(pGameWork->registry, 0, sizeof(pGameWork->registry));
    pGameWork->reg_no = 0;
}

/*
================
MegaDemo

The leaves that are on the screen while the world is read (kkMegaDemo): they appear within a second, stay until GAME_LEAVES_OFF is set, and go.
================
*/
void MegaDemo(TASK *pTask)
{
    static float alpha;

    switch (pTask->mode) {
    case 0:
        pGameWork->flg &= ~GAME_LEAVES_OFF;
        alpha = 0.0f;
        pTask->mode++;
        break;
    case 1:
        if (alpha < 128.0f) {
            alpha += 2.0f;
        }
        kkMegaDemo(alpha);
        if (pGameWork->flg & GAME_LEAVES_OFF) {
            pTask->mode++;
        }
        break;
    case 2:
        if (alpha > 0.0f) {
            kkMegaDemo(alpha);
            alpha -= 2.0f;
        } else {
            KillTask(pTask);
        }
        break;
    }
}

/*
================
game

The game. STEP_RUN is its ordinary state: with each picture the clock, the feelings, the scripts and the actors go on. Whatever stops the world has a
step of its own: the menu, the message board, a choice, the bed. After a night and after a death everything is read again, from STEP_START on.
================
*/
static int game(void)
{
    static ACTOR *pActor;
    static TASK *DispTask;                // kkMain, which draws everything
    static TASK *task;
    static int timer;
    static int bFlip;

    switch (mode) {
    case STEP_START:
        SD_GameStart();
        bFlip = 0;
        pGameWork->flg = 0;
        if (bSaveFlg) {
            pGameWork->flg = GAME_SAVED;
        }
        pGameWork->effect_flg = 0;
        *(int *) &pGameWork->p_condition = 0;    // all bit-fields at once
        pGameWork->clock += pGameWork->sleep_sec;
        pGameWork->sleep_sec = 0;
        pGameWork->pactPlayer = NULL;
        pGameWork->scr_param = &screen;
        pGameWork->view_param = &view;
        sub_task = InitTask(NULL);
        DispTask = NULL;
        InitDataAddr();
        InitGsDataAddr(0x1300);
        InitAreaLoadStep();
        InitActor();
        InitWorldApdRead();
        InitPlCtrl();
        initialize_memory((char *) 0x400000, (char *) 0xC00000);
        area_change_task = NULL;
        mode = STEP_READ_ACTORS;
        break;
    case 1:                               // nothing leads here: title() has done it already
        task = SetTask(sys_task, load_chr_def, NULL, 2);
        mode++;
        break;
    case 2:
        if (task->mode != TASK_MODE_DONE) {
            FntPrint("busy\n");
            return NOT_READY;
        }
        KillTask(task);
        mode++;
        break;
    case STEP_READ_ACTORS: {
        void *adrs;    // our name

        adrs = (void *) GetNextEeDataAddr(0, 0);
        task = SetTask(sys_task, read_act, adrs, 2);
        mode++;
        break;
    }
    case STEP_READ_ACTORS + 1:
        if (task->mode != TASK_MODE_DONE) {
            FntPrint("busy\n");
            break;
        }
        KillTask(task);
        InitApdSema();
        mode = STEP_READ_PICTURES;
        break;
    case STEP_READ_PICTURES:
        action(pGameWork->actor_list);
        if (WaitApdRead() == 0) {
            mode = STEP_BEGIN;
        }
        break;

    case STEP_BEGIN:
        if (DispTask == NULL) {
            DispTask = SetTask(sys_task, kkMain, pGameWork, 3);
        } else {
            ContinueTask(DispTask);
        }
        pGameWork->cam.target = search_actor(ACTOR_NO_CAMERA_TARGET);
        ASSERT(pGameWork->cam.target!=NULL, 967);
        pGameWork->cam.body = search_actor(ACTOR_NO_CAMERA);
        ASSERT(pGameWork->cam.body!=NULL, 969);
        pGameWork->flg |= GAME_RUNNING;
        mode = STEP_RUN;
        break;
    case STEP_BEGIN + 1:                  // nothing leads here
        if (pGameWork->flg & GAME_SLEEP_OFF) {
            break;
        }
        pGameWork->flg &= ~GAME_RUNNING;
        mode = STEP_RUN;
        break;

    case STEP_RUN:
        rand();
        AreaLoadStep();
        if (pGameWork->flg & GAME_WORLD_RUNS) {
            if (pGameWork->clock % CLOCK_HOUR == 0) {
                broadcast_message(ACTOR_ID_SYSTEM, pGameWork->clock % CLOCK_DAY / CLOCK_HOUR);
            }
            if (pGameWork->clock >= CLOCK_DEMO_END) {
                mode = STEP_OVER;
                break;
            }
            pGameWork->clock++;
            KJ_StepIt(pGameWork->p_condition.pad | pGameWork->p_condition.lock, pGameWork->p_condition.move);
        }
        action(pGameWork->actor_list);

        if (pGameWork->flg & GAME_SLEEP) {
            VAR v;

            v = GetGV(GV_BED);
            if (v.v.i == BED_OF_DEATH) {
                mode = STEP_DEAD;
                break;
            }
            mode = STEP_BED;
            break;
        }
        if (pGameWork->flg & GAME_OVER) {
            mode = STEP_OVER;
            break;
        }
        if (system_data.PadTrig & SCE_PADRleft) {
            if (!(pGameWork->flg & (GAME_PAD_OFF | GAME_PLAYER_ACT))) {
                send_message(pGameWork->pactPlayer, ACTOR_ID_SYSTEM, MSG_SQUARE_FREE);
                break;
            }
        } else if (pGameWork->flg & GAME_MENU) {
            if (kkInitMenu() == 1) {
                SetGV(GV_ITEM_CHOSEN, -1);
                mode = STEP_MENU;
            }
            break;
        }
        if (pGameWork->flg & GAME_ITEMS_FULL) {
            VAR v;

            v = GetGV(GV_ITEM_NO_ROOM);
            if (kkExchgMenu(v.v.i) == 1) {
                mode = STEP_MENU;
            }
            break;
        }
        if (pGameWork->flg & GAME_SHOW) {
            player_action_mode = 0;
            mode = STEP_SHOW;
            break;
        }
        if (pGameWork->flg & GAME_DIALOG) {
            InitDialog();
            mode = STEP_DIALOG;
            break;
        }
        if (pGameWork->flg & GAME_BBS) {
            if (kkInitBBS() == 1) {
                mode = STEP_BBS;
            }
            break;
        }
        SetCameraPos();
        ExecTask(sub_task);
        break;

    case STEP_BED:
        flush_bbs(pGameWork->bbs_array);
        pGameWork->flg &= ~GAME_SLEEP;
        KJ_SleepEvent(pGameWork->sleep_type, pGameWork->sleep_sec / 60);
        if (pGameWork->flg & 0x800000) {    // both ways are the same. guess: one of them went to STEP_BED + 1, which saves the game
            SetFadeOut();
            timer = 1000;
            mode = STEP_NEXT_DAY;
            break;
        }
        SetFadeOut();
        timer = 1000;
        mode = STEP_NEXT_DAY;
        break;
    case STEP_BED + 1:                    // nothing in the demo leads here, or to STEP_LOAD: it doesn't save
        SetFadeOut();
        mode = STEP_SAVE;
        break;
    case STEP_BED + 2:
        if (--timer <= 0) {
            SetFadeInit(255, 255, 255);
            SetFadeOut();
            mode = STEP_SAVE;
        }
        break;
    case STEP_SAVE:
        FntPrint("mcard saving...\n");
        if (!WaitSaveStep()) {
            break;
        }
        mode = STEP_NEXT_DAY;
        // falls through
    case STEP_NEXT_DAY:
        if (!WaitFade()) {
            break;
        }
        delete_all_actor(2);
        KillTaskByPri(sys_task, 3);
        KillAllTask(sub_task);
        DispTask = NULL;
        pGameWork->area_no = -1;
        pGameWork->area_name[0] = 0;
        SD_Game_ReStart();
        SetGV(GV_RESTART, 1);
        reset_start = 1;
        SetTask(sys_task, MegaDemo, NULL, 6);
        mode = STEP_START;
        break;

    case STEP_LOAD:
        InitLoadStep();
        SetFadeOut();
        mode++;
        // falls through
    case STEP_LOAD + 1:
        FntPrint("mcard loading...\n");
        if (!WaitLoadStep()) {
            break;
        }
        if (!WaitFade()) {
            break;
        }
        delete_all_actor(2);
        KillTaskByPri(sys_task, 3);
        KillAllTask(sub_task);
        memcpy(pGameWork, (void *) READ_BUFFER, sizeof(GAME_WORK));
        RestoreMasterEmotion();
        pGameWork->area_no = -1;
        pGameWork->area_name[0] = 0;
        SD_Game_ReStart();
        pGameWork->flg &= ~GAME_LEAVES_OFF;
        SetGV(GV_RESTART, 1);
        reset_start = 1;
        SetTask(sys_task, MegaDemo, NULL, 6);
        mode = STEP_START;
        break;

    case STEP_MENU:
        if (view.mode == 0) {
            VAR v;

            pGameWork->flg &= ~GAME_MENU;
            pGameWork->flg &= ~GAME_ITEMS_FULL;
            v = GetGV(GV_ITEM_CHOSEN);
            if (v.v.i == -1) {
                scePrintf("cancel item\n");
                broadcast_message(ACTOR_ID_SYSTEM, MSG_ITEM_CANCELED);
            }
            mode = STEP_RUN;
        }
        break;
    case STEP_SHOW:
        if (!(pGameWork->flg & GAME_SHOW)) {
            mode = STEP_RUN;
        }
        break;
    case STEP_DIALOG:
        if (dialog_proc(&pGameWork->dialog)) {
            mode = STEP_RUN;
        }
        break;
    case STEP_BBS:
        if (view.mode == 0) {
            pGameWork->flg &= ~GAME_BBS;
            mode = STEP_RUN;
        }
        break;
    case STEP_BED_MENU:                   // nothing leads here
        InitBedMenu();
        mode = STEP_BED_MENU + 1;
        break;
    case STEP_BED_MENU + 1:
        if (DoBedMenu()) {
            mode = STEP_RUN;
        }
        break;

    case STEP_DEAD:
    case 180:
        pGameWork->effect_flg |= 0x100;
        if (pGameWork->p_condition.health == HEALTH_SWIMS) {
            SetTask(sys_task, DrownAction, NULL, 3);
        } else {
            set_anime(pGameWork->pactPlayer->anm, ANM_DIE);
            pGameWork->pactPlayer->anm->flg &= ~APD_LOOP;
            pGameWork->pactPlayer->anm->flg |= APD_IN_FRONT;
        }
        timer = 120;
        mode++;
        break;
    case STEP_DEAD + 1:
        if (--timer <= 0) {
            DeadOut();
            SD_GameOver();
            timer = 256;
            mode++;
        }
        break;
    case STEP_DEAD + 2:
        if (WaitFade()) {
            mode++;
            SetTask(sys_task, MegaDemo, NULL, 6);
        }
        break;
    case STEP_DEAD + 3:
        delete_all_actor(2);
        KillTaskByPri(sys_task, 3);
        KillAllTask(sub_task);
        DispTask = NULL;
        pGameWork->area_no = -1;
        pGameWork->area_name[0] = 0;
        pGameWork->clock = 0;
        pGameWork->flg |= GAME_DIED;
        KJ_Reset();
        SD_Game_ReStart();
        InitLoopStart();
        pGameWork->flg &= ~GAME_LEAVES_OFF;
        pGameWork->clock = CLOCK_MORNING;
        SetGV(GV_RESTART, 1);
        reset_start = 1;
        mode = STEP_START;
        break;

    case STEP_OVER:
        mode = STEP_LEAVE;
        system_data.flg |= SYSTEM_RESET;
        break;

    case STEP_DEBUG:                      // for programmers. Nothing in the demo leads here, or to STEP_PAUSE
        actor_debug();
        if (system_data.PadTrig & SCE_PADL2) {
            ContinueTask(DispTask);
            mode = STEP_RUN;
        }
        break;
    case STEP_PAUSE:
        FntPrint("puase\n");
        if (system_data.PadTrig2 & SCE_PADR2) {
            for (pActor = pGameWork->actor_list; pActor; pActor = pActor->next) {
                if (pActor->anm) {
                    pActor->anm->flg &= ~APD_PAUSED;
                }
            }
            mode = STEP_RUN;
        } else if (system_data.PadTrig2 & SCE_PADRdown) {
            for (pActor = pGameWork->actor_list; pActor; pActor = pActor->next) {
                if (pActor->anm) {
                    pActor->anm->flg &= ~APD_PAUSED;
                }
            }
            fScreenPause = 0;
            mode = STEP_RUN;
        }
        break;

    case STEP_LEAVE:                      // exo_main is killed
        delete_all_actor(2);
        KillAllTask(sub_task);
        if (pGameWork->dialog.nItem) {
            int i;

            for (i = 0; i < pGameWork->dialog.nItem; i++) {
                DeleteText2(&pGameWork->dialog.text[i]);
            }
        }
        break;
    }
    return NOT_READY;
}

/*
================
test_task

For programmers: the triangle shows a feeling. Nothing starts it.
================
*/
void test_task(TASK *pTask)
{
    switch (pTask->mode) {
    case 0:
        if (system_data.PadTrig & SCE_PADRup) {
            pTask->mode = 1;
        }
        break;
    case 1:
        KJ_AllOn(21);
        KJ_Event(21, -120.0f);
        kkDispEmotion();
        pTask->mode++;
        break;
    }
}

/*
================
exo_main

The results of init() and title() are the next mode: 1 for the title, 2 for the game.
================
*/
void exo_main(TASK *pTask)
{
    static int (*proc)();

    apdw_max = 0;
    apdw_max2 = 0;
    switch (pTask->mode) {
    case 0:
        mode = 0;
        proc = init;
        pTask->mode = NOT_READY;
        break;
    case 1:
        mode = 0;
        proc = title;
        pTask->mode = NOT_READY;
        break;
    case 2:
        mode = STEP_START;
        proc = game;
        pTask->mode = NOT_READY;
        break;
    case 3:
    case 4:
    case 5:
        break;
    case TASK_MODE_KILL:
        mode = STEP_LEAVE;
        proc();
        break;
    case NOT_READY:
        if (proc) {
            pTask->mode = proc();
        }
        break;
    }
}

/*
================
SetRect
================
*/
void SetRect(RECT *rect, int x, int y, int w, int h)
{
    rect->x = x;
    rect->y = y;
    rect->w = w;
    rect->h = h;
}

/*
================
IsPtInRect
================
*/
int IsPtInRect(RECT *rect, int x, int y)
{
    if (rect->x < x && x < rect->x + rect->w) {
        if (rect->y < y && y < rect->y + rect->h) {
            return TRUE;
        }
    }
    return FALSE;
}
