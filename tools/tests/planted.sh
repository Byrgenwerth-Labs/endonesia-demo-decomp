#!/bin/bash
# planted.sh -- plant mistakes in a copy of this project, and see whether tools/rules.c and tools/compare.py report them. Run it in WSL; tools/selftest.sh does.
#
# The examples of tools/tests/rules can't show everything: they are code of another game, which wasn't optimised. This is about assembly, the places of
# config/proposed.csv and config/accepted.csv, the macros and registers that only some functions may use, `volatile`, the order of the functions, addresses in two halves, and Japanese texts.
# Each case changes one thing in the copy, runs one tool, looks for one message, and puts everything back.
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
EXE=$(sed -n 's/.*"exe": *"\([^"]*\)".*/\1/p' "$ROOT/config/game.json")
[ -f "$ROOT/orig/$EXE" ] || { echo "planted.sh: no $EXE in orig/"; exit 2; }
T=$(mktemp -d /tmp/gg-planted.XXXXXX) || exit 2
trap 'rm -rf "$T"' EXIT
mkdir -p "$T/orig" "$T/build/bin" "$T/kept" && cp -r "$ROOT/config" "$ROOT/include" "$ROOT/src" "$ROOT/tools" "$T/" && cp "$ROOT/orig/$EXE" "$T/orig/" &&
    { [ ! -d "$ROOT/build/obj" ] || cp -r "$ROOT/build/obj" "$T/build/"; } && make -s -j 8 -C "$T/tools" 2>/dev/null || exit 2
cd "$T" || exit 2
FONT=lib/disp_font.c TASK=lib/task.c MENU=src/letter_menu.c INLINE=disp/inline.h
PROPOSED=config/proposed.csv ACCEPTED=config/accepted.csv
bad=0 cases=0

