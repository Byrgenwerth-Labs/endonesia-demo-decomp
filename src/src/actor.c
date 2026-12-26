// actor.c -- the actors: the list of them, their tasks and messages, and the player
//
// Everything that acts in the game is an ACTOR, the camera and signs included. pGameWork->actor_list has all of them; action calls the act_proc of
// each for every picture: npc_action, or player_action for the player. What an actor does stands in its scripts (act_func.c). Each task of an actor
// (ACTOR_TASK) runs one of them, step by step. Messages start the tasks and end them; an actor keeps the last eight.

#include "common.h"

static void DeleteOneAT(ACTOR_TASK *at_ptr);
static void DeleteChildActor(ACTOR *pActor);
static void SetPlayerEvent(ACTOR *pActor);

int player_action_mode = 0;
static int at_pid;
static int aid;
static int actor_cnt;
static int at_num;
ACTOR *active_actor;
static ACTOR *pactManagerTable[ACTOR_MAX];
PLAYER_CONTROL PlCtrl;

/*
================
InitActor
================
*/
void InitActor(void)
{
    int i;

    at_pid = 0;
    aid = 0;
    actor_cnt = 0;
    at_num = 0;
    for (i = ACTOR_MAX - 1; i >= 0; i--) {
        pactManagerTable[i] = NULL;
    }
}

/*
================
SetActManagerTable

Makes an actor known by its number. A later actor takes the place of an earlier one with the same number
================
*/
void SetActManagerTable(ACTOR *pActor)
{
    ASSERT(pActor!=NULL, 82);
    ASSERT(pActor->id>=0, 83);
    ASSERT(pActor->id<ACTOR_MAX, 84);
    pactManagerTable[pActor->id] = pActor;
}

/*
================
GetActManagerTable
================
*/
ACTOR *GetActManagerTable(int aid)
{
    ASSERT(aid>=0, 96);
    ASSERT(aid<ACTOR_MAX, 97);
    return pactManagerTable[aid];
}

/*
================
ClearActManagerTable
================
*/
void ClearActManagerTable(ACTOR *pActor)
{
    if (pActor->id >= 0) {
        pactManagerTable[pActor->id] = NULL;
    }
}

/*
================
IsRecieveMessage

Returns TRUE when the actor has got a message, and takes it out. The sender, id, isn't looked at
================
*/
BOOL IsRecieveMessage(ACTOR *pActor, int id, int msg)
{
    int i;    // our name

    for (i = 0; i < 8; i++) {
        if (pActor->post[i].flg & POST_FULL) {
            if (msg == pActor->post[i].msg.content) {
                pActor->post[i].flg = 0;
                return TRUE;
            }
        }
    }
    return FALSE;
}

/*
================
exec_actor_script

Runs a script of an actor for one picture: instruction after instruction, until one has bit 16, which means that the rest can wait. An instruction's
function returns how many words to go on; with 0 it is called again. A sleeping script waits for its message (wakeup). A message can also end one
(break_msg)
================
*/
void exec_actor_script(ACTOR *actor_ptr, ACTOR_TASK *at_ptr)
{
    int pc_offset;
    int i;

    switch (at_ptr->mode) {
    case AT_MODE_SLEEP:
        if (at_ptr->wakeup.sender == -1 && at_ptr->wakeup.content == 0) {
            goto run;
        }
        for (i = 0; i < 8; i++) {
            if (actor_ptr->post[i].flg & POST_FULL) {
                if (at_ptr->wakeup.content == actor_ptr->post[i].msg.content) {
                    at_ptr->mode = AT_MODE_RUNNING;
                    actor_ptr->post[i].flg = 0;
                    goto run;
                }
            }
        }
        break;

    case AT_MODE_RUNNING:
    run:
        if (!at_ptr->proc) {
            at_ptr->proc = action_proc_table[*at_ptr->code & 0xFF];
        }
        while (1) {
            int cmd;

            cmd = *at_ptr->code;
            pc_offset = at_ptr->proc(actor_ptr, at_ptr, (*at_ptr->code >> 8) & 0xFF, at_ptr->code, (cmd >> 24) & 0xFF);
            if (pc_offset) {
                int (*proc)();

                at_ptr->step = 0;
                at_ptr->code += pc_offset;
                proc = action_proc_table[*at_ptr->code & 0xFF];
                at_ptr->proc = proc;
            }
            if ((cmd >> 16) & 1) {
                break;
            }
        }
        break;

    case AT_MODE_TIMER:
        at_ptr->timer--;
        if (at_ptr->timer <= 0) {
            at_ptr->mode = AT_MODE_RUNNING;
            goto run;
        }
        break;

    case AT_MODE_END:
        DeleteOneAT(at_ptr);
        return;

    case AT_MODE_NONE:
        break;
    }

    if (at_ptr->break_msg.sender != -1) {
        for (i = 0; i < 8; i++) {
            if (actor_ptr->post[i].flg & POST_FULL) {
                if (at_ptr->break_msg.content == actor_ptr->post[i].msg.content) {
                    DeleteOneAT(at_ptr);
                }
            }
        }
    }
}

/*
================
GetSeniorAT

Does nothing in this demo
================
*/
ACTOR_TASK *GetSeniorAT(ACTOR_TASK *senior, ACTOR_TASK *me)
{
    return NULL;
}

/*
================
npc_action

The act_proc of all actors but the player: runs its scripts, and removes the actor when one of them wanted that.
A frozen actor stands still, unless its pictures are being read
================
*/
int npc_action(ACTOR *pActor)
{
    ACTOR_TASK *task;

    task = pActor->at_list->next;
    while (task) {
        ACTOR_TASK *next;

        next = task->next;
        if (!(pActor->flg & ACTOR_FROZEN)) {
            exec_actor_script(pActor, task);
        } else if (pActor->flg & ACTOR_READING) {
            exec_actor_script(pActor, task);
        }
        task = next;
        at_num++;
    }

    if (pActor->flg & ACTOR_DELETE) {
        if (pActor->prev) {
            pActor->prev->next = pActor->next;
        }
        if (pActor->next) {
            pActor->next->prev = pActor->prev;
        }
        DeleteChildActor(pActor);
    }
    return 0;
}

/*
================
action

Lets every actor of the list act, for one picture
================
*/
void action(ACTOR *root)
{
    ACTOR *pActor;
    ACTOR *next;

    if (!root) {
        return;
    }
    at_num = 0;
    pActor = root;
    while (pActor) {
        next = pActor->next;
        if (pActor->act_proc) {
            active_actor = pActor;
            pActor->act_proc(pActor);
        }
        pActor = next;
    }
    SetPlayerEvent(pGameWork->pactPlayer);
}

