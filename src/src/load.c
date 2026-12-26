/*
====================================================================================================

    load.c -- creates the actors: those of the whole world when the game starts, and those of an area
    each time the player comes into another one

    An actor's file is a SCRIPT_HEADER with its script and texts. file.c has the lists of the files.

====================================================================================================
*/
#include "common.h"

static _cd_read cr;                       // nothing uses it: read_area has one of its own
int active_buffer;                        // the area that is read now: 0 or 1
int flg_change;                           // read_area is at work
static LOCAL_DATA local_data_table[512];
static int area_load_step;
static int LoadStartArea;

/*
================
load_chr_def

Fills the table of the actors' pictures with their places on the disc.
================
*/
void load_chr_def(TASK *task)
{
    APD_FILE_INFO *apd;
    int idx;

    if (task->mode == 0) {
        InitApdTable();
        for (idx = 0, apd = apd_file; apd->file.size; idx++, apd++) {
            apd_table[idx].file = &apd->file;
            apd_table[idx].se_dat_no = apd->se_dat_no;
            apd_table[idx].anm_size = apd->anm_size;
            apd_table[idx].flg = 0;
        }
        task->mode = TASK_MODE_DONE;
    }
}

SCRIPT_HEADER system_act_header = { system_act, NULL, 64 };

/*
================
CreateSystemActor

The actor that sends the first message to the others. Its script is in system_act.c.
================
*/
static ACTOR *CreateSystemActor(void)
{
    ACTOR_MESSAGE msg;
    ACTOR_TASK *pAT;
    ACTOR *pActor;

    pActor = CreateParentActor(0, &system_act_header);
    ASSERT(pActor!=NULL, 154);

    pActor->serial_no = 0;
    pActor->at_list = CreateAT();

    msg.sender = ACTOR_ID_SYSTEM;
    msg.content = MSG_START;
    pAT = CreateAT();
    add_actor_task(pActor->at_list, pAT);
    StandbyAT(pAT, pActor->code_start, &msg);
    send_message(pActor, ACTOR_ID_SYSTEM, MSG_START);
    return pActor;
}

/*
================
CreateWorldActor

An actor for each of the files that read_act has read.
================
*/
static void CreateWorldActor(ACTOR *top, _cd_read *pCdRead, int num)
{
    int serial_no;
    int i;
    ACTOR *pActor;
    ACTOR_MESSAGE msg;
    ACTOR_TASK *pAT;

    serial_no = 1;
    for (i = 0; i < num; i++, serial_no++, pCdRead++) {
        pActor = CreateParentActor(0, (SCRIPT_HEADER *) pCdRead->buffer);
        ASSERT(pActor!=NULL, 184);
        pActor->serial_no = serial_no;

        pActor->at_list = CreateAT();
        msg.sender = ACTOR_ID_SYSTEM;
        msg.content = MSG_START;
        pAT = CreateAT();
        add_actor_task(pActor->at_list, pAT);
        StandbyAT(pAT, pActor->code_start, &msg);
        send_message(pActor, ACTOR_ID_SYSTEM, MSG_START);

        add_actor(pGameWork->actor_list, pActor);
    }
}

/*
================
read_act

Reads the actors of the whole world, one after the other into the main memory from task->work on, and creates them.
When the game starts again after a reset they are still there.
================
*/
void read_act(TASK *task)
{
    static int act_cnt;
    static FILE_INFO *pFile;
    static u_int read_addr;
    static _cd_read act_data_table[256];
    int i;

    switch (task->mode) {
    case 0:
        read_addr = (u_int) task->work;
        if (reset_start) {
            task->mode = 8;
            break;
        }
        act_cnt = 0;
        pFile = global_act_file;
        task->mode++;
        // falls through
    case 1:
        if (pFile->size == 0 && pFile->offset == 0) {
            pGameWork->end_of_world_actor = (u_char *) read_addr;
            task->mode = 7;
            break;
        }
        cd_read(&act_data_table[act_cnt], pFile, (char *) read_addr);
        task->mode++;
        // falls through
    case 2:
        if (cd_wait(&act_data_table[act_cnt])) {
            break;
        }
        RelocateScript((u_int) act_data_table[act_cnt].buffer);
        read_addr = (read_addr + (act_data_table + act_cnt)->size + 15) / 16 * 16;
        SetNextEeDataAddr(0, active_buffer, read_addr);
        act_cnt++;
        pFile++;
        task->mode = 1;
        break;
    case 7:
        pGameWork->actor_list = CreateSystemActor();
        CreateWorldActor(pGameWork->actor_list, act_data_table, act_cnt);
        task->mode = TASK_MODE_DONE;
        break;
    case 8:
        for (i = 0; i < act_cnt; i++) {
            read_addr = (read_addr + (act_data_table + i)->size + 15) / 16 * 16;
            SetNextEeDataAddr(0, active_buffer, read_addr);
        }
        task->mode = 7;
        break;
    }
}

