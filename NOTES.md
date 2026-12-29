# What is known about this game

The demo of Endonesia on the disc "PurePure Volume 1", PlayStation 2, Japan, `SLPS_123.45`. The original's folder is `/game/exo/pp2/` in its records, and `src/` stands for it: `src/src/main.c` is `/game/exo/pp2/src/main.c`.

## State

`python tools/compare.py` and `build/bin/rules` say what matches. All of it is done but for two functions ("The open functions" below), and so are the eleven files that have only variables.

## What the executable holds

`.text` has 1,747 KB, and four fifths of it are no code:

| part of `.text` | KB |
|---|---|
| `font2424_tex.s`, the picture of the kanji font | 1,272 |
| the game's C with debug info | 310 |
| the game's functions in the three C++ files without it | 14 |
| Sony's libraries | 57 |
| newlib | 53 |
| libgcc and the C++ runtime | 30 |

The rest is what lies between them. `.vutext` (352 KB) has about 12 KB of programs for the vector units and their data, which are in `vu/`, and four pictures, which `vu/` only names.

**What counts:** 917 functions, 317,652 bytes, in 43 C files; 11 more files have only variables. 11 of the functions are assembly from the first to the last line (`config/original_asm.csv`, form 2 below) and are counted apart: 906 functions, 315,428 bytes are the measure.

**The game's own, not counted, in `named/`:** `kjsys/kj_sys.cc` (24 functions, 3,560 bytes), `kj_0.cc` (71: 6,480) and `kj_1.cc` (54: 4,392), together 149 functions and 14,432 bytes, listed in `config/not_counted.csv`. They are C++ and were compiled without debug info: there are the functions' names, but no types, parameters, locals or lines,
so nothing would tell a good reconstruction from a guess. They work out the characters' feelings; `kj_calc.c` and the tables `kj_dat.c` and `kj_sdat.c`, which belong to them, have debug info and count.

**Relatives:** none. A comparison with the functions of other PS2 programs that have symbols found no game nearer than 1.2 %. Of the 917 names seven other decompiled games share only general ones: main, init, init_work, search, send_message, FntPrint, each with other code.
So no sample of Sony's (film player, memory card) is in the game under a known name. `disp/lhaps2.c` unpacks LHA files and may come from public source: a guess from its names.

## How the game is made

- **Tasks** (`lib/task.c`): the program is a list of tasks, each a function that is called once a picture; `TASK.mode` is its step, and 9999 its last call, for freeing what it has. `src/main.c` starts them, `src/game.c` is the game itself.
- **Actors and scripts** (`src/actor.c`, `src/act_func.c`): everybody and everything in the world is an actor, moved by scripts in a language of the game's own. An instruction has a number, its length in words and the count of its values on the stack; `action_proc_table` has a function for each. It returns how many words to go on, or 0 to be called again.
  Fractions are ints in 1/4096. Actors send each other messages, and a script can sleep until one comes. An actor's number -1 is nobody, -2 the system, -3 all, -4 the actor itself, -5 its parent.
- **The clock** (`GAME_WORK.clock`): 30 is a minute, 1,800 an hour, 43,200 a day.
- **The world** (`disp/field.c`): 12 areas of 4096 x 4096 in a row, each of 64 x 64 squares with a height, a texture and water. Four of them are in memory at a time.
- **Drawing** (`disp/`): people and things are flat pictures of several parts (APD_WORK) in a world with depth. Packets are made in the scratchpad at 0x70000000 and sent from there. `disp/kohji.c` has the pictures and the camera, `test.c` draws them, `particle.c` has 31 kinds of particles, `effect.c` light, weather and changes of the whole picture.
- **Feelings** (`kjsys/`, `disp/emotion.c`): hunger, tiredness and others of the player, which grow with the time. Most of it is C++ without debug info and stands in `named/kjsys/`.
- **Sound** (`sound/ee/`): `SD_Call(sender, code, ...)` asks for everything. Bits 16 to 23 of the code are the number of values, bits 8 to 11 the part: effects, music, voices, recordings, files.
- **Left over in the demo:** a menu for the programmers (actor_debug), the pause, saving and loading from game() and the memory card's questions in title(). Nothing leads to them.

## The compiler

Sony's `ee-gcc2.9-991111-01` with its own assembler. Everything has `-g -G8 -fno-common`; the other options differ by folder:

