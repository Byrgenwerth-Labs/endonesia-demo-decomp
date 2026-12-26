/*
====================================================================================================

    mcard.c -- saves the game on the memory card in slot 1, and loads it

    mcard_main is a task that does one thing with the card at a time: set_mcard_func asks for it, and
    MCARD.status is not 0 when it is done. The functions *_step are called once for each picture until
    they give another number than 0, and ask for one thing after the other.

====================================================================================================
*/
#include "common.h"

#define SAVE_DIR "/BISLPS-12345"
#define SAVE_FILE "/BISLPS-12345/BISLPS-12345"
#define SAVE_SIZE sizeof(GAME_WORK)

// What mcard_main can do, MCARD.func. TASK.mode is one of these, or one more while it waits for the end
#define MC_IDLE 1
#define MC_INFO 10                        // looks what is in the slot, as long as nothing else is wanted
#define MC_OPEN 20                        // param0 is the name
#define MC_READ 30                        // where to, and how much
#define MC_CLOSE 40
#define MC_CREATE 50                      // the name
#define MC_MKDIR 60                       // the name
#define MC_CHDIR 70                       // into SAVE_DIR
#define MC_OPEN_WRITE 80                  // the name
#define MC_WRITE 90                       // from where, and how much
#define MC_FORMAT 100
#define MC_ERROR 999

#define STEP_FAILED 999                   // mode and write_step in the functions *_step

sceMcIconSys icon_sys = {
    { 'P', 'S', '2', 'D' }, 0, 0, 0, 128,
    {
        { 128 },
        { 0, 128 },
        { 0, 0, 128 },
        { 128, 128, 128 }
    },
    {
        { 0.5f, 0.5f, 0.5f },
        { 0.0f, -0.4f, -0.1f },
        { -0.5f, -0.5f, 0.5f }
    },
    {
        { 0.48f, 0.48f, 0.03f },
        { 0.5f, 0.33f, 0.2f },
        { 0.14f, 0.14f, 0.38f }
    },
    { 0.5f, 0.5f, 0.5f },
    "\203G\203L\203]\203`\203J",          // エキゾチカ, "Exotica": the browser of the console wants Shift-JIS
    "exo.ico", "exo.ico", "exo.ico", { 0 }
};
MCARD mcard;
static int mode;                          // the step of all functions *_step but card_write_step
static TASK *mcard_task;
static char path[256];
static int write_step;

