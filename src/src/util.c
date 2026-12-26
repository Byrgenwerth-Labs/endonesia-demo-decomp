/*
====================================================================================================

    util.c -- what several files use: directions, asking for an actor's data, reading from the disc,
    the registry (values that scripts keep), the texts that actors say, and the scripts' variables

====================================================================================================
*/
#include "common.h"
#include "util.h"

#define SECTOR_SIZE 2048
#define CD_READ_DONE 1                    // _cd_read.attr
#define CD_READ_STOPPED 2

#define TEXT_ROWS 3                       // rows of TEXT.pTex: a new one goes over the oldest
#define TEXT_ROW_SIZE (256 * 24)          // bytes: 512 x 24 pixels of 4 bits
#define TEXT_TEX_SIZE 0x6000              // 4 rows: one more than it needs
#define LETTER_BUFFER 0x70000000          // the scratchpad

int fCdBusy;
static u_int top_sector;                  // where EXO.BIN begins on the disc: all files are in it
static GSTEXINFO gsFontTex;
static sceCdRMode cd_mode;

/*
================
bit_count

The power of two that is large enough for x: 512 gives 9.
================
*/
int bit_count(int x)
{
    int i;

    x = x * 2 - 1;
    for (i = 0; i < 32; i++, x >>= 1) {
        if (x == 0) {
            return i - 1;
        }
    }
    return 0;
}

/*
================
RelocateScript

Makes pointers of the two offsets at the beginning of an actor's file, SCRIPT_HEADER.script and strings.
================
*/
void RelocateScript(u_int data_ptr)
{
    u_int *p = (u_int *) data_ptr;    // our name

    p[0] = data_ptr + p[0];
    p[1] = data_ptr + p[1];
}

/*
================
set_actor_direction
================
*/
void set_actor_direction(ACTOR *pActor, float *v)
{
    float a;

    a = atan2f(v[2], v[0]);
    a += M_PI;
    a /= M_PI / 8;
    pActor->dir_anm = dir_anm_table[(int) a];
    set_anime(pActor->anm, pActor->base_anm + pActor->dir_anm);
}

// the directions of an actor's eight animations
static float anm_to_dir_table[] = {
    M_PI / 2, M_PI * 3 / 4, -M_PI, -M_PI * 3 / 4, -M_PI / 2, -M_PI / 4, 0.0f, M_PI / 4
};

/*
================
anm_to_dir
================
*/
float anm_to_dir(int anm_no)
{
    ASSERT(anm_no < 8, 123);
    return anm_to_dir_table[anm_no];
}

/*
================
ang_to_anm

From degrees.
================
*/
int ang_to_anm(float ang)
{
    int n;

    if (ang < -180.0f) {
        ang = 360.0f - ang;    // BUG: + is meant. -190 gives 550, and stops at the assert below
    } else if (ang > 180.0f) {
        ang -= 360.0f;
    }
    ang /= 22.5f;
    n = ang;
    ASSERT(n >= 0, 138);
    ASSERT(n < 15, 139);
    return dir_anm_table[n];
}

/*
================
GetParent

The first of the actors that have made each other.
================
*/
ACTOR *GetParent(ACTOR *pActor)
{
    if (pActor->parent) {
        pActor = GetParent(pActor->parent);
    }
    return pActor;
}

/*
================
search_actor
================
*/
ACTOR *search_actor(int aid)
{
    ACTOR *pActor;

    if (aid >= 0) {
        return GetActManagerTable(aid);
    }
    pActor = pGameWork->actor_list;
    while (pActor) {
        if (pActor->id == aid) {
            return pActor;
        }
        pActor = pActor->next;
    }
    return NULL;
}

