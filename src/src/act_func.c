/*
====================================================================================================

    act_func.c -- the instructions of the language in which the actors' scripts are written

    exec_actor_script (actor.c) runs the scripts. An instruction is one word and the words that belong to it:

        bits 0-7      its number, a place in action_proc_table at the end of this file
        bits 8-15     how many words it has with this one: argc
        bit 16        the script stops here until the next picture
        bits 24-31    how many values it takes from the stack: st_param

    argv points to the instruction, so its own words are argv[1] and up. The stack's values come off it in the reverse order,
    the last one first. A function returns how many words the script goes on: argc for the next instruction, the distance of
    a jump, or 0 to be called again in the next picture. pAT->step counts the steps of one that takes several pictures.

    A result goes into register 7. There are no fractions: where one is needed, 4096 stands for 1. Angles are in degrees.
    An actor can have several tasks (ACTOR_TASK), each with its own place in the script and its own stack.

====================================================================================================
*/
#include "common.h"
#include "../disp/inline.h"
#include "util.h"

// our names
#define REG_RESULT 7                      // the register for the result of an instruction
#define AT_FLG_ZERO 0x1                   // ACTOR_TASK.flg. Nothing sets this one
#define AT_FLG_GT 0x4                     // what act_cmp found
#define AT_FLG_LT 0x8
#define AT_FLG_EQ 0x10
#define RAND_FACTOR 1103515245            // the C library's own series of random numbers
#define MOVE_TIME 0x1                     // act_move: a time is given, and no speed
#define MOVE_KEEP_ANIME 0x2               // don't turn to the target, and don't walk
#define MOVE_ABSOLUTE 0x4                 // a place in the field, and no distance

// not written yet, see notes/open/
static int print_format(char *str, VAR *param_list, ACTOR *pActor);

static int unique_id = 10000;    // act_get_data, 10: a new number each time
static char digit[21] = "０１２３４５６７８９";    // the wide digits, for print_format
// a direction in steps of 22.5 degrees, from -180 on: which of an actor's eight pictures it is
int dir_anm_table[] = { 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 0, 0, 1, 1, 2 };
static ACTOR *org_player;      // the player's own actor during a scene: act_player_act
static VAR work_var[15];       // the values of the instruction, in the order in which the script has them
static char w_buff[1024];      // the text that print_format has made
static char param[256];        // one value of it
static u_int keep_icon_flg;    // P_Icon

/*
================
AddSjis

guess: a remainder of a checksum over a text in Shift-JIS. act_talk hands it to the sound as the number of what is said.
================
*/
static u_int AddSjis(u_char *str)
{
    u_int sum = 0;

    while (*str) {
        sum += *str;
        str++;
    }
    return sum;
}

/*
================
pop_param

Takes the topmost value from the stack of the script.
================
*/
static VAR pop_param(ACTOR_TASK *pAT)
{
    pAT->stack.cur_pt--;
    return pAT->stack.array[pAT->stack.cur_pt];
}

/*
================
pop_int
================
*/
static int pop_int(ACTOR_TASK *pAT)
{
    VAR v = pop_param(pAT);

    return v.v.i;
}

/*
================
act_array

Does nothing.
================
*/
static int act_array(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    return argc;
}

/*
================
act_pop

From the stack into a variable.
================
*/
static int act_pop(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->var_array[argv[1]] = pop_param(pAT);
    return argc;
}

/*
================
act_pushi
================
*/
static int act_pushi(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pAT->stack.array[pAT->stack.cur_pt].v.i = argv[1];
    pAT->stack.array[pAT->stack.cur_pt].type = VAR_INT;
    pAT->stack.cur_pt++;
    return argc;
}

/*
================
act_pushf
================
*/
static int act_pushf(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    float f = ((float *) argv)[1];

    pAT->stack.array[pAT->stack.cur_pt].v.f = f;
    pAT->stack.array[pAT->stack.cur_pt].type = VAR_FLOAT;
    pAT->stack.cur_pt++;
    return argc;
}

/*
================
act_pushs

A text is pushed as its number: GetString.
================
*/
static int act_pushs(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pAT->stack.array[pAT->stack.cur_pt].v.i = argv[1];
    pAT->stack.array[pAT->stack.cur_pt].type = VAR_STRING;
    pAT->stack.cur_pt++;
    return argc;
}

/*
================
act_push

From a variable onto the stack.
================
*/
static int act_push(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pAT->stack.array[pAT->stack.cur_pt] = pActor->var_array[argv[1]];
    pAT->stack.cur_pt++;
    return argc;
}

/*
================
act_store

From a register into a variable.
================
*/
static int act_store(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->var_array[argv[1]] = pActor->reg[argv[2]];
    return argc;
}

/*
================
act_store_global

Does nothing: act_set_gv is what sets a global variable.
================
*/
static int act_store_global(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    return argc;
}

/*
================
act_load

From a variable into a register.
================
*/
static int act_load(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->reg[argv[1]] = pActor->var_array[argv[2]];
    return argc;
}

/*
================
act_load_global

Does nothing: act_get_gv is what reads a global variable.
================
*/
static int act_load_global(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    return argc;
}

/*
================
act_loadi
================
*/
static int act_loadi(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->reg[argv[1]].v.i = argv[2];
    pActor->reg[argv[1]].type = VAR_INT;
    return argc;
}

/*
================
act_loadf

The script has the number as an int, unlike for act_pushf.
================
*/
static int act_loadf(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->reg[argv[1]].v.f = argv[2];
    pActor->reg[argv[1]].type = VAR_FLOAT;
    return argc;
}

/*
================
act_loads
================
*/
static int act_loads(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->reg[argv[1]].v.i = argv[2];
    pActor->reg[argv[1]].type = VAR_STRING;
    return argc;
}

/*
================
act_push_reg
================
*/
static int act_push_reg(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pAT->stack.array[pAT->stack.cur_pt] = pActor->reg[argv[1]];
    pAT->stack.cur_pt++;
    return argc;
}

/*
================
act_copy_reg
================
*/
static int act_copy_reg(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->reg[argv[1]] = pActor->reg[argv[2]];
    return argc;
}

/*
================
act_add

Register 1 = register 2 + register 3, by the numbers in the instruction. Arithmetic is for ints only, here and below.
================
*/
static int act_add(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->reg[argv[1]].v.i = pActor->reg[argv[2]].v.i + pActor->reg[argv[3]].v.i;
    pActor->reg[argv[1]].type = VAR_INT;
    return argc;
}

/*
================
act_sub
================
*/
static int act_sub(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v1, v2, v;

    v1 = pActor->reg[argv[2]];
    v2 = pActor->reg[argv[3]];
    v.v.i = v1.v.i - v2.v.i;
    v.type = VAR_INT;
    pActor->reg[argv[1]] = v;
    return argc;
}

/*
================
act_mul
================
*/
static int act_mul(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v1, v2, v;

    v1 = pActor->reg[argv[2]];
    v2 = pActor->reg[argv[3]];
    v.v.i = v1.v.i * v2.v.i;
    v.type = VAR_INT;
    pActor->reg[argv[1]] = v;
    return argc;
}

/*
================
act_div
================
*/
static int act_div(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v1, v2, v;

    v1 = pActor->reg[argv[2]];
    v2 = pActor->reg[argv[3]];
    v.v.i = v1.v.i / v2.v.i;
    v.type = VAR_INT;
    pActor->reg[argv[1]] = v;
    return argc;
}

/*
================
act_cmp

Compares two registers for the jumps that follow: act_jeq to act_jne.
================
*/
static int act_cmp(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v1, v2;

    v1 = pActor->reg[argv[1]];
    v2 = pActor->reg[argv[2]];
    pAT->flg &= ~(AT_FLG_GT | AT_FLG_LT | AT_FLG_EQ);
    if (v1.v.i > v2.v.i) {
        pAT->flg |= AT_FLG_GT;
    }
    if (v1.v.i < v2.v.i) {
        pAT->flg |= AT_FLG_LT;
    }
    if (v1.v.i == v2.v.i) {
        pAT->flg |= AT_FLG_EQ;
    }
    return argc;
}

/*
================
act_cmp_gt

The comparisons with a result put 1 or 0 into a register, for act_jt and act_jf.
================
*/
static int act_cmp_gt(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v0, v1, v2;

    v1 = pActor->reg[argv[2]];
    v2 = pActor->reg[argv[3]];
    v0.v.i = v1.v.i > v2.v.i;
    v0.type = VAR_INT;
    pActor->reg[argv[1]] = v0;
    return argc;
}

/*
================
act_cmp_ge
================
*/
static int act_cmp_ge(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v0, v1, v2;

    v1 = pActor->reg[argv[2]];
    v2 = pActor->reg[argv[3]];
    v0.v.i = v1.v.i >= v2.v.i;
    v0.type = VAR_INT;
    pActor->reg[argv[1]] = v0;
    return argc;
}

/*
================
act_cmp_eq
================
*/
static int act_cmp_eq(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v0, v1, v2;

    v1 = pActor->reg[argv[2]];
    v2 = pActor->reg[argv[3]];
    v0.v.i = v1.v.i == v2.v.i;
    v0.type = VAR_INT;
    pActor->reg[argv[1]] = v0;
    return argc;
}

/*
================
act_cmp_ne
================
*/
static int act_cmp_ne(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v0, v1, v2;

    v1 = pActor->reg[argv[2]];
    v2 = pActor->reg[argv[3]];
    v0.v.i = v1.v.i != v2.v.i;
    v0.type = VAR_INT;
    pActor->reg[argv[1]] = v0;
    return argc;
}

/*
================
act_cmp_le
================
*/
static int act_cmp_le(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v0, v1, v2;

    v1 = pActor->reg[argv[2]];
    v2 = pActor->reg[argv[3]];
    v0.v.i = v1.v.i <= v2.v.i;
    v0.type = VAR_INT;
    pActor->reg[argv[1]] = v0;
    return argc;
}

/*
================
act_cmp_lt
================
*/
static int act_cmp_lt(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v0, v1, v2;

    v1 = pActor->reg[argv[2]];
    v2 = pActor->reg[argv[3]];
    v0.v.i = v1.v.i < v2.v.i;
    v0.type = VAR_INT;
    pActor->reg[argv[1]] = v0;
    return argc;
}

/*
================
act_and
================
*/
static int act_and(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v1, v2, v;

    v1 = pActor->reg[argv[2]];
    v2 = pActor->reg[argv[3]];
    v.v.i = v1.v.i & v2.v.i;
    v.type = VAR_INT;
    pActor->reg[argv[1]] = v;
    return argc;
}

/*
================
act_or
================
*/
static int act_or(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v1, v2, v;

    v1 = pActor->reg[argv[2]];
    v2 = pActor->reg[argv[3]];
    v.v.i = v1.v.i | v2.v.i;
    v.type = VAR_INT;
    pActor->reg[argv[1]] = v;
    return argc;
}

/*
================
act_eor
================
*/
static int act_eor(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v1, v2, v;

    v1 = pActor->reg[argv[2]];
    v2 = pActor->reg[argv[3]];
    v.v.i = v1.v.i ^ v2.v.i;
    v.type = VAR_INT;
    pActor->reg[argv[1]] = v;
    return argc;
}

/*
================
act_not

Turns each bit round.
================
*/
static int act_not(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v1, v;

    v1 = pActor->reg[argv[2]];
    v.v.i = ~v1.v.i;
    v.type = VAR_INT;
    pActor->reg[argv[1]] = v;
    return argc;
}

/*
================
act_mod
================
*/
static int act_mod(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v1, v2, v;

    v1 = pActor->reg[argv[2]];
    v2 = pActor->reg[argv[3]];
    v.v.i = v1.v.i % v2.v.i;
    v.type = VAR_INT;
    pActor->reg[argv[1]] = v;
    return argc;
}

/*
================
act_end
================
*/
static int act_end(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pAT->mode = AT_MODE_END;
    return 0;
}