/*
================
mcard_main

Each thing has two steps: the first one asks the card for it, the second one waits for the end and puts the outcome into mcard.result. What fails is
tried again, mcard.retry times.
================
*/
void mcard_main(TASK *pTask)
{
    int result;
    int status;

    switch (pTask->mode) {
    case 0:
        if (sceMcInit() != 0) {
            exit(1);
        }
        mcard.status = 0;
        mcard.func = 0;
        mcard.cmd = -1;
        mcard.info = -1;
        pTask->mode++;
        break;
    case MC_IDLE:
        if (mcard.func) {
            pTask->mode = mcard.func;
            mcard.func = 0;
        } else {
            pTask->mode = MC_INFO;
        }
        break;

    case MC_INFO:
        sceMcGetInfo(0, 0, &mcard.type, &mcard.free, &mcard.format);
        pTask->mode++;
        // falls through
    case MC_INFO + 1:
        mcard.status = 0;
        status = sceMcSync(1, &mcard.cmd, &mcard.info);
        switch (status) {
        case sceMcExecRun:
            break;
        case sceMcExecIdle:
        case sceMcExecFinish:
            pTask->mode = MC_IDLE;
            break;
        }
        break;

    case MC_OPEN:
        mcard.status = 0;
        status = sceMcOpen(0, 0, (char *) mcard.param0, SCE_RDWR);
        if (status != 0) {
            break;
        }
        pTask->mode++;
        // falls through
    case MC_OPEN + 1:
        mcard.status = 0;
        status = sceMcSync(1, &mcard.cmd, &result);
        switch (status) {
        case sceMcExecRun:
            break;
        case sceMcExecIdle:
            mcard.status = status;
            mcard.result = result;
            pTask->mode = MC_ERROR;
            break;
        case sceMcExecFinish:
            if (result < 0) {
                if (mcard.retry-- < 0) {
                    mcard.status = status;
                    mcard.result = result;
                    pTask->mode = MC_ERROR;
                } else {
                    pTask->mode = MC_OPEN;
                }
                break;
            }
            mcard.fd = mcard.result;    // BUG: result is meant. set_mcard_func has put 0 into mcard.result
            mcard.result = result;
            mcard.status = status;
            pTask->mode = MC_IDLE;
            break;
        }
        break;

    case MC_READ:
        status = sceMcRead(mcard.fd, (void *) mcard.param0, mcard.param1);
        if (status != 0) {
            break;
        }
        pTask->mode++;
        // falls through
    case MC_READ + 1:
        mcard.status = 0;
        status = sceMcSync(1, &mcard.cmd, &result);
        switch (status) {
        case sceMcExecRun:
            break;
        case sceMcExecIdle:
            mcard.status = status;
            mcard.result = result;
            pTask->mode = MC_ERROR;
            break;
        case sceMcExecFinish:
            if (result < 0) {
                if (mcard.retry-- < 0) {
                    mcard.status = status;
                    mcard.result = result;
                    pTask->mode = MC_ERROR;
                } else {
                    pTask->mode = MC_READ;
                }
                break;
            }
            mcard.result = result;
            mcard.status = status;
            pTask->mode = MC_IDLE;
            break;
        }
        break;

    case MC_OPEN_WRITE:
        status = sceMcOpen(0, 0, (char *) mcard.param0, SCE_RDWR);
        if (status != 0) {
            break;
        }
        pTask->mode++;
        // falls through
    case MC_OPEN_WRITE + 1:
        mcard.status = 0;
        status = sceMcSync(1, &mcard.cmd, &result);
        switch (status) {
        case sceMcExecRun:
            break;
        case sceMcExecIdle:
            mcard.status = status;
            mcard.result = result;
            pTask->mode = MC_ERROR;
            break;
        case sceMcExecFinish:
            if (result < 0) {
                if (mcard.retry-- < 0) {
                    mcard.status = status;
                    mcard.result = result;
                    pTask->mode = MC_ERROR;
                } else {
                    pTask->mode = MC_OPEN_WRITE;
                }
                break;
            }
            mcard.status = status;
            mcard.fd = result;
            mcard.result = result;
            pTask->mode = MC_IDLE;
            break;
        }
        break;

    case MC_WRITE:
        status = sceMcWrite(mcard.fd, (void *) mcard.param0, mcard.param1);
        if (status != 0) {
            break;
        }
        pTask->mode++;
        // falls through
    case MC_WRITE + 1:
        mcard.status = 0;
        status = sceMcSync(1, &mcard.cmd, &result);
        switch (status) {
        case sceMcExecRun:
            break;
        case sceMcExecIdle:
            mcard.status = status;
            mcard.result = result;
            pTask->mode = MC_ERROR;
            break;
        case sceMcExecFinish:
            if (result < 0) {
                if (mcard.retry-- < 0) {
                    mcard.status = status;
                    mcard.result = result;
                    pTask->mode = MC_ERROR;
                } else {
                    pTask->mode = MC_WRITE;
                }
                break;
            }
            mcard.result = result;
            mcard.status = status;
            pTask->mode = MC_IDLE;
            break;
        }
        break;

    case MC_CLOSE:
        status = sceMcClose(mcard.fd);
        if (status != 0) {
            break;
        }
        pTask->mode++;
        // falls through
    case MC_CLOSE + 1:
        mcard.status = 0;
        status = sceMcSync(1, &mcard.cmd, &result);
        switch (status) {
        case sceMcExecRun:
            break;
        case sceMcExecIdle:
            mcard.status = status;
            mcard.result = result;
            pTask->mode = MC_ERROR;
            break;
        case sceMcExecFinish:
            if (result < 0) {
                if (mcard.retry-- < 0) {
                    mcard.status = status;
                    mcard.result = result;
                    pTask->mode = MC_ERROR;
                } else {
                    pTask->mode = MC_CLOSE;
                }
                break;
            }
            mcard.result = result;
            mcard.status = status;
            pTask->mode = MC_IDLE;
            break;
        }
        break;

    case MC_CREATE:
        status = sceMcOpen(0, 0, (char *) mcard.param0, SCE_RDWR | SCE_CREAT);
        if (status != 0) {
            break;
        }
        pTask->mode++;
        // falls through
    case MC_CREATE + 1:
        mcard.status = 0;
        status = sceMcSync(1, &mcard.cmd, &result);
        switch (status) {
        case sceMcExecRun:
            break;
        case sceMcExecIdle:
            mcard.status = status;
            mcard.result = result;
            pTask->mode = MC_ERROR;
            break;
        case sceMcExecFinish:
            if (result < 0) {
                if (mcard.retry-- < 0) {
                    mcard.status = status;
                    mcard.result = result;
                    pTask->mode = MC_ERROR;
                } else {
                    pTask->mode = MC_CREATE;
                }
                break;
            }
            mcard.result = result;
            mcard.status = status;
            pTask->mode = MC_IDLE;
            break;
        }
        break;

    case MC_MKDIR:
        status = sceMcMkdir(0, 0, (char *) mcard.param0);
        if (status != 0) {
            pTask->mode = MC_IDLE;
            break;
        }
        pTask->mode++;
        // falls through
    case MC_MKDIR + 1:
        mcard.status = 0;
        status = sceMcSync(1, &mcard.cmd, &result);
        switch (status) {
        case sceMcExecRun:
            break;
        case sceMcExecIdle:
            mcard.status = status;
            mcard.result = result;
            pTask->mode = MC_ERROR;
            break;
        case sceMcExecFinish:
            if (result < 0) {
                if (mcard.retry-- < 0) {
                    mcard.status = status;
                    mcard.result = result;
                    pTask->mode = MC_ERROR;
                } else {
                    pTask->mode = MC_MKDIR;
                }
                break;
            }
            mcard.result = result;
            mcard.status = status;
            pTask->mode = MC_IDLE;
            break;
        }
        break;

    case MC_CHDIR:
        status = sceMcChdir(0, 0, SAVE_DIR, path);
        if (status != 0) {
            break;
        }
        pTask->mode++;
        // falls through
    case MC_CHDIR + 1:
        mcard.status = 0;
        status = sceMcSync(1, &mcard.cmd, &result);
        switch (status) {
        case sceMcExecRun:
            break;
        case sceMcExecIdle:
            mcard.status = status;
            mcard.result = result;
            pTask->mode = MC_ERROR;
            break;
        case sceMcExecFinish:
            if (result < 0) {
                if (mcard.retry-- < 0) {
                    mcard.status = status;
                    mcard.result = result;
                    pTask->mode = MC_ERROR;
                } else {
                    pTask->mode = MC_CHDIR;
                }
                break;
            }
            mcard.result = result;
            mcard.status = status;
            pTask->mode = MC_IDLE;
            break;
        }
        break;

    case MC_FORMAT:
        status = sceMcFormat(0, 0);
        if (status != 0) {
            break;
        }
        pTask->mode++;
        // falls through
    case MC_FORMAT + 1:
        mcard.status = 0;
        status = sceMcSync(1, &mcard.cmd, &result);
        switch (status) {
        case sceMcExecRun:
            break;
        case sceMcExecIdle:
            mcard.status = status;
            mcard.result = result;
            pTask->mode = MC_ERROR;
            break;
        case sceMcExecFinish:
            if (result < 0) {
                if (mcard.retry-- < 0) {
                    mcard.status = status;
                    mcard.result = result;
                    pTask->mode = MC_ERROR;
                } else {
                    pTask->mode = MC_FORMAT;
                }
                break;
            }
            mcard.result = result;
            mcard.status = status;
            pTask->mode = MC_IDLE;
            break;
        }
        break;
    case MC_ERROR:
        mcard.status = 0;
        mcard.func = 0;
        pTask->mode = MC_IDLE;
        break;
    case TASK_MODE_KILL:
        break;
    }
}