// The animation for the directions of cond.pad (GetPad); 65535 where two of them can't be together
static int anm_table[] = { 65535, 0, 4, 65535, 6, 7, 5, 65535, 2, 1, 3, 65535, 65535, 65535, 65535, 65535 };

// How the player moves: [what it does][P_CONDITION.health][P_CONDITION.move, 1 when it runs], each with the way in a picture, the speed of the
// animation, and the first of the animations for the directions. mv_param2 is for the second set of pictures, pGameWork->player_sw
static MV_PARAM mv_param[4][6][2] = {
    {    // begins to walk
        { { 0.0f, 1.0f, 210 }, { 0.0f, 1.0f, 210 } },    // weak
        { { 0.0f, 1.0f, 344 }, { 0.0f, 1.0f, 344 } },    // hungry
        { { 0.0f, 1.0f, 102 }, { 0.0f, 1.0f, 110 } },    // well
        { { 0.0f, 1.0f, 344 }, { 0.0f, 1.0f, 344 } },    // sleepy
        { { 0.0f, 1.0f, 75 }, { 0.0f, 1.0f, 75 } },    // 4
        { { 0.0f, 1.0f, 284 }, { 0.0f, 1.0f, 284 } },    // swims
    },
    {    // walks
        { { 1.0f, 0.85f, 64 }, { 1.0f, 1.5f, 64 } },    // weak
        { { 1.56f, 0.85f, 312 }, { 1.65f, 1.5f, 312 } },    // hungry
        { { 1.56f, 0.85f, 0 }, { 2.75f, 1.0f, 8 } },    // well
        { { 1.56f, 0.85f, 312 }, { 1.65f, 1.5f, 312 } },    // sleepy
        { { 0.0f, 1.0f, 75 }, { 0.0f, 1.0f, 75 } },    // 4
        { { 0.25f, 1.0f, 284 }, { 0.25f, 1.0f, 284 } },    // swims
    },
    {    // stops
        { { 1.0f, 1.0f, 210 }, { 1.5f, 3.0f, 210 } },    // weak
        { { 1.0f, 1.0f, 202 }, { 2.5f, 1.0f, 202 } },    // hungry
        { { 1.0f, 1.0f, 0 }, { 2.5f, 1.0f, 118 } },    // well
        { { 1.0f, 1.0f, 202 }, { 2.5f, 1.0f, 202 } },    // sleepy
        { { 0.0f, 0.0f, 75 }, { 0.0f, 1.0f, 75 } },    // 4
        { { 0.25f, 1.0f, 284 }, { 0.25f, 1.0f, 284 } },    // swims
    },
    {    // stands
        { { 0.0f, 1.0f, 242 }, { 0.0f, 1.0f, 242 } },    // weak
        { { 0.0f, 1.0f, 320 }, { 0.0f, 1.0f, 320 } },    // hungry
        { { 0.0f, 1.0f, 129 }, { 0.0f, 1.0f, 129 } },    // well
        { { 0.0f, 1.0f, 328 }, { 0.0f, 1.0f, 328 } },    // sleepy
        { { 0.0f, 1.0f, 75 }, { 0.0f, 1.0f, 75 } },    // 4
        { { 0.0f, 1.0f, 284 }, { 0.0f, 1.0f, 284 } },    // swims
    },
};

static MV_PARAM mv_param2[4][6][2] = {
    {    // begins to walk
        { { 0.0f, 1.0f, 33 }, { 0.1f, 0.85f, 0 } },
        { { 0.0f, 1.0f, 33 }, { 0.1f, 0.85f, 0 } },
        { { 0.0f, 1.0f, 33 }, { 0.1f, 0.85f, 0 } },
        { { 0.0f, 1.0f, 33 }, { 0.1f, 0.85f, 0 } },
        { { 0.0f, 1.0f, 33 }, { 0.1f, 0.85f, 0 } },
        { { 0.0f, 1.0f, 33 }, { 0.1f, 0.85f, 0 } },
    },
    {    // walks
        { { 1.3f, 1.0f, 0 }, { 1.3f, 0.85f, 0 } },
        { { 1.3f, 1.0f, 0 }, { 1.3f, 0.85f, 0 } },
        { { 1.3f, 1.0f, 0 }, { 1.3f, 0.85f, 0 } },
        { { 1.3f, 1.0f, 0 }, { 1.3f, 0.85f, 0 } },
        { { 1.3f, 1.0f, 0 }, { 1.3f, 0.85f, 0 } },
        { { 1.3f, 1.0f, 0 }, { 1.3f, 0.85f, 0 } },
    },
    {    // stops
        { { 1.3f, 0.85f, 0 }, { 1.3f, 0.85f, 0 } },
        { { 1.3f, 0.85f, 0 }, { 1.3f, 0.85f, 0 } },
        { { 1.3f, 0.85f, 0 }, { 1.3f, 0.85f, 0 } },
        { { 1.3f, 0.85f, 0 }, { 1.3f, 0.85f, 0 } },
        { { 1.3f, 0.85f, 0 }, { 1.3f, 0.85f, 0 } },
        { { 1.3f, 0.85f, 0 }, { 1.3f, 0.85f, 0 } },
    },
    {    // stands
        { { 1.3f, 0.85f, 8 }, { 1.3f, 0.85f, 8 } },
        { { 1.3f, 0.85f, 8 }, { 1.3f, 0.85f, 8 } },
        { { 1.3f, 0.85f, 8 }, { 1.3f, 0.85f, 8 } },
        { { 1.3f, 0.85f, 8 }, { 1.3f, 0.85f, 8 } },
        { { 1.3f, 0.85f, 8 }, { 1.3f, 0.85f, 8 } },
        { { 1.3f, 0.85f, 8 }, { 1.3f, 0.85f, 8 } },
    },
};

// The angle of the directions of cond.pad
static float angle_table[] = {
    0.0f, 1.5707964f, -1.5707964f, 0.0f, 0.0f, 0.7853982f, -0.7853982f, 0.0f,
    -3.1415927f, 2.3561945f, -2.3561945f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
};