/*
================
act_move

Sends the actor to a place on the ground. The time that it takes comes with the instruction (MOVE_TIME), or its speed does.
act_move_wait then moves it, once for every picture. Result: when it will be there, by the clock of the game.
================
*/
static int act_move(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    float x, z;
    float dx, dz;
    float s;
    int flg;
    int t;
    int arrive_time;
    VAR v;

    flg = pop_int(pAT);

    if (flg & MOVE_TIME) {
        t = pop_int(pAT);
        z = pop_int(pAT);
        x = pop_int(pAT);

        if (flg & MOVE_ABSOLUTE) {
            pActor->mv.target[0] = x;
            pActor->mv.target[2] = z;
        } else {
            pActor->mv.target[0] = pActor->pos[0] + x;
            pActor->mv.target[2] = pActor->pos[2] + z;
        }
        pActor->mv.timer = t;
        arrive_time = pGameWork->clock + t;
        if (t) {
            pActor->mv.mv_vec[0] = (pActor->mv.target[0] - pActor->pos[0]) / t;
            pActor->mv.mv_vec[2] = (pActor->mv.target[2] - pActor->pos[2]) / t;
        }
    } else {
        float t;

        s = pop_int(pAT);
        z = pop_int(pAT);
        x = pop_int(pAT);

        if (flg & MOVE_ABSOLUTE) {
            pActor->mv.target[0] = x;
            pActor->mv.target[2] = z;
        } else {
            pActor->mv.target[0] = pActor->pos[0] + x;
            pActor->mv.target[2] = pActor->pos[2] + z;
        }
        s /= 4096.0f;
        pActor->mv.speed = s;
        x = pActor->mv.target[0] - pActor->pos[0];
        z = pActor->mv.target[2] - pActor->pos[2];
        dx = x * x;
        dz = z * z;
        dz = sqrtf(dx + dz);
        t = dz / s;
        pActor->mv.timer = t;
        arrive_time = pGameWork->clock + pActor->mv.timer;
        if (pActor->mv.timer) {
            pActor->mv.mv_vec[0] = x / t;
            pActor->mv.mv_vec[2] = z / t;
        }
    }

    if (!(flg & MOVE_KEEP_ANIME)) {
        if (pActor->mv.timer) {
            if (pActor != pGameWork->pactPlayer) {
                if (pActor->anm) {
                    set_actor_direction(pActor, pActor->mv.mv_vec);
                    pActor->anm->flg |= APD_LOOP;
                }
            } else {
                pGameWork->p_direction = atan2f(pActor->mv.mv_vec[2], pActor->mv.mv_vec[0]);
                SetWalkAnime(pActor, pGameWork->p_condition, pGameWork->p_direction);
            }
        }
    }
    if (pActor->anm) {
        pActor->mv.base_anm = pActor->base_anm;
    }

    pActor->mv.target[1] = pActor->pos[1];
    pActor->flg |= ACTOR_MOVING;

    v.v.i = arrive_time;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_move_xyz

act_move through the air: the actor no longer keeps to the ground.
================
*/
static int act_move_xyz(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    float x, y, z;
    float dx, dy, dz;
    float s;
    int flg;
    int arrive_time;
    VAR v;

    flg = pop_int(pAT);

    if (flg & MOVE_TIME) {
        int t;

        t = pop_int(pAT);
        z = pop_int(pAT);
        y = pop_int(pAT);
        x = pop_int(pAT);

        if (flg & MOVE_ABSOLUTE) {
            pActor->mv.target[0] = x;
            pActor->mv.target[1] = y;
            pActor->mv.target[2] = z;
        } else {
            pActor->mv.target[0] = pActor->pos[0] + x;
            pActor->mv.target[1] = pActor->pos[1] + y;
            pActor->mv.target[2] = pActor->pos[2] + z;
        }
        pActor->mv.timer = t;
        arrive_time = pGameWork->clock + t;
        if (t) {
            pActor->mv.mv_vec[0] = (pActor->mv.target[0] - pActor->pos[0]) / t;
            pActor->mv.mv_vec[1] = (pActor->mv.target[1] - pActor->pos[1]) / t;
            pActor->mv.mv_vec[2] = (pActor->mv.target[2] - pActor->pos[2]) / t;
        }
    } else {
        float t;

        s = pop_int(pAT);
        z = pop_int(pAT);
        y = pop_int(pAT);
        x = pop_int(pAT);

        if (flg & MOVE_ABSOLUTE) {
            pActor->mv.target[0] = x;
            pActor->mv.target[1] = y;
            pActor->mv.target[2] = z;
        } else {
            pActor->mv.target[0] = pActor->pos[0] + x;
            pActor->mv.target[1] = pActor->pos[1] + y;
            pActor->mv.target[2] = pActor->pos[2] + z;
        }
        s /= 4096.0f;
        pActor->mv.speed = s;
        x = pActor->mv.target[0] - pActor->pos[0];
        y = pActor->mv.target[1] - pActor->pos[1];
        z = pActor->mv.target[2] - pActor->pos[2];
        dx = x * x;
        dy = y * y;
        dz = z * z;
        dx = sqrtf(dx + dy + dz);
        t = dx / s;
        pActor->mv.timer = t;
        arrive_time = pGameWork->clock + pActor->mv.timer;
        if (pActor->mv.timer) {
            pActor->mv.mv_vec[0] = x / t;
            pActor->mv.mv_vec[1] = y / t;
            pActor->mv.mv_vec[2] = z / t;
        }
    }

    if (!(flg & MOVE_KEEP_ANIME)) {
        if (pActor->mv.timer) {
            if (pActor != pGameWork->pactPlayer) {
                if (pActor->anm) {
                    set_actor_direction(pActor, pActor->mv.mv_vec);
                    pActor->anm->flg |= APD_LOOP;
                }
            } else {
                pGameWork->p_direction = atan2f(pActor->mv.mv_vec[2], pActor->mv.mv_vec[0]);
                SetWalkAnime(pActor, pGameWork->p_condition, pGameWork->p_direction);
            }
        }
    }
    if (pActor->anm) {
        pActor->anm->flg &= ~APD_ON_GROUND;
    }

    pActor->flg |= ACTOR_MOVING;

    v.v.i = arrive_time;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_move_wait

Moves the actor on by one step, and lets the script wait until it is there. If the actor can be seen, its steps can be heard.
================
*/
static int act_move_wait(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    if (pActor->anm) {
        if (pActor->anm->flg & APD_ON_GROUND) {
            kkSetY(pActor->pos);
        }
    }
    kkAddVector(pActor->pos, pActor->mv.mv_vec);

    if (pActor->type == 0) {
        pActor->area_no = (int) pActor->pos[2] / AREA_SIZE * AREA_COLUMNS + (int) pActor->pos[0] / AREA_SIZE;
    }

    if (--pActor->mv.timer > 0) {
        if (pActor->flg & ACTOR_SHOWN) {
            if (pActor->id != ACTOR_ID_NONE) {
                pActor->map_id = kkGetFieldID(pActor->pos[0], pActor->pos[2]);
                if (pActor->anm) {
                    if (pActor->anm->trig_code != -1) {
                        SD_Call(pActor, SD_FOOTSTEP, pActor->map_id | pActor->anm->trig_code);
                    }
                }
            }
        }
        return 0;
    }

    kkCopyVector(pActor->pos, pActor->mv.target);
    if (pActor->anm) {
        if (pActor->anm->flg & APD_ON_GROUND) {
            kkSetY(pActor->pos);
        }
    }
    pActor->flg &= ~ACTOR_MOVING;
    pAT->flg &= ~0x400;
    if (pActor->anm) {
        pActor->anm->flg &= ~APD_LOOP;
    }
    return argc;
}

/*
================
act_anm_set
================
*/
static int act_anm_set(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int nAnimeNo;

    nAnimeNo = pop_int(pAT);
    pActor->anm_no = nAnimeNo;
    set_anime(pActor->anm, nAnimeNo);
    return argc;
}

/*
================
act_anm_set_timer

Shows one step of an animation, and doesn't let it go on.
================
*/
static int act_anm_set_timer(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int nTimerNo;
    int nAnimeNo;    // our name

    nTimerNo = pop_int(pAT);
    nAnimeNo = pop_int(pAT);
    kkApdAnimPattern(pActor->anm, nAnimeNo, nTimerNo);
    return argc;
}

/*
================
act_anm_loop
================
*/
static int act_anm_loop(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int sw;    // our name

    sw = pop_int(pAT);
    if (sw == TRUE) {
        pActor->anm->flg |= APD_LOOP;
    } else {
        pActor->anm->flg &= ~APD_LOOP;
    }
    return argc;
}

/*
================
act_anm_speed

1.0, which the script writes as 4096, is the usual speed.
================
*/
static int act_anm_speed(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->anm->timer_add = pop_int(pAT) / 4096.0f;
    return argc;
}

/*
================
act_anm_wait

Waits for the end of the animation.
================
*/
static int act_anm_wait(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    if (pActor->anm->flg & APD_END) {
        return argc;
    }
    return 0;
}

/*
================
act_anm_flg_on
================
*/
static int act_anm_flg_on(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    u_int flg;

    flg = pop_int(pAT);
    pActor->anm->flg |= flg;
    if (flg & APD_SCREEN) {
        pActor->disp_proc = otkScreenAnime;
    }
    return argc;
}

/*
================
act_anm_flg_off
================
*/
static int act_anm_flg_off(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int flg;    // our name

    flg = pop_int(pAT);
    pActor->anm->flg &= ~flg;
    return argc;
}

/*
================
act_anm_alpha

How the picture is mixed with what is behind it: the four selectors of the graphics chip, and a transparency.
================
*/
static int act_anm_alpha(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int a, b, c, d;    // our names
    int alpha;

    alpha = pop_int(pAT);
    d = pop_int(pAT);
    c = pop_int(pAT);
    b = pop_int(pAT);
    a = pop_int(pAT);
    SetAnmAlpha(pActor->anm, a, b, c, d, alpha);
    return argc;
}

/*
================
act_anm_rgb
================
*/
static int act_anm_rgb(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int r, g, b;    // our names

    b = pop_int(pAT);
    g = pop_int(pAT);
    r = pop_int(pAT);
    pActor->anm->rgba[0] = r;
    pActor->anm->rgba[1] = g;
    pActor->anm->rgba[2] = b;
    return argc;
}

/*
================
act_anm_scale
================
*/
static int act_anm_scale(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    sceVu0FVECTOR v;

    v[2] = pop_int(pAT);
    v[1] = pop_int(pAT);
    v[0] = pop_int(pAT);
    sceVu0DivVector(pActor->anm->scale, v, 4096.0f);
    return argc;
}

/*
================
act_anm_pri

Moves the picture to the front or to the back of others at the same place.
================
*/
static int act_anm_pri(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int pri;    // our name

    pri = pop_int(pAT);
    pActor->anm->z_offset = pri;
    return argc;
}

/*
================
act_anm_disp
================
*/
static int act_anm_disp(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int sw;    // our name

    sw = pop_int(pAT);
    if (sw == TRUE) {
        pActor->anm->flg &= ~APD_HIDDEN;
    } else {
        pActor->anm->flg |= APD_HIDDEN;
    }
    return argc;
}

/*
================
act_anm_rot

Three angles in degrees.
================
*/
static int act_anm_rot(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int x, y, z;

    z = pop_int(pAT);
    y = pop_int(pAT);
    x = pop_int(pAT);

    z %= 360;
    y %= 360;
    x %= 360;

    if (z > 180) {
        z -= 360;
    } else if (z < -180) {
        z += 360;
    }
    if (y > 180) {
        y -= 360;
    } else if (y < -180) {
        y += 360;
    }
    if (x > 180) {
        x -= 360;
    } else if (x < -180) {
        x += 360;
    }

    pActor->anm->rot[2] = z * M_PI / 180.0f;
    pActor->anm->rot[1] = y * M_PI / 180.0f;
    pActor->anm->rot[0] = x * M_PI / 180.0f;
    return argc;
}

/*
================
act_anm_rot_ex

act_anm_rot with angles that have a fraction, in 1/4096 of a degree.
================
*/
static int act_anm_rot_ex(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int x, y, z;

    z = pop_int(pAT);
    y = pop_int(pAT);
    x = pop_int(pAT);

    z %= 360 * 4096;
    y %= 360 * 4096;
    x %= 360 * 4096;

    if (z > 180 * 4096) {
        z -= 360 * 4096;
    } else if (z < -180 * 4096) {
        z += 360 * 4096;
    }
    if (y > 180 * 4096) {
        y -= 360 * 4096;
    } else if (y < -180 * 4096) {
        y += 360 * 4096;
    }
    if (x > 180 * 4096) {
        x -= 360 * 4096;
    } else if (x < -180 * 4096) {
        x += 360 * 4096;
    }

    pActor->anm->rot[2] = z / 4096.0f * M_PI / 180.0f;
    pActor->anm->rot[1] = y / 4096.0f * M_PI / 180.0f;
    pActor->anm->rot[0] = x / 4096.0f * M_PI / 180.0f;
    return argc;
}

/*
================
act_wait

Waits for a number of pictures.
================
*/
static int act_wait(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pAT->timer = pop_int(pAT) - 1;
    if (pAT->timer <= 0) {
        pAT->timer = 0;
    }
    pAT->mode = AT_MODE_TIMER;
    return argc;
}

/*
================
act_set_pos

Puts the actor on the ground at a place.
================
*/
static int act_set_pos(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->pos[3] = 1.0f;
    pActor->pos[2] = pop_int(pAT);
    pActor->pos[1] = 0.0f;
    pActor->pos[0] = pop_int(pAT);
    kkSetY(pActor->pos);
    if (pActor->anm) {
        pActor->anm->flg |= APD_ON_GROUND;
    }
    if (pActor->type == 0) {
        pActor->area_no = (int) pActor->pos[2] / AREA_SIZE * AREA_COLUMNS + (int) pActor->pos[0] / AREA_SIZE;
    }
    return argc;
}

/*
================
act_set_xyz

Puts the actor at a place in the air.
================
*/
static int act_set_xyz(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->pos[3] = 1.0f;
    pActor->pos[2] = pop_int(pAT);
    pActor->pos[1] = pop_int(pAT);
    pActor->pos[0] = pop_int(pAT) - 0.5f;
    if (pActor->anm) {
        pActor->anm->flg &= ~APD_ON_GROUND;
        kkCopyVector(pActor->anm->pos, pActor->pos);
    }
    return argc;
}

/*
================
act_set_height
================
*/
static int act_set_height(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    float y;

    y = pop_int(pAT);
    pActor->pos[1] = y;
    if (pActor->anm) {
        pActor->anm->flg &= ~APD_ON_GROUND;
    }
    return argc;
}

/*
================
act_set_area_pos

A place within the area where the player is.
================
*/
static int act_set_area_pos(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->pos[2] = pop_int(pAT) + pGameWork->area_z * AREA_SIZE;
    pActor->pos[0] = pop_int(pAT) + pGameWork->area_x * AREA_SIZE;
    return argc;
}

/*
================
act_jr

The jumps carry a distance in words, from the instruction itself.
================
*/
static int act_jr(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    return argv[1];
}

/*
================
act_jrnw

guess: "no wait". The script goes on in the same picture, unlike after act_jr. The difference isn't here but in a bit of the instruction.
================
*/
static int act_jrnw(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    return argv[1];
}

/*
================
act_jz
================
*/
static int act_jz(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    if (pAT->flg & AT_FLG_ZERO) {
        return argv[1];
    }
    return argc;
}

/*
================
act_jeq
================
*/
static int act_jeq(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    if (pAT->flg & AT_FLG_EQ) {
        return argv[1];
    }
    return argc;
}

/*
================
act_jgt
================
*/
static int act_jgt(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    if (pAT->flg & AT_FLG_GT) {
        return argv[1];
    }
    return argc;
}

/*
================
act_jlt
================
*/
static int act_jlt(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    if (pAT->flg & AT_FLG_LT) {
        return argv[1];
    }
    return argc;
}

/*
================
act_jge
================
*/
static int act_jge(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    if (pAT->flg & (AT_FLG_GT | AT_FLG_EQ)) {
        return argv[1];
    }
    return argc;
}

/*
================
act_jle
================
*/
static int act_jle(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    if (pAT->flg & (AT_FLG_LT | AT_FLG_EQ)) {
        return argv[1];
    }
    return argc;
}

/*
================
act_jne
================
*/
static int act_jne(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    if (!(pAT->flg & AT_FLG_EQ)) {
        return argv[1];
    }
    return argc;
}

/*
================
act_jf

Jumps if a register is 0.
================
*/
static int act_jf(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;

    v = pActor->reg[argv[1]];
    if (v.v.i == 0) {
        return argv[2];
    }
    return argc;
}

/*
================
act_jt

Jumps if a register isn't 0.
================
*/
static int act_jt(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;

    v = pActor->reg[argv[1]];
    if (v.v.i) {
        return argv[2];
    }
    return argc;
}

/*
================
act_set_task

Starts another task of the same actor, which runs beside this one. Result: its number, for act_start, act_stop and act_kill.
================
*/
static int act_set_task(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int pc;
    ACTOR_TASK *pATnew;
    ACTOR_MESSAGE msg;
    VAR v;

    pc = pop_int(pAT);

    pATnew = CreateAT();
    add_actor_task(pAT, pATnew);

    msg.sender = pActor->id;
    msg.content = MSG_START;
    StandbyAT(pATnew, pActor->code_start + pc, &msg);
    pATnew->mode = AT_MODE_RUNNING;

    v.v.i = pATnew->pid;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_set_event

Makes a task that sleeps until a message comes, nMsgS from the actor ids, and ends with another, nMsgE from ide.
Messages that have come before are forgotten. Result: the task itself, for act_clr_event.
================
*/
static int act_set_event(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int ids, ide;
    int pc;
    u_short nMsgS, nMsgE;
    ACTOR_TASK *pATnew;
    ACTOR_MESSAGE msgS;
    VAR v;
    int i;             // our name
    int sw = FALSE;    // our name

    pc = pop_int(pAT);
    nMsgE = pop_int(pAT);
    ide = pop_int(pAT);
    nMsgS = pop_int(pAT);
    ids = pop_int(pAT);

    if (ids == ACTOR_ID_SELF && pActor->id != ACTOR_ID_NONE) {
        msgS.sender = pActor->id;
    } else {
        msgS.sender = ids;
    }
    msgS.content = nMsgS;

    pATnew = CreateAT();
    add_actor_task(pAT, pATnew);
    StandbyAT(pATnew, pActor->code_start + pc, &msgS);
    pATnew->flg |= 0x100;
    if (sw == TRUE) {    // never. guess: a switch as in the functions around it, turned off for the demo
        pATnew->flg |= 0x200;
    }
    pATnew->break_msg.sender = ide;
    pATnew->break_msg.content = nMsgE;

    for (i = 0; i < 8; i++) {
        pActor->post[i].flg = 0;
        clear_message(&pActor->post[i].msg);
    }

    v.v.i = (int) pATnew;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_clr_event
================
*/
static int act_clr_event(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    ACTOR_TASK *pATintr;

    pATintr = (ACTOR_TASK *) pop_int(pAT);
    pATintr->flg &= ~0x100;
    pATintr->mode = AT_MODE_END;
    return argc;
}

/*
================
act_break_msg

The message that ends this task.
================
*/
static int act_break_msg(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int msg;
    int id;    // our name

    msg = pop_int(pAT);
    id = pop_int(pAT);

    pAT->break_msg.sender = id;
    pAT->break_msg.content = msg;
    return argc;
}

/*
================
act_get_data

Reads something of an actor (get_actor_info) or of the game: the controller, the time of day, the screen and others.
================
*/
static int act_get_data(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    ACTOR *pTarget;
    int n = 0;
    int p1, p2;
    VAR v;

    p2 = pop_int(pAT);
    p1 = pop_int(pAT);
    if (p1 == ACTOR_ID_SYSTEM) {
        switch (p2) {
        case 24:
            n = system_data.PadData;
            break;
        case 35:
            n = system_data.PadTrig;
            break;
        case 2:
            n = pGameWork->clock;
            break;
        case 6:
            n = pGameWork->scr_param->scrz;
            break;
        case 9:
            n = pGameWork->flg;
            break;
        case 10:
            n = unique_id;
            unique_id++;
            break;
        case 14:
            n = pGameWork->clock / CLOCK_DAY + 1;
            break;
        case 15:
            n = pGameWork->clock % CLOCK_DAY / CLOCK_HOUR;
            break;
        case 16:
            n = pGameWork->clock % CLOCK_HOUR / CLOCK_MINUTE;
            break;
        case 17:
            n = pGameWork->p_direction * 180.0f / M_PI;
            break;
        case 18:
            n = pGameWork->dialog.nSelected;
            break;
        case 27:
            n = kkGetScreenPosX(0);
            break;
        case 28:
            n = kkGetScreenPosY(0);
            break;
        case 29:
            n = kkGetScreenPosX(1);
            break;
        case 30:
            n = kkGetScreenPosY(1);
            break;
        case 31:
            n = kkGetScreenPosX(2);
            break;
        case 32:
            n = kkGetScreenPosY(2);
            break;
        case 37:
            n = pGameWork->area_no;
            break;
        case 59:
            n = GetHoldItemNum();
            break;
        case 60:
            n = system_data.PadPressA;
            break;
        case 61:
            n = system_data.PadPressB;
            break;
        case 62:
            n = system_data.PadPressC;
            break;
        case 63:
            n = system_data.PadPressD;
            break;
        case 64:
            n = system_data.PadStickLX;
            break;
        case 65:
            n = system_data.PadStickLY;
            break;
        case 67:
            n = pGameWork->pactPlayer->anm->flg;
            break;
        case 68:
            n = pGameWork->p_condition.health;
            break;
        case 69:
            n = pGameWork->effect_flg;
            break;
        }
    } else {
        if (p1 == ACTOR_ID_SELF) {
            pTarget = pActor;
        } else if (p1 == ACTOR_ID_PARENT) {
            pTarget = pActor->parent;
        } else {
            pTarget = search_actor(p1);
        }
        n = get_actor_info(pTarget, p2);
    }

    v.v.i = n;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_set_data

Changes something of the game. The numbers are those of act_get_data.
================
*/
static int act_set_data(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int p1;
    int p2;    // our name

    p1 = pop_int(pAT);
    p2 = pop_int(pAT);
    switch (p2) {
    case 6:
        pGameWork->scr_param->scrz = p1;
        break;
    case 9:
        pGameWork->flg = p1;
        break;
    case 20:
        KJ_AllOn(p1);
        break;
    case 21:
        KJ_AllOff(p1);
        break;
    case 23:
        pGameWork->view_param->depth = p1 / 4096.0f;
        break;
    case 26:
        KJ_Call(0x10002, p1);
        break;
    case 25:
        KJ_Call(0x10003, p1);
        break;
    case 34:
        pActor->dir_anm = p1;
        break;
    case 2:
        pGameWork->clock = p1;
        break;
    case 67:
        pGameWork->pactPlayer->anm->flg = p1;
        break;
    case 69:
        pGameWork->effect_flg = p1;
        break;
    }
    return argc;
}

/*
================
act_send_message
================
*/
static int act_send_message(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    ACTOR *pTarget;
    int id;
    int msg;

    msg = pop_int(pAT);
    id = pop_int(pAT);
    if (id == ACTOR_ID_ALL) {
        broadcast_message(pActor->id, msg);
    } else if (id == ACTOR_ID_SELF) {
        send_message(pActor, ACTOR_ID_SELF, msg);
    } else if (id == ACTOR_ID_PARENT) {
        send_message(pActor->parent, ACTOR_ID_PARENT, msg);
    } else {
        pTarget = search_actor(id);
        if (pTarget) {
            send_message(pTarget, pActor->id, msg);
        }
    }
    return argc;
}

/*
================
act_wait_message

Lets this task sleep until a message comes. exec_actor_script looks only at the message's number, and not at its sender.
================
*/
static int act_wait_message(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int msg;
    int id;    // our name

    msg = pop_int(pAT);
    id = pop_int(pAT);
    if (id == ACTOR_ID_SELF) {
        id = ACTOR_ID_ALL;
    }

    pAT->mode = AT_MODE_SLEEP;
    pAT->wakeup.sender = id;
    pAT->wakeup.content = msg;
    return argc;
}

/*
================
act_rnd

Result: a random number from 0 to n - 1.
================
*/
static int act_rnd(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int n;
    VAR v;

    n = pop_int(pAT);
    n = rand() % n;
    v.v.i = n;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_apd

Reads the pictures of an actor from the disc, and waits until they are there. Only one actor can read at a time.
With a number below 0 there are no pictures, only the sounds are read. The message MSG_APD_READ tells the actor's scripts about the end.
================
*/
static int act_apd(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv)
{
    int sw;
    int apd_no;
    int result;

    switch (pAT->step) {
    case 0:
        pActor->flg |= ACTOR_READING;
        if (WaitApdRead()) {
            return 0;
        }
        LockApdRead();
        sw = pop_int(pAT);
        apd_no = pop_int(pAT);
        if (apd_no < 0) {
            pAT->step = 3;
            return 0;
        }
        InitApdRead(pActor, apd_no, 0, sw);
        pAT->step++;
        // the first step at once
    case 1:
        result = ReadApdStep();
        if (result == 0) {
            return 0;
        }
        if (result == -1) {
            UnlockApdRead();
            pAT->step++;
            return 0;
        }
        pActor->flg &= ~ACTOR_READING;
        UnlockApdRead();
        send_message(pActor, ACTOR_ID_SYSTEM, MSG_APD_READ);
        return argc;
    case 2:
        return 0;
    case 3:
        UnlockApdRead();
        SetTask(sub_task, SdcReadBankMain, pActor, 2);
        pActor->flg &= ~ACTOR_READING;
        break;
    }
    return argc;
}

/*
================
GetString

A text of the script by its number. In the file the list of the texts has their distances from the script's head.
================
*/
static char *GetString(SCRIPT_HEADER *data, int no)
{
    u_int offset;

    offset = (u_int) data->strings[no];
    return (char *) data + offset;
}

/*
================
act_print

guess: a message for the programmer. It takes the values and looks for the text, and does nothing with them in this demo.
================
*/
static int act_print(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int i;

    for (i = st_param - 1; i >= 0; i--) {
        work_var[i] = pop_param(pAT);
    }
    GetString(pActor->data, work_var[0].v.i);
    return argc;
}

/*
================
act_print_var

Takes a value and does nothing with it.
================
*/
static int act_print_var(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pop_int(pAT);
    return argc;
}

/*
================
act_set_id
================
*/
static int act_set_id(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int id;

    id = pop_int(pAT);
    pActor->id = id;
    if (pActor->id >= 0) {
        SetActManagerTable(pActor);
    }
    return argc;
}

/*
================
set_player

Makes the actor the one that the controller moves, or takes that from it again.
================
*/
static void set_player(ACTOR *pActor, int sw)
{
    if (sw == TRUE) {
        pGameWork->pactPlayer = pActor;
        pActor->act_proc = player_action;
        pActor->disp_proc = otkPlayerAnime;
        player_action_mode = 0;
    } else {
        pActor->act_proc = npc_action;
        pActor->disp_proc = otkNpcAnime;
    }
}

/*
================
act_set_range

How near the player has to come for this actor to notice.
================
*/
static int act_set_range(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int range;    // our name

    range = pop_int(pAT);
    pActor->range = range;
    return argc;
}

/*
================
act_yeild

Ends the script's turn. What does it is a bit of the instruction: exec_actor_script.
================
*/
static int act_yeild(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    return argc;
}

/*
================
act_mv_pause

Takes a value and does nothing with it.
================
*/
static int act_mv_pause(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pop_int(pAT);
    return argc;
}

/*
================
act_start

Lets another task of the actor run, by its number.
================
*/
static int act_start(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int pid;    // our name
    ACTOR_TASK *task;

    pid = pop_int(pAT);
    task = GetAT(pActor, pid);
    if (!task) {
        return argc;
    }
    task->mode = AT_MODE_RUNNING;
    return argc;
}

/*
================
act_stop
================
*/
static int act_stop(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int pid;    // our name
    ACTOR_TASK *pATstop;

    pid = pop_int(pAT);
    pATstop = GetAT(pActor, pid);
    if (pATstop) {
        pATstop->mode = AT_MODE_NONE;
    }
    return argc;
}

/*
================
act_continue
================
*/
static int act_continue(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int pid;    // our name
    ACTOR_TASK *task;

    pid = pop_int(pAT);
    task = GetAT(pActor, pid);
    if (!task) {
        return argc;
    }
    task->mode = AT_MODE_RUNNING;
    return argc;
}

/*
================
act_kill
================
*/
static int act_kill(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int pid;
    ACTOR_TASK *task;

    pid = pop_int(pAT);
    if (pid) {
        task = GetAT(pActor, pid);
        if (task) {
            task->mode = AT_MODE_END;
        }
    }
    return argc;
}

/*
================
act_change_task

Lets another task of the actor begin anew at another place of the script.
================
*/
static int act_change_task(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int pc;
    int pid;    // our name
    ACTOR_TASK *p;
    ACTOR_MESSAGE msg;

    pc = pop_int(pAT);
    pid = pop_int(pAT);
    p = GetAT(pActor, pid);
    if (p) {
        msg.sender = ACTOR_ID_SYSTEM;
        msg.content = MSG_START;
        p->mode = AT_MODE_SLEEP;
        p->code_start = pActor->code_start + pc;
        p->code = p->code_start;
        p->proc = NULL;
        p->stack.cur_pt = 0;
        p->wakeup.sender = msg.sender;
        p->wakeup.content = msg.content;
        send_message(pActor, ACTOR_ID_SYSTEM, MSG_START);
    }
    return argc;
}

/*
================
act_debug_pause

Stops this task for good: it comes back to this instruction in every picture.
================
*/
static int act_debug_pause(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    return 0;
}

/*
================
act_shadow
================
*/
static int act_shadow(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int sw;    // our name

    sw = pop_int(pAT);
    if (sw == TRUE) {
        pActor->anm->flg &= ~APD_NO_SHADOW;
    } else {
        pActor->anm->flg |= APD_NO_SHADOW;
    }
    return argc;
}

/*
================
act_act_flg_on
================
*/
static int act_act_flg_on(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int flg;    // our name

    flg = pop_int(pAT);
    pActor->flg |= flg;
    return argc;
}

/*
================
act_act_flg_off

BUG: clears bits of the actor's picture. act_act_flg_on sets those of the actor itself.
================
*/
static int act_act_flg_off(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int flg;    // our name

    flg = pop_int(pAT);
    pActor->anm->flg &= ~flg;
    return argc;
}

/*
================
act_abs
================
*/
static int act_abs(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int p;
    VAR v;

    p = pop_int(pAT);
    p = abs(p);
    v.type = VAR_INT;
    v.v.i = p;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_atn

Result: the direction of (px, py) in degrees, -180 to 180.
================
*/
static int act_atn(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int px;
    int py;       // our name
    float rad;    // our name
    int deg;      // our name
    VAR v;

    px = pop_int(pAT);
    py = pop_int(pAT);
    rad = atan2f(py, px);
    deg = rad * 180.0f / M_PI;
    v.v.i = deg;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_cos

Of an angle in degrees. Result in 1/4096.
================
*/
static int act_cos(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int deg;    // our name
    int n;      // our name
    VAR v;

    deg = pop_int(pAT);
    n = cosf(deg * (M_PI / 180.0f)) * 4096.0f;
    v.v.i = n;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_sin
================
*/
static int act_sin(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int deg;    // our name
    int n;      // our name
    VAR v;

    deg = pop_int(pAT);
    n = sinf(deg * (M_PI / 180.0f)) * 4096.0f;
    v.v.i = n;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_sqr

Result: the square root.
================
*/
static int act_sqr(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int n;      // our name
    float f;    // our name
    VAR v;

    n = pop_int(pAT);
    f = sqrtf(n);
    v.v.i = f;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_tan
================
*/
static int act_tan(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int deg;    // our name
    int n;      // our name
    VAR v;

    deg = pop_int(pAT);
    n = tanf(deg * (M_PI / 180.0f)) * 4096.0f;
    v.v.i = n;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_get_dir_anm

Result: which of the eight pictures of an actor looks in a direction, which is given in degrees.
================
*/
static int act_get_dir_anm(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int dir;
    int n;
    VAR v;

    dir = pop_int(pAT);
    dir %= 360;
    if (dir >= 180) {
        dir -= 360;
    } else if (dir < -180) {
        dir += 360;
    }
    n = (dir + 180) * 2 / 45;
    n = dir_anm_table[n];
    v.type = VAR_INT;
    v.v.i = n;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_set_emotion

Changes a feeling by a value.
================
*/
static int act_set_emotion(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int no;    // our name
    int val;

    val = pop_int(pAT);
    no = pop_int(pAT);
    KJ_Call(KJ_FEELING, no, val);
    return argc;
}

/*
================
act_get_emotion

Result: how strong a feeling is.
================
*/
static int act_get_emotion(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int no;    // our name
    VAR v;

    no = pop_int(pAT);
    v.v.i = pGameWork->emotion[no];
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_get_emo_flg
================
*/
static int act_get_emo_flg(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int no;    // our name
    VAR v;

    no = pop_int(pAT);
    v.v.i = pGameWork->emo_flg[no];
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_sleep

Lets the player sleep until a full hour. 30 for sleep_sec are an hour, and from half past on the hour that has begun doesn't count.
================
*/
static int act_sleep(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int sleep_sec;
    int wake_up;
    ACTOR *pTarget;    // our name

    sleep_sec = pop_int(pAT);
    pGameWork->sleep_type = pop_int(pAT);
    if (pGameWork->clock % CLOCK_HOUR / CLOCK_MINUTE >= 30) {
        sleep_sec += 30;
    }
    wake_up = pGameWork->clock + sleep_sec * 60;
    wake_up = wake_up / CLOCK_HOUR * CLOCK_HOUR;
    sleep_sec = wake_up - pGameWork->clock;

    pGameWork->flg |= GAME_SLEEP;
    pGameWork->sleep_sec = sleep_sec;
    pTarget = search_actor(ACTOR_ID_SYSTEM);
    send_message(pTarget, pActor->id, MSG_SLEEP);
    return argc;
}

/*
================
act_set_gv

Sets a variable that all scripts share.
================
*/
static int act_set_gv(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int no;    // our name
    int val;
    VAR v;

    val = pop_int(pAT);
    no = pop_int(pAT);
    v.v.i = val;
    v.type = VAR_INT;
    pGameWork->var_array[no] = v;
    return argc;
}

/*
================
act_get_gv
================
*/
static int act_get_gv(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int no;    // our name

    no = pop_int(pAT);
    pActor->reg[REG_RESULT] = GetGV(no);
    return argc;
}

/*
================
act_return

Goes back from a part of the script that has been called. The place comes from the stack, where the script has put it.
================
*/
static int act_return(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int pc;    // our name

    pc = pop_int(pAT);
    pAT->code = pActor->code_start + pc;
    pAT->proc = NULL;
    return 0;
}

/*
================
P_Icon

Hides the signs that show the player what can be done with this actor (sw is 0), and shows them again. It keeps them for one actor at a time.
Nothing calls it.
================
*/
void P_Icon(ACTOR *pActor, int sw)
{
    if (sw == 0) {
        keep_icon_flg = pActor->flg & ACTOR_ICONS;
        pActor->flg &= ~ACTOR_ICONS;
    } else {
        pActor->flg |= keep_icon_flg;
    }
}

/*
================
act_player_act

Shows a scene with the player: the script goes on in a new actor, which looks like the player and stands in the same place.
The player's own actor is hidden and gets no input until act_player_act_end. While a scene is on, a second one has to wait.
================
*/
static int act_player_act(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv)
{
    int pc;
    ACTOR *pNewActor;
    ACTOR_TASK *pNewAT;
    ACTOR_MESSAGE msg;

    if (pGameWork->flg & GAME_PLAYER_ACT) {
        return 0;
    }

    if (pActor->type == 1) {
        pGameWork->flg |= GAME_AREA_ACT;
    }
    pc = pop_int(pAT);

    pNewActor = CreateChildActor(0, ACTOR_CHILD, pActor->data);
    pNewActor->id = 95;
    SetActManagerTable(pNewActor);
    pNewActor->var_array = pActor->var_array;
    pNewActor->parent = pActor;
    kkCopyVector(pNewActor->pos, pGameWork->pactPlayer->pos);
    add_actor(pActor, pNewActor);

    pNewActor->at_list = CreateAT();
    msg.sender = ACTOR_ID_SYSTEM;
    msg.content = MSG_START;
    pNewAT = CreateAT();
    add_actor_task(pNewActor->at_list, pNewAT);
    StandbyAT(pNewAT, pNewActor->code_start + pc, &msg);
    send_message(pNewActor, ACTOR_ID_SYSTEM, MSG_START);

    if (pGameWork->player_sw) {
        pNewActor->pAnime = CreateAnime(233, 0);
    } else {
        pNewActor->pAnime = CreateAnime(0, 0);
    }
    pNewActor->apd = &pNewActor->pAnime->apd;
    pNewActor->anm = &pNewActor->pAnime->apd_work;
    pNewActor->anm->flg |= APD_ON_GROUND;
    pNewActor->anm->room_no = pGameWork->pactPlayer->anm->room_no;
    pNewActor->anm->light_per = pGameWork->pactPlayer->anm->light_per;

    set_player(pGameWork->pactPlayer, FALSE);
    pGameWork->pactPlayer->disp_proc = NULL;
    pGameWork->flg |= GAME_PLAYER_ACT;
    org_player = pGameWork->pactPlayer;
    pGameWork->pactPlayer = pNewActor;
    SetStandbyAnime(pNewActor, pGameWork->p_condition, pGameWork->p_direction);
    pGameWork->effect_flg |= EFFECT_NO_RANGE;
    return argc;
}

/*
================
act_player_act_ex

An old name of act_player_act. It says so, and stops the program for the debugger.
================
*/
static int act_player_act_ex(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    scePrintf("sorry, you can't use this function\n");
    scePrintf("use 'player_act' function\n");
    BREAKPOINT();
    return argc;
}

/*
================
act_player_act_end

Ends the scene: the player's own actor appears again, where the other one stands now.
================
*/
static int act_player_act_end(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    ACTOR *dummy;

    if (!(pGameWork->flg & GAME_PLAYER_ACT)) {
        return argc;
    }

    dummy = pGameWork->pactPlayer;
    pGameWork->pactPlayer = org_player;
    pGameWork->pactPlayer->anm->timer_add = 1.0f;
    pGameWork->pactPlayer->anm->flg = dummy->anm->flg | APD_ON_GROUND;
    pGameWork->pactPlayer->anm->room_no = dummy->anm->room_no;
    pGameWork->pactPlayer->anm->light_per = dummy->anm->light_per;
    SetStandbyAnime(pGameWork->pactPlayer, pGameWork->p_condition, pGameWork->p_direction);
    set_player(pGameWork->pactPlayer, TRUE);
    kkCopyVector(pGameWork->pactPlayer->pos, dummy->pos);

    pGameWork->flg &= ~GAME_PLAYER_ACT;
    pGameWork->flg &= ~GAME_AREA_ACT;
    pGameWork->effect_flg &= ~EFFECT_NO_RANGE;
    pGameWork->p_condition.lock = 0;
    dummy->flg |= ACTOR_DELETE;
    return argc;
}

/*
================
act_wait_player_act

Waits for the end of the scene.
================
*/
static int act_wait_player_act(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    if (pGameWork->flg & GAME_PLAYER_ACT) {
        return 0;
    }
    return argc;
}

/*
================
act_create_actor

Makes an actor out of a part of this script. It stands where this one does and shares its variables, and has no picture yet.
Result: the new actor, for act_delete_actor and act_set_camera.
================
*/
static int act_create_actor(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    ACTOR *pNewActor;
    ACTOR_MESSAGE msg;
    ACTOR_TASK *pNewAT;
    int pc;
    VAR v;

    pc = pop_int(pAT);

    pNewActor = CreateChildActor(pActor->type, ACTOR_CHILD, pActor->data);
    pNewActor->var_array = pActor->var_array;
    pNewActor->area_no = pActor->area_no;
    pNewActor->parent = pActor;
    pNewActor->disp_w = pActor->disp_w;
    pNewActor->disp_h = pActor->disp_h;
    pNewActor->serial_no = pActor->serial_no;
    kkCopyVector(pNewActor->pos, pActor->pos);
    add_actor(pActor, pNewActor);
    pActor->flg |= 0x80000;

    pNewActor->at_list = CreateAT();
    msg.sender = ACTOR_ID_SYSTEM;
    msg.content = MSG_START;
    pNewAT = CreateAT();
    add_actor_task(pNewActor->at_list, pNewAT);
    StandbyAT(pNewAT, pNewActor->code_start + pc, &msg);
    send_message(pNewActor, ACTOR_ID_SYSTEM, MSG_START);

    v.v.i = (int) pNewActor;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_delete_actor

Deletes an actor that act_create_actor has made, or with 0 this one itself. It has to belong to the same script.
================
*/
static int act_delete_actor(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    ACTOR *pDelActor;

    pDelActor = (ACTOR *) pop_int(pAT);
    if (!pDelActor) {
        pDelActor = pActor;
    }
    if (pDelActor->magic_id != ACTOR_MAGIC) {
        return argc;
    }
    if (pDelActor->serial_no != pActor->serial_no) {
        return argc;
    }

    if (pDelActor->flg & ACTOR_CHILD) {
        pDelActor->flg |= ACTOR_DELETE;
    }
    if (pDelActor->flg & ACTOR_READING) {
        UnlockApdRead();
    }
    return argc;
}

/*
================
act_item

Makes the actor a thing that the player can pick up.
================
*/
static int act_item(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int no;    // our name

    no = pop_int(pAT);
    pActor->flg |= ACTOR_ITEM;
    pActor->item_no = no;
    return argc;
}

/*
================
act_set_item

Gives the player an item and shows it over this actor. If there is no room for it, the global variable 7 has its number.
================
*/
static int act_set_item(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int n;

    n = pop_int(pAT);
    if (!SetItem(n)) {
        pGameWork->flg |= GAME_ITEMS_FULL;
        SetGV(GV_ITEM_NO_ROOM, n);
        return argc;
    }
    pActor->item_no = n;
    kkDispGetItem(pActor);
    return argc;
}

/*
================
act_set_item_no_eff

act_set_item without showing the item.
================
*/
static int act_set_item_no_eff(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int n;

    n = pop_int(pAT);
    if (!SetItem(n)) {
        pGameWork->flg |= GAME_ITEMS_FULL;
        SetGV(GV_ITEM_NO_ROOM, n);
    }
    return argc;
}

/*
================
act_item_check

Result: 1 if the player has the item.
================
*/
static int act_item_check(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;
    int i;
    int n;

    n = pop_int(pAT);

    v.v.i = FALSE;
    v.type = VAR_INT;
    for (i = 0; i < 32; i++) {
        if (pGameWork->item_slot[i].no == n) {
            v.v.i = TRUE;
            v.type = VAR_INT;
            break;
        }
    }

    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_get_item_info

Result: something of an item's description.
================
*/
static int act_get_item_info(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;
    int info_type;
    int item_no;

    info_type = pop_int(pAT);
    item_no = pop_int(pAT);

    switch (info_type) {
    case 0:
        v.type = VAR_INT;
        v.v.i = item_table[item_no].starting;
        break;
    case 1:
        v.type = VAR_INT;
        v.v.i = item_table[item_no].anim;
        break;
    case 2:
        v.type = VAR_INT;
        v.v.i = item_table[item_no].id;
        break;
    case 3:
        v.type = VAR_INT;
        v.v.i = item_table[item_no].kind;
        break;
    case 4:
        v.type = VAR_INT;
        v.v.i = item_table[item_no].change;
        break;
    }

    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
insertion_sort

Sorts by index, and those of one index by key, as BinarySearch needs it.
================
*/
void insertion_sort(REGISTRY *reg, int n)
{
    int i, j;
    long key0, key1;
    REGISTRY t;

    for (i = 1; i < n; i++) {
        for (j = i; j > 0; j--) {
            key0 = ((long) reg[j - 1].index << 32) + reg[j - 1].key;
            key1 = ((long) reg[j].index << 32) + reg[j].key;
            if (key1 >= key0) {
                break;
            }
            t = reg[j];
            reg[j] = reg[j - 1];
            reg[j - 1] = t;
        }
    }
}

/*
================
act_save_var

Keeps a value under a number and the place where the actor stands, also when the actor is gone. act_load_var finds it again.
================
*/
static int act_save_var(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int i;
    int entry;
    long key;
    VAR v;

    v = pop_param(pAT);
    i = pop_int(pAT);
    key = ((long) pActor->pos[2] << 16) + (long) pActor->pos[0];
    entry = SearchRegistryEntry(key, i);
    if (entry >= 0) {
        pGameWork->registry[entry].value.i = v.v.i;
        pGameWork->registry[entry].type = v.type;
    } else {
        pGameWork->registry[pGameWork->reg_no].value.i = v.v.i;
        pGameWork->registry[pGameWork->reg_no].type = v.type;
        pGameWork->registry[pGameWork->reg_no].key = key;
        pGameWork->registry[pGameWork->reg_no].index = i;
        pGameWork->reg_no++;
        insertion_sort(pGameWork->registry, pGameWork->reg_no);
    }
    return argc;
}

/*
================
act_load_var

Result: the value that act_save_var has kept, or 0.
================
*/
static int act_load_var(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int i;
    long key;    // our name
    VAR v;
    VAR ret;

    i = pop_int(pAT);
    key = ((long) pActor->pos[2] << 16) + (long) pActor->pos[0];
    v = GetRegistryValue(key, i);
    if (v.type == -1) {
        ret.v.i = 0;
        ret.type = VAR_INT;
        pActor->reg[REG_RESULT] = ret;
    } else {
        pActor->reg[REG_RESULT] = v;
    }
    return argc;
}

/*
================
act_light_on

Does nothing, like the three that follow.
================
*/
static int act_light_on(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    return argc;
}

/*
================
act_light_off
================
*/
static int act_light_off(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    return argc;
}

/*
================
act_set_light_color
================
*/
static int act_set_light_color(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    return argc;
}

/*
================
act_set_light_range
================
*/
static int act_set_light_range(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    return argc;
}

/*
================
act_set_room

The room that the actor is in. While the player looks into a room, everything that isn't in it fades.
================
*/
static int act_set_room(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int r;

    r = pop_int(pAT);
    if (pActor->anm) {
        pActor->anm->room_no = r;
    }
    return argc;
}

/*
================
act_room

Lets the player see a room from inside (sw is 1), or the world again.
================
*/
static int act_room(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int r;
    int sw;

    sw = pop_int(pAT);
    r = pop_int(pAT);
    if (sw == TRUE) {
        pGameWork->flg |= GAME_ROOM;
        pGameWork->room_no = r;
    } else {
        pGameWork->flg &= ~GAME_ROOM;
        pGameWork->room_no = 0;
    }
    return argc;
}

/*
================
DispTalk

The task of what an actor says: writes the letters into three rows, keeps the text for a while, and lets it fade.
The rows float over the actor's head, and are only drawn while the actor is. When all letters are there, MSG_TALK_SHOWN goes to the actor.
================
*/
static void DispTalk(TASK *pTask)
{
    ACTOR *pActor;
    int i;
    sceVu0FVECTOR p;
    sceVu0FVECTOR v0 = { 0.0f, 0.0f, 0.0f, 1.0f };
    sceVu0IVECTOR v;
    sceVu0FMATRIX mUnit, mWorld, mScreen;
    int n;    // our name

    pActor = pTask->work;
    switch (pTask->mode) {
    case 0:
        if (pActor->anm) {
            set_anime(pActor->anm, pActor->base_anm + pActor->dir_anm);
            pActor->anm->flg |= APD_LOOP;
            pActor->flg |= 0x100000;
        }
        pTask->mode++;
        break;
    case 1:
        pActor->text.timer--;
        if (pActor->text.timer < 0) {
            switch (pActor->text.mode) {
            case TEXT_NEW_ROW:
                for (i = 0; i < 3; i++) {
                    n = (pActor->text.row + 3 - (2 - i)) % 3;
                    set_anime(pActor->text.anm[i], n);
                }
                if (pActor->anm) {
                    pActor->anm->flg |= APD_LOOP;
                }
                if (!SetFontTexture(&pActor->text, pActor->flg & ACTOR_SHOWN, 0)) {
                    if (pActor->anm) {
                        pActor->anm->flg &= ~APD_LOOP;
                        SD_Call(pActor, SD_VOICE_OFF);
                    }
                    send_message(pActor, ACTOR_ID_SYSTEM, MSG_TALK_SHOWN);
                    pActor->flg &= ~0x100000;
                    pActor->text.timer = pActor->text.letter_num * (pActor->text.disp_time + 4);
                    pActor->text.mode = TEXT_SHOWN;
                }
                break;
            case TEXT_WRITE:
                if (!SetFontTexture(&pActor->text, pActor->flg & ACTOR_SHOWN, 0)) {
                    if (pActor->anm) {
                        pActor->anm->flg &= ~APD_LOOP;
                        SD_Call(pActor, SD_VOICE_OFF);
                    }
                    pActor->flg &= ~0x100000;
                    send_message(pActor, ACTOR_ID_SYSTEM, MSG_TALK_SHOWN);
                    pActor->text.timer = pActor->text.letter_num * (pActor->text.disp_time + 4);
                    pActor->text.mode = TEXT_SHOWN;
                }
                break;
            case TEXT_SHOWN:
                pActor->text.mode = TEXT_FADE;
                break;
            case TEXT_FADE:
                break;
            case TEXT_END:
                KillTask(pTask);
                return;
            }
        }

        if (pActor->flg & ACTOR_SHOWN) {
            float height;

            kkCopyVector(p, pActor->pos);
            p[2] = -p[2];
            sceVu0UnitMatrix(mUnit);
            sceVu0TransMatrix(mWorld, mUnit, p);
            sceVu0MulMatrix(mScreen, view.ws, mWorld);

            height = 0.0f;
            height -= pActor->text.height;
            v0[0] = 0.0f;
            v0[1] = height;
            v0[2] = 0.0f;
            v0[3] = 1.0f;
            sceVu0RotTransPers(v, mScreen, v0, 0);
            sceVu0ITOF0Vector(v0, v);
            v0[0] = v0[0] / 16.0f - (2048 - 256);
            v0[1] = v0[1] / 16.0f - (2048 - 112);

            for (i = 0; i < 3; i++) {
                pActor->text.anm[i]->pos[0] = v0[0];
                pActor->text.anm[i]->pos[1] = v0[1] + i * 12.0f;
                pActor->text.anm[i]->pos[2] = 0.0f;
                otkSetScreenAnm(pActor->text.anm[i]);
            }
        }

        if (pActor->text.mode == TEXT_FADE) {
            float alpha = 8.0f;

            pActor->text.timer = 16;
            pActor->text.anm[0]->rgba[3] -= alpha;
            pActor->text.anm[1]->rgba[3] -= alpha;
            pActor->text.anm[2]->rgba[3] -= alpha;
            if ((int) pActor->text.anm[2]->rgba[3] == 0) {
                pActor->text.mode = TEXT_END;
            }
        }
        if (pActor->flg & 0x400) {
            pActor->flg &= ~0x400;
            pActor->text.timer = 0;
            pActor->text.mode = TEXT_END;
        }
        break;
    case TASK_MODE_KILL:
        if (pActor->flg & ACTOR_TALKING) {
            SD_Call(pActor, SD_VOICE_OFF);
            pActor->flg &= ~ACTOR_TALKING;
            DeleteText(&pActor->text);
            debug_free(pActor->text.str_top);
            pActor->text.str = NULL;
        }
        break;
    }
}

/*
================
act_talk

Lets the actor say a text. The first value is the text's number, the others are for print_format.
If it is still saying something, the new text goes into the same rows.
================
*/
static int act_talk(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int i;
    u_int strSUM;
    int n;        // our name
    char *str;    // our name

    for (i = st_param - 1; i >= 0; i--) {
        work_var[i] = pop_param(pAT);
    }
    str = GetString(pActor->data, work_var[0].v.i);
    pActor->text.letter_num = print_format(str, &work_var[1], pActor);

    pActor->flg &= ~0x400;
    if (pActor->flg & ACTOR_TALKING) {
        debug_free(pActor->text.str_top);
        pActor->text.str_top = pActor->text.str = debug_malloc(strlen(w_buff) + 1);
        if (pActor->text.mode != TEXT_NEW_ROW) {
            strcpy(pActor->text.str, "\n");
            strcat(pActor->text.str, w_buff);
        } else {
            strcpy(pActor->text.str, w_buff);
        }
        pActor->text.timer = 0;
        pActor->text.mode = TEXT_NEW_ROW;
    } else {
        pActor->flg |= ACTOR_TALKING;
        pActor->text.str_top = pActor->text.str = debug_malloc(strlen(w_buff) + 1);
        strcpy(pActor->text.str, w_buff);
        strSUM = AddSjis(pActor->text.str);
        InitText(&pActor->text, pActor->text.str);
        for (i = 0; i < 3; i++) {
            n = (pActor->text.row + 3 - (2 - i)) % 3;
            set_anime(pActor->text.anm[i], n);
            SetAnmAlpha(pActor->text.anm[i], 0, 1, 0, 1, 128);
            kkCopyVector(pActor->text.anm[i]->pos, pActor->pos);
            pActor->text.anm[i]->pos[1] -= pActor->text.height - i * 24.0f / pGameWork->scr_param->scrz / 4096.0f;
            pActor->text.anm[i]->pos[2] += 1.0f;
            if (pActor->anm) {
                pActor->text.anm[i]->room_no = pActor->anm->room_no;
            }
        }
        SD_Call(pActor, SD_VOICE_ON, strSUM);
        SetTask(sub_task, DispTalk, pActor, 0);
    }
    return argc;
}

/*
================
act_set_text

How high the text floats over the actor, how long it stays for each letter, and how many pictures a letter takes.
================
*/
static int act_set_text(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->text.height = pop_int(pAT);
    pActor->text.disp_time = pop_int(pAT);
    pActor->text.text_spd = pop_int(pAT);
    return argc;
}

/*
================
act_wait_talk

Waits until the text is gone.
================
*/
static int act_wait_talk(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    if (pActor->flg & ACTOR_TALKING) {
        return 0;
    }
    return argc;
}

/*
================
_strlen
================
*/
static int _strlen(u_char *p)
{
    int cnt = 0;

    while (*p) {
        cnt++;
        p++;
    }
    return cnt;
}

static TASK *disp_message_task = NULL;

/*
================
DispFont

The task of a message in the lower part of the screen, for which no actor speaks: keeps it for a while and lets it fade within 15 pictures.
================
*/
static void DispFont(TASK *pTask)
{
    DISP_MESSAGE_WORK *pDMW;
    int i;

    pDMW = pTask->work;
    switch (pTask->mode) {
    case 0:
        pGameWork->flg |= GAME_MESSAGE;
        if (--pDMW->text.timer < 0) {
            pTask->mode++;
        }
        break;
    case 1:
        pDMW->alpha -= 128.0f / 15.0f;
        if (pDMW->alpha < 0.0f) {
            KillTask(pTask);
            return;
        }
        break;
    case TASK_MODE_KILL:
        debug_free(pDMW->text.str_top);
        DeleteText(&pDMW->text);
        delete_anime(pDMW->anmIcon);
        debug_free(pDMW);
        disp_message_task = NULL;
        pGameWork->flg &= ~GAME_MESSAGE;
        return;
    }

    for (i = 0; i < 3; i++) {
        pDMW->text.anm[i]->rgba[3] = pDMW->alpha * pDMW->alpha_rate;
        otkSetScreenAnm(pDMW->text.anm[i]);
    }
    if (pDMW->anmIcon) {
        pDMW->anmIcon->rgba[3] = pDMW->alpha;
        otkSetScreenAnm(pDMW->anmIcon);
    }
}

/*
================
act_disp_font

Shows a message on the screen, in place of the one before. The values: with a sign or without, which sign, x, y, the layout, a time
that is added, the text's number, and the values for print_format. Result: for how many pictures the message stays.
================
*/
static int act_disp_font(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int len;
    int sw;
    int anm;
    int i;
    int x, y;
    int layout;
    int t_off;
    DISP_MESSAGE_WORK *pDMW;
    VAR v;
    ACTOR *pIcon;    // our name
    char *str;       // our name

    if (disp_message_task) {
        KillTask(disp_message_task);
    }
    pDMW = debug_malloc(sizeof(DISP_MESSAGE_WORK));

    for (i = st_param - 1; i >= 0; i--) {
        work_var[i] = pop_param(pAT);
    }
    sw = work_var[0].v.i;
    anm = work_var[1].v.i;
    x = work_var[2].v.i;
    y = work_var[3].v.i;
    layout = work_var[4].v.i;
    t_off = work_var[5].v.i;

    str = GetString(pActor->data, work_var[6].v.i);
    print_format(str, &work_var[7], pActor);
    pDMW->text.str_top = pDMW->text.str = debug_malloc(strlen(w_buff) + 1);
    strcpy(pDMW->text.str, w_buff);
    InitText(&pDMW->text, pDMW->text.str);
    while (SetFontTexture(&pDMW->text, 1, layout)) {
        // letter by letter
    }

    pDMW->alpha = 128.0f;
    pDMW->alpha_rate = 1.0f;
    for (i = 0; i < 3; i++) {
        pDMW->text.anm[i]->pos[0] = x + 24.0f + 12.0f;
        pDMW->text.anm[i]->pos[1] = y + i * 12.0f;
        pDMW->text.anm[i]->pos[2] = 0.0f;
        pDMW->text.anm[i]->pos[3] = 0.0f;
        pDMW->text.anm[i]->scale[0] = 1.0f;
        pDMW->text.anm[i]->scale[1] = 1.0f;
        pDMW->text.anm[i]->scale[2] = 1.0f;
        pDMW->text.anm[i]->scale[3] = 0.0f;
    }
    len = _strlen(pDMW->text.str) * 2 + 80 + t_off;
    pDMW->text.timer = len;

    pDMW->anmIcon = NULL;
    if (sw) {
        pIcon = search_actor(33);
        pDMW->anmIcon = create_anime(pIcon->apd, 0);
        set_anime(pDMW->anmIcon, anm);
        pDMW->anmIcon->pos[0] = 12.0f;
        pDMW->anmIcon->pos[1] = 170.0f;
        pDMW->anmIcon->pos[2] = 0.0f;
        pDMW->anmIcon->pos[3] = 0.0f;
        pDMW->anmIcon->scale[0] = 1.0f;
        pDMW->anmIcon->scale[1] = 1.0f;
        pDMW->anmIcon->scale[2] = 0.0f;
        pDMW->anmIcon->scale[3] = 0.0f;
    }

    disp_message_task = SetTask(sub_task, DispFont, pDMW, 0);
    v.v.i = len;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_set_disp_font_color

Of the message that is shown: red, green, blue and how solid it is, 128 for all of it.
================
*/
static int act_set_disp_font_color(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    DISP_MESSAGE_WORK *pDMW;
    int r;    // our name
    int g, b, a;
    int i;

    a = pop_int(pAT);
    b = pop_int(pAT);
    g = pop_int(pAT);
    r = pop_int(pAT);

    pDMW = disp_message_task->work;
    pDMW->alpha_rate = a / 128.0f;
    for (i = 0; i < 3; i++) {
        pDMW->text.anm[i]->rgba[0] = r;
        pDMW->text.anm[i]->rgba[1] = g;
        pDMW->text.anm[i]->rgba[2] = b;
    }
    return argc;
}

/*
================
act_set_disp_font_scale
================
*/
static int act_set_disp_font_scale(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    DISP_MESSAGE_WORK *pDMW;
    int sx;    // our name
    int sy;
    int i;

    sy = pop_int(pAT);
    sx = pop_int(pAT);

    pDMW = disp_message_task->work;
    for (i = 0; i < 3; i++) {
        pDMW->text.anm[i]->scale[0] = sx / 4096.0f;
        pDMW->text.anm[i]->scale[1] = sy / 4096.0f;
    }
    return argc;
}

/*
================
act_wait_disp_font

Waits until the message is gone.
================
*/
static int act_wait_disp_font(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    if (isTaskBusy(disp_message_task)) {
        return 0;
    }
    return argc;
}

/*
================
act_menu_dialog

Lets the player choose one of several texts. The first value is the one that is marked at the start, the others are the texts.
DispDialog shows them and takes the choice. The number that was chosen is in act_get_data's 18.
================
*/
static int act_menu_dialog(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int i;
    char *str;    // our name
    int width;    // our name

    switch (pAT->step) {
    case 0:
        if (pGameWork->flg & GAME_DIALOG) {
            return 0;
        }

        pGameWork->flg |= GAME_DIALOG;
        pGameWork->dialog.nItem = 0;
        for (i = st_param - 1; i >= 0; i--) {
            work_var[i] = pop_param(pAT);
        }
        pGameWork->dialog.nSelected = work_var[0].v.i;
        pGameWork->dialog.text = debug_malloc((st_param - 1) * sizeof(TEXT2));

        for (i = 1; i < st_param; i++) {
            TEXT2 *pText;

            str = GetString(pActor->data, work_var[i].v.i);
            print_format(str, NULL, pActor);
            pText = &pGameWork->dialog.text[i - 1];
            pText->str = debug_malloc(strlen(w_buff) + 1);
            strcpy(pText->str, w_buff);
            InitText2(pText, pText->str);
            width = SetFontTexture2(pText);
            SetTextPos(pText, 256 - width / 2, 112 - (st_param - 1) * 6 + (i - 1) * 12);
            pGameWork->dialog.nItem++;
        }
        pAT->step++;
        break;
    case 1:
        pGameWork->flg &= ~GAME_DIALOG;
        for (i = 0; i < pGameWork->dialog.nItem; i++) {
            TEXT2 *pText;

            pText = &pGameWork->dialog.text[i];
            DeleteText2(pText);
            debug_free(pText->str);
        }
        debug_free(pGameWork->dialog.text);
        pGameWork->dialog.nItem = 0;
        return argc;
    }
    return 0;
}

/*
================
act_e_rnd

Result: a random number from 0 to n - 1, from a series of the actor's own. act_seed begins it anew.
================
*/
static int act_e_rnd(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;
    u_int r;
    u_int n;

    n = pop_int(pAT);
    r = pActor->seed * RAND_FACTOR;
    r += 12345;
    r &= 0x7FFFFFFF;
    pActor->seed = r;
    r = r / (0x7FFFFFFF / n + 1);
    v.v.i = r;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_seed

Begins the actor's series of random numbers from the time of the game.
================
*/
static int act_seed(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->seed = pGameWork->clock * RAND_FACTOR + RAND_FACTOR;
    return argc;
}

/*
================
act_set_voice

Which voice the actor speaks with.
================
*/
static int act_set_voice(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->voice = pop_int(pAT);
    return argc;
}

/*
================
act_get_distance

Result: how far another actor is away, or -65535 if it isn't there.
================
*/
static int act_get_distance(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;
    int d;
    ACTOR *pTarget;
    int id;    // our name

    id = pop_int(pAT);
    pTarget = search_actor(id);
    if (!pTarget) {
        v.v.i = -65535;
        v.type = VAR_INT;
        pActor->reg[REG_RESULT] = v;
        return argc;
    }
    d = GetDistance(pTarget, pActor);
    v.v.i = d;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_dist_to_pos

Result: how far a place on the ground is away.
================
*/
static int act_dist_to_pos(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;
    sceVu0FVECTOR pos;

    pos[2] = pop_int(pAT);
    pos[0] = pop_int(pAT);
    pos[1] = kkGetY(pos);
    GetVectorDistance(pos, pos, pActor->pos);
    v.v.i = pos[0];
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_dir_to_deg

Result: the direction of one of an actor's eight pictures, in degrees. act_get_dir_anm is the way back.
================
*/
static int act_dir_to_deg(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;
    float deg;
    int dir;    // our name

    dir = pop_int(pAT);
    deg = anm_to_dir(dir) * 180.0f / M_PI;
    v.v.i = deg;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_set_disp_wd

The size of the rectangle around the camera's target in which the actor has to be, or else it isn't drawn: kkMain.
================
*/
static int act_set_disp_wd(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->disp_h = pop_int(pAT);
    pActor->disp_w = pop_int(pAT);
    return argc;
}

/*
================
act_flg_on

Sets a flag: 0 = one of the game's, by its number, 1 = the actor's (ACTOR.flg), 2 = its picture's (APD_WORK.flg).
================
*/
static int act_flg_on(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int type;
    int no;

    no = pop_int(pAT);
    type = pop_int(pAT);
    switch (type) {
    case 0:
        pGameWork->flg_array[no / 8] |= 1 << (no % 8);
        break;
    case 1:
        pActor->flg |= no;
        break;
    case 2:
        pActor->anm->flg |= no;
        break;
    }
    return argc;
}

/*
================
act_flg_off
================
*/
static int act_flg_off(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int type;
    int no;

    no = pop_int(pAT);
    type = pop_int(pAT);
    switch (type) {
    case 0:
        pGameWork->flg_array[no / 8] &= ~(1 << (no % 8));
        break;
    case 1:
        pActor->flg &= ~no;
        break;
    case 2:
        pActor->anm->flg &= ~no;
        break;
    }
    return argc;
}

/*
================
act_is_flg_on

Result: 1 if the flag is on.
================
*/
static int act_is_flg_on(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int type;
    int no;
    VAR v;

    no = pop_int(pAT);
    type = pop_int(pAT);
    switch (type) {
    case 0:
        if ((pGameWork->flg_array[no / 8] >> (no % 8)) & 1) {
            v.v.i = TRUE;
            v.type = VAR_INT;
        } else {
            v.v.i = FALSE;
            v.type = VAR_INT;
        }
        break;
    case 1:
        if (pActor->flg & no) {
            v.v.i = TRUE;
            v.type = VAR_INT;
        } else {
            v.v.i = FALSE;
            v.type = VAR_INT;
        }
        break;
    case 2:
        if (pActor->anm->flg & no) {
            v.v.i = TRUE;
            v.type = VAR_INT;
        } else {
            v.v.i = FALSE;
            v.type = VAR_INT;
        }
        break;
    }
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_effect_on

Starts one of the game's effects by its number. What the four values are for depends on it: kkEffectOn.
================
*/
static int act_effect_on(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int p0, p1, p2, p3;
    int no;    // our name

    p3 = pop_int(pAT);
    p2 = pop_int(pAT);
    p1 = pop_int(pAT);
    p0 = pop_int(pAT);
    no = pop_int(pAT);
    kkEffectOn(no, p0, p1, p2, p3);
    return argc;
}

/*
================
act_effect_off
================
*/
static int act_effect_off(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int no;    // our name

    no = pop_int(pAT);
    kkEffectOff(no);
    return argc;
}

/*
================
act_set_offset

Moves the middle of the range in which the actor notices the player (rx, rz), and its picture: a_offset and t_offset.
================
*/
static int act_set_offset(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int ax, ay;
    int tx, ty;
    int rx, rz;

    rz = pop_int(pAT);
    rx = pop_int(pAT);
    ty = pop_int(pAT);
    tx = pop_int(pAT);
    ay = pop_int(pAT);
    ax = pop_int(pAT);

    pActor->rz = rz;
    pActor->rx = rx;
    if (pActor->anm) {
        pActor->anm->a_offset[0] = ax;
        pActor->anm->a_offset[1] = ay;
        pActor->anm->t_offset[0] = tx;
        pActor->anm->t_offset[1] = ty;
    }
    return argc;
}

/*
================
act_set_camera

From now on the camera is where another actor is, which is moved to the camera's place first. Moving that actor moves the camera.
Result: the actor that the camera was tied to.
================
*/
static int act_set_camera(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    ACTOR *pNewCamBody;
    ACTOR *pOldCamBody;
    VAR v;

    pOldCamBody = pGameWork->cam.body;
    pNewCamBody = (ACTOR *) pop_int(pAT);
    if (pNewCamBody->magic_id != ACTOR_MAGIC) {
        return argc;
    }
    kkCopyVector(pNewCamBody->pos, pOldCamBody->pos);
    pGameWork->cam.body = pNewCamBody;
    pGameWork->flg |= GAME_CAMERA_FREE;
    v.v.i = (int) pOldCamBody;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_reset_camera

Ties the camera to its own actor again and lets it follow the player.
================
*/
static int act_reset_camera(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    ACTOR *pOldCamBody;
    ACTOR *pSysCamBody;

    pOldCamBody = pGameWork->cam.body;
    pSysCamBody = search_actor(ACTOR_NO_CAMERA);
    kkCopyVector(pSysCamBody->pos, pOldCamBody->pos);
    pGameWork->cam.body = pSysCamBody;
    pGameWork->flg &= ~GAME_CAMERA_FREE;
    return argc;
}

/*
================
act_set_cam_target

Like act_set_camera, for the place that the camera looks at.
================
*/
static int act_set_cam_target(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    ACTOR *pNewCamTarget;
    ACTOR *pOldCamTarget;
    VAR v;

    pOldCamTarget = pGameWork->cam.target;
    pNewCamTarget = (ACTOR *) pop_int(pAT);
    if (pNewCamTarget->magic_id != ACTOR_MAGIC) {
        return argc;
    }
    kkCopyVector(pNewCamTarget->pos, pOldCamTarget->pos);
    pGameWork->cam.target = pNewCamTarget;
    pGameWork->flg |= GAME_CAMERA_FREE;
    v.v.i = (int) pOldCamTarget;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_reset_cam_target
================
*/
static int act_reset_cam_target(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    ACTOR *pSysCamTarget;
    ACTOR *pOldCamTarget;

    pOldCamTarget = pGameWork->cam.target;
    pSysCamTarget = search_actor(ACTOR_NO_CAMERA_TARGET);
    kkCopyVector(pSysCamTarget->pos, pOldCamTarget->pos);
    pGameWork->cam.target = pSysCamTarget;
    pGameWork->flg &= ~GAME_CAMERA_FREE;
    return argc;
}

/*
================
act_set_player

Makes this actor the player. The value chooses between two sets of pictures and speeds: 0 for mv_param, or else mv_param2.
================
*/
static int act_set_player(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int sw;    // our name

    sw = pop_int(pAT);
    pGameWork->player_sw = sw;
    pGameWork->pactPlayer = pActor;
    UpdatePlayerAnime();
    return argc;
}

/*
================
act_change_player

The player goes on as this actor. The one before is hidden.
================
*/
static int act_change_player(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    set_player(pGameWork->pactPlayer, FALSE);
    if (pGameWork->pactPlayer->anm) {
        pGameWork->pactPlayer->anm->flg |= APD_HIDDEN;
    }
    set_player(pActor, TRUE);
    return argc;
}

/*
================
act_control

The player can (1) or can't (0) move this actor: set_player.
================
*/
static int act_control(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int sw;    // our name

    sw = pop_int(pAT);
    set_player(pActor, sw);
    return argc;
}

/*
================
act_fade_out
================
*/
static int act_fade_out(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    SetFadeOut();
    return argc;
}

/*
================
act_fade_in
================
*/
static int act_fade_in(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    SetFadeIn();
    return argc;
}

/*
================
act_clear_post

Throws away the messages that have come for the actor.
================
*/
static int act_clear_post(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int i;    // our name

    for (i = 0; i < 8; i++) {
        pActor->post[i].flg = 0;
        clear_message(&pActor->post[i].msg);
    }
    return argc;
}

/*
================
act_sd_call

Passes the values on to SD_Call, the sound's own function: the first is what to do. Result: what SD_Call returns.
================
*/
static int act_sd_call(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int i;
    int result;
    VAR v;

    for (i = 0; i < st_param; i++) {
        work_var[-(i + 1) + st_param] = pop_param(pAT);
    }

    result = 0;
    switch (st_param) {
    case 0:
        break;
    case 1:
        result = SD_Call(pActor, work_var[0].v.i);
        break;
    case 2:
        result = SD_Call(pActor, work_var[0].v.i, work_var[1].v.i);
        break;
    case 3:
        result = SD_Call(pActor, work_var[0].v.i, work_var[1].v.i, work_var[2].v.i);
        break;
    case 4:
        result = SD_Call(pActor, work_var[0].v.i, work_var[1].v.i, work_var[2].v.i, work_var[3].v.i);
        break;
    case 5:
        result = SD_Call(pActor, work_var[0].v.i, work_var[1].v.i, work_var[2].v.i, work_var[3].v.i, work_var[4].v.i);
        break;
    case 6:
        result = SD_Call(pActor, work_var[0].v.i, work_var[1].v.i, work_var[2].v.i, work_var[3].v.i, work_var[4].v.i, work_var[5].v.i);
        break;
    case 7:
        result = SD_Call(pActor, work_var[0].v.i, work_var[1].v.i, work_var[2].v.i, work_var[3].v.i, work_var[4].v.i, work_var[5].v.i,
            work_var[6].v.i);
        break;
    case 8:
        result = SD_Call(pActor, work_var[0].v.i, work_var[1].v.i, work_var[2].v.i, work_var[3].v.i, work_var[4].v.i, work_var[5].v.i,
            work_var[6].v.i, work_var[7].v.i);
        break;
    }

    v.v.i = result;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_kj_call

The same for KJ_Call, which looks after the player's feelings.
================
*/
static int act_kj_call(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int i;
    int result;
    VAR v;

    for (i = 0; i < st_param; i++) {
        work_var[-(i + 1) + st_param] = pop_param(pAT);
    }

    result = 0;
    switch (st_param) {
    case 0:
        break;
    case 1:
        result = KJ_Call(work_var[0].v.i);
        break;
    case 2:
        result = KJ_Call(work_var[0].v.i, work_var[1].v.i);
        break;
    case 3:
        result = KJ_Call(work_var[0].v.i, work_var[1].v.i, work_var[2].v.i);
        break;
    case 4:
        result = KJ_Call(work_var[0].v.i, work_var[1].v.i, work_var[2].v.i, work_var[3].v.i);
        break;
    }

    v.v.i = result;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_turn

Turns the actor into one of eight directions. While it speaks, its picture goes on moving if it did before.
================
*/
static int act_turn(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int anm;

    anm = pop_int(pAT);
    if (pActor->anm) {
        pActor->dir_anm = anm;
        if (pActor == pGameWork->pactPlayer) {
            float ang;

            ang = anm_to_dir(anm);
            pGameWork->p_direction = ang;
            SetStandbyAnime(pGameWork->pactPlayer, pGameWork->p_condition, ang);
        } else {
            if (pActor->flg & ACTOR_TALKING) {
                if (pActor->anm->flg & APD_LOOP) {
                    set_anime(pActor->anm, pActor->base_anm + pActor->dir_anm);
                    pActor->anm->flg |= APD_LOOP;
                } else {
                    set_anime(pActor->anm, pActor->base_anm + pActor->dir_anm);
                }
            } else {
                set_anime(pActor->anm, pActor->base_anm + pActor->dir_anm);
            }
        }
    }
    return argc;
}

/*
================
act_set_se_data

Does nothing any more: act_read_se_data reads the actor's sounds.
================
*/
static int act_set_se_data(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pop_int(pAT);
    return argc;
}

/*
================
act_get_surface_height

Result: how high the water is where the actor stands.
================
*/
static int act_get_surface_height(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;

    v.v.i = kkGetWaterY(pActor->pos);
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_get_surface_height_by_pos
================
*/
static int act_get_surface_height_by_pos(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;
    sceVu0FVECTOR pos;

    pos[3] = 0.0f;
    pos[2] = pop_int(pAT);
    pos[1] = 0.0f;
    pos[0] = pop_int(pAT);
    v.v.i = kkGetWaterY(pos);
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_get_height_by_pos

Result: how high the ground is at a place in the field.
================
*/
static int act_get_height_by_pos(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;
    sceVu0FVECTOR pos;

    pos[3] = 0.0f;
    pos[2] = pop_int(pAT);
    pos[1] = 0.0f;
    pos[0] = pop_int(pAT);
    v.v.i = kkGetY(pos);
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_recieve_item

The actor takes the item that the player offers (SendItemInRange), and MSG_ITEM_TAKEN goes to the player. Result: the item's number.
================
*/
static int act_recieve_item(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int item_no;
    VAR v;

    item_no = pGameWork->item_slot[pActor->item_no].no;
    pGameWork->item_slot[pActor->item_no].no = ITEM_NONE;
    pActor->item_no = -1;
    send_message(pGameWork->pactPlayer, pActor->id, MSG_ITEM_TAKEN);
    v.v.i = item_no;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_return_item

Does nothing in this demo.
================
*/
static int act_return_item(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    return argc;
}

/*
================
act_send_item

Offers the item that is chosen in the menu to an actor near the player. Result: 1 if there is one that takes items.
================
*/
static int act_send_item(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;
    int slot;       // our name
    int item_no;    // our name; nothing reads it

    slot = pop_int(pAT);
    // the original loads pGameWork here and does nothing with it. guess: that it was the item's number, as in act_use_item
    item_no = pGameWork->item_slot[slot].no;

    v.v.i = FALSE;
    v.type = VAR_INT;
    if (SendItemInRange(pGameWork->pactPlayer, kk_menu.num)) {
        v.v.i = TRUE;
        v.type = VAR_INT;
    }
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_use_item

The player uses an item: up to three feelings change, and what is left of the item takes its place.
================
*/
static int act_use_item(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int item_no;
    int slot;    // our name

    slot = pop_int(pAT);
    item_no = pGameWork->item_slot[slot].no;

    KJ_Call(KJ_FEELING, item_table[item_no].emotion_1, item_table[item_no].value_1);
    KJ_Call(KJ_FEELING, item_table[item_no].emotion_2, item_table[item_no].value_2);
    KJ_Call(KJ_FEELING, item_table[item_no].emotion_3, item_table[item_no].value_3);
    pGameWork->item_slot[slot].no = ITEM_NONE;

    if (item_table[item_no].change) {
        pGameWork->item_slot[slot].no = item_table[item_no].change;
    }
    return argc;
}

/*
================
act_push_action

Remembers what the actor is doing, how it walks and stands, so that act_pop_action lets it go on after something else.
================
*/
static int act_push_action(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pAT->push_mv = pActor->mv;
    pAT->push_mv.base_anm = pActor->base_anm;
    pAT->push_mv.dir_anm = pActor->dir_anm;
    pAT->push_mv.anm_flg = pActor->anm->flg;
    return argc;
}

/*
================
act_pop_action

The way back from act_push_action. If the actor is on a way, the rest of it is worked out anew from where it is now.
================
*/
static int act_pop_action(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    float s;
    float x;
    float z;
    float dx;
    float dz;
    float r;    // our name

    pActor->mv = pAT->push_mv;
    if (pActor->flg & ACTOR_MOVING) {
        pActor->base_anm = pAT->push_mv.base_anm;
        x = pActor->mv.target[0] - pActor->pos[0];
        z = pActor->mv.target[2] - pActor->pos[2];
        s = pActor->mv.speed;
        dx = x * x;
        dz = z * z;
        r = sqrtf(dx + dz);
        pActor->mv.timer = r / s;
        pActor->mv.mv_vec[0] = x / pActor->mv.timer;
        pActor->mv.mv_vec[2] = z / pActor->mv.timer;
        if (pActor != pGameWork->pactPlayer) {
            if (pActor->anm) {
                set_actor_direction(pActor, pActor->mv.mv_vec);
                pActor->anm->flg |= APD_LOOP;
            }
        } else {
            pGameWork->p_direction = atan2f(pActor->mv.mv_vec[2], pActor->mv.mv_vec[0]);
            SetWalkAnime(pActor, pGameWork->p_condition, pGameWork->p_direction);
        }
    } else {
        pActor->anm->flg = pActor->mv.anm_flg;
        pActor->base_anm = pActor->mv.base_anm;
        pActor->dir_anm = pActor->mv.dir_anm;
        set_anime(pActor->anm, pActor->base_anm + pActor->dir_anm);
    }
    return argc;
}

/*
================
act_set_anm_base

The first of the eight pictures from which act_turn and walking choose one by the direction.
================
*/
static int act_set_anm_base(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->base_anm = pop_int(pAT);
    return argc;
}

/*
================
act_goto_var

Goes on at a place that a value names. How far it is from here counts from pc, the place of this instruction.
================
*/
static int act_goto_var(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int pc;
    int dest;    // our name

    pc = pop_int(pAT);
    dest = pop_int(pAT);
    return dest - pc;
}

/*
================
act_set_anm_light

guess: how much the light of the world changes the actor's picture. 1 is as usual, and with 0 it is always bright.
================
*/
static int act_set_anm_light(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    float rate;

    rate = pop_int(pAT) / 4096.0f * 100.0f;
    if (pActor->anm) {
        kkSetApdLight(pActor->anm, rate);
    }
    return argc;
}

/*
================
act_is_in_actor

Result: 1 if there is an actor with this number.
================
*/
static int act_is_in_actor(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;
    int id;            // our name
    ACTOR *pTarget;    // our name

    id = pop_int(pAT);
    pTarget = search_actor(id);
    if (!pTarget) {
        v.v.i = FALSE;
        v.type = VAR_INT;
    } else {
        v.v.i = TRUE;
        v.type = VAR_INT;
    }
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_get_actor

Result: the actor with this number, for act_set_camera and the like, or 0.
================
*/
static int act_get_actor(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;
    ACTOR *pTarget;
    int id;    // our name

    id = pop_int(pAT);
    pTarget = search_actor(id);
    if (!pTarget) {
        v.v.i = 0;
        v.type = VAR_ACTOR;
    } else {
        v.v.i = (int) pTarget;
        v.type = VAR_ACTOR;
    }
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_read_se_data

Reads the actor's own sounds as soon as the disc is free.
================
*/
static int act_read_se_data(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    SetTask(sub_task, ExSdcReadBankMain, pActor, 2);
    return argc;
}

/*
================
act_release_se_data
================
*/
static int act_release_se_data(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    SD_Call(pActor, SD_ASE_RELEASE);
    return argc;
}

/*
================
act_freeze_world

1: the world stands still, but for the actor itself, those with the flag ACTOR_NEVER_FREEZES, and those with the number no from
act_set_freeze_no. 0: it goes on.
================
*/
static int act_freeze_world(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    ACTOR *pTarget;
    int no;
    int sw;    // our name

    no = pop_int(pAT);
    sw = pop_int(pAT);
    if (sw) {
        pGameWork->flg |= 0x20000000;
        for (pTarget = pGameWork->actor_list; pTarget; pTarget = pTarget->next) {
            if (pTarget->flg & ACTOR_NEVER_FREEZES) {
                continue;
            }
            if (pTarget->flg & 0x1000) {
                continue;
            }
            if (pTarget == pActor) {
                continue;
            }
            if (pGameWork->flg & GAME_READING_AREA) {
                if (pTarget->type == 1) {
                    continue;
                }
            }
            if (no == 0) {
                pTarget->flg |= ACTOR_FROZEN;
                if (pTarget->anm) {
                    pTarget->anm->flg |= APD_FROZEN;
                }
            } else if (no != pTarget->freeze_no) {
                pTarget->flg |= ACTOR_FROZEN;
                if (pTarget->anm) {
                    pTarget->anm->flg |= APD_FROZEN;
                }
            }
        }
        pGameWork->flg |= 0x20000;
        pGameWork->flg &= ~GAME_WORLD_RUNS;
    } else {
        pGameWork->flg &= ~0x20000000;
        for (pTarget = pGameWork->actor_list; pTarget; pTarget = pTarget->next) {
            if (pTarget->flg & ACTOR_FROZEN) {
                pTarget->flg &= ~ACTOR_FROZEN;
                if (pTarget->anm) {
                    pTarget->anm->flg &= ~APD_FROZEN;
                }
            }
        }
        pGameWork->flg &= ~0x20000;
        pGameWork->flg |= GAME_WORLD_RUNS;
    }
    return argc;
}

/*
================
act_submit

Puts a text on the message board, by its number.
================
*/
static int act_submit(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int no;    // our name

    no = pop_int(pAT);
    submit(no);
    return argc;
}

/*
================
TraceLinear

The task of act_trace_linear. It ends at once if the actor is gone when it begins; later it no longer looks.
================
*/
static void TraceLinear(TASK *pTask)
{
    TRACE_LINEAR *pTL = pTask->work;
    ACTOR *pActor;

    switch (pTask->mode) {
    case 0:
        pActor = pTL->pActor;
        if (pActor->magic_id != ACTOR_MAGIC) {
            KillTask(pTask);
            return;
        }
        pTL->stp = (pTL->final - pTL->initial) / pTL->time;
        pTL->value = pTL->initial;
        pTL->pVar->v.i = pTL->initial;
        pTask->mode++;
        break;
    case 1:
        if ((pTL->time -= 1.0f) < 0.0f) {
            pTL->pVar->v.i = pTL->final;
            KillTask(pTask);
            return;
        }
        pTL->value += pTL->stp;
        pTL->pVar->v.i = pTL->value;
        break;
    case TASK_MODE_KILL:
        debug_free(pTL);
        break;
    }
}

/*
================
act_trace_linear

Lets a variable of the script go evenly from one value to another, while the script goes on.
================
*/
static int act_trace_linear(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    TRACE_LINEAR *pTL;
    int var_no;    // our name

    pTL = debug_malloc(sizeof(TRACE_LINEAR));
    pTL->pActor = pActor;
    pTL->time = pop_int(pAT);
    pTL->final = pop_int(pAT);
    pTL->initial = pop_int(pAT);
    var_no = pop_int(pAT);
    pTL->pVar = &pActor->var_array[var_no];
    SetTask(sub_task, TraceLinear, pTL, 2);
    return argc;
}

/*
================
act_me_x

Result: where this actor is. y is the height.
================
*/
static int act_me_x(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;

    v.v.i = pActor->pos[0];
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_me_y
================
*/
static int act_me_y(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;

    v.v.i = pActor->pos[1];
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_me_z
================
*/
static int act_me_z(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;

    v.v.i = pActor->pos[2];
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_p_x

Result: where the player is.
================
*/
static int act_p_x(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;

    v.v.i = pGameWork->pactPlayer->pos[0];
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_p_y
================
*/
static int act_p_y(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;

    v.v.i = pGameWork->pactPlayer->pos[1];
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_p_z
================
*/
static int act_p_z(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;

    v.v.i = pGameWork->pactPlayer->pos[2];
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_set_freeze_no

A number for act_freeze_world.
================
*/
static int act_set_freeze_no(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pActor->freeze_no = pop_int(pAT);
    return argc;
}

/*
================
DispLetterMenu
================
*/
static void DispLetterMenu(TASK *pTask)
{
    kkExecLetterMenu(pTask);
}

/*
================
act_name_entry

Opens the menu of letters, for the name of the player.
================
*/
static int act_name_entry(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    SetTask(sub_task, DispLetterMenu, pActor, 2);
    return argc;
}

/*
================
act_get_mcard

Result: something about the memory card, by a number: get_mcard.
================
*/
static int act_get_mcard(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    VAR v;
    int result;
    int type;    // our name

    type = pop_int(pAT);
    result = get_mcard(type);
    v.v.i = result;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_check_mcard

Looks whether the memory card has a saved game, and waits for the answer (GAME_SAVED).
================
*/
static int act_check_mcard(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int result;

    switch (pAT->step) {
    case 0:
        init_check_mcard();
        pAT->step++;
        // the first step at once
    case 1:
        result = check_mcard();
        if (result == 0) {
            return 0;
        }
        if (result < 0) {
            pGameWork->flg &= ~GAME_SAVED;
        } else {
            pGameWork->flg |= GAME_SAVED;
        }
        return argc;
    }
    return 0;
}

/*
================
act_is_recieve_msg

Result: 1 if a message has come. It is taken out of the box, and its sender makes no difference: IsRecieveMessage.
================
*/
static int act_is_recieve_msg(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    int msg;
    int id;    // our name
    VAR v;

    msg = pop_int(pAT);
    id = pop_int(pAT);
    if (IsRecieveMessage(pActor, id, msg)) {
        v.v.i = TRUE;
        v.type = VAR_INT;
        pActor->reg[REG_RESULT] = v;
        return argc;
    }
    v.v.i = FALSE;
    v.type = VAR_INT;
    pActor->reg[REG_RESULT] = v;
    return argc;
}

/*
================
act_pad_off

The player stops and doesn't react to the controller any more.
================
*/
static int act_pad_off(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    pGameWork->flg |= GAME_PAD_OFF;
    pGameWork->p_condition.pad = 0;
    pGameWork->p_condition.lock = 0;
    player_action_mode = 0;
    if (pGameWork->pactPlayer) {
        SetStandbyAnime(pGameWork->pactPlayer, pGameWork->p_condition, pGameWork->p_direction);
    }
    return argc;
}

/*
================
act_wait_tex_read

Waits until the actor's pictures are there.
================
*/
static int act_wait_tex_read(ACTOR *pActor, ACTOR_TASK *pAT, int argc, int *argv, int st_param)
{
    if (isKeepingTexture(pActor->apd_no)) {
        return 0;
    }
    return argc;
}

// The instructions by their number. NULL: a number without an instruction
int (*action_proc_table[])() = {
    /*   0 */ act_end, act_is_recieve_msg, act_move_wait, act_anm_set, act_wait,
    /*   5 */ act_set_pos, act_jr, act_add, act_jz, act_set_task,
    /*  10 */ act_get_data, act_send_message, act_wait_message, act_cmp, act_jeq,
    /*  15 */ act_jgt, act_jlt, act_rnd, NULL, act_pushi,
    /*  20 */ act_push, act_apd, act_pop, act_sub, act_mul,
    /*  25 */ act_div, act_jge, act_jle, act_print, act_set_id,
    /*  30 */ act_control, act_set_range, act_jne, act_yeild, act_set_event,
    /*  35 */ act_mv_pause, act_stop, act_start, act_continue, act_kill,
    /*  40 */ act_anm_loop, act_anm_speed, act_anm_wait, act_print_var, act_debug_pause,
    /*  45 */ act_set_height, act_shadow, act_anm_flg_on, act_anm_flg_off, act_act_flg_on,
    /*  50 */ act_act_flg_off, act_get_surface_height, act_recieve_item, act_set_text, NULL,
    /*  55 */ NULL, act_set_data, act_abs, act_atn, act_cos,
    /*  60 */ act_sin, act_sqr, act_tan, act_get_dir_anm, act_copy_reg,
    /*  65 */ act_set_emotion, act_and, act_or, act_eor, act_get_emotion,
    /*  70 */ act_sleep, act_set_gv, act_get_gv, act_set_area_pos, act_return,
    /*  75 */ act_mod, act_player_act, act_create_actor, act_delete_actor, act_player_act_ex,
    /*  80 */ act_player_act_end, act_set_xyz, act_wait_player_act, act_anm_alpha, act_anm_rgb,
    /*  85 */ act_array, act_set_anm_base, act_anm_scale, act_move_xyz, act_not,
    /*  90 */ act_goto_var, NULL, NULL, act_set_anm_light, act_dir_to_deg,
    /*  95 */ act_item, act_save_var, act_load_var, act_anm_pri, act_is_in_actor,
    /* 100 */ act_anm_rot_ex, NULL, act_light_on, act_light_off, act_set_light_color,
    /* 105 */ act_set_light_range, NULL, NULL, NULL, NULL,
    /* 110 */ NULL, NULL, act_move, act_get_actor, NULL,
    /* 115 */ NULL, act_pushf, act_pushs, act_set_room, act_room,
    /* 120 */ act_store, act_load, act_loadi, act_loadf, act_push_reg,
    /* 125 */ act_loads, act_load_global, act_store_global, NULL, act_anm_disp,
    /* 130 */ act_anm_set_timer, act_change_task, NULL, act_e_rnd, act_seed,
    /* 135 */ act_set_voice, act_anm_rot, act_jrnw, act_disp_font, act_get_distance,
    /* 140 */ act_set_disp_wd, act_flg_on, act_flg_off, act_is_flg_on, act_effect_on,
    /* 145 */ act_wait_disp_font, act_menu_dialog, act_set_offset, act_set_camera, act_set_cam_target,
    /* 150 */ act_reset_camera, act_reset_cam_target, act_get_emo_flg, act_effect_off, act_set_player,
    /* 155 */ act_fade_out, act_fade_in, act_clear_post, act_push_action, act_pop_action,
    /* 160 */ act_kj_call, act_sd_call, act_turn, act_talk, act_wait_talk,
    /* 165 */ act_clr_event, act_break_msg, act_set_se_data, act_set_item, act_cmp_gt,
    /* 170 */ act_cmp_ge, act_cmp_eq, act_cmp_ne, act_cmp_le, act_cmp_lt,
    /* 175 */ act_jf, act_jt, NULL, act_get_surface_height_by_pos, act_get_height_by_pos,
    /* 180 */ act_set_item_no_eff, act_item_check, act_get_item_info, act_use_item, act_read_se_data,
    /* 185 */ act_release_se_data, NULL, act_freeze_world, act_submit, act_trace_linear,
    /* 190 */ act_me_x, act_me_y, act_me_z, act_p_x, act_p_y,
    /* 195 */ act_p_z, act_dist_to_pos, act_set_freeze_no, act_change_player, NULL,
    /* 200 */ act_name_entry, act_set_disp_font_color, act_set_disp_font_scale, act_get_mcard, act_check_mcard,
    /* 205 */ act_pad_off, act_send_item, act_wait_tex_read
};