| folder | options | what decides |
|---|---|---|
| `src/`, `disp/`, `lib/` | `-O2 -fshort-double -fno-strict-aliasing` | the debug info gives `double` 4 bytes; SetTask, SetCameraPos, SetTextPos and send_message match only without strict aliasing |
| `sound/ee/` | `-O2` | `double` has 8 bytes; Emo_Init, Emo_Reset and SD_Mms_Play match only with strict aliasing |
| `kjsys/` | `-O2` | `double` has 8 bytes (Calc_Type_0 and Calc_Type_1 are full of calls of dpmul and litodp; with `-fshort-double` 114 of 97 and 205 of 176 instructions differ). Aliasing: both functions match with and without; `-fno-strict-aliasing` isn't set, because nothing asks for it |
| `deci2drv/` | `-O0` | InitDeci2drv matches; every local has its place on the stack |

- **The version:** 53 functions of `src/`, `disp/` and `lib/`, only the compiler changed:

  | compiler | match |
  |---|---|
  | **Sony 2.9-991111-01** (its build `-dtls13010` too) | **47** |
  | Sony 2.9-991111, 2.9-991111a, SN 2.9-991111b | 41 |
  | Sony 2.9-990721 | 31 |
  | SN 2.95.x | 14 to 19 |
  | 2.96 | 8 |

  Two `nop` stand in front of every `div.s`, and of these compilers only 991111-01 writes them. The debug info gives int's range with 24 octal digits, as Sony's do; SN's have 44.
- **The assembler:** those of 991111-01, 991111a and SN's 991111b give the same. 991111 and 990721 write a `nop` in front of `cvt.s.w` that the original doesn't have, and lose 7.
- **Other options** give fewer matches: `-O0` 0, `-O1` 7, `-Os` 32, `-G0` 27, `-ffast-math` 43, `-fno-gcse` 43. `-fno-common` changes no code; the globals without a value stand in `.data` among the others. `-G8`: variables of up to 8 bytes stand in `.sdata` and `.sbss`.
- **Folders:** the files of `disp/` and `lib/` were compiled in `src/`, because `__FILE__` is `"../disp/effect.c"` in their asserts; those of `src/` have `"game.c"`. `tools/cc.sh` does the same.

## Texts

The game's texts are EUC-JP (4,571 runs of them; 419 clear cases against 2 that could be Shift-JIS). The source is UTF-8, and `tools/cc.sh` converts it for the compiler (`encoding` in `config/toolchain.json`). Tested with all 4,571 runs, with half-width katakana, a backslash behind a kanji and the signs that converters differ in (〜 − ‖ ￥): Python and
iconv give the same bytes, and those of the original. In EUC-JP no second byte is a backslash, so nothing has to be escaped. Japanese comments compile.
One text is Shift-JIS, because the memory card's browser wants it so: the title in `src/mcard.c`, エキゾチカ ("Exotica"). It has to stand as `"\203G\203L\203]\203`\203J"`, with a comment; `draft` writes it like that.
A wrong letter in `src/letter_menu.c` is reported by `match` and `compare.py`.

Several files of `sound/ee/` have texts with the control characters of a terminal, `"\e[36m"`; the pseudo C and `texts.py` show them as `\e`.

## Types

All 2,143 checks of sizes and offsets pass (`python tools/build.py --types`). Three things aren't as the records have them:

- `struct memblock` (`src/memory.c`) has 17 bytes and an int at offset 6 and 10: it was declared without alignment, and `types.h` gives it `__attribute__((packed))` (the table PACKED in `tools/extract.py`). otkFree and otkMalloc match with it.
- `KK_FIELD_TEX`, a texture of the field, is aligned to 16, which no record says (ALIGNED in `tools/extract.py`). kkGetFieldTexBank works its address out in two steps, and 28 of its 43 instructions differ without the alignment.
- `struct exception` and `__dmath` of the C library's math.h are left out: they have a `double` of 4 bytes next to parts for one of 8. Nothing in the game uses them.

## Pictures in the source