/*
================
GetPad

The direction of the left stick, for cond.pad: 1 down, 2 up, 4 right, 8 left, and their sums. A new direction counts when it has been the same for
four pictures. cond.move tells the player to run, when the stick is pushed to its end
================
*/
static P_CONDITION GetPad(P_CONDITION cond)
{
    static u_int paddata[4];
    static u_int pad_flg = 0;
    int dx;
    int dy;
    int mode;
    int i;
    int j;
    float rad;
    u_int flg;

    if (pGameWork->flg & GAME_PAD_OFF) {
        cond.lock = 0;
        for (i = 3; i >= 0; i--) {
            paddata[i] = 0;
        }
        return cond;
    }

    dx = rdata[6] - 128;
    if (dx > -32 && dx < 32) {
        dx = 0;
    }
    dy = rdata[7] - 128;
    if (dy > -32 && dy < 32) {
        dy = 0;
    }
    flg = 0;
    if (dx + dy != 0) {
        rad = atan2f(dy, dx);
        mode = (rad + M_PI) * 180.0f / M_PI / 22.5f;
        switch (mode) {
        case 1:
        case 2:
            flg = 10;
            break;
        case 3:
        case 4:
            flg = 2;
            break;
        case 5:
        case 6:
            flg = 6;
            break;
        case 7:
        case 8:
            flg = 4;
            break;
        case 9:
        case 10:
            flg = 5;
            break;
        case 11:
        case 12:
            flg = 1;
            break;
        case 13:
        case 14:
            flg = 9;
            break;
        case 0:
        case 15:
            flg = 8;
            break;
        }

        // the stick reaches further in the diagonals
        rad *= 2.0f;
        dx = dx * (1.0f - sinf(rad) * 0.04625f);
        dy = dy * (1.0f - sinf(rad) * 0.04625f);
        if (pGameWork->player_sw == 0) {
            if (dx * dx + dy * dy > 126 * 126) {
                cond.move = 1;
            } else {
                cond.move = 0;
            }
        }
    }

    for (i = 3; i > 0; i--) {
        paddata[i] = paddata[i - 1];
    }
    paddata[0] = flg;
    j = 0;
    for (i = 0; i < 3; i++) {
        if (paddata[i] != paddata[i + 1]) {
            j = 1;
            break;
        }
    }
    if (j == 0) {
        pad_flg = flg;
    }
    cond.pad = pad_flg;
    return cond;
}

/*
================
GetSpeed

How far the player goes in one picture, and where to. Sets the player's direction, too. mode is what it does, the first index of mv_param
================
*/
void GetSpeed(float *v, int mode, P_CONDITION cond)
{
    float speed;

    if (pGameWork->player_sw) {
        speed = mv_param2[mode][cond.health][cond.move].speed;
    } else {
        speed = mv_param[mode][cond.health][cond.move].speed;
    }
    v[0] = cosf(angle_table[cond.pad]) * speed;
    v[1] = 0.0f;
    v[2] = sinf(angle_table[cond.pad]) * speed;
    v[3] = 0.0f;
    pGameWork->p_direction = angle_table[cond.pad];
}

/*
================
GetPlayerAnimeByCondition

The number of the player's animation: that of mv_param, and behind it one for each of eight directions
================
*/
static int GetPlayerAnimeByCondition(int mode, P_CONDITION cond)
{
    int anm_offset;

    if (pGameWork->p_direction > M_PI) {
        pGameWork->p_direction -= 2.0f * M_PI;
    } else if (pGameWork->p_direction < -M_PI) {
        pGameWork->p_direction += 2.0f * M_PI;
    }
    anm_offset = pGameWork->p_direction / (M_PI / 8.0f);
    anm_offset += 8;
    anm_offset = dir_anm_table[anm_offset];
    if (pGameWork->player_sw) {
        return anm_offset + mv_param2[mode][cond.health][cond.move].anm_base;
    }
    return anm_offset + mv_param[mode][cond.health][cond.move].anm_base;
}

/*
================
SetPlayerAnimeByCondition
================
*/
static void SetPlayerAnimeByCondition(int mode, P_CONDITION cond, int bLoop)
{
    int anm;    // our name

    anm = GetPlayerAnimeByCondition(mode, cond);
    set_anime(pGameWork->pactPlayer->anm, anm);
    if (pGameWork->player_sw) {
        pGameWork->pactPlayer->anm->timer_add = mv_param2[mode][cond.health][cond.move].anm_spd;
    } else {
        pGameWork->pactPlayer->anm->timer_add = mv_param[mode][cond.health][cond.move].anm_spd;
    }
    if (bLoop) {
        pGameWork->pactPlayer->anm->flg |= APD_LOOP;
    } else {
        pGameWork->pactPlayer->anm->flg &= ~APD_LOOP;
    }
}

/*
================
Walk

Moves an actor by pControl->speed, as far as the field lets it. A swimmer (health 5) floats; in shallow water it is slower, the more so the deeper it
stands. On a slope of more than 30 degrees it stays where it is and begins to slip: player_action moves it down
================
*/
void Walk(ACTOR *pActor, PLAYER_CONTROL *pControl)
{
    float depth;
    float deg;
    float x;
    float z;
    sceVu0FVECTOR pos;

    x = pControl->speed[0];
    z = pControl->speed[2];
    if (pControl->p_condition.health == HEALTH_SWIMS) {
        sceVu0FVECTOR v;

        v[0] = x;
        v[1] = 0.0f;
        v[2] = -z;
        v[3] = 0.0f;
        kkAtari(pActor->pos, v, pActor->pos);
        pActor->pos[1] = kkGetWaterY(pActor->pos) + 50.0f;
        pActor->anm->flg &= ~APD_ON_GROUND;
    } else {
        depth = pActor->pos[1] - kkGetWaterY(pActor->pos);
        if (depth > 1.0f) {
            depth = (75.0f - depth) / 75.0f;
            x *= depth;
            z *= depth;
            if (pGameWork->player_sw) {
                pActor->anm->timer_add = mv_param2[2][pControl->p_condition.health][pControl->p_condition.move].anm_spd * depth;
            } else {
                pActor->anm->timer_add = mv_param[2][pControl->p_condition.health][pControl->p_condition.move].anm_spd * depth;
            }
        }
        sceVu0CopyVector(pos, pActor->pos);
        kkWalkField(pos, x, z);
        if (!(pActor->anm->flg & APD_ON_GROUND)) {
            sceVu0CopyVector(pActor->pos, pos);
        } else {
            deg = 0.0f;
            if (!(pControl->flg & 0x1)) {
                deg = kkGetInclination(pos, pControl->slope);
            }
            if ((int) deg > 30) {
                pControl->p_condition.slip = 1;
                pControl->slope[0] = pControl->slope[0] * 0.125f;
                pControl->slope[1] = 0.0f;
                pControl->slope[2] = -pControl->slope[2] * 0.125f;
                pControl->slope[3] = 0.0f;
            } else {
                pControl->p_condition.slip = 0;
                sceVu0CopyVector(pActor->pos, pos);
                kkSetY(pActor->pos);
            }
        }
    }

    pActor->map_id = kkGetFieldID(pActor->pos[0], pActor->pos[2]);
    if (pActor->anm->trig_code != -1) {
        SD_Call(pActor, SD_FOOTSTEP, pActor->map_id | pActor->anm->trig_code);
    }
}