/*
================
set_mcard_func
================
*/
static void set_mcard_func(int cmd, int param0, int param1, int param2, int param3)
{
    mcard.func = cmd;
    mcard.result = 0;
    mcard.status = 0;
    mcard.retry = 2;
    mcard.param0 = param0;
    mcard.param1 = param1;
    mcard.param2 = param2;
    mcard.param3 = param3;
}

/*
================
init_mcard
================
*/
void init_mcard(void)
{
    mode = 0;
    memset(&mcard, 0, sizeof(mcard));
    mcard_task = SetTask(sys_task, mcard_main, NULL, 2);
}

/*
================
init_card_read
================
*/
void init_card_read(void)
{
    mode = 0;
}

/*
================
card_read_step

Reads a saved game to READ_BUFFER. 0: not ready yet, 1: it is there, -1: it didn't work.
================
*/
int card_read_step(void)
{
    switch (mode) {
    case 0:
        set_mcard_func(MC_OPEN, (int) SAVE_FILE, 0, 0, 0);
        mode++;
        break;
    case 1:
        if (mcard.cmd != sceMcFuncNoOpen) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            return -1;
        }
        mode = 2;
        break;
    case 2:
        set_mcard_func(MC_READ, READ_BUFFER, SAVE_SIZE, 0, 0);
        mode++;
        break;
    case 3:
        if (mcard.cmd != sceMcFuncNoRead) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            return -1;
        }
        mode = 4;
        break;
    case 4:
        set_mcard_func(MC_CLOSE, 0, 0, 0, 0);
        mode++;
        break;
    case 5:
        if (mcard.cmd != sceMcFuncNoClose) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            return -1;
        }
        return 1;
    case STEP_FAILED:
        FntPrint("cmd = %d, result = %d\n", mcard.cmd, mcard.result);
        return -1;
    }
    return 0;
}