/*
================
get_actor_info

What the scripts may know of an actor, by the number that act_get_data hands over. Angles, scales and speeds are in 1/4096.
================
*/
int get_actor_info(ACTOR *pActor, int info_id)
{
    switch (info_id) {
    case 0:
        return pActor->pos[0];
    case 7:
        return pActor->pos[1];
    case 1:
        return pActor->pos[2];
    case 8:
        if (pActor->anm) {
            return pActor->anm->anim;
        }
        return 0;
    case 12:
        return pActor->anm->timer_add * 4096.0f;
    case 11:
        return pActor->anm->trig_code;
    case 13:
        return pActor->flg;
    case 19:
        return (int) pActor;
    case 33:
        return pGameWork->item_slot[pActor->item_no].no;
    case 34:
        return pActor->dir_anm;
    case 36:
        return pActor->map_id & 0xFF;
    case 38:
        return pActor->range;
    case 39:
        return pActor->apd_no;
    case 37:
        return pActor->area_no;
    case 40:
        return pActor->room_no;
    case 41:
        return pActor->base_anm;
    case 42:
        return pActor->disp_w;
    case 43:
        return pActor->disp_h;
    case 44:
        return pActor->se_dat_no;
    case 45:
        if (pActor->anm) {
            return pActor->anm->timer;
        }
        return 0;
    case 46:
        if (pActor->anm) {
            return pActor->anm->timer_index;
        }
        return 0;
    case 47:
        if (pActor->anm) {
            return pActor->anm->part_nums;
        }
        return 0;
    case 48:
        if (pActor->anm) {
            return pActor->anm->rot[0] * 4096.0f;
        }
        return 0;
    case 49:
        if (pActor->anm) {
            return pActor->anm->rot[1] * 4096.0f;
        }
        return 0;
    case 50:
        if (pActor->anm) {
            return pActor->anm->rot[2] * 4096.0f;
        }
        return 0;
    case 51:
        if (pActor->anm) {
            return pActor->anm->scale[0] * 4096.0f;
        }
        return 0;
    case 52:
        if (pActor->anm) {
            return pActor->anm->scale[1] * 4096.0f;
        }
        return 0;
    case 53:
        if (pActor->anm) {
            return pActor->anm->scale[2] * 4096.0f;
        }
        return 0;
    case 54:
        if (pActor->anm) {
            return pActor->anm->rgba[0];
        }
        return 0;
    case 55:
        if (pActor->anm) {
            return pActor->anm->rgba[1];
        }
        return 0;
    case 56:
        if (pActor->anm) {
            return pActor->anm->rgba[2];
        }
        return 0;
    case 57:
        if (pActor->anm) {
            return pActor->anm->rgba[3];
        }
        return 0;
    case 58:
        if (pActor->anm) {
            return pActor->anm->timer_total;
        }
        return 0;
    case 66:
        if (pActor->flg) {    // BUG: anm is meant, as in all the others
            return pActor->anm->flg;
        }
        return 0;
    }
    return 0;
}

/*
================
GetDistance

On the ground: the heights don't count.
================
*/
int GetDistance(ACTOR *pTarget, ACTOR *pActor)
{
    sceVu0FVECTOR v;
    sceVu0FVECTOR v0;

    sceVu0CopyVector(v0, pTarget->pos);
    v0[0] += pTarget->rx;
    v0[1] = pActor->pos[1];
    v0[2] += pTarget->rz;
    GetVectorDistance(v, pActor->pos, v0);
    return v[0];
}

/*
================
init_cd_read
================
*/
void init_cd_read(void)
{
    sceCdlFILE fp;

    cd_mode.trycount = 0;
    cd_mode.spindlctrl = SCECdSpinNom;
    cd_mode.datapattern = SCECdSecS2048;
    FlushCache(WRITEBACK_DCACHE);
    sceCdSearchFile(&fp, "\\ENDNESIA\\EXO.BIN;1");
    top_sector = fp.lsn;
}