/*
================
UpdateHealth

The player's P_CONDITION.health, the second index of mv_param, by the feeling that is the strongest: 0 weak (Life), 1 hungry (Manpuku), 3 sleepy
(Suimin), and 2 for all others. In deep water it is 5, and the player begins to drown
================
*/
int UpdateHealth(void)
{
    short health;
    float h;

    health = KJ_GetActive();
    h = kkGetY(pGameWork->pactPlayer->pos);
    if (kkGetWaterY(pGameWork->pactPlayer->pos) + 50.0f < h) {
        pGameWork->p_condition.drown = 1;
    }
    if (pGameWork->p_condition.drown) {
        return 5;
    }
    if (health != -1) {
        if (health == 0) {
            return 1;
        }
        if (health == 1) {
            return 3;
        }
        if (health == 21) {
            return 0;
        }
    }
    return 2;
}

/*
================
SetStandbyAnime

The player stands and looks where p_direction says. dir isn't used
================
*/
void SetStandbyAnime(ACTOR *pActor, P_CONDITION cond, float dir)
{
    int anm;
    int d;

    d = (pGameWork->p_direction + M_PI) / (M_PI / 8.0f);
    d = dir_anm_table[d];
    if (pGameWork->player_sw) {
        anm = d + mv_param2[3][cond.health][cond.move].anm_base;
    } else {
        anm = d + mv_param[3][cond.health][cond.move].anm_base;
    }
    set_anime(pActor->anm, anm);
    pActor->anm_no = anm;
    pActor->anm->flg |= APD_LOOP;
}

/*
================
SetWalkAnime

SetStandbyAnime for a player who walks
================
*/
void SetWalkAnime(ACTOR *pActor, P_CONDITION cond, float dir)
{
    int anm;
    int d;

    d = (pGameWork->p_direction + M_PI) / (M_PI / 8.0f);
    d = dir_anm_table[d];
    if (pGameWork->player_sw) {
        anm = d + mv_param2[1][cond.health][cond.move].anm_base;
    } else {
        anm = d + mv_param[1][cond.health][cond.move].anm_base;
    }
    set_anime(pActor->anm, anm);
    if (pGameWork->player_sw) {
        pActor->anm->timer_add = mv_param2[1][cond.health][cond.move].anm_spd;
    } else {
        pActor->anm->timer_add = mv_param[1][cond.health][cond.move].anm_spd;
    }
    pActor->anm->flg |= APD_LOOP;
}

/*
================
UpdatePlayerAnime

After a menu or the change of the player's pictures: the animation that it had in a scene, or that of standing
================
*/
void UpdatePlayerAnime(void)
{
    if (pGameWork->flg & GAME_PLAYER_ACT) {
        set_anime(pGameWork->pactPlayer->anm, pGameWork->pactPlayer->anm_no);
    } else {
        SetStandbyAnime(pGameWork->pactPlayer, pGameWork->p_condition, pGameWork->p_direction);
    }
    pGameWork->p_condition.lock = 0;
    pGameWork->p_condition.health = UpdateHealth();
}

/*
================
ResetPlayerAction

Does nothing in this demo
================
*/
void ResetPlayerAction(void)
{
}

PLAYER_CONTROL *pPlCtrl = &PlCtrl;

/*
================
InitPlCtrl
================
*/
void InitPlCtrl(void)
{
    memset(pPlCtrl, 0, sizeof(PLAYER_CONTROL));
}

/*
================
sgn
================
*/
int sgn(int n)
{
    if (n > 0) {
        return 1;
    }
    if (n < 0) {
        return -1;
    }
    return 0;
}

