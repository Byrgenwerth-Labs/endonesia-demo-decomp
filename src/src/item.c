// item.c -- the 32 places for items that the player carries, GAME_WORK.item_slot

#include "common.h"

#define ITEM_SLOT_MAX 32
#define ITEM_TROPHY 2                     // ITEM.kind: 1 is a map or a lamp, everything else has 0

/*
================
SendItemInRange

Offers the item in a place to the first actor that takes one. The actor decides with its script: act_recieve_item.
================
*/
int SendItemInRange(ACTOR *pActor, int slot_no)
{
    ACTOR *pTarget;

    for (pTarget = pGameWork->actor_list; pTarget; pTarget = pTarget->next) {
        if ((pTarget->flg & ACTOR_IN_RANGE) && (pTarget->flg & ACTOR_TAKES_ITEM)) {
            pTarget->item_no = slot_no;
            send_message(pTarget, 0, MSG_ITEM_OFFERED);
            return TRUE;
        }
    }
    return FALSE;
}

/*
================
UseItem

Uses the item that the menu has chosen: an actor nearby gets it, or the scripts learn of it by their global variables.
================
*/
int UseItem(void)
{
    ITEM *item_info;

    if (pGameWork->item_slot[kk_menu.num].no == ITEM_NONE) {
        return 0;
    }
    item_info = &item_table[pGameWork->item_slot[kk_menu.num].no];
    if (SendItemInRange(pGameWork->pactPlayer, kk_menu.num)) {
        return 0;
    }
    if (item_info->kind == ITEM_TROPHY) {
        SetGV(GV_TROPHY, pGameWork->item_slot[kk_menu.num].no);
    }
    SetGV(GV_ITEM_CHOSEN, pGameWork->item_slot[kk_menu.num].no);
    SetGV(GV_ITEM_PLACE, kk_menu.num);
    return 0;
}

/*
================
DropItem
================
*/
int DropItem(void)
{
    ACTOR *pActor;    // our name

    if (pGameWork->item_slot[kk_menu.num].no == ITEM_NONE) {
        return 0;
    }
    SetGV(GV_ITEM_DROPPED, pGameWork->item_slot[kk_menu.num].no);
    SetGV(GV_ITEM_CHOSEN, -1);
    SetGV(GV_ITEM_PLACE, kk_menu.num);
    pActor = search_actor(item_table[pGameWork->item_slot[kk_menu.num].no].id);
    send_message(pActor, 0, MSG_ITEM_DROPPED);
    pGameWork->item_slot[kk_menu.num].no = ITEM_NONE;
    return 0;
}

/*
================
SetItem

Puts an item into the first free place. FALSE: there is none.
================
*/
BOOL SetItem(int no)
{
    int i;

    for (i = 0; i < ITEM_SLOT_MAX; i++) {
        if (pGameWork->item_slot[i].no == ITEM_NONE) {
            pGameWork->item_slot[i].no = no;
            return TRUE;
        }
    }
    return FALSE;
}

/*
================
GetHoldItemNum
================
*/
int GetHoldItemNum(void)
{
    int num;
    int i;

    num = 0;
    for (i = 0; i < ITEM_SLOT_MAX; i++) {
        if (pGameWork->item_slot[i].no != ITEM_NONE) {
            num++;
        }
    }
    return num;
}