/*
================
set_check_sum

The sum of all bytes of the game's state, but its own.
================
*/
void set_check_sum(void)
{
    int sum;
    int i;
    u_char *buffer;

    sum = 0;
    buffer = (u_char *) pGameWork;
    *buffer = 0;
    for (i = 0; i < SAVE_SIZE; i++) {
        sum += *buffer++;
    }
    pGameWork->sum = sum;
}

/*
================
get_check_sum

The same for a game that has been read. The sum that it had is lost.
================
*/
u_char get_check_sum(void *buff)
{
    int sum;
    int i;
    u_char *buffer;

    sum = 0;
    buffer = buff;
    *buffer = 0;
    for (i = 0; i < SAVE_SIZE; i++) {
        sum += *buffer++;
    }
    return sum;
}

/*
================
init_card_write
================
*/
void init_card_write(void)
{
    write_step = 0;
}

/*
================
card_write_step

Writes the game, and reads it again to compare the sums. The result is that of card_read_step.
================
*/
int card_write_step(void)
{
    switch (write_step) {
    case 0:
        set_mcard_func(MC_OPEN_WRITE, (int) SAVE_FILE, 0, 0, 0);
        write_step++;
        break;
    case 1:
        if (mcard.cmd != sceMcFuncNoOpen) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            return -1;
        }
        write_step = 2;
        break;
    case 2:
        set_check_sum();
        set_mcard_func(MC_WRITE, (int) pGameWork, SAVE_SIZE, 0, 0);
        write_step++;
        break;
    case 3:
        if (mcard.cmd != sceMcFuncNoWrite) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            return -1;
        }
        write_step++;
        break;
    case 4:
        set_mcard_func(MC_CLOSE, 0, 0, 0, 0);
        write_step++;
        break;
    case 5:
        if (mcard.cmd != sceMcFuncNoClose) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            return -1;
        }
        write_step++;
        break;
    case 6:
        set_mcard_func(MC_OPEN, (int) SAVE_FILE, 0, 0, 0);
        write_step++;
        break;
    case 7:
        if (mcard.cmd != sceMcFuncNoOpen) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            return -1;
        }
        write_step = 8;
        break;
    case 8:
        set_mcard_func(MC_READ, READ_BUFFER, SAVE_SIZE, 0, 0);
        write_step++;
        break;
    case 9:
        if (mcard.cmd != sceMcFuncNoRead) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            return -1;
        }
        write_step = 10;
        break;
    case 10:
        set_mcard_func(MC_CLOSE, 0, 0, 0, 0);
        write_step++;
        break;
    case 11:
        if (mcard.cmd != sceMcFuncNoClose) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            return -1;
        } else {
            u_char sum;    // our name

            sum = get_check_sum((void *) READ_BUFFER);
            if (sum != pGameWork->sum) {
                write_step = STEP_FAILED;
                break;
            }
        }
        return 1;
    case STEP_FAILED:
        FntPrint("cmd = %d, result = %d\n", mcard.cmd, mcard.result);
        return -1;
    }
    return 0;
}