/*
================
player_action

The act_proc of the player: its script, and then what the stick tells it. player_action_mode is what the player is doing: 0 stands, 1 and 2 begins to
walk, 3 walks, 5 changes to running, 10 comes to a stop, 20 walks on by itself (the cross switches that), 30 to 32 is in deep water, 40 to 42 turns
round, 50 and 51 slips down a slope. Nobody sets 4 and 11. 60 is for health 4, which UpdateHealth never gives; guess: the player lies there
================
*/
int player_action(ACTOR *pActor)
{
    static float ang;
    int anm;
    sceVu0FVECTOR nor;
    float deg;    // our name

    npc_action(pActor);
    if (pActor->act_proc != player_action) {
        return 0;
    }
    if (!pActor->anm) {
        return 0;
    }

    if (pGameWork->p_condition.lock) {
        pPlCtrl->p_condition = pGameWork->p_condition;
    } else {
        pPlCtrl->p_condition.pad = 0;
        pPlCtrl->p_condition.lock = 0;
        pPlCtrl->p_condition = GetPad(pPlCtrl->p_condition);
    }
    pPlCtrl->p_condition.health = UpdateHealth();
    if (pPlCtrl->p_condition.health != pGameWork->p_condition.health) {
        if (pGameWork->p_condition.health == HEALTH_SWIMS) {
            player_action_mode = 30;
            pActor->anm->flg |= APD_ON_GROUND;
        } else {
            SetStandbyAnime(pGameWork->pactPlayer, pPlCtrl->p_condition, pGameWork->p_direction);
            player_action_mode = 0;
        }
    }
    {
        float h;

        h = kkGetY(pGameWork->pactPlayer->pos);
        if (kkGetWaterY(pGameWork->pactPlayer->pos) < h) {
            pPlCtrl->p_condition.water = 1;
        } else {
            pPlCtrl->p_condition.water = 0;
        }
    }
    if (pPlCtrl->p_condition.slip) {
        player_action_mode = 50;
    }
    if (pPlCtrl->p_condition.health == HEALTH_SWIMS) {
        pPlCtrl->p_condition.lock = 0;
        KJ_Event(21, -0.3f);
    }
    if (pPlCtrl->p_condition.health == 4) {
        if (pGameWork->p_condition.health != 4) {
            pPlCtrl->p_condition.lock = 0;
            anm = 360;
            set_anime(pActor->anm, anm);
            pActor->anm->flg |= APD_LOOP;
            player_action_mode = 60;
        }
    }

    FntPrint("pam=%d\n", player_action_mode);
    switch (player_action_mode) {
    case 0:
        pGameWork->flg &= ~0x40;
        if (pPlCtrl->p_condition.pad) {
            if (pGameWork->p_direction != angle_table[pPlCtrl->p_condition.pad]) {
                pPlCtrl->keep_cond = pPlCtrl->p_condition;
                player_action_mode = 40;
            } else {
                pPlCtrl->keep_cond = pPlCtrl->p_condition;
                GetSpeed(pPlCtrl->speed, 0, pPlCtrl->p_condition);
                pGameWork->flg |= 0x40;
                pPlCtrl->lock_timer = 0;
                pPlCtrl->timer = 2;
                player_action_mode++;
            }
        }
        break;
    case 1:
        if (--pPlCtrl->timer <= 0) {
            if (pPlCtrl->p_condition.pad) {
                SetPlayerAnimeByCondition(0, pPlCtrl->p_condition, FALSE);
                player_action_mode++;
            } else {
                player_action_mode = 0;
            }
        }
        break;
    case 2:
        if (pActor->anm->flg & APD_END) {
            if (pPlCtrl->p_condition.pad) {
                GetSpeed(pPlCtrl->speed, 1, pPlCtrl->p_condition);
                SetPlayerAnimeByCondition(1, pPlCtrl->p_condition, TRUE);
                pPlCtrl->keep_cond = pPlCtrl->p_condition;
                player_action_mode = 3;
            } else {
                SetPlayerAnimeByCondition(3, pPlCtrl->keep_cond, TRUE);
                player_action_mode = 0;
            }
        }
        Walk(pActor, pPlCtrl);
        break;

    case 3:
        Walk(pActor, pPlCtrl);
        if (pPlCtrl->p_condition.pad == 0) {
            if (pPlCtrl->keep_cond.move) {
                SetPlayerAnimeByCondition(2, pPlCtrl->keep_cond, FALSE);
                player_action_mode = 10;
            } else {
                SetPlayerAnimeByCondition(3, pPlCtrl->keep_cond, TRUE);
                player_action_mode = 0;
            }
        } else {
            if (pPlCtrl->p_condition.move != pPlCtrl->keep_cond.move) {
                if (pPlCtrl->p_condition.move && !pPlCtrl->keep_cond.move) {
                    SetPlayerAnimeByCondition(0, pPlCtrl->p_condition, FALSE);
                    pPlCtrl->keep_cond = pPlCtrl->p_condition;
                    player_action_mode = 5;
                } else {
                    pPlCtrl->keep_cond = pPlCtrl->p_condition;
                    pPlCtrl->keep_cond.move = 1;
                    SetPlayerAnimeByCondition(2, pPlCtrl->keep_cond, FALSE);
                    player_action_mode = 10;
                }
            } else if (pPlCtrl->p_condition.pad != pPlCtrl->keep_cond.pad) {
                pPlCtrl->keep_cond = pPlCtrl->p_condition;
                GetSpeed(pPlCtrl->speed, 1, pPlCtrl->p_condition);
                SetPlayerAnimeByCondition(1, pPlCtrl->p_condition, TRUE);
            }
            if (pGameWork->player_sw == 0) {
                if (system_data.PadTrig & SCE_PADRdown) {
                    pPlCtrl->p_condition.lock = ~pPlCtrl->p_condition.lock;
                }
            }
            if (pPlCtrl->p_condition.lock) {
                player_action_mode = 20;
            }
        }
        pPlCtrl->lock_timer++;
        break;

    case 4:
        if (--pPlCtrl->timer <= 0) {
            if (pPlCtrl->p_condition.pad) {
                SetPlayerAnimeByCondition(1, pPlCtrl->p_condition, TRUE);
                pPlCtrl->keep_cond = pPlCtrl->p_condition;
                player_action_mode = 3;
            } else if (pPlCtrl->p_condition.health == 0) {
                SetPlayerAnimeByCondition(3, pPlCtrl->keep_cond, TRUE);
                player_action_mode = 0;
            } else {
                SetPlayerAnimeByCondition(2, pPlCtrl->keep_cond, FALSE);
                player_action_mode = 10;
            }
        }
        break;
    case 5:
        if (pActor->anm->flg & APD_END) {
            GetSpeed(pPlCtrl->speed, 1, pPlCtrl->keep_cond);
            SetPlayerAnimeByCondition(1, pPlCtrl->keep_cond, TRUE);
            player_action_mode = 3;
        }
        break;

    case 10:
        if (pPlCtrl->keep_cond.health == 2 && pPlCtrl->keep_cond.move == 0) {
            SetPlayerAnimeByCondition(3, pPlCtrl->keep_cond, TRUE);
            player_action_mode = 0;
        } else {
            if (pActor->anm->flg & APD_END) {
                SetPlayerAnimeByCondition(3, pPlCtrl->keep_cond, TRUE);
                player_action_mode = 0;
            }
        }
        break;
    case 11:
        BREAKPOINT();
        Walk(pActor, pPlCtrl);
        if (pActor->anm->timer_index == 0 || pActor->anm->timer_index == 7) {
            SetPlayerAnimeByCondition(3, pPlCtrl->keep_cond, TRUE);
            player_action_mode = 0;
        }
        break;

    case 20: {
        P_CONDITION cond;

        Walk(pActor, pPlCtrl);
        if (system_data.PadTrig & SCE_PADRdown) {
            pPlCtrl->p_condition.lock = ~pPlCtrl->p_condition.lock;
            player_action_mode = 3;
        }
        cond.pad = 0;
        cond = GetPad(cond);
        if (cond.pad && cond.pad != pPlCtrl->p_condition.pad) {
            pPlCtrl->p_condition.pad = cond.pad;
            player_action_mode = 3;
        }
        break;
    }

    case 30:
        if (pPlCtrl->p_condition.pad) {
            pPlCtrl->keep_cond = pPlCtrl->p_condition;
            pPlCtrl->keep_cond.move = 0;
            GetSpeed(pPlCtrl->speed, 1, pPlCtrl->keep_cond);
            SetPlayerAnimeByCondition(1, pPlCtrl->keep_cond, TRUE);
            pPlCtrl->timer = 15;
            player_action_mode++;
        }
        break;
    case 31:
        if (--pPlCtrl->timer != 0) {
            Walk(pActor, pPlCtrl);
            break;
        }
        pPlCtrl->timer = 60;
        anm = anm_table[pPlCtrl->keep_cond.pad];
        set_anime(pActor->anm, anm + 303);
        player_action_mode = 32;
        break;
    case 32:
        if (--pPlCtrl->timer == 0) {
            SetPlayerAnimeByCondition(3, pPlCtrl->keep_cond, TRUE);
            player_action_mode = 0;
        }
        break;

    case 40:
        ang = angle_table[pPlCtrl->keep_cond.pad] - pGameWork->p_direction;
        if (ang > M_PI) {
            ang -= 2.0f * M_PI;
        }
        if (ang < -M_PI) {
            ang += 2.0f * M_PI;
        }
        if (ang < 0.0f) {
            player_action_mode = 41;
        } else if (ang > 0.0f) {
            player_action_mode = 42;
        }
        break;
    case 41:
        pGameWork->p_direction -= M_PI / 18.0f;
        ang = angle_table[pPlCtrl->keep_cond.pad] - pGameWork->p_direction;
        if (ang > M_PI) {
            ang -= 2.0f * M_PI;
        }
        if (ang < -M_PI) {
            ang += 2.0f * M_PI;
        }
        if (ang > 0.0f) {
            pGameWork->p_direction = angle_table[pPlCtrl->keep_cond.pad];
            player_action_mode = 0;
        }
        SetPlayerAnimeByCondition(3, pPlCtrl->keep_cond, TRUE);
        break;
    case 42:
        pGameWork->p_direction += M_PI / 18.0f;
        ang = angle_table[pPlCtrl->keep_cond.pad] - pGameWork->p_direction;
        if (ang > M_PI) {
            ang -= 2.0f * M_PI;
        }
        if (ang < -M_PI) {
            ang += 2.0f * M_PI;
        }
        if (ang <= 0.0f) {
            pGameWork->p_direction = angle_table[pPlCtrl->keep_cond.pad];
            player_action_mode = 0;
        }
        SetPlayerAnimeByCondition(3, pPlCtrl->keep_cond, TRUE);
        break;

    case 50:
        sceVu0CopyVector(nor, pPlCtrl->slope);
        sceVu0AddVector(pPlCtrl->speed, pPlCtrl->speed, nor);
        kkWalkField(pActor->pos, pPlCtrl->speed[0], pPlCtrl->speed[2]);
        kkSetY(pActor->pos);
        deg = kkGetInclination(pActor->pos, pPlCtrl->slope);
        pPlCtrl->slope[0] = pPlCtrl->slope[0] * 0.125f;
        pPlCtrl->slope[1] = 0.0f;
        pPlCtrl->slope[2] = -pPlCtrl->slope[2] * 0.125f;
        pPlCtrl->slope[3] = 0.0f;
        if (deg <= 30.0f) {
            pPlCtrl->p_condition.slip = 0;
            SetPlayerAnimeByCondition(3, pPlCtrl->p_condition, TRUE);
            player_action_mode = 0;
        } else {
            // it no longer goes uphill
            if (sgn(pPlCtrl->speed[0]) == sgn(nor[0]) || sgn(pPlCtrl->speed[2]) == sgn(nor[2])) {
                player_action_mode++;
                pPlCtrl->p_condition.slip = 0;
            }
        }
        break;
    case 51:
        sceVu0CopyVector(nor, pPlCtrl->slope);
        sceVu0AddVector(pPlCtrl->speed, pPlCtrl->speed, nor);
        kkWalkField(pActor->pos, pPlCtrl->speed[0], pPlCtrl->speed[2]);
        kkSetY(pActor->pos);
        if (rand() % 7 == 3) {
            int n;    // our name

            // dust
            n = rand() % 41;
            kkEffectOn(46, n / 2 + 100, n / 2 + 100, n + 80, rand() % 33 + 32);
            kkEffectOn(37, pActor->pos[0], pActor->pos[1], pActor->pos[2], 15);
        }
        deg = kkGetInclination(pActor->pos, pPlCtrl->slope);
        pPlCtrl->slope[0] = pPlCtrl->slope[0] * 0.125f;
        pPlCtrl->slope[1] = 0.0f;
        pPlCtrl->slope[2] = -pPlCtrl->slope[2] * 0.125f;
        pPlCtrl->slope[3] = 0.0f;
        if (deg <= 30.0f) {
            pPlCtrl->p_condition.slip = 0;
            SetPlayerAnimeByCondition(3, pPlCtrl->p_condition, TRUE);
            player_action_mode = 0;
        }
        break;

    case 60:
        pActor->anm->flg |= APD_LOOP;
        break;
    }

    pGameWork->p_condition = pPlCtrl->p_condition;
    pActor->area_no = (int) pActor->pos[2] / AREA_SIZE * AREA_COLUMNS + (int) pActor->pos[0] / AREA_SIZE;
    return 0;
}