/*
================
get_area_file

Row no of a text, without what follows the first space or semicolon. A row that begins with a semicolon doesn't count.
A remainder: nothing calls it.
================
*/
char *get_area_file(int no, char *str)
{
    int nn;
    char *token;

    token = str;
    strtok(token, "\n");
    nn = 0;
    while (token) {
        switch (*token) {
        case ';':
            break;
        default:
            if (no == nn) {
                strtok(token, " ;\t");
                return token;
            }
            nn++;
            break;
        }
        token = strtok(NULL, "\n");
    }
    return NULL;
}

/*
================
read_area

Reads the actors of the area pGameWork->area_no in one piece to task->work, and creates them. They stay hidden until all their pictures are there and
those of the area before have gone. In file.c an actor without a file has that of the one before it.
================
*/
void read_area(TASK *task)
{
    static int idx;                       // how many actors the area has
    static ACT_FILE_INFO *af;
    static FILE_INFO fp;
    static _cd_read cr;
    static u_int read_addr;
    static u_int code;
    static ACTOR *prev;
    ACTOR *pActor;
    int i;
    int ax;
    int az;
    u_long area_data_size;
    int serial_no;

    if (pGameWork->flg & GAME_AREA_ACT) {
        return;
    }

    read_addr = (u_int) task->work;
    switch (task->mode) {
    case 0:
        pGameWork->flg |= GAME_READING_AREA;
        broadcast_message(ACTOR_ID_SYSTEM, MSG_AREA_CHANGE);

        pGameWork->area_x = (int) pGameWork->cam.target->pos[0] / AREA_SIZE;
        pGameWork->area_z = (int) pGameWork->cam.target->pos[2] / AREA_SIZE;
        af = area_file[pGameWork->area_no];
        idx = 0;
        area_data_size = 0;
        while (af->file.size != -1 || af->file.offset != -1) {
            local_data_table[idx].x = af->off_x;
            local_data_table[idx].z = af->off_z;
            if (af->file.size == 0 && af->file.offset == 0) {
                local_data_table[idx].offset_adrs = local_data_table[idx - 1].offset_adrs;
                local_data_table[idx].flg = 1;
            } else {
                local_data_table[idx].offset_adrs = area_data_size;
                local_data_table[idx].flg = 0;
            }
            area_data_size += af->file.size;
            af++;
            idx++;
        }
        fp.size = area_data_size;
        fp.offset = area_file[pGameWork->area_no]->file.offset;
        cd_read(&cr, &fp, (char *) read_addr);
        task->mode = 5;
        break;
    case 5:
        if (cd_wait(&cr)) {
            break;
        }
        SetNextEeDataAddr(1, active_buffer, (read_addr + cr.size + 15) / 16 * 16);
        init_area_apd();

        prev = pGameWork->actor_list;
        for (i = 0, serial_no = (pGameWork->area_no + 1) * 1000; i < idx; i++, serial_no++) {
            ax = pGameWork->area_x;
            az = pGameWork->area_z;
            code = local_data_table[i].offset_adrs + read_addr;
            if (local_data_table[i].flg == 0) {
                RelocateScript(code);
            }
            pActor = CreateParentActor(1, (SCRIPT_HEADER *) code);
            ASSERT(pActor!=NULL, 505);
            pActor->pos[0] = local_data_table[i].x + ax * AREA_SIZE;
            pActor->pos[1] = 0.0f;
            pActor->pos[2] = local_data_table[i].z + az * AREA_SIZE;
            pActor->pos[3] = 0.0f;
            kkSetY(pActor->pos);
            pActor->area_no = pGameWork->area_no;
            pActor->serial_no = serial_no;
            add_actor(prev, pActor);
            pActor->flg |= ACTOR_HIDDEN;
            local_data_table[i].act_ptr = pActor;

            pActor->at_list = CreateAT();
            {
                ACTOR_MESSAGE msg;
                ACTOR_TASK *pAT;

                msg.sender = ACTOR_ID_SYSTEM;
                msg.content = MSG_START;
                pAT = CreateAT();
                add_actor_task(pActor->at_list, pAT);
                StandbyAT(pAT, pActor->code_start, &msg);
                send_message(pActor, ACTOR_ID_SYSTEM, MSG_START);
            }
            send_message(pActor, ACTOR_ID_SYSTEM, MSG_AREA_READ);
            prev = pActor;
        }
        task->mode = 8;
        break;
    case 8:
        if (WaitApdRead()) {
            break;
        }
        task->mode = 9;
        break;
    case 9:
        delete_out_area_actor(pGameWork->area_no);
        broadcast_message(ACTOR_ID_SYSTEM, MSG_AREA_READ);
        for (i = 0; i < idx; i++) {
            local_data_table[i].act_ptr->flg &= ~ACTOR_HIDDEN;
        }
        KillTask(task);
        break;
    case TASK_MODE_KILL:
        pGameWork->flg &= ~GAME_READING_AREA;
        cd_stop(&cr);
        area_change_task = NULL;
        flg_change = 0;
        break;
    default:
        task->mode++;
        break;
    }
}

