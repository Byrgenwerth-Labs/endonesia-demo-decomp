// print_format (src/act_func.c, 608 bytes): the original's 152 instructions are right, but ours has four `nop` more in front of the jump back behind strtok (+1c8)
//
// They are the assembler's (tools/nops.py has its rule): the block of its memory in which the jump's label stands is too long.
// The code is the original's 608 bytes when a block ends in front of one of the four lines `move $6,$2`, `move $4,$17`, `$L530:`, `$L529:`
// (42 lines tried). No C statement ends a block there without changing the code, so it would be the end of a piece of memory, which
// depends on everything in front in the file and on the machine that built the game. But no size of these pieces is right for kkFinalDayEffect, too.
// With an assembler that counts from the label both match: NOTES.md, "The open functions". Measured with all open functions of the file in their places:
//   - labels of debug lines and blocks have no effect: without them, and with 3,239 where the original's records have lines and blocks,
//     the whole file's code is the same as with ours
//   - 0 to 1010 instructions more in front of the function: right with 318, 320 and 321 only. The ends come back every 998 instructions
//   - with memory in pieces of 4072 bytes in place of today's 4064: right with 339, 341 and 342 only
//   - the assemblers of 991111a and 991111b (a Windows program) write the four nops, too
// So it isn't shown that this source is the original's. 17 other forms of it have the four nops as well.
/*
================
print_format

Puts values into a text, which goes to w_buff:

    %d    a number, in wide digits
    %s    another text of the script
    %n    the name that the player has chosen
    %i    the name of an item

Every other letter behind % vanishes with it. Returns how many bytes it has read, and a %d counts as one.
================
*/
static int print_format(char *str, VAR *param_list, ACTOR *pActor)
{
    int letter;
    char *dst;
    char *p;

    letter = 0;
    dst = w_buff;
    while (*str) {
        if (*str == '%') {
            str++;
            switch (*str) {
            case 'd':
            case 'D':
                sprintf(param, "%d", param_list->v.i);
                p = param;
                while (*p) {
                    int d;

                    d = *p - '0';
                    *dst++ = digit[d * 2];
                    *dst++ = digit[d * 2 + 1];
                    p++;
                }
                param_list++;
                break;
            case 's':
            case 'S':
                sprintf(param, "%s", GetString(pActor->data, param_list->v.i));
                strcpy(dst, param);
                dst += strlen(param);
                param_list++;
                break;
            case 'n':
            case 'N':
                sprintf(param, "%s", pGameWork->name);
                strtok(param, "\n");
                strcpy(dst, param);
                dst += strlen(param);
                break;
            case 'i':
            case 'I':
                sprintf(param, "%s", item_table[param_list->v.i].name);
                strcpy(dst, param);
                dst += strlen(param);
                param_list++;
                break;
            }
            str++;
            letter++;
        } else {
            *dst++ = *str++;
            letter++;
        }
    }
    *dst = '\0';
    return letter;
}
