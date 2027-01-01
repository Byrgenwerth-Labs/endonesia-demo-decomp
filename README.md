<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/readme/banner-dark.svg">
  <img src="docs/readme/banner-light.svg" alt="Endonesia. Demo, Japan. Four silent instructions remain. With the share of its functions and code matched so far." width="100%">
</picture>

<div align="center">

*A byte-matching decompilation of Endonesia*<br>
*(PlayStation 2, Japan): C that the original compiler turns back*<br>
*into the game's own instructions, function by function.*

</div>

<div align="center">

<sub>[status](docs/status.svg) &nbsp;·&nbsp; [what the code revealed](NOTES.md) &nbsp;·&nbsp; [which C gives which code](docs/idioms.md) &nbsp;·&nbsp; [the source rules](AGENTS.md)</sub>

</div>

<br>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/readme/heading-how-it-works-dark.svg">
  <img src="docs/readme/heading-how-it-works-light.svg" alt="How it works" width="100%">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/readme/how-it-works-dark.svg">
  <img src="docs/readme/how-it-works-light.svg" alt="The source in src/ is compiled again with the original compiler and options, and compared with the original, function by function." width="100%">
</picture>

A byte-matching decompilation of the demo of **Endonesia** on the disc "PurePure Volume 1", PlayStation 2, Japan. Its executable still has the debug info, so types, names, source files and lines are the originals. It is C, and optimised but for one file.

**Progress: 904 of 906 functions** of the game's own C compile to the original's bytes, 313,608 of 315,428 bytes (99.42 %), and all eleven files that have only variables are done. Two functions are open, both by four `nop` that the assembler adds ("Not done yet").

NOTES.md says how the compiler was found, what the executable holds, which odd forms the source has and why, and what is still open.

<a id="setup"></a>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/readme/heading-setup-dark.svg">
  <img src="docs/readme/heading-setup-light.svg" alt="Setup" width="100%">
</picture>