# expect NAME PATTERN COMMAND...: the output of COMMAND must have a line that fits PATTERN, or with "none PATTERN" must not have one
expect() {
    local name=$1 want=$2 out no=; shift 2
    [ "$want" != "${want#none }" ] && no=1 && want=${want#none }
    out=$("$@" 2>&1); cases=$((cases + 1))
    if grep -q -- "$want" <<< "$out"; then found=1; else found=; fi
    if [ "$found" = "$no" ]; then
        bad=$((bad + 1)); echo "FAILED: $name: ${no:+not }wanted: $want"; grep '\[match\]\|CONSTANTS\|rror\|not in\|needs four' <<< "$out" | head -5 | cut -c1-250
    fi
}
# plant NAME FILE PERL PATTERN COMMAND...: change FILE with a perl expression first; it must change something
plant() {
    local name=$1 f=$2 change=$3; shift 3
    mkdir -p "kept/$(dirname "$f")"; cp "$f" "kept/$f"
    perl -0777 -i -pe "$change" "$f"
    if cmp -s "$f" "kept/$f"; then bad=$((bad + 1)); echo "FAILED: $name: nothing was planted in $f"; else expect "$name" "$@"; fi
    cp "kept/$f" "$f"
}
# upper ADDRESS VALUE: the upper half that the lui at ADDRESS of the original loads, or the number of an addiu
upper() {
    python3 - "orig/$EXE" "$1" "$2" <<'END'
import struct, sys
path, address, value = sys.argv[1], int(sys.argv[2], 16), int(sys.argv[3], 16)
with open(path, "r+b") as f:
    d = f.read()
    table, n = struct.unpack_from("<I", d, 28)[0], struct.unpack_from("<H", d, 44)[0]
    for kind, offset, start, _p, size in (struct.unpack_from("<5I", d, table + 32 * i) for i in range(n)):
        if kind == 1 and start <= address < start + size:
            f.seek(address - start + offset)
            f.write(struct.pack("<H", value))
END
}
rules() { build/bin/rules "$@"; }
constants() { python3 tools/compare.py | grep "CONSTANTS.*$1"; }
ASM='static inline void FntInvented(float *p)    \/\/ our name\n{\n    __asm__("lqc2 \$vf1, 0(%0)\\n sqc2 \$vf1, 0(%0)" : : "r"(p));\n}\n\n'

expect "as it is" 'functions: 0 \[match\]' rules $FONT $TASK

echo "assembly"
plant "an invented inline function of a .c file" src/$FONT "s/(?=\/\*\n=+\nFntReset\n)/$ASM/" 'FntInvented: R18 \[match\]' rules $FONT
plant "assembly that C could give" src/$FONT 's/(void FntReset.*?)    num_letter = 0;/$1    num_letter = 0;\n    __asm__("nop");/s' 'FntReset: R18 \[match\]' rules $FONT
plant "the same on the list of proposed places" src/$FONT 's/(void FntReset.*?)    num_letter = 0;/$1    num_letter = 0;\n    __asm__("nop");/s; system q(echo "FntReset,asm,,planted" >> config/proposed.csv)' "FntReset: R18 advisory.*waits for a decision" rules $FONT
sed -i '/planted$/d' $PROPOSED
plant "a function of the header that isn't on a list" $ACCEPTED 's/kkCopyVector,asm[^\n]*\n//' 'kkCopyVector: R18 \[match\]' rules $INLINE
plant "... and one that C can't give" $ACCEPTED 's/kkAddVector,asm[^\n]*\n//' 'kkAddVector: R18 \[match\]' rules $INLINE
expect "the header as it is" 'none R18 \[match\]' rules $INLINE
expect "the header's assembly" '0 pieces with a difference' python3 tools/inline_asm.py
plant "another instruction in the header" src/$INLINE 's/vaddx\.y \$vf6/vaddx.z \$vf6/' 'kkScaleMatrix.*\|1 pieces with a difference' python3 tools/inline_asm.py

echo "code that gives nothing"
plant "an unread local" src/$TASK 's/(void KillAfterAllTask\(TASK \*pTask\)\n\{\n)/$1    int other;\n\n    other = pTask->pri;    \/\/ unused\n/' 'KillAfterAllTask: R17 \[match\] local other' rules $TASK
plant "an empty if" src/$FONT 's/(void FntReset.*?)(    num_letter = 0;\n)/$1    if (num_letter) {\n    }\n$2/s' 'FntReset: R17 \[match\] empty if' rules $FONT
for list in $PROPOSED $ACCEPTED; do
    plant "code behind a return where nothing shows it ($list)" src/$FONT 's/(void FntReset.*?    num_letter = 0;\n)/$1\n    return;    \/\/ the rest is never reached\n\n    pos_x = 0;\n/s; system q(echo "FntReset,return,,planted" >> '$list')' 'FntReset: R17 \[match\].*the same without it' rules $FONT
    sed -i '/planted$/d' $list
    plant "an entry that nothing needs ($list)" $list 's/\z/FntReset,unread,i,planted\n/' "FntReset: R17 \[match\] $list has" rules $FONT
    plant "an entry for a function that the game hasn't got ($list)" $list 's/\z/FntInvented,unread,i,planted\n/' 'needs four fields' rules $FONT
done
plant "an empty macro that isn't on a list" src/$FONT 's/(#include "common\.h"\n)/$1#define NOTHING() while (0) { }\n/; s/(    num_letter = 0;\n)/    NOTHING();\n$1/' 'FntReset: R17 \[match\] a macro that gives an empty loop' rules $FONT
plant "a volatile local" src/$FONT 's/(void FntInit.*?)    int i;/$1    volatile int i;    \/\/ volatile: planted/s' 'FntInit: R17 \[match\] volatile local' rules $FONT

echo "accepted macros, registers and volatile"
FLUSH='s/(void FntFlush\(void\)\n\{\n)(.*?)(\n\}\n)/$1$2\n    '
plant "a transfer's macro in a function that isn't on the list" src/$FONT "${FLUSH}SEND_GIF(pktbuf, 1);\$3/s" 'FntFlush: R17 \[match\] SEND_GIF: only the functions' rules $FONT
plant "a register in such a function" src/$FONT "${FLUSH}*D2_CHCR = 0;\$3/s" 'FntFlush: R17 \[match\] D2_CHCR: only the functions' rules $FONT
plant "sync.p in such a function" src/$FONT "${FLUSH}SYNC_P();\$3/s" 'FntFlush: R17 \[match\] SYNC_P: only the functions' rules $FONT
plant "... which is assembly without an entry, too" src/$FONT "${FLUSH}SYNC_P();\$3/s" 'FntFlush: R18 \[match\]' rules $FONT
plant "a register by its address" src/$FONT "${FLUSH}*(volatile u_int *) 0x1000A000 = 0;\$3/s" 'FntFlush: R17 \[match\] volatile' rules $FONT
plant "a macro of the file's own around the accepted one" src/$FONT 's/(#include "common\.h"\n)/$1#define KICK() SEND_GIF(pktbuf, 1)\n/' 'R17 \[match\] SEND_GIF outside a function' rules $FONT
plant "a volatile variable with a note that isn't on the list" src/$FONT 's/static int num_letter;/static volatile int num_letter;    \/\/ volatile: planted/' 'R17 \[match\] volatile num_letter: config' rules $FONT
plant "an assert in a function that isn't on the list" src/$TASK 's/(\w+ KillTask\([^)]*\)\n\{\n.*?)(\n\}\n)/$1\n    ASSERT(1, 1);$2/s' 'KillTask: R17 \[match\] ASSERT: only the functions' rules $TASK
plant "an entry whose name its function doesn't use" $ACCEPTED 's/\z/FntReset,uses,SEND_GIF,planted\n/' "FntReset: R17 \[match\] $ACCEPTED has SEND_GIF" rules $FONT
plant "an entry that names the file, too" $ACCEPTED 's/\z/lib\/disp_font.c:FntReset,unread,i,planted\n/' "FntReset: R17 \[match\] $ACCEPTED has" rules $FONT
plant "... and the wrong one" $ACCEPTED 's/\z/lib\/task.c:FntReset,unread,i,planted\n/' 'needs four fields' rules $FONT
plant "an accepted assert without its entry" $ACCEPTED 's/SetTask,uses,ASSERT[^\n]*\n//' 'SetTask: R17 \[match\] ASSERT' rules $TASK
# functions that the project may not have yet: whole files of the planted project's own
mkdir -p src/deci2drv
[ ! -f src/disp/emotion.c ] || cp src/disp/emotion.c kept/emotion.c; [ ! -f src/deci2drv/deci2drv.c ] || cp src/deci2drv/deci2drv.c kept/deci2drv.c; [ ! -f src/disp/field.c ] || cp src/disp/field.c kept/field.c
cat > src/disp/emotion.c <<'END'
#include "common.h"

/*
================
kkBackupDrawFrame
================
*/
void kkBackupDrawFrame(void)
{
    QWdata *buf = (QWdata *) 0x70003000;

    buf[0].ul64[0] = SCE_GIF_SET_TAG(4, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_BITBLTBUF((1 - fr) * 0x700, 8, SCE_GS_PSMCT32, 0x1400, 8, SCE_GS_PSMCT32);
    buf[1].ul64[1] = SCE_GS_BITBLTBUF;
    buf[2].ul64[0] = SCE_GS_SET_TRXPOS(0, 0, 0, 0, 0);
    buf[2].ul64[1] = SCE_GS_TRXPOS;
    buf[3].ul64[0] = SCE_GS_SET_TRXREG(512, 224);
    buf[3].ul64[1] = SCE_GS_TRXREG;
    buf[4].ul64[0] = SCE_GS_SET_TRXDIR(2);
    buf[4].ul64[1] = SCE_GS_TRXDIR;
    SEND_GIF((u_int) buf | DMA_SPR, 5);
    sceGsSyncPath(0, 0);
}
END
expect "an accepted macro in its function" 'none R[0-9]* \[match\]' rules disp/emotion.c
expect "... which matches" 'MATCH .*kkBackupDrawFrame' build/bin/match kkBackupDrawFrame
plant "... and not without volatile" include/library.h 's/volatile u_int/u_int/g' 'DIFFERS.*kkBackupDrawFrame' build/bin/match disp/emotion.c
cat > src/disp/field.c <<'END'
#include "common.h"

/*
================
kkCheckAtariRange
================
*/
BOOL kkCheckAtariRange(FIELD_LINE *lp, float *pos)
{
    int mac;

    __asm__("lqc2 $vf1, 0(%1)\n vabs.xyzw $vf1, $vf1\n cfc2 %0, $vi17" : "=r"(mac) : "r"(lp), "r"(pos));
    return mac != 0xF0;
}
END
plant "a stretch of assembly that nobody accepted" $ACCEPTED 's/kkCheckAtariRange,asm[^\n]*\n//' 'kkCheckAtariRange: R18 \[match\].*one by one' rules disp/field.c
cat > src/deci2drv/deci2drv.c <<'END'
#include "common.h"

static volatile OPT opt;    // volatile: planted

/*
================
SendInfo
================
*/
static void SendInfo(int result)
{
    opt.wlen = result;
}
END
expect "an accepted volatile variable" 'none R17 \[match\]' rules deci2drv/deci2drv.c
plant "... but no other one of the file" src/deci2drv/deci2drv.c 's/(static volatile OPT opt;[^\n]*\n)/$1static volatile int other;    \/\/ volatile: planted\n/' 'R17 \[match\] volatile other: config' rules deci2drv/deci2drv.c
for f in disp/emotion.c disp/field.c deci2drv/deci2drv.c; do rm "src/$f"; [ ! -f "kept/${f#*/}" ] || cp "kept/${f#*/}" "src/$f"; done

echo "order, addresses and texts"
plant "two functions in the wrong order" src/$TASK 's/(\/\*\n=+\nStopTask\n.*?\n\}\n)\n(\/\*\n=+\nContinueTask\n.*?\n\}\n)/$2\n$1/s' 'StopTask: R15 .*stands after ContinueTask' rules $TASK
expect "an address in two halves: compare.py" 'MATCH .*FntReset' python3 tools/compare.py
expect "... and match" 'MATCH .*FntReset' build/bin/match FntReset
upper 17BDBA8 195
expect "the upper half of another address: compare.py" 'DIFFERS.*FntReset' python3 tools/compare.py
expect "... and match" 'DIFFERS.*FntReset' build/bin/match FntReset
upper 17BDBA8 196
expect "put back" 'MATCH .*FntReset' python3 tools/compare.py
echo "a low half in front of its two high halves"
for tool in "python3 tools/compare.py" "build/bin/match SetPlayerEvent"; do expect "as it is: $tool" 'MATCH .*SetPlayerEvent' $tool; done
for half in "1646F14 844" "1646FC8 185" "1646FE4 185"; do
    upper $half
    for tool in "python3 tools/compare.py" "build/bin/match SetPlayerEvent"; do expect "another address at ${half% *}: $tool" 'DIFFERS.*SetPlayerEvent' $tool; done
    case $half in 1646F14*) upper 1646F14 840;; *) upper ${half% *} 184;; esac