/*
================
cd_read_main

The task that reads one file. Only one can read at a time: the others wait with mode 0.
================
*/
void cd_read_main(TASK *pTask)
{
    _cd_read *w = pTask->work;
    int status;    // our name

    switch (pTask->mode) {
    case 0:
        if (fCdBusy) {
            FntPrint("cd_read:locked\n");
            break;
        }
        fCdBusy = 1;
        pTask->mode = 2;
        break;
    case 1:
        status = sceCdStatus();
        if (status == SCECdStatRead) {
            break;
        }
        pTask->mode++;
        break;
    case 2:
        if (!sceCdRead(top_sector + w->file->offset / SECTOR_SIZE, (w->file->size + SECTOR_SIZE - 1) / SECTOR_SIZE, w->buffer, &cd_mode)) {
            break;
        }
        pTask->mode++;
        break;
    case 3:
        if (sceCdSync(1)) {
            break;
        }
        fCdBusy = 0;
        w->attr = CD_READ_DONE;
        w->size = w->file->size;
        KillTask(pTask);
        return;
    case TASK_MODE_KILL:
        w->task = NULL;
        break;
    }
}

/*
================
cd_read

Starts to read a file, cd_wait tells when it is there. cr has to stay until then.
================
*/
int cd_read(_cd_read *cr, FILE_INFO *fp, char *buffer)
{
    cr->attr = 0;
    cr->file = fp;
    cr->buffer = buffer;
    cr->task = SetTask(sys_task, cd_read_main, cr, 0);
    ASSERT(cr->task!=NULL, 413);
    return 0;
}

/*
================
GetFileSize
================
*/
long GetFileSize(char *name)
{
    int fd;
    long file_size;

    fd = sceOpen(name, SCE_RDONLY);
    file_size = sceLseek(fd, 0, SCE_SEEK_END);
    sceClose(fd);
    return file_size;
}

/*
================
cd_wait

TRUE as long as the file isn't there.
================
*/
int cd_wait(_cd_read *cr)
{
    return cr->attr == 0;
}

/*
================
cd_stop
================
*/
void cd_stop(_cd_read *cr)
{
    if (cr->task) {
        sceCdBreak();
        KillTask(cr->task);
        cr->attr = CD_READ_STOPPED;
        fCdBusy = 0;
    }
}

/*
================
is_in_range

Is pActor near enough to pTarget? The middle of the range is beside pTarget, by rx and rz.
================
*/
int is_in_range(ACTOR *pActor, ACTOR *pTarget)
{
    sceVu0FVECTOR pos;
    sceVu0FVECTOR v0;

    if (pTarget->range == 0) {
        return FALSE;
    }
    sceVu0CopyVector(pos, pTarget->pos);
    pos[0] += pTarget->rx;
    pos[2] += pTarget->rz;
    sceVu0SubVector(v0, pActor->pos, pos);
    if (v0[0] * v0[0] + v0[2] * v0[2] < (float) pTarget->range * (float) pTarget->range) {
        return TRUE;
    }
    return FALSE;
}

/*
================
isAreaOut

Has the camera left the area that is loaded?
================
*/
int isAreaOut(void)
{
    int x;
    int z;

    if (pGameWork->pactPlayer == NULL) {
        return FALSE;
    }
    x = pGameWork->cam.target->pos[0];
    x /= AREA_SIZE;
    z = pGameWork->cam.target->pos[2];
    z /= AREA_SIZE;
    if (pGameWork->area_no != z * AREA_COLUMNS + x) {
        return TRUE;
    }
    return FALSE;
}

/*
================
BinarySearch

Finds an entry of the registry, which is sorted by (index << 32) + key, or gives -1.
================
*/
int BinarySearch(long key, int min, int max)
{
    int i;
    long reg_key;

    i = min + (max - min) / 2;
    reg_key = ((long) pGameWork->registry[i].index << 32) + pGameWork->registry[i].key;
    if (reg_key < key) {
        if (i + 1 > max) {
            return -1;
        }
        i = BinarySearch(key, i + 1, max);
    } else if (reg_key > key) {
        if (i - 1 < min) {
            return -1;
        }
        i = BinarySearch(key, min, i - 1);
    }
    return i;
}