`icon_data` (89,712 bytes, the save file's icon) and `ascii_font` (16,384 bytes) are pictures. `tools/extract.py` writes them from your executable into `include/icon_data.h` and `include/ascii_font_data.h`, which git leaves out. The kanji font and the four in `.vutext` come from assembly files and aren't part of the source.

## Accepted forms

`config/accepted.csv` has each function with such a form, with lines and addresses; its evidence begins with the number of this table. `rules` reports a function that uses such a name without an entry, an entry whose name isn't used, and any other `volatile` or assembly.
"Places" are places in the executable; a function can stand in several rows.

| # | form | places | functions | bytes |
|---|---|---|---|---|
| 1 | the 23 inline functions of `disp/inline.h` (22) and `src/util.h` (1), which are assembly for vector unit 0 | 231 | 81 | 82,588 |
| 2 | functions whose whole body is one assembly statement: listed in `config/original_asm.csv`, counted apart | 11 | 11 | 2,224 |
| 3 | assembly of a function's own for vector unit 0, each decided by itself | 26 | 18: kkSplineCam, kkSetApdPart, kkMegaDemo, ten in `field.c`, five in `test.c` | 22,272 |
| 4 | SEND_GIF, SEND_VIF1 and SEND_VIF0, macros that start a DMA transfer (names ours) | 124 | 58 | 71,436 |
| 5 | the hardware's registers as `volatile`, by Sony's names. By themselves, outside the macros: | 136 | 22 | 24,416 |
| 6 | SYNC_P and WAIT_DMA (names ours) | 13 | 10 | 11,220 |
| 7 | `static volatile OPT opt` in `deci2drv.c`, and EventHandler's parameter `volatile OPT *opt` | 2 declarations | 4 need them | 1,656 |
| 8 | `ASSERT(e, line)` with the original's line as a number | 40 | 28 | 21,380 |
| 9 | a `case` that is never reached | 1 | SD_Call | 400 |
| 10 | an `if` whose two arms are the same | 1 | Fade (`sd_se.c`) | 204 |
| 11 | a comparison with an expression that is always 0 | 1 | SE_DelLoop_FromAseNo | 72 |
| 12 | `BREAKPOINT()`, a macro of ours for the instruction `break` | 4 | act_player_act_ex, player_action, ExecSaveStep | 5,040 |
| 13 | a value that is read and not used | 1 | act_send_item | 116 |
| 14 | an arm with the same statements as the last `else` | 2 | make_apd_packet, SetApdPacket | 1,660 |
| 15 | `static volatile int apd_sema` in `apd.c` | 1 declaration | StopApdRead, LockApdRead, UnlockApdRead, InitApdSema need it | 76 |
| 16 | a value that is set again before anything reads it | 1 | FadeOut | 920 |
| 17 | a random number that nothing reads | 1 | testtest | 1,324 |
| 18 | a test whose two ways are the same | 1 | game | 3,600 |
| 19 | a store to all bit-fields of a structure at once, through `int *` | 1 | game | 3,600 |
| 20 | `case TASK_MODE_KILL: break;`, a case that does nothing | 2 | DispTitle, mcard_main | 2,772 |
| 21 | `TEX_LOG2(n)` in `kohji.c`, a macro of ours for an expression that stands four times | 4 | kkSetApdPart | 2,800 |
| 22 | `RANDOM(min, max)`, a macro of ours for a random number within limits | 72 | 24; kkSetSpark needs it | 572 |
| 23 | a block with two static variables that nothing reads | 1 | kkDispEffect | 364 |
| 24 | kkPlaneY and kkVectorAngle, inline functions of `field.c` with assembly for vector unit 0 (names ours) | 7 | kkSetY, kkGetY, kkGetWaterY, kkGetInclination, kkWalkField | 2,744 |
| 25 | `FABS_S(a, b)`, a macro of ours for the instruction `abs.s` | 7 | kkSetY, kkGetY, kkGetWaterY, kkGetNormal, kkGetWaterNormal, kkGetFieldID, kkGetFieldTexBank | 2,428 |
| 26 | a test that never holds | 1 | act_set_event | 356 |
| 27 | a value given to a parameter at the end, which nothing reads | 1 | KillAllTask | 100 |

**1. The headers' inline functions.** The debug info gives each instruction its line in the header, so these were inline functions in the original, and each has one line for its whole body. Their names aren't recorded and are ours. Our 23 functions give the original's instructions at all 231 places (`python tools/inline_asm.py`); a function that calls
them matches (kkSetPartcleStandard, kkSetTexObjST, act_reset_camera, kkSetVu1Env). Even the copy of a vector was assembly: `lq $6, 0(from); sq $6, 0(to)` always goes through register 6, at 81 places, even where the caller has to save something else out of it. C can't ask for a register.

**2. Whole bodies.** All seven functions of `disp/vu0.c`, kkFTOI4Vector2D, kkMakeShadowRect (`test.c`), kkMakeLookAtMatrix and kkMakeRotTarget. Each has one line for all its instructions. They aren't pure assembly files: the compiler moved the parameters out of registers that the statement uses, for example kkVu0PolyTex4UnLit
`178F8E0 move v0,a0`, then `lqc2 vf1,(a1)` to `vcallms 0x210; vnop; sqc2 vf28,(v0)`. As C with one `__asm__` statement kkFTOI4Vector2D matches.

**3. Assembly of a function's own.** Only the instructions that C can't give are assembly; the rest is C, and where a function of `disp/inline.h` fits, it is called. How many lines the text took can be read from the line of the next statement. An example is kkCheckAtariRange (`field.c`, line 1773), which makes four comparisons at once:
`17A8B48 mfc1 v0,f0; qmtc2 v0,vf3; lqc2 vf1,(a0); vitof0; lqc2 vf2,(a1); vsubx.xz; vsubz.yw; vabs; vsubx.xyzw vf0,vf1,vf3x`, five `vnop`, `cfc2 a0,vi17; andi a0,a0,0xF0`, then in C `return mac != 0xF0;`.
"Differ" counts the instructions that differ when C or a function of the header stands in its place.

- **kkSplineCam:** line 539, 1790AE8 to 1790B48: 25 instructions, all but the first four for vector unit 0. They work out the curve of kkSpline2 for three numbers at once, and no function of `disp/inline.h` has this order. The next statement is on line 569.
- **kkSetApdPart:** lines 1448 (1792C18 to 1792C4C) and 1534 (17931A8 to 17931DC): the same 14 instructions, which set the corners of a part. The next statement is 17 lines further both times, so the original has them written out twice.
- **kkMegaDemo:** line 1562, 17A4624 to 17A468C: 28 instructions, a loop over the four corners of a leaf. kkApplyMatrix and kkFTOI4Vector would store between their steps, and the original doesn't. The list of changed registers names `$5`, though the text doesn't use it: without it 28 of 757 instructions differ.
- **kkSetField:** line 860, 17A676C to 17A67A0: 14 instructions that hold three numbers between 0 and 96 at once (with `?:` 110 of 1166 differ).
- **kkGetWaterType, kkGetWaterColor:** lines 1229 (17A7DFC to 17A7E1C) and 1253 (17A7EB8 to 17A7ED8): the same nine instructions, on lines of the two functions themselves, so they were written out twice. The number 0.015625 stands in the text: as an operand it changes the place of `lqc2` (2 of 46 differ).
- **kkMakeRotMatrix** (line 1598, 17A87E8 to 17A884C), **kkGetCrossPoint2D** (1641, 17A887C to 17A88E8), **kkCheckAtari** (1704, 1718 and 1733, 17A8A54 to 17A8AEC), **kkCheckAnmAtariRange** (1797, 17A8BA0 to 17A8BD4), **kkWalkField** (1943, 17A9244 to 17A92B4): vectors and matrices, and nothing is stored in between.
- **kkAtari:** lines 1833 (17A8C34) and 1887 (17A8F8C to 17A8FB4), and 1852 (17A8D40 to 17A8D58), which copies a FIELD_LINE as kkCopyVector does, with `lq $6` and `sq $6`. As an assignment it is `ld` and `sd` (59 of 291 differ), and kkCopyVector itself would have a line of the header.
- **kkDrawPointLight2D** (line 426, 17947AC to 179482C), **disp_2d_anime** (524, 1794C38 to 1794C9C), **kkDispShadowText** (688, 1795408 to 1795484): a loop over the four corners, as in kkMegaDemo. disp_2d_anime names `$5` as changed, too: without it 7 of 285 differ.
- **kkDispShadowText**, two more: line 679 (17953D0 to 17953E4), the shadow's colour (67 of 224 differ), and 729 (17954E4 to 179550C), which moves the corners (77 of 232).
- **kkApdMakePacketNormal:** line 1287 (1797610 to 1797638), a matrix copied and moved (59 of 763 differ with kkCopyMatrix and three sums), and 1314 (179770C to 1797718), (0, 0, 0, 1) stored four times from one address. **kkApdMakePacketSOnly** has the latter, too: 1454 (17981B0 to 17981BC). With kkInitVector four times 24 of 757 and 16 of 523 differ.

**4. The transfer macros.** At 99 places in 51 functions one source line has five stores, always with the same values: `D2_MADR = address; D2_QWC = n; D_PCR = 4; D_STAT = 4; D2_CHCR = 0x100` (kkFillMask, line 830: 179C5B4 to 179C5F4). At 24 places in 13 functions it is `D1_QWC = 0; D1_TADR = address; D_STAT = 2; D1_CHCR = 0x145`, a chain to
vector unit 1 (kkDrawRain, line 785), and once the same for unit 0 (kkSetVu1Env, line 1643). The address is of the scratchpad, with 0x80000000, or of the memory, as it is or with `& 0x0FFFFFFF`: so that part belongs to the argument. No line of a header stands there and no block, so it was no inline function. Tested:

| function | the macro | an inline function in its place | without `volatile` |
|---|---|---|---|
| kkFillMask2 | matches, same records | 13 of 104 instructions differ, and there is a block more | 95 differ |
| kkBackupDrawFrame | matches, same records | 17 of 57, a block more | 41 differ |
| kkSetVu1Env (SEND_VIF1 twice, SEND_VIF0) | matches, same records | 11 of 137, blocks more | 24 differ |

Written out, a line for each register, the bytes are the same; only the records of the lines tell that it was one line.

**5. The registers.** Sony's eeregs.h defines them as `volatile`. Beside the table above: without it 35 of 88 instructions of send_image differ, 29 of 119 of FallingStarDust, 102 of 118 of _send_image_i; with it all three match. `include/library.h` has the 19 registers that the game uses.

**6. Waiting.** `sync.p` behind a store of a register (8 places; send_image, line 375: 17944B4), and `sync.p`, four `nop`, `bc0f` back to the `sync.p` for the end of a transfer to the scratchpad (5 places; kkFieldMakePacket, line 2027: 17A9608 to 17A9624). C has no word for either. send_image matches with SYNC_P, _send_image_i with WAIT_DMA.
The ten functions: StressGauge, _disp_2d_anime, TrnsImage4, _send_image_i, send_image, kkDrawPointLight2D, disp_2d_anime, kkDispShadowText, kkFieldMakePacket, kkViewAreaMap.

**7. opt.** An interrupt handler and the main program share it. SendInfo, SendData and SendFlag copy `opt.wlen`, an int, into a short: the original loads four bytes (`17CA4E4 lw`), and unoptimised code without `volatile` two (`lhu`). In each of the three 3 instructions differ without it and none with it. BranchTypeRead and InitDeci2drv match either way.
EventHandler gets the address of the same variable as its parameter and loads `opt->wlen` in the same way (`17CA2E0 lw; move; 17CA2E8 andi 0xFFFF`): 3 instructions differ without `volatile` there. The debug info writes the type as `OPT *`, but it never records `volatile`.

**8. ASSERT.** The original calls newlib's `__assert(file, line, text)`. The line is a number in the code (InitTask: 31), and our files have other lines, so `__LINE__` can't give it. The macro in `include/library.h` takes it as its second argument and makes the text from the condition, as newlib's does. InitTask and SetTask match with it.

**9 to 11** hold for these three functions of `sound/ee/` and no others.

- **9. SD_Call:** `case 0x30000: break;` in a switch over `pFuncCode & 0xFF00`. The original still compares: 17CAC70 `lui v0,3`, 17CAC74 `beq a3,v0`. Without it 6 of 100 instructions differ.
- **10. Fade:** 17CEABC `slt s0,s0,s2` compares pEndExp with pStartExp, nothing uses the result, and there is one computation: both arms were the same for the compiler. Without the `if` 58 of 74 instructions differ, with only the division shared 29 of 53.
- **11. SE_DelLoop_FromAseNo:** the 0 lies in a register of its own (17CEF54 `move a2,zero`, 17CEF64 `bnel v0,a2`), so the compiler saw only late that it is one. With a plain 0 8 of 18 instructions differ. `(pAseNo & 0xFF) >> 8` is a guess: `(u_char) pAseNo >> 8` and `((pAseNo & 0xFF) >> 8) & 0xFF` match as well.
  The comment in the source says so.

**12 to 21, 23, and 25 to 27** hold for these functions and no others.

- **12. act_player_act_ex:** 1786BA0 `break`, with a line of its own (2275) between the second scePrintf (1786B98, line 2274) and `return argc;` (1786BA4, line 2276). C gives only `break 7`, behind a test for 0. Without it 1 of 16 instructions differs.
  **player_action:** 16467AC, line 1149, at the start of `case 11`, which nothing sets (3 of 889). **ExecSaveStep:** 164B214 and 164B25C, lines 1987 and 2004, where formatting a card or making its file has failed (11 of 355 without both). `__builtin_trap()` isn't in this compiler.
- **13. act_send_item:** 1789CF8 `jal pop_int` (line 3815), then 1789D00 `lw v1,pGameWork(gp)` on a line of its own (3816), and nothing of that line is left but this load. Without it 6 of 29 instructions differ, with a pointer to the player there 7.
  That it was `item_slot[slot].no` is a guess: act_use_item has these two statements (3837, 3838) and uses the value.
- **14. make_apd_packet, SetApdPacket:** `else if (pTexInfo->bitcount == 16) { X } else { X }`. 178BD1C `li v0,16` stands in the slot of the `bne` for 8, and nothing compares with it. The source lines leave room for exactly one arm of the same length (SetApdPacket: 200 and 208). Without it 36 of 213 and 2 of 202 instructions differ.
- **15. apd_sema** is a lock between tasks. Four functions end with `sw v1,apd_sema(gp); jr ra; nop`, where others have such a store in the slot of the `jr` (InitWorldApdRead, 178C728). Without `volatile` 3 of 6, 3 of 5, 3 of 5 and 3 of 3 instructions differ; WaitApdRead matches either way.
- **16. FadeOut:** `pkt` is set at its declaration and again behind the switch. The colours are converted anew for each of the four corners (1648A08 to 1648ABC, sixteen `cvt.w.s`), which this compiler only does when the pointer is set twice. Without the first one 151 of 230 instructions differ, without the second 172. That the first one stands at the declaration is a guess.
- **17. testtest:** 16498CC to 16498D8, line 1108: of `c = rand() % 361;` the call and the test for a division by 0 are left. Without it 11 of 331 instructions differ, with `rand() % 361;` and no assignment 2. What it was for is a guess.
- **18. game:** `if (pGameWork->flg & 0x800000)` with three statements, and the same three behind it. 16430D4 to 16430E4 load and test the flag, and nothing reads the result. The test is on line 1182, what follows on 1189 to 1192: room for exactly these lines. Without the test, or with an empty branch, 6 of 900 instructions differ, with one shared call 10 of 908.
  What the two ways were is a guess: one of them saved the game, which the demo doesn't do.
- **19. game:** `*(int *) &pGameWork->p_condition = 0;`: 1642BD4 is one `sw zero` (line 879), and pGameWork is loaded again behind it (1642BE4), as after a store through a pointer to a plain number. With `memset` 15 of 900 instructions differ, with `.pad = 0` 22.
- **20. DispTitle, mcard_main:** the search in the `switch` has a value above the last one, which leads out. Without the case 14 of 91 and 6 of 602 instructions differ. In other tasks (read_area, cd_read_main) this case frees what the task has.
- **21. kkSetApdPart:** lines 1482, 1484, 1568 and 1570 have the same nested `?:` each, which finds the power of two for a texture's size. As an inline function 242 of 700 instructions differ, with `if` and `return` in it 257.
- **22. RANDOM(min, max)** is `kk_rand() % ((max) + 1 - (min)) + (min)`. kkSetSpark shows it, because its limits aren't constant: `RANDOM(-str, str)` is `negu; addiu -1; subu` at 17B85C0 (line 1209), and line 1210 has the same with 101. As `kk_rand() % (str * 2 + 1) - str` and `kk_rand() % 101 - str` 49 of 143 instructions differ. With constant limits both ways give the same instructions, so `particle.c` and `effect.c` use the macro everywhere.
- **23. kkDispEffect:** the debug info has `nnn` and `vvv` as static variables of a block on the lines 1077 to 1092, and their first values, 0.0f and 1, stand at 1932630 and 1932634. No instruction uses them: the 91 instructions are the same without the block, and only the two variables are missing then. What else stood in the block isn't known.
- **24. kkPlaneY, kkVectorAngle:** the same 29 instructions with the lines 1074 to 1076 stand five times (kkSetY and kkGetY twice each, kkGetWaterY), and nine with the line 1125 and the call of acosf twice (kkGetInclination 17A85D8, kkWalkField 17A92B8). So they were inline functions of `field.c` itself.
- **25. FABS_S:** `abs.s` stands at seven places, each on one line of the original and in front of everything else, and nowhere else in the game: 17A7720, 17A78F0, 17A7C48, 17A8180, 17A82E0, 17A8638 and 17A86F8. With `fabsf` 16 to 23 instructions differ, with the assembly but without `volatile` 15 to 24, with `?:` 6 to 16, and each function is four instructions longer.
- **26. act_set_event:** `int sw = FALSE;` and `if (sw == TRUE)`. 178545C `li v1,1` and 1785464 `bnez v1` (line 1324) are this comparison with 0 in place of `sw`. The compiler puts the 0 in, but leaves the jump, because a branch stands between the two places. So the flag 0x200 (178546C) is never set. Without it 6 of 89 instructions differ, and none of some 3,000 other conditions gives these without such a local.
  Five other functions of the file have `if (sw == TRUE)`. The name isn't recorded, and that the switch was turned off for the demo is a guess.
- **27. KillAllTask:** `task_list = NULL;` as the last statement. The first test uses `$a0` (17BD928 `beqz a0`) and not p_task's `$v0`: this compiler takes the parameter there only when it is named again behind the last use of p_task. Without it 9 of 25 instructions differ. The second loop ends on line 302 and the function on 305, so there is room for one statement. Which one it was is a guess.

Four more places look odd, but are ordinary C. kkViewAreaMap (`menu.c`) starts its second transfer with `SEND_GIF((u_int) 0x70000000 | DMA_SPR, 70);`, where the packet's pointer `buf` has the same value: 17AA364 `lui v1,0xf000` is the address as one constant (with `buf` 264 of 718 instructions differ). rd_lzhhdr (`lhaps2.c`) has `case 2:` right in front of `default:`: 17BBF08 `slti v0,a0,2` splits three cases at 2 (without it 23 of 122 differ). And two locals: ScreenCheck's `int fbp = 0;` never changes (with a plain 0 in its place 88 of 148 instructions differ; ox and oy beside it are recorded, the name fbp is ours), and key_check_task's `static int cnt` is recorded, though nothing uses it.

## How an odd form is decided

A form that is odd (assembly, `volatile`, a macro of ours, an empty branch, a value that nothing reads, a condition without effect) is accepted where the evidence asks for it, function by function. All of this has to hold:

1. The original's instructions or its records show it.
2. It was tested with and without, one statement at a time, and the numbers are written down.
3. More natural forms were tried and don't match.
4. Of the forms that match it invents least. Content is guessed only where something surely stood there, and the comment says `guess`.

Contrived code stays open: a trick that only moves a register or a jump is no form of the original. The function then stays in `notes/open/`.

Accepted places stand in `config/accepted.csv` and in the table above. `config/proposed.csv` has those that aren't decided yet (none now).

**Locals without a record.** A local that never got a register or a place isn't recorded. Some functions show one all the same: a value stays in a register over several statements, or a constant is worked out as a whole. Such a local has `// our name`. They are in kkLoadMap, kkSetField, kkAtari, kkWalkField and kkWetMakePacket (`field.c`), and in _send_image_i,
otkApdMakePacket and kkApdMakePacketNormal (`test.c`). With the constant in place of `buf` 90 of 305 instructions of otkApdMakePacket differ, with it in place of `bBuf` 176 of 753 of kkApdMakePacketNormal; kkApdMakePacketSOff has that name in its records.

## The open functions

| function | file | instructions that differ | why it is open |
|---|---|---|---|
| print_format | src/act_func.c | 4 `nop` more | see below |
| kkFinalDayEffect | disp/effect.c | 4 `nop` more | see below |

**The assembler's nops in print_format and kkFinalDayEffect.** All of the original's instructions are there, 152 and 303, and the assembler adds four `nop` in front of one jump back in each. It takes the loop for a short one, because it counts from the start of a block of its memory and not from the jump's label (`tools/nops.py` describes the rule).

- The labels of the debug lines have no part in it. Without them, and with labels where the original's records have lines and blocks, the code of both files is the same (`nops.py src/act_func.c print_format -labels`, with all functions in their places).
- A block end directly in front of the label gives the original's size, and nothing in C puts one there. It could be the end of a piece of the assembler's memory. But no single size of these pieces gives both functions: of all sizes from 1000 to 14,500 bytes in steps of 4, print_format needs 1052, 4328, 4332, 4340, 4804, 6176, 8616, 10,764, 14,324 or 14,328, and kkFinalDayEffect 1320, 3504, 6936, 6940 or 13,796 to 13,808.
- What does explain both is an assembler that counts from the label. A copy of this one with two instructions changed to do so was tried on all 54 files: both functions then match, every function in `src/` still matches, and the code of the other 52 files is the same to the byte. So the game was probably built with a slightly different version of the assembler. None of those tried is that version: 991111-01, its later package dtls13010 of August 2000, 991111a and 991111b write these nops, and 991111, 990721 and 2.96 differ elsewhere.
- The build uses the assembler as Sony delivered it, so the two functions don't count.

## Records that differ

The debug info of 14 matching functions has blocks that ours hasn't, or the other way round (`python tools/records.py`). They leave no instruction. In KillAfterAllTask, SE_Branch, Sys_Branch, Voice_Branch, error_check and root_task a block lies around the whole body and declares nothing that is recorded: a local that nothing uses gives that,
and so does a declaration such as `extern void exo_main(TASK *pTask);` (both tried in root_task). Nothing tells which it was, so it is left out. In kkLoadParticleTex it is surely `extern u_int efe_tex[];`, which stands in `library.h`, and in send_image `extern u_int font2424_tex[];` would give it. The others: act_print_var, act_mv_pause, act_set_se_data, FntPrint, Step_Zone_Read, Step_Ase_Read.

## Mistakes of the original

They stay in the source, with `// BUG:` at the place.

- **FootStep, SetFootStep** (`sd_se.c`): the test of an actor's number lets 256 through, but the table has 256 entries, 0 to 255.
- **SE_DelLoop_FromAseNo** (`sd_se.c`): it compares with 0 where the actor's number should stand, so it takes the wrong sounds out of the list and counts empty entries down.
- **SleepEffect** (`omake.c`): of the four corners' places it doesn't set the last word of the first one.
- **_decode** (`decode.c`): it compares the wrong counter with the size, so the end isn't noticed when it comes inside a pair.
- **ang_to_anm** (`util.c`): for an angle below -180 it takes 360 minus the angle, where plus is meant.
- **kkExecActRange** (`gauge.c`): it turns a point, but takes the new first coordinate for the second one.
- **kkStartCollection** (`menu.c`): with -1 for no god, kkDispGetCollectionIcon looks in front of the table of gods.
- **kkDispBBS** (`menu.c`): behind the last article stands -1, so it looks far behind the end of the articles' table.
- **GetStrLen** (`util.c`), and **kkGetStrLen** (`menu.c`) in the same way: it never ends when the text has a letter of one byte that isn't a space, a digit for example.
- **mcard_main** (`mcard.c`): after opening a file it stores a result that set_mcard_func has set to 0, and not the file's number.
- **title** (`game.c`): it shows a message that nothing has made.
- **get_actor_info** (`util.c`), number 66: it asks whether the actor has flags, where all other cases ask whether it has a picture.
- **Step_Ase_Read** (`sd_file.c`): after an error it takes one bank off the count, where Read_AseBank has added all of the actor's.
- **act_act_flg_off** (`act_func.c`): it clears bits of the actor's picture, where act_act_flg_on sets those of the actor.
- **kkEndMask** (`effect.c`): a tag for the graphics unit announces one register, but two follow. The second one is taken for an empty tag, and the texture stays smoothed.
- **kkEffectOff** (`effect.c`), number 59: no `break`, so the end of the umbrella ends the window (68), too.
- **kkInitField** (`field.c`): the loop writes 12 entries into each row of `water_ex_table`, which has 10 rows of 10.
- **kkDrawSpotLight** (`particle.c`): it has room for 16 lights, and nothing stops a 17th.
- **kkDrawHalo** (`effect.c`), **MakeBallVertex** (`omake.c`): declared with `vois` and `vold` where `void` is meant, which makes an int parameter of that name. The callers give them nothing.
- **Voice_VTask** (`sd_voice.c`): a sound's number counts from start_no, but is compared as if it counted from 0, when the same one came twice.

## Not checked

- The game was never run for this project. What the comments say about it comes from reading the code.
- There is no link step: functions are compared one by one.
- `disp/vu0.c` calls programs of the vector units by their address (`vcallms 0x210`). Which program that is wasn't followed up.

## Tests of the tools

- `tools/selftest.sh` with Hard Hitter Tennis's folder (it needs that game's executable and compiler, `ee-gcc2.96`): both comparison programs accept each of 23 right answers and report each of the 53 and 54 planted mistakes; the rule checker gives the 248 findings that its examples ask for.
- `tools/tests/planted.sh`, a part of it: 63 cases in this project's own files, among them a text whose bytes stand in the original by chance, where a picture begins (kkStartMap), a changed half of an address on each way round a loop (SetPlayerEvent), an accepted macro, register, `volatile` or assembly in a function that isn't on the list, and a Japanese letter: all as expected.
- `tools/ee.py --test`: the text of each of the 550 different vector unit and 128-bit instructions of the game is assembled to the same word.
- **Planted mistakes:** `build/bin/mutate` changes one thing in every matching function and compares again: a number, the last place of a float, a letter of a text, two labels, a name or an operator. Five rounds over `src/` (`-n 1 -r 7` and `-n 4 -r 26`) and forty over the three functions that came last planted 3,532 mistakes; 2,890 of them compiled, and 20 of those still matched.
  All 20 were read, and none is a hole, because they compile to the same code: `while (2)` for `while (1)` (KillAllTask, 10), 180 with another last place in `M_PI / 180.0f`, which rounds to the same (act_sin, act_cos, act_tan, 7), labels of the same value exchanged (kkExecMenu, rd_lzhhdr), and another shift in an expression that is always 0 (SE_DelLoop_FromAseNo, form 11). A change that doesn't compile takes the other functions of its file with it.
- **Values that nothing reads:** clang's analyser went over all 54 files. It finds two, both accepted: `item_no` in act_send_item (form 13) and `c` in testtest (17). The variables that it calls unused are static ones, which the debug info has. The last statement of KillAllTask (27) is a third such value, which neither clang nor `rules` reports.
- `tools/extract.py` writes the same files twice.
- **A clean copy** without `build/` and the generated pictures, with only the executable in `orig/` and the compiler freshly unpacked from its archive, followed the steps of README.md: `extract.py` changed no file, all 2,143 layout checks passed, `compare.py` gave 904 of 906 with exit code 0, `rules` 0 [match] findings and 7 advisories, and each command of README.md ran.