/*
================
SetPlayerEvent

Tells the actors what the player does: that it comes near or goes away, and which button it presses beside them. An item is picked up with the circle
================
*/
static void SetPlayerEvent(ACTOR *pActor)
{
    ACTOR *pTarget;

    if (!pActor) {
        return;
    }
    if (pGameWork->flg & GAME_PAD_OFF) {
        return;
    }
    for (pTarget = pGameWork->actor_list; pTarget; pTarget = pTarget->next) {
        if (pActor == pTarget) {
            continue;
        }
        if (is_in_range(pActor, pTarget)) {
            if (!(pTarget->flg & ACTOR_IN_RANGE)) {
                pTarget->flg |= ACTOR_IN_RANGE;
                send_message(pTarget, 0, MSG_PLAYER_NEAR);
            }
            if (system_data.PadTrig & SCE_PADRright) {
                if (pTarget->flg & ACTOR_ITEM) {
                    GetItem(pTarget);
                    break;
                }
                send_message(pTarget, 0, MSG_CIRCLE);
            }
            if (system_data.PadTrig & SCE_PADRdown) {
                send_message(pTarget, 0, MSG_CROSS);
            }
            if (system_data.PadTrig & SCE_PADRleft) {
                send_message(pTarget, 0, MSG_SQUARE);
            }
            if (system_data.PadTrig & SCE_PADRup) {
                send_message(pTarget, 0, MSG_TRIANGLE);
            }
        } else if (pTarget->flg & ACTOR_IN_RANGE) {
            pTarget->flg &= ~ACTOR_IN_RANGE;
            send_message(pTarget, 0, MSG_PLAYER_GONE);
        }
    }
}

/*
================
send_message

Puts a message into the next of the actor's eight places, whether the one there has been read or not. It stays there until somebody
takes it out: IsRecieveMessage, or the script that it wakes
================
*/
void send_message(ACTOR *pActor, short sender, short msg)
{
    pActor->post[pActor->cur_post].flg |= POST_FULL;
    pActor->post[pActor->cur_post].msg.sender = sender;
    pActor->post[pActor->cur_post].msg.content = msg;
    pActor->cur_post = (pActor->cur_post + 1) % 8;
}

/*
================
clear_message
================
*/
void clear_message(ACTOR_MESSAGE *pMsg)
{
    pMsg->sender = -1;
    pMsg->content = 0;
}