/*
================
GetRegistryValue

A value that a script has kept with act_save_var. Its type is -1 when there is none.
================
*/
VAR GetRegistryValue(long key, long index)
{
    int i;
    VAR v;
    long reg_key;    // our name

    reg_key = (index << 32) + key;
    i = BinarySearch(reg_key, 0, pGameWork->reg_no);
    if (i < 0) {
        v.type = -1;
    } else {
        v.v.i = pGameWork->registry[i].value.i;
        v.type = pGameWork->registry[i].type;
    }
    return v;
}

/*
================
SearchRegistryEntry
================
*/
int SearchRegistryEntry(long key, long index)
{
    long reg_key;    // our name

    reg_key = (index << 32) + key;
    return BinarySearch(reg_key, 0, pGameWork->reg_no);
}

/*
================
GetStrLen

How many letters a row has: spaces, and those of two bytes
================
*/
int GetStrLen(u_char *str)
{
    int len = 0;
    u_int d;

    while (*str != 0 && *str != '\n') {    // BUG: this never ends when the text has another letter of one byte, a digit for example
        d = *str;
        if (d >= 0xA1 && d <= 0xFE) {
            str++;
            if (*str >= 0xA1 && *str <= 0xFE) {
                str++;
                len++;
            }
        } else if (d == ' ') {
            str++;
            len++;
        }
    }
    return len;
}

/*
================
ClearNewLine
================
*/
void ClearNewLine(u_char *buffer)
{
    memset(buffer, 0, TEXT_ROW_SIZE);
}

/*
================
SetFontTexture

Draws the next letter of a text. FALSE: there is none. Without sw it goes on, but doesn't draw. Without layout each row stands in the middle.
================
*/
int SetFontTexture(TEXT *pText, int sw, int layout)
{
    u_char *pTexBuf;
    u_short sjis;
    int nStrLen;

    pTexBuf = pText->pCursor;
    switch (*pText->str) {
    case 0:
        pText->timer = 0;
        return FALSE;
    case '\n':
        pText->row++;
        pText->pCursor = (u_char *) pText->anm[0]->bmp->addr + pText->row % TEXT_ROWS * TEXT_ROW_SIZE;
        pText->str++;
        pText->mode = TEXT_NEW_ROW;
        pText->timer = pText->text_spd;
        break;
    default:
        if (pText->mode == TEXT_NEW_ROW) {
            ClearNewLine(pTexBuf);
            pText->mode = TEXT_WRITE;
            if (!layout) {
                nStrLen = GetStrLen(pText->str);
                pText->pCursor = pTexBuf - (nStrLen * 5 - 128);
                if (pText->width < nStrLen * 20) {
                    pText->width = nStrLen * 20;
                }
            }
        }

        sjis = *pText->str;
        pText->str++;
        if (sjis == ' ') {
            pText->pCursor += 5;
        } else {
            sjis <<= 8;
            sjis |= *pText->str;
            pText->str++;
            if (sjis == 0xA1A1) {    // a space, too
                pText->pCursor += 5;
            } else {
                if (sw) {
                    GetFont((char *) LETTER_BUFFER, sjis);
                    PutFont(pText->pCursor, (u_char *) LETTER_BUFFER);
                }
                pText->pCursor += 10;
            }
        }
        pText->timer = pText->text_spd;
        break;
    }
    return TRUE;
}

/*
================
SetFontTextureEx

SetFontTexture, but the space of two bytes is as wide as a letter.
================
*/
int SetFontTextureEx(TEXT *pText, int sw, int layout)
{
    u_char *pTexBuf;
    u_short sjis;
    int nStrLen;

    pTexBuf = pText->pCursor;
    switch (*pText->str) {
    case 0:
        pText->timer = 0;
        return FALSE;
    case '\n':
        pText->row++;
        pText->pCursor = (u_char *) pText->anm[0]->bmp->addr + pText->row % TEXT_ROWS * TEXT_ROW_SIZE;
        pText->str++;
        pText->mode = TEXT_NEW_ROW;
        pText->timer = pText->text_spd;
        break;
    default:
        if (pText->mode == TEXT_NEW_ROW) {
            ClearNewLine(pTexBuf);
            pText->mode = TEXT_WRITE;
            if (!layout) {
                nStrLen = GetStrLen(pText->str);
                pText->pCursor = pTexBuf - (nStrLen * 5 - 128);
                if (pText->width < nStrLen * 20) {
                    pText->width = nStrLen * 20;
                }
            }
        }

        sjis = *pText->str;
        pText->str++;
        if (sjis == ' ') {
            pText->pCursor += 5;
        } else {
            sjis <<= 8;
            sjis |= *pText->str;
            pText->str++;
            if (sw) {
                GetFont((char *) LETTER_BUFFER, sjis);
                PutFont(pText->pCursor, (u_char *) LETTER_BUFFER);
            }
            pText->pCursor += 10;
        }
        pText->timer = pText->text_spd;
        break;
    }
    return TRUE;
}

