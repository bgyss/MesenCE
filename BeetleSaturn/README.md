# Beetle Saturn (Sega Saturn)

The Sega Saturn support uses the emulation core of [Beetle Saturn](https://github.com/libretro/beetle-saturn-libretro), which is
the libretro team's version of the Saturn emulator in [Mednafen](https://mednafen.github.io/), by Ryphecha and the Mednafen team.
License: GNU GPL v2 or later (`src/COPYING`), which allows its use in this project (GPL v3). Its libraries have their licenses in
their files.

- `src/`: copies of Beetle Saturn's files (commit `863e8760cc0a5017419b693821b18b1279f52272`, December 2026). Only the files that
  the core needs are here.
- `patches/mesen.patch`: this project's changes to them, which are already in `src/`: calls to the memory viewer's and the debugger's
  code, and the alignment of the caches with Clang on Windows.
- `Interface/`: this project's code around it.
  - `SaturnCore`: the only class that the rest of the emulator uses (`Core/Saturn` calls it).
  - `SaturnGlue`: the functions in C that `SaturnCore` needs. It takes the place of the parts of Beetle Saturn that talk to RetroArch
    (`libretro.c`, `input.c`, `link_sci.c`, `save_writer.c`).
  - `SaturnDebug.inc`: memory viewer, frozen bytes, debugger, and states in the middle of a frame. `src/mednafen/ss/ss.c` includes it,
    because most of the console's variables can only be used from there.
  - `SaturnDebugSteps.inc`: the functions that run one instruction of the SH-2, with the debugger.
  - `M68k.c`: the sound processor in one file. In the original way, Clang needs more than 10 minutes to compile it.
- `BeetleSaturn.vcxproj`: built with the Clang compiler of Visual Studio ("C++ Clang tools for Windows"), like melonDS.

## One console

Everything is global in this engine: there is only one console. MesenCE sometimes needs two (when the game changes, for the history
viewer...). `SaturnCore` hides this: the state of the consoles that aren't in use is kept in memory, and the engine changes from one
to the other when it is needed.

## Changes to `src/`

Prefer changes in `Interface/`. When a change in `src/` is needed, mark it with "MesenCE", then write the patch again with
`python3 -I BeetleSaturn/vendor.py diff <folder of Beetle Saturn>`. `python3 -I BeetleSaturn/vendor.py check` (part of
`mise run test:saturn`) checks that `src/` is Beetle Saturn's files plus this patch. Problems of this project aren't problems of
Beetle Saturn or Mednafen: don't report them there.

## Update

1. `python3 -I BeetleSaturn/vendor.py copy <folder of Beetle Saturn>` (it applies the patch, too)
2. Change the commit in this file, and `STATE_VERSION` in `Interface/SaturnGlue.c` when `MEDNAFEN_CORE_VERSION_NUMERIC` in
   `libretro.c` has changed.
3. Add new source files to `BeetleSaturn.vcxproj` (the `makefile` finds them by itself).
4. `mise run test:saturn`, and a build on Windows.

## What is used

- The interpreter for the two SH-2 processors, without the JIT compiler: it is fast enough (more than 4 times the speed of the
  console on a computer from 2020), and the memory viewer sees every change. The two DSPs use Beetle Saturn's JIT compilers.
- Not the option `_LOW_ACCURACY_` (Beetle Saturn's default): it runs some pairs of instructions together, so that games would run a little
  differently when the debugger is open.
- The console needs its BIOS (`sega_101.bin` or `mpr-17933.bin`), which isn't here.
- Not used: arcade games (ST-V), the MPEG card, the cable between two consoles, multitaps.
