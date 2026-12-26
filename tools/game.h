// game.h -- what is particular to this game, for the C tools. tools/stabs.py has the same for the Python scripts: change both.
// Its name and its executable stand in config/game.json.

#ifndef HH_GAME_H
#define HH_GAME_H

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GAME_OLDER "the older build"    // what the comments at the places of config/older-tests.csv would call it. There is none so far

// The number of $f0 in the debug records: RestoreMasterEmotion has emo0 in 58, and its code in $f20
#define GAME_FIRST_FLOAT 38

// The encoding of the game's texts, as iconv calls it. src/ is UTF-8; config/toolchain.json ("encoding") has Python's name for the same
#define GAME_ENCODING "EUC-JP"

// The bytes of the character at s
static __attribute__((unused)) int game_character(const unsigned char *s)
{
    return s[0] == 0x8F && s[1] >= 0xA1 && s[2] >= 0xA1 ? 3 : (s[0] == 0x8E || s[0] >= 0xA1) && s[1] >= 0xA1 ? 2 : 1;
}

// The function behind the game's assert macro. It has none
#define GAME_ASSERT ""

// The alignment of a type that has one of its own, or 0. No record says so: tools/extract.py (ALIGNED) has the evidence.
static __attribute__((unused)) int game_alignment(const char *type)
{
    return !strcmp(type, "sceVu0FVECTOR") || !strcmp(type, "sceVu0IVECTOR") || !strcmp(type, "sceVu0FMATRIX") || !strcmp(type, "KK_FIELD_TEX") ? 16 : 0;
}

// The header that a file includes in place of common.h because of a type in its debug info, or NULL
static __attribute__((unused)) const char *game_header(const char *file, const char *type)
{
    (void) file;
    (void) type;
    return NULL;
}

// A variable that one file defines as raw memory and others use as a structure: the type those others give it, or NULL
static __attribute__((unused)) const char *game_view(const char *file, const char *variable)
{
    (void) file;
    (void) variable;
    return NULL;
}

// The type that a `void *` of the game points to in this file, or NULL
static __attribute__((unused)) const char *game_pointee(const char *file, const char *expression)
{
    (void) file;
    (void) expression;
    return NULL;
}

// Expressions for which include/library.h has a macro of ours: {what a draft would say, the macro}, the longest first
static __attribute__((unused)) const char *const game_phrase[][2] = {
    {NULL, NULL}
};

// The folder of the game on the disk of the original. src/ is this folder
#define GAME_TOP "/game/exo/pp2/"

// Where a source file of the debug records stands under src/, or NULL when it isn't part of this project. Everything was compiled in the folder of
// its kind, so a file is named relative to that: ../disp/core.c in /game/exo/pp2/src/ is disp/core.c.
//
// Not part of it: Sony's libraries, newlib and the compiler's own, which have other folders (README.md).
static __attribute__((unused)) const char *game_source(const char *folder, const char *src)
{
    char *p = malloc(strlen(folder) + strlen(src) + 2), *part[64], *out;
    size_t top = strlen(GAME_TOP), last = strlen(src);
    int n = 0;
    if (!p || last < 3 || (strcmp(src + last - 2, ".c") && strcmp(src + last - 2, ".h"))) {
        return NULL;
    }
    sprintf(p, "%s%s", src[0] == '/' ? "" : folder, src);
    out = calloc(strlen(p) + 2, 1);
    for (char *q = strtok(p, "/"); q && n < 64; q = strtok(NULL, "/")) {
        if (!strcmp(q, "..") && n) {
            n--;
        } else if (strcmp(q, ".")) {
            part[n++] = q;
        }
    }
    for (int i = 0; out && i < n; i++) {
        strcat(strcat(out, "/"), part[i]);
    }
    return out && !strncmp(out, GAME_TOP, top) ? out + top : NULL;
}

// The same, but a file that isn't part of the project keeps the name it has in the records
static __attribute__((unused)) const char *file_name(const char *folder, const char *src)
{
    const char *own = game_source(folder, src);
    return own ? own : src;
}

#endif
