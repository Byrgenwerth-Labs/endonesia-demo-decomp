/*
====================================================================================================

    task.c -- the list of tasks that main() runs once for every picture

    A task is a function with a pointer to its own data. The list is sorted by priority, the
    lowest number first. The first entry, the root, has no function.

====================================================================================================
*/
#include "common.h"

#define TASK_RUN 1                // TASK.status
#define TASK_STOP 2

/*
================
InitTask

Makes the root of a list. Nothing uses the memory that main() hands over.
================
*/
TASK *InitTask(void *task_work)
{
    TASK *task_list;

    task_list = malloc(sizeof(TASK));
    ASSERT(task_list != NULL, 31);
    memset(task_list, 0, sizeof(TASK));
    task_list->func = NULL;
    task_list->next = NULL;
    task_list->prev = NULL;
    return task_list;
}

/*
================
GetTaskTableEntry

A remainder: nothing calls it.
================
*/
static TASK *GetTaskTableEntry(void)
{
    return NULL;
}

/*
================
SetTask

Puts a new task behind those of the same or a lower priority number, and calls it for the first time, with the mode 0.
================
*/
TASK *SetTask(TASK *root_task, void *func, void *work, int pri)
{
    TASK *p_task;
    TASK *p_prev = NULL;
    TASK *p_new;

    p_task = root_task;
    while (p_task) {
        if (p_task->pri > pri) {
            break;
        }
        p_prev = p_task;
        p_task = p_task->next;
    }

    p_new = malloc(sizeof(TASK));
    ASSERT(p_new != NULL, 95);
    p_new->func = func;
    p_new->next = NULL;
    p_new->work = work;
    p_new->mode = 0;
    p_new->status = TASK_RUN;
    p_new->pri = pri;

    p_new->prev = p_prev;
    p_prev->next = p_new;
    if (p_task) {
        p_new->next = p_task;
        p_task->prev = p_new;
    }
    p_new->func(p_new);
    return p_new;
}

/*
================
KillTask
================
*/
int KillTask(TASK *p_deltask)
{
    if (p_deltask == NULL) {
        return FALSE;
    }
    p_deltask->mode = TASK_MODE_KILL;
    if (p_deltask->func) {
        p_deltask->func(p_deltask);
    }
    if (p_deltask->prev) {
        p_deltask->prev->next = p_deltask->next;
    }
    if (p_deltask->next) {
        p_deltask->next->prev = p_deltask->prev;
    }
    free(p_deltask);
    return TRUE;
}

/*
================
KillTaskByPri

Reads the next task from the one that KillTask has just freed.
================
*/
void KillTaskByPri(TASK *root_task, int pri)
{
    TASK *p_task;

    for (p_task = root_task; p_task; p_task = p_task->next) {
        if (p_task->pri == pri) {
            KillTask(p_task);
        }
    }
}

/*
================
ExecTask
================
*/
void ExecTask(TASK *p_task)
{
    while (p_task) {
        if (p_task->status == TASK_RUN) {
            if (p_task->func) {
                p_task->func(p_task);
            }
        }
        p_task = p_task->next;
    }
}

/*
================
ChangeTaskFunc
================
*/
void *ChangeTaskFunc(TASK *p_task, void *func)
{
    void *old_func = p_task->func;

    p_task->func = func;
    return old_func;
}

/*
================
isTaskBusy
================
*/
int isTaskBusy(TASK *p_task)
{
    return p_task != NULL;
}

/*
================
KillAllTask

Goes to the end of the list and kills from there to the front.
================
*/
void KillAllTask(TASK *task_list)
{
    TASK *p_task;
    TASK *p_prev;

    p_prev = NULL;
    p_task = task_list;
    while (1) {
        if (p_task == NULL) {
            break;
        }
        p_prev = p_task;
        p_task = p_task->next;
    }

    p_task = p_prev;
    while (1) {
        if (p_task == NULL) {
            break;
        }
        p_prev = p_task->prev;
        KillTask(p_task);
        p_task = p_prev;
    }
    task_list = NULL;    // nothing reads it. guess: something stood here that names task_list once more, and this is the plainest
}

/*
================
KillAfterAllTask

Ends the list in front of pTask, and kills it and all that follow.
================
*/
void KillAfterAllTask(TASK *pTask)
{
    pTask->prev->next = NULL;
    while (pTask) {
        KillTask(pTask);
        pTask = pTask->next;
    }
}

/*
================
SleepAllTask
================
*/
void SleepAllTask(TASK *task_list)
{
    TASK *p_task = task_list;

    while (p_task) {
        p_task->status = TASK_STOP;
        p_task = p_task->next;
    }
}

/*
================
WakeUpAllTask
================
*/
void WakeUpAllTask(TASK *task_list)
{
    TASK *p_task = task_list;

    while (p_task) {
        p_task->status = TASK_RUN;
        p_task = p_task->next;
    }
}

/*
================
StopTask
================
*/
void StopTask(TASK *p_task)
{
    p_task->status = TASK_STOP;
}

/*
================
ContinueTask
================
*/
void ContinueTask(TASK *p_task)
{
    p_task->status = TASK_RUN;
}