/*
================
init_card_format
================
*/
void init_card_format(void)
{
    mode = 0;
}

/*
================
card_format_step
================
*/
int card_format_step(void)
{
    switch (mode) {
    case 0:
        set_mcard_func(MC_FORMAT, 0, 0, 0, 0);
        mode++;
        break;
    case 1:
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            return -1;
        }
        return 1;
    case STEP_FAILED:
        return -1;
    }
    return 0;
}

/*
================
init_card_create
================
*/
void init_card_create(void)
{
    mode = 0;
}

/*
================
card_create

Makes the folder with the empty file, and the icon that the console's browser shows. 1: it is done. When something doesn't work
it goes on for ever, with a line on the screen.
================
*/
int card_create(void)
{
    switch (mode) {
    case 0:
        set_mcard_func(MC_MKDIR, (int) SAVE_DIR, 0, 0, 0);
        mode++;
        break;
    case 1:
        if (mcard.cmd != sceMcFuncNoMkdir) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            mode = STEP_FAILED;
            break;
        }
        mode = 2;
        break;

    case 2:
        set_mcard_func(MC_CREATE, (int) SAVE_FILE, 0, 0, 0);
        mode++;
        break;
    case 3:
        if (mcard.cmd != sceMcFuncNoOpen) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            mode = STEP_FAILED;
            break;
        }
        mode = 4;
        break;
    case 4:
        set_mcard_func(MC_CLOSE, 0, 0, 0, 0);
        mode++;
        break;
    case 5:
        if (mcard.cmd != sceMcFuncNoClose) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            mode = STEP_FAILED;
            break;
        }
        mode++;
        break;

    case 6:
        set_mcard_func(MC_CREATE, (int) SAVE_DIR "/icon.sys", 0, 0, 0);
        mode++;
        break;
    case 7:
        if (mcard.cmd != sceMcFuncNoOpen) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            mode = STEP_FAILED;
            break;
        }
        mode = 8;
        break;
    case 8:
        set_mcard_func(MC_WRITE, (int) &icon_sys, sizeof(icon_sys), 0, 0);
        mode++;
        break;
    case 9:
        if (mcard.cmd != sceMcFuncNoWrite) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            mode = STEP_FAILED;
            break;
        }
        mode = 10;
        break;
    case 10:
        set_mcard_func(MC_CLOSE, 0, 0, 0, 0);
        mode++;
        break;
    case 11:
        if (mcard.cmd != sceMcFuncNoClose) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            mode = STEP_FAILED;
            break;
        }
        mode = 12;
        break;

    case 12:
        set_mcard_func(MC_CREATE, (int) SAVE_DIR "/exo.ico", 0, 0, 0);
        mode++;
        break;
    case 13:
        if (mcard.cmd != sceMcFuncNoOpen) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            mode = STEP_FAILED;
            break;
        }
        mode = 14;
        break;
    case 14:
        set_mcard_func(MC_WRITE, (int) icon_data, sizeof(icon_data), 0, 0);
        mode++;
        break;
    case 15:
        if (mcard.cmd != sceMcFuncNoWrite) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            mode = STEP_FAILED;
            break;
        }
        mode++;
        break;
    case 16:
        set_mcard_func(MC_CLOSE, 0, 0, 0, 0);
        mode++;
        break;
    case 17:
        if (mcard.cmd != sceMcFuncNoClose) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            mode = STEP_FAILED;
            break;
        }
        return 1;

    case STEP_FAILED:
        FntPrint("cmd = %d, result = %d\n", mcard.cmd, mcard.result);
        break;
    }
    return 0;
}