/*
================
GetColumns
================
*/
int GetColumns(char *str)
{
    int columns = 0;

    while (*str != 0 && *str != '\n') {
        str++;
        columns++;
    }
    return columns;
}

/*
================
GetRows
================
*/
int GetRows(u_char *str)
{
    int rows = 0;

    while (*str) {
        if (*str == '\n') {
            rows++;
        }
        str++;
    }
    return rows + 1;
}

/*
================
InitText

Makes the picture for a text of an actor, and its three animations: one for each row of the picture.
================
*/
void InitText(TEXT *pText, u_char *str)
{
    int i;

    pText->timer = 0;
    pText->mode = TEXT_NEW_ROW;
    pText->row = 0;
    pText->str = str;
    pText->width = 0;

    pText->apd = apd_kanji;
    SendImage(&gsFontTex, &pText->apd.texture_info, 0);
    pText->apd.texture_info.packet = make_apd_packet(&pText->apd.texture_info, &gsFontTex);

    pText->pTex = debug_malloc(TEXT_TEX_SIZE);
    ASSERT(pText->pTex != NULL, 903);
    memset(pText->pTex, 0, TEXT_TEX_SIZE);

    for (i = 0; i < TEXT_ROWS; i++) {
        pText->anm[i] = create_anime(&pText->apd, 0);
        pText->anm[i]->bmp->addr = (u_int *) pText->pTex;
        set_anime(pText->anm[i], i);
        pText->anm[i]->flg |= APD_NO_FOG | APD_NO_SHADOW | APD_LOOP;
    }
    pText->pCursor = pText->pTex;
}

/*
================
SetFontClut

Sets the 16 colours of the kanji font. The first one stays transparent.
================
*/
void SetFontClut(void *clut)
{
    memcpy(font2424_tex, clut, 64);
    font2424_tex[0] = 0;
}

/*
================
DeleteText
================
*/
void DeleteText(TEXT *pText)
{
    int i;

    debug_free(pText->pTex);
    for (i = 0; i < TEXT_ROWS; i++) {
        delete_anime(pText->anm[i]);
    }
    debug_free(pText->apd.texture_info.packet);
}

/*
================
SetGV

A global variable of the actors' scripts.
================
*/
void SetGV(int gv_no, int value)
{
    VAR v;

    v.v.i = value;
    v.type = VAR_INT;
    pGameWork->var_array[gv_no] = v;
}

/*
================
GetGV
================
*/
VAR GetGV(int gv_no)
{
    VAR v;

    v = pGameWork->var_array[gv_no];
    return v;
}

/*
================
SetCameraPos

The camera follows the player.
================
*/
void SetCameraPos(void)
{
    if (pGameWork->flg & GAME_CAMERA_FREE) {
        return;
    }
    pGameWork->cam.body->pos[0] = pGameWork->pactPlayer->pos[0];
    pGameWork->cam.body->pos[1] = -2200.0f;
    pGameWork->cam.body->pos[2] = pGameWork->pactPlayer->pos[2] + 4000.0f;
    sceVu0CopyVector(pGameWork->cam.target->pos, pGameWork->pactPlayer->pos);
    pGameWork->cam.target->pos[1] -= 50.0f;
}