/*
================
broadcast_message

To all actors
================
*/
void broadcast_message(short sender, short msg)
{
    ACTOR *actor;

    actor = pGameWork->actor_list;
    while (actor) {
        send_message(actor, sender, msg);
        actor = actor->next;
    }
}

/*
================
GetNearActorInRange

Of the actors that the player stands beside, the one that is nearest to pActor
================
*/
ACTOR *GetNearActorInRange(ACTOR *pActor)
{
    ACTOR *p;
    ACTOR *pTarget;
    int near;
    int d;

    near = 0x7FFFFFFF;
    pTarget = NULL;
    p = pGameWork->actor_list;
    while (p) {
        if (pActor != p && p->range != 0 && (p->flg & ACTOR_IN_RANGE)) {
            d = GetDistance(pActor, p);
            if (d < near) {
                near = d;
                pTarget = p;
            }
        }
        p = p->next;
    }
    return pTarget;
}

/*
================
SendMessageInRange

To all actors that the player stands beside. Returns NULL
================
*/
ACTOR *SendMessageInRange(short sender, short msg)
{
    ACTOR *pTarget;
    ACTOR *next;

    search_actor(sender);
    pTarget = pGameWork->actor_list;
    while (pTarget) {
        next = pTarget->next;
        if (pTarget->flg & ACTOR_IN_RANGE) {
            send_message(pTarget, sender, msg);
        }
        pTarget = next;
    }
    return NULL;
}

/*
================
get_last_at
================
*/
ACTOR_TASK *get_last_at(ACTOR_TASK *pAT)
{
    if (!pAT) {
        return NULL;
    }
    while (pAT->next) {
        pAT = pAT->next;
    }
    return pAT;
}

/*
================
StandbyAT

Gives a task its script. It sleeps until the message msg comes
================
*/
void StandbyAT(ACTOR_TASK *pAT, int *code, ACTOR_MESSAGE *msg)
{
    pAT->mode = AT_MODE_SLEEP;
    pAT->code = code;
    pAT->code_start = code;
    pAT->wakeup.content = msg->content;
    pAT->wakeup.sender = msg->sender;
    clear_message(&pAT->break_msg);
}

/*
================
add_actor_task

Appends a task to the list that begins with parent
================
*/
void add_actor_task(ACTOR_TASK *parent, ACTOR_TASK *me)
{
    ACTOR_TASK *pAT;

    pAT = get_last_at(parent);
    pAT->next = me;
    me->prev = pAT;
}

/*
================
DeleteOneAT
================
*/
static void DeleteOneAT(ACTOR_TASK *at_ptr)
{
    ACTOR_TASK *next;
    ACTOR_TASK *prev;

    prev = at_ptr->prev;
    next = at_ptr->next;
    if (prev) {
        prev->next = next;
    }
    if (next) {
        next->prev = prev;
    }
    debug_free(at_ptr);
}

/*
================
DeleteAT

Deletes a task and all behind it
================
*/
void DeleteAT(ACTOR_TASK *pAT)
{
    ACTOR_TASK *next;

    while (pAT) {
        next = pAT->next;
        debug_free(pAT);
        pAT = next;
    }
}

/*
================
CreateAT
================
*/
ACTOR_TASK *CreateAT(void)
{
    ACTOR_TASK *pAT;

    pAT = debug_malloc(sizeof(ACTOR_TASK));
    pAT->prev = NULL;
    pAT->next = NULL;
    pAT->magic_id = 0x5441534B;    // "TASK"
    pAT->mode = AT_MODE_NONE;
    pAT->proc = NULL;
    pAT->stack.cur_pt = 0;
    pAT->wakeup.sender = -1;
    pAT->wakeup.content = 0;
    pAT->break_msg.sender = -1;
    pAT->break_msg.content = 0;
    pAT->pid = at_pid++;
    return pAT;
}

/*
================
GetAT
================
*/
ACTOR_TASK *GetAT(ACTOR *pActor, int pid)
{
    ACTOR_TASK *pAT;

    pAT = pActor->at_list;
    while (pAT) {
        if (pAT->pid == pid) {
            return pAT;
        }
        pAT = pAT->next;
    }
    return NULL;
}

/*
================
DeleteActor

Frees an actor with its tasks and pictures. When it was the last one with these pictures, a world actor's are freed and its sounds go, too.
The caller has to take it out of the list
================
*/
void DeleteActor(ACTOR *pActor)
{
    if (pActor->read_bmp) {
        KillTask(pActor->read_bmp);
    }
    if (pActor->pAnime) {
        DeleteAnime(pActor->pAnime);
    }
    if (pActor->at_list) {
        DeleteAT(pActor->at_list);
    }
    if (pActor->apd_no >= 0) {
        if (pActor->type == 0) {
            apd_table[pActor->apd_no].apd_ref_cnt--;
            if (apd_table[pActor->apd_no].apd_ref_cnt == 0) {
                SD_Call(pActor, SD_ASE_RELEASE);
                otkFree(apd_table[pActor->apd_no].apd_addr);
                apd_table[pActor->apd_no].flg = 0;
                apd_table[pActor->apd_no].apd_ref_cnt = 0;
                apd_table[pActor->apd_no].bmp_ref_cnt = 0;
                apd_table[pActor->apd_no].apd = NULL;
                pActor->apd_no = -1;
            }
        }
    }
    ClearActManagerTable(pActor);
    pActor->magic_id = 0;
    debug_free(pActor);
    actor_cnt--;
}

/*
================
DeleteChildActor

The same for an actor that a script removes (npc_action)
================
*/
static void DeleteChildActor(ACTOR *pActor)
{
    if (pActor->read_bmp) {
        KillTask(pActor->read_bmp);
    }
    if (pActor->pAnime) {
        DeleteAnime(pActor->pAnime);
    }
    if (pActor->at_list) {
        DeleteAT(pActor->at_list);
    }
    if (pActor->apd_no >= 0) {
        if (pActor->type == 0) {
            apd_table[pActor->apd_no].apd_ref_cnt--;
            if (apd_table[pActor->apd_no].apd_ref_cnt == 0) {
                SD_Call(pActor, SD_ASE_RELEASE);
                otkFree(apd_table[pActor->apd_no].apd_addr);
                apd_table[pActor->apd_no].flg = 0;
                apd_table[pActor->apd_no].apd_ref_cnt = 0;
                apd_table[pActor->apd_no].bmp_ref_cnt = 0;
                apd_table[pActor->apd_no].apd = NULL;
                pActor->apd_no = -1;
            }
        }
    }
    ClearActManagerTable(pActor);
    pActor->magic_id = 0;
    debug_free(pActor);
    actor_cnt--;
}

