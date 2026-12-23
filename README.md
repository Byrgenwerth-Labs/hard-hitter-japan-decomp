# Hard Hitter (Japan) decompilation

A byte-matching decompilation of **Hard Hitter (Japan)**, PlayStation 2, SLPS-20098, May 2001.
The first game of the series.

**Progress:** all 1,478 functions of the game's own code compile to the original's bytes (846,932 bytes).
The disc shipped unoptimised and with its debug info, so types, names and source files are the originals.

NOTES.md says how the game differs from its relatives and what its code revealed.

No executable, picture, sound or other file from a disc is in this repository, and neither is a compiler. You need your own copy of the
game. This is an unofficial project, not connected with the game's developer or publishers.

## Setup

1. Put your disc's `SLPS_200.98` in `orig/`. SHA-1: `6c3eab51b52ee5179e27fda17185a4ccb95551d3`
2. Get `ee-gcc2.9-991111-01` from [decompme/compilers](https://github.com/decompme/compilers), in a folder of that name
   under `~/ps2-compilers`. For another place, change `config/toolchain.json` or set `HH_COMPILERS`.
   They are Linux programs. On Windows the scripts run them through WSL, so the folder is in WSL, too.
3. Run `python tools/extract.py`, then `python tools/compare.py`.
4. Build the C tools with the host `gcc`: `make -C tools`, on Windows `wsl.exe -e make -C tools`. They go to `build/bin/`.

You need Python 3.9 or later. `pip install capstone` adds instruction text to the listings.

## Commands

Run them from the top of the repository. On Windows, put `wsl.exe -e` in front of the C tools (those in `build/bin/`).

```
python tools/compare.py              the check: build what changed and compare every function; exit code 0 if all are the same
python tools/build.py --types        the size and layout of every type
python tools/show.py NAME            the original's lines, locals and instructions
build/bin/match NAME                 what differs, by statement. FILE.c gives one line for each function
build/bin/draft NAME                 a machine-made draft from the executable's code and debug info
build/bin/near NAME                  similar functions
build/bin/rules                      check src/ against the source rules
```

## Compiler

| | |
|---|---|
| Compiler | Sony EE GCC 2.9 (`2.9-991111-01`), C |
| Assembler | its own |
| Compiler flags | `-O0 -g -G8 -fno-common` |
| Assembler flags | `-g -G8` |
| Source encoding | UTF-8 here, converted to Shift-JIS for the compiler |

This compiler keeps every jump, test and unreachable statement, so the comparison proves those, too. docs/idioms.md, "GCC 2.9", says which C gives which
instructions.

## Layout

| Path | |
|---|---|
| `src/` | the decompiled C, in the original's folders |
| `include/types.h`, `functions.h`, `globals.h` | generated from the debug info; don't edit |
| `include/library.h` | the library functions the game calls, written by hand from their public interfaces, and the macros |
| `config/` | the compiler settings, and generated lists of every function, variable and symbol |
| `tools/` | the build, the comparison and the drafting tools. The American project has the same ones, with their self-tests |
| `docs/idioms.md` | which C gives which instructions with these compilers |
| `AGENTS.md` | the source rules |

## Open

- Some comments were carried over from the source of Hard Hitter 2 and haven't been checked against this older game. 632 functions differ from that game's, so a comment there may be wrong. The code isn't affected.
- The game was never run for this project. What the comments say about screens and rules comes from reading the code.
- There is no link step: functions are compared one by one, and no complete executable is built.
- RenderWare, Sony's libraries and the C library are not part of the functions counted here.

## Related releases

| Release | Repository |
|---|---|
| Hard Hitter Tennis, USA (SLUS-20568) | [hard-hitter-tennis-decomp](https://github.com/lemiur/hard-hitter-tennis-decomp) |
| Hard Hitter, Japan (SLPS-20098) | this one |
| Hard Hitter 2, Japan (SLPS-20173) | [hard-hitter-2-japan-decomp](https://github.com/lemiur/hard-hitter-2-japan-decomp) |
| Centre Court - Hard Hitter, Europe (SLES-50636) | [centre-court-hard-hitter-decomp](https://github.com/lemiur/centre-court-hard-hitter-decomp) |
| Hard Hitter 2, Europe (SLES-51057) | [hard-hitter-2-europe-decomp](https://github.com/lemiur/hard-hitter-2-europe-decomp) |
| European Tennis Pro, Europe (SLES-51813) | [european-tennis-pro-decomp](https://github.com/lemiur/european-tennis-pro-decomp) |