/*
================
init_check_mcard
================
*/
void init_check_mcard(void)
{
    mode = 0;
}

/*
================
check_mcard

Is there a saved game? The result is that of card_read_step.
================
*/
int check_mcard(void)
{
    switch (mode) {
    case 0:
        set_mcard_func(MC_OPEN, (int) SAVE_FILE, 0, 0, 0);
        mode++;
        break;
    case 1:
        if (mcard.cmd != sceMcFuncNoOpen) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        mode = 2;
        break;
    case 2:
        set_mcard_func(MC_CLOSE, 0, 0, 0, 0);
        mode++;
        break;
    case 3:
        FntPrint("cmd=%d,status=%d,result=%d\n", mcard.cmd, mcard.status, mcard.result);
        if (mcard.cmd != sceMcFuncNoClose) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            return -1;
        }
        return 1;
    }
    return 0;
}

/*
================
get_mcard

What mcard_main knows of the card, for act_get_mcard and the tasks that save and load.
================
*/
int get_mcard(int type)
{
    switch (type) {
    case 0:
        return mcard.type;
    case 1:
        return mcard.info;
    case 2:
        return mcard.free;
    case 3:
        return mcard.format;
    case 4:
        return mcard.status;
    case 5:
        return mcard.result;
    }
    return -1;
}

/*
================
init_card_debug
================
*/
void init_card_debug(void)
{
    mode = 0;
}

/*
================
card_debug

For programmers: fills the card with the main memory from READ_BUFFER on.
================
*/
int card_debug(void)
{
    switch (mode) {
    case 0:
        set_mcard_func(MC_CREATE, (int) "debug", 0, 0, 0);
        mode++;
        break;
    case 1:
        if (mcard.cmd != sceMcFuncNoOpen) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            mode = STEP_FAILED;
            break;
        }
        mode = 2;
        break;
    case 2:
        set_mcard_func(MC_WRITE, READ_BUFFER, 8191 * 1024, 0, 0);
        mode++;
        break;
    case 3:
        if (mcard.cmd != sceMcFuncNoWrite) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            mode = STEP_FAILED;
            break;
        }
        mode = 4;
        break;
    case 4:
        set_mcard_func(MC_CLOSE, 0, 0, 0, 0);
        mode++;
        break;
    case 5:
        if (mcard.cmd != sceMcFuncNoClose) {
            break;
        }
        if (mcard.status == 0) {
            break;
        }
        if (mcard.result < 0) {
            mode = STEP_FAILED;
            break;
        }
        return 1;
    case STEP_FAILED:
        FntPrint("cmd = %d, result = %d\n", mcard.cmd, mcard.result);
        return -1;
    }
    return 0;
}