u_int local_apd_addr[2] = { 0x2000, 0x3000 };    // where the pictures of an area's actors begin in the GS's memory, for two areas

/*
================
InitAreaLoadStep
================
*/
void InitAreaLoadStep(void)
{
    flg_change = 0;
    area_load_step = 0;
}

/*
================
AreaLoadStep

Looks once for each picture whether the camera has come into another area, and starts read_area. When it moves on to a third area meanwhile,
the reading begins again, but not when it goes back to where it came from.
================
*/
void AreaLoadStep(void)
{
    int x;
    int z;
    u_int read_addr;    // our name

    switch (area_load_step) {
    case 0:
        x = (int) pGameWork->cam.target->pos[0] / AREA_SIZE;
        z = (int) pGameWork->cam.target->pos[2] / AREA_SIZE;
        if (z * AREA_COLUMNS + x < 0) {
            break;
        }
        if (isAreaOut()) {
            x = (int) pGameWork->cam.target->pos[0] / AREA_SIZE;
            z = (int) pGameWork->cam.target->pos[2] / AREA_SIZE;
            LoadStartArea = pGameWork->area_no;
            pGameWork->area_no = z * AREA_COLUMNS + x;
            area_load_step++;
        }
        break;
    case 1:
        flg_change = 1;
        kkInitPtLight();
        ResetAreaDataAddr(pGameWork->local_buffer_sw);
        InitGsDataAddr(local_apd_addr[pGameWork->local_buffer_sw]);
        active_buffer = pGameWork->local_buffer_sw;
        read_addr = GetNextEeDataAddr(1, active_buffer);
        area_change_task = SetTask(sub_task, read_area, (void *) read_addr, 2);
        area_load_step++;
        break;
    case 2:
        if (flg_change == 0) {
            pGameWork->local_buffer_sw = 1 - pGameWork->local_buffer_sw;
            area_load_step = 0;
            break;
        }
        if (isAreaOut()) {
            InitApdSema();
            KillTask(area_change_task);
            delete_out_area_actor(LoadStartArea);
            StopApdRead();
            InitApdSema();
            x = (int) pGameWork->cam.target->pos[0] / AREA_SIZE;
            z = (int) pGameWork->cam.target->pos[2] / AREA_SIZE;
            pGameWork->area_no = z * AREA_COLUMNS + x;
            pGameWork->area_x = x;
            pGameWork->area_z = z;
            if (LoadStartArea == z * AREA_COLUMNS + x) {
                area_load_step = 0;
            } else {
                area_load_step = 1;
            }
        }
        break;
    }
}