/*
================
CreateParentActor

An actor of the world (type 0) or of an area (1), with room for its script's variables behind it. It isn't in the list yet
================
*/
ACTOR *CreateParentActor(short type, SCRIPT_HEADER *pScript)
{
    ACTOR *pActor;

    pActor = debug_malloc(sizeof(ACTOR) + pScript->variable_nums * sizeof(VAR));
    memset(pActor, 0, sizeof(ACTOR) + pScript->variable_nums * sizeof(VAR));
    if (pScript->variable_nums) {
        pActor->var_array = (VAR *) (pActor + 1);
    }
    pActor->magic_id = ACTOR_MAGIC;
    pActor->id = ACTOR_ID_NONE;
    pActor->act_proc = npc_action;
    pActor->disp_proc = otkNpcAnime;
    pActor->code_start = NULL;
    pActor->flg = 0;
    pActor->type = type;
    pActor->apd_no = -1;
    pActor->disp_w = 680;
    pActor->disp_h = 680;
    pActor->data = pScript;
    pActor->code_start = pScript->script;
    pActor->aid = aid;
    aid++;
    actor_cnt++;
    return pActor;
}

/*
================
CreateChildActor

An actor that another one's script makes. It has no variables of its own
================
*/
ACTOR *CreateChildActor(short type, u_short flg, SCRIPT_HEADER *pScript)
{
    ACTOR *pActor;

    pActor = debug_malloc(sizeof(ACTOR));
    ASSERT(pActor != NULL, 1841);
    memset(pActor, 0, sizeof(ACTOR));
    pActor->magic_id = ACTOR_MAGIC;
    pActor->id = ACTOR_ID_NONE;
    pActor->act_proc = npc_action;
    pActor->disp_proc = otkNpcAnime;
    pActor->code_start = NULL;
    pActor->flg = flg;
    pActor->type = type;
    pActor->apd_no = -1;
    pActor->disp_w = 680;
    pActor->disp_h = 680;
    pActor->data = pScript;
    pActor->code_start = pScript->script;
    pActor->aid = aid;
    aid++;
    actor_cnt++;
    return pActor;
}

/*
================
add_actor

Appends an actor to the list that pActor is in. pActor can't be NULL
================
*/
void add_actor(ACTOR *pActor, ACTOR *new)
{
    ACTOR *tail;

    if (!new) {
        return;
    }
    tail = NULL;
    while (pActor) {
        tail = pActor;
        pActor = tail->next;
    }
    tail->next = new;
    new->prev = tail;
}

/*
================
delete_out_area_actor

The player has changed the area: deletes the actors of all others. Pictures that nobody uses any more count as not read, and their sounds are released
================
*/
void delete_out_area_actor(int area_no)
{
    ACTOR *next;
    ACTOR *pActor;
    APDINFO *apd_ptr;
    int i;

    apd_ptr = apd_table;
    for (i = 0; i < 512; i++) {
        apd_ptr->flg &= ~APDI_USED;
        apd_ptr++;
    }

    pActor = pGameWork->actor_list;
    apd_ptr = apd_table;
    while (pActor) {
        next = pActor->next;
        if (pActor->type == 1 && pActor->area_no != area_no) {
            if (pActor->prev) {
                pActor->prev->next = pActor->next;
            }
            if (pActor->next) {
                pActor->next->prev = pActor->prev;
            }
            DeleteActor(pActor);
        } else {
            if (pActor->apd_no != -1) {
                apd_ptr[pActor->apd_no].flg |= APDI_USED;
            }
        }
        pActor = next;
    }

    apd_ptr = apd_table;
    for (i = 0; i < 512; i++) {
        if (!(apd_ptr->flg & APDI_USED)) {
            apd_ptr->flg = 0;
            if (apd_ptr->se_dat_no) {
                ACTOR dummy;

                dummy.se_dat_no = apd_ptr->se_dat_no;
                SD_Call(&dummy, SD_ASE_RELEASE);
            }
        }
        apd_ptr++;
    }
}

/*
================
stop_out_area_actor

The actors of all other areas no longer act
================
*/
void stop_out_area_actor(int area_no)
{
    ACTOR *next;
    ACTOR *pActor;

    pActor = pGameWork->actor_list;
    while (pActor) {
        next = pActor->next;
        if (pActor->type == 1 && pActor->area_no != area_no) {
            pActor->act_proc = NULL;
        }
        pActor = next;
    }
}

/*
================
delete_all_actor

type 0: the actors of the world, 1: those of the areas, 2: all
================
*/
void delete_all_actor(short type)
{
    ACTOR *next;
    ACTOR *pActor;
    int i;

    pActor = pGameWork->actor_list;
    for (i = 0; i < 512; i++) {
        apd_table[i].flg &= ~APDI_USED;
    }

    while (pActor) {
        next = pActor->next;
        if (type == 2) {
            DeleteActor(pActor);
        } else if (type == pActor->type) {
            if (pActor->prev) {
                pActor->prev->next = pActor->next;
            }
            if (pActor->next) {
                pActor->next->prev = pActor->prev;
            }
            DeleteActor(pActor);
        } else {
            if (pActor->apd_no != -1) {
                apd_table[pActor->apd_no].flg |= APDI_USED;
            }
        }
        pActor = next;
    }

    for (i = 0; i < 512; i++) {
        if (!(apd_table[i].flg & APDI_USED)) {
            apd_table[i].flg = 0;
            if (apd_table[i].se_dat_no) {
                ACTOR dummy;

                dummy.se_dat_no = apd_table[i].se_dat_no;
                SD_Call(&dummy, SD_ASE_RELEASE);
            }
        }
    }
}

/*
================
GetItem

The player picks up an item: it goes into the first empty place, and its actor disappears. With all 32 places full it is lost
================
*/
void GetItem(ACTOR *pActor)
{
    int i;

    for (i = 0; i < 32; i++) {
        if (pGameWork->item_slot[i].no == ITEM_NONE) {
            pGameWork->item_slot[i].no = pActor->item_no;
            kkDispGetItem(pActor);
            break;
        }
    }
    if (pActor->prev) {
        pActor->prev->next = pActor->next;
    }
    if (pActor->next) {
        pActor->next->prev = pActor->prev;
    }
    DeleteActor(pActor);
}

/*
================
otkNpcAnime

The disp_proc of an actor. All three do nothing in this demo: kkMain draws the actors
================
*/
int otkNpcAnime(ACTOR *pActor)
{
    return 0;
}

/*
================
otkPlayerAnime
================
*/
int otkPlayerAnime(ACTOR *pActor)
{
    return 0;
}

/*
================
otkScreenAnime
================
*/
int otkScreenAnime(ACTOR *pActor)
{
    return 0;
}