1. Put the demo's executable, `SLPS_123.45` on the disc, in `orig/` as `SLPS_123.45.elf` (4,868,039 bytes). SHA-1: `602d3c24e05e446a2779f9524116c89b86552c65`
2. Get `ee-gcc2.9-991111-01.tar.xz` (Sony's GCC, for Linux; SHA-1 `9d18c4bdf501c4ce0162591bf7a2dec8ef15b4e9`) from the release "compilers" of [decompme/compilers](https://github.com/decompme/compilers), and unpack it into a folder of its name under `~/ps2-compilers` in WSL:

   | File in `ee-gcc2.9-991111-01/` | SHA-1 |
   |---|---|
   | `lib/gcc-lib/ee/2.9-ee-991111-01/cc1`, the compiler | `4af299f2cebfa6043e876b34af7f8173d99c43c7` |
   | `ee/bin/as`, the assembler | `51e0893fd2076a4d92cd12056de85f043244377c` |

   For another place, change "compilers" in `config/toolchain.json`, or set `HH_COMPILERS` in both Windows and WSL. The programs are 32-bit ones, so WSL needs the 32-bit C library (`apt install libc6-i386`). The scripts are written for Windows and run the compiler in WSL; plain Linux isn't tested.
3. `python tools/extract.py`, then `python tools/build.py --types`: all 2,143 layout checks must pass. `extract.py` also writes the two pictures that the source includes (`include/*_data.h`).
4. Build the C tools with the host `gcc` in WSL: `wsl.exe -e make -C tools`. They go to `build/bin/`.
5. `python tools/compare.py` (under a minute) must say `904 of 906 functions match (313,608 of 315,428 bytes, 99.42%)` and end with exit code 0, and `wsl.exe -e build/bin/rules` must report 0 [match] findings.

You need Python 3.9 or later. `pip install capstone` adds instruction text to the listings.

<a id="working-on-a-function"></a>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/readme/heading-working-dark.svg">
  <img src="docs/readme/heading-working-light.svg" alt="Working on a function" width="100%">
</picture>

```
python tools/show.py UseItem                    # instructions with source lines, inlined functions, variables with registers
python tools/show.py src/item.c                 # a file's functions, in order
python tools/texts.py init                      # the texts that a function, or a file, uses
python tools/compare.py --todo 20               # the smallest functions still to do
python tools/compare.py                         # the gate: build what changed and compare everything
python tools/records.py src/memory.c            # variables and blocks in the debug info, ours against the original's (no file: all of src/)
python tools/nops.py src/act_func.c             # where the assembler has filled up a short loop with nops
python tools/inline_asm.py                      # the assembly of the two headers against every place of the original
```

The C tools run in WSL. From PowerShell, put `wsl.exe -e` in front:

```
build/bin/match KillTask                        # compile, compare, and show what differs by statement (-a: every instruction)
build/bin/match src/memory.c                    # one line for each function in the file
build/bin/draft src/game.c                      # the variables at the top of a file, with their values
build/bin/near kkGetWaterY                      # near-twins in this game
build/bin/rules                                 # check src/ against the source rules (exit code 1: a [match] rule is broken)
```

- Below a MATCH, `structure:` means that the bytes are right but the records of the lines suggest another form of source.
- `CONSTANTS`, `ORDER`, `VALUE` and `DECLARE` lines are about the constants and variables of a file as a whole. They count.
- To use another source folder: `match -s DIR`; `HH_SRC` for `near` and `rules`; `HH_SRC` and `HH_BUILD` for `compare.py`. `HH_JOBS` limits the parallel jobs.

A function counts as matched when its length and every instruction are identical, every address points at the same function, variable or constant as in the original, and it declares the same static variables. It must also pass the [match] rules (`rules`); until then it stands in `notes/open/`, not in `src/`.

<table>
<tr>
<td>
<details>
<summary><b>The progress map</b></summary>

<img src="docs/status.svg" alt="Progress map" width="780">

<sub>Left: every function in address order; green is matched, yellow-green is open. Right: every source file, sized by its functions, filled from the bottom with its matched share. Grey is assembly in the original, which is counted apart. `python tools/status_chart.py` redraws it from `config/functions.csv` and `notes/open/`. `python tools/progress_report.py FILE` writes an objdiff report for [ByteMatch](https://bytematch.dev); it counts every function, the libraries included.</sub>

<!-- status:figures -->904 of 906 functions matched (99.78%), 313,608 of 315,428 bytes (99.42%).

<!-- whole:figures -->With the libraries that the program contains: 1,618 of 1,850 functions (87.46%), 432,224 of 467,640 bytes (92.43%). [ByteMatch](https://bytematch.dev/Byrgenwerth-Labs/endonesia-demo-decomp) shows these.

<!-- linked:figures -->Linked: 28 of 43 files, 102,916 of 317,652 bytes (32.40%), come out of the linker as they are in the original, with their constants and variables. [`config/linked.csv`](config/linked.csv) says why the others don't yet: a function is open, or variables stand in another order. `python tools/link.py --write` repeats it, after `tools/compare.py`. What this project doesn't have is known to the linker only by its address.

</details>
<details>
<summary><b>What is missing</b></summary>

The map and the first line of figures count the code of `src/`: 315,428 of the 2,099,076 bytes of code in the executable (15%). The rest isn't here:

| What | Functions | Bytes | |
|---|---|---|---|
| Functions of the game that are assembly in the original | 11 | 2,224 | listed in `config/original_asm.csv` |
| Libraries that come with the tools: Sony's, the C library, GCC's | 201 | 23,844 | part of every PS2 game |
| Four pictures: effects, the loading screen, the map, letters |  | 339,568 | from assembly files; only named in `vu/02_efe_tex.dsm` |
| The kanji font, which stands among the code |  | 1,275,980 | data |

The programs for the vector units, 12,384 bytes, are here: 3 files in [`vu/`](vu), in the language of Sony's assembler. `python tools/vu.py check orig/SLPS_123.45.elf vu` compares them with the original, and all are identical. The figures don't count them.

More of the program's code is in [`named/`](named), compared by the functions' names alone, because it has no debug info or isn't the studio's: those parts of Sony's libraries, of the C library (newlib) and of GCC's own functions that are solved in one of these projects and have exactly the same instructions here (`named/shared/`). Of its 743 functions 714 match (118,616 bytes), with everything they refer to; 29 still differ. `python tools/named.py` compiles and compares them, and [`config/named.csv`](config/named.csv) lists each with its state. These are first versions; the names of types, members, parameters and of some files are ours. The map doesn't count them; the figures with the libraries do. newlib and GCC's library are other people's work under their own licences: `named/shared/newlib/COPYING.NEWLIB`, `named/shared/newlib/COPYING.GCC` and the heads of the files.

[`config/left_out.csv`](config/left_out.csv) names every function of it.

**Before any code is left out of this project, for whatever reason, the project's owner has to be asked.** That goes for people and for AI agents alike.

</details>
<details>
<summary><b>What counts</b></summary>

906 functions, 315,428 bytes, in 43 C files: the game's own code as far as it has debug info. 11 more files have only variables.

- **11 functions (2,224 bytes) are assembly as a whole** and are counted apart: `config/original_asm.csv`.
- **The game's own, in `named/`:** `kjsys/kj_sys.cc`, `kj_0.cc` and `kj_1.cc`, 149 functions and 14,432 bytes, listed in `config/named.csv`. They are C++ without debug info: no types, parameters, locals or lines, only names. The instructions are the original's; the names of types, members and parameters are ours.
- **Left out, apart from what `named/` has:** Sony's libraries, the C library and the compiler's own functions, four pictures, and the kanji font, which alone takes 1,272 KB of the code section.

</details>
<details>
<summary><b>Compiler</b></summary>

| | |
|---|---|
| Compiler, assembler, preprocessor | Sony's `ee-gcc2.9-991111-01` |
| Flags | `-g -G8 -fno-common`, assembler `-g -G8`, and for each folder: |
| `src/`, `disp/`, `lib/` | `-O2 -fshort-double -fno-strict-aliasing` |
| `sound/ee/`, `kjsys/` | `-O2` |
| `deci2drv/` | `-O0` |
| Texts | UTF-8 in the source, EUC-JP for the compiler; the build converts them |

</details>
<details>
<summary><b>Layout</b></summary>

| Path | |
|---|---|
| `src/` | the decompiled C and the headers with inline functions, in the original's folders: `src/` is its `/game/exo/pp2/`, so there is a `src/src/` |
| `include/types.h`, `functions.h`, `globals.h` | generated from the debug info; don't edit |
| `include/library.h` | what the game uses of other people's libraries: functions, registers and values. Written by hand |
| `include/names.h` | names of ours for numbers that several files use |
| `include/icon_data.h`, `ascii_font_data.h` | generated from your executable: two pictures. Not for git |
| `config/functions.csv`, `headers.csv`, `header_lines.csv`, `variables.csv`, `symbols.csv`, `not_counted.csv` | generated by `extract.py` |
| `config/inlines.csv` | generated by `tools/inlines.py`: which inline function stands on which lines of a header |
| `config/proposed.csv`, `accepted.csv`, `original_asm.csv`, `lost_texts.csv` | places with odd forms that aren't decided yet; those that are accepted, function by function; functions that are assembly as a whole; texts that no code reads (none) |
| `config/toolchain.json` | compiler, flags for each folder, the original's folder, the encoding |
| `docs/idioms.md` | which C gives which instructions. The first section is about this game |
| `notes/open/` | the best version of each function that isn't in `src/`, `NAME.c` |
| `NOTES.md` | what is known about the game and the compiler, and what is open |
| `AGENTS.md` | the source rules |

</details>
<details>
<summary><b>Is the comparison to be trusted?</b></summary>

`build/bin/mutate` plants a mistake in every matching function and compares again. Of 3,532 planted mistakes 2,890 compiled, and 20 of these still matched. All were read, and none is a hole: they compile to the same code. NOTES.md, "Tests of the tools", names them.

The tools have tests of their own: `bash tools/selftest.sh FOLDER`, in WSL, where FOLDER is that of [Hard Hitter Tennis's decompilation](https://github.com/Byrgenwerth-Labs/hard-hitter-tennis-decomp). They need that game's executable in its `orig/`, and its compiler, `ee-gcc2.96`, beside this game's.

</details>
<details>
<summary><b>Not done yet</b></summary>

- Two functions, 1,820 bytes: print_format and kkFinalDayEffect. Their instructions are the original's, but the assembler adds four `nop` to each. They stand in `notes/open/`, and NOTES.md, "The open functions", has what is known.
- The game was never run for this project. What the comments say about it comes from reading the code.
- There is no link step: functions are compared one by one, and no complete executable is built.

</details>
<details>
<summary><b>Credits</b></summary>

The tools come from the decompilations of [Hard Hitter Tennis](https://github.com/Byrgenwerth-Labs/hard-hitter-tennis-decomp), Go Go Golf, XGRA and XGIII. The compilers are kept by [decompme](https://github.com/decompme/compilers).

</details>
<details>
<summary><b>Licence</b></summary>

The project's own work is dedicated to the public domain under [CC0 1.0](LICENSE). That isn't every file: [LICENSE](LICENSE) names what it doesn't cover, among it code and libraries by others, which keep their own licences (some the GNU General Public License), the pictures of this page, and the game itself.

</details>
<details>
<summary><b>Disclaimer</b></summary>

No executable, picture, sound or other file of the game is in this repository, and neither is a compiler. You need your own copy of the game. The texts and tables that stand in the code are here, because the source doesn't match without them. They belong to their owners.
This is an unofficial project, not connected with the game's developer or publishers.

Rights holders who have a concern about this repository can write to the e-mail address on
[the organization's GitHub profile](https://github.com/Byrgenwerth-Labs).

</details>
</td>
</tr>
</table>