done
expect "put back, too" 'MATCH .*SetPlayerEvent' python3 tools/compare.py
echo "a text with the right bytes at the wrong place"
for tool in "python3 tools/compare.py" "build/bin/match kkStartMap"; do
    plant "a text of one letter for a picture that begins with it: $tool" src/disp/menu.c 's/kkLHAPS2Init\(map_tex\)/kkLHAPS2Init("N")/g' 'DIFFERS.*kkStartMap' $tool
done
for tool in "python3 tools/compare.py" "build/bin/match game"; do expect "as it is: $tool" 'MATCH .*src/game.c *game$' $tool; done
upper 192979A 1                                              # behind "mcard saving...\n", where the assembler puts zeros
for tool in "python3 tools/compare.py" "build/bin/match game"; do expect "more behind a text: $tool" 'DIFFERS.*src/game.c *game ' $tool; done
upper 192979A 0
expect "texts as they are" "none $MENU" constants .
plant "a Japanese letter of a text" src/$MENU 's/荒地ゾーン/荒地ゾーソ/' "DECLARE.*zone_name" python3 tools/compare.py
plant "... and match" src/$MENU 's/荒地ゾーン/荒地ゾーソ/' "DECLARE.*zone_name" build/bin/match $MENU
plant "a letter in the text of an assert" src/$TASK 's/ASSERT\(p_new != NULL/ASSERT(p_new != 0/' "DIFFERS.*SetTask " python3 tools/compare.py
plant "another line in an assert" src/$TASK 's/NULL, 95\)/NULL, 96)/' "DIFFERS.*SetTask " python3 tools/compare.py
echo "$cases planted cases, $bad not as expected"
[ $bad = 0 ]
