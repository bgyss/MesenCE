# Sega Saturn: what was checked, and what was found

The console (`Core/Saturn`) uses the core of Beetle Saturn, the libretro team's version of Mednafen (`BeetleSaturn/`, commit `863e876`,
with the small changes of `patches/mesen.patch`). This project doesn't check the accuracy of Mednafen itself: these checks are for
everything around it (controllers, save states, cheats, saved data, discs, memory viewer, frozen memory), and for what the engine
expects from the program that uses it.

## How it is checked

`mise run test:saturn`:

1. The files in `BeetleSaturn/src` are Beetle Saturn's, plus the patch (`BeetleSaturn/vendor.py check`).
2. Twelve programs written for this (`tests/Saturn/src`) take the place of the console's BIOS, which isn't in this project. They
   run for 90 frames (300 for the disc) with random input. The checksums of each picture, of 9 memories after each frame, and of the
   sound must be the recorded ones, in 5 modes: normally, with the memory viewer looking at the memory of the 3 processors, with the
   debugger (which is called before each instruction of the 3 processors), and with the complete emulation of the processors'
   caches, without and with the debugger; then again with garbage in newly allocated memory. The programs show pictures in 4 modes
   (320x224, 352x240, 640x224, 704x448 interlaced) with
   backgrounds, sprites and polygons, read the controllers, save data in the console and in a cartridge, read sectors and play the
   music of a disc, play sounds with a program for the 68000, compute with both SH-2 processors, and write to all the memories in all
   the ways that exist (8, 16 and 32 bits, with and without the cache, DMA of the SCU and of the SH-2). The last one (`debug.s`) has
   functions, calls and interrupts for the debugger's tests.
3. `saturn-check features`: the 13 buttons of both control pads (keys, turbo), mouse, light gun in both ports (position of the beam,
   trigger, reload), picture sizes with all the video settings, Action Replay codes with conditions, every byte of 12 blocks of memory
   frozen while the program writes to it, the memory viewer (values, addresses, changes seen by the program through the
   processor's cache, changes seen in the picture), saved data and its files, 4 types of cartridges, discs as `.cue`, `.ccd`, `.chd` and
   `.m3u`, files that can't be used, a missing BIOS, a game with 2 discs, save states of 7 programs in the same console and in a new one,
   2 consoles used in turns, and a game that runs in its own thread while another thread pauses it, changes memory, saves, loads
   and rewinds.
4. The debugger, with both emulations of the cache: steps into, over and out of functions (with delay slots, arguments put on the stack
   by the delay slot, `TRAPA`), interrupts, also between a call and the first instruction of the function, call stacks, all of this for the 3
   processors; breakpoints on instructions, reads and writes (also of both kinds of DMA, and by type of memory) and conditions; steps of
   a line or of a frame; changing registers, the next instruction and the program; states saved in the middle of a frame, whichever
   processor is stopped (the same instructions run after loading them); step back; trace logger, Lua scripts, disassembly at every
   place of the memory map with all the display settings, and searches in it. The address and the size that the debugger shows for each
   instruction must be those of the memory access that the processor makes: this is compared for every type of instruction of the SH-2
   that uses memory, and for the jumps to an address in a register.
5. On Windows, before a new version: a script opens the application's windows (debuggers, memory viewer, memory search, settings...)
   on one of GitHub's machines, uses them, and takes pictures, which are then looked at.

There are no commercial games in the tests, and no BIOS. Commercial games couldn't be tried during the development. The owner of this
project tried the first version with two games (FEDA Remake!, Genso Suikoden): picture, sound, music and videos were right.

## Findings

### S1. The engine only has one console

- **Problem:** all the state of the engine is in global variables. MesenCE creates the new console before it deletes the old one
  when the game changes, and the history viewer uses a second console while the first one waits.
- **Solution:** `SaturnCore` keeps the state, the backup memory and the frozen bytes of the consoles that aren't in use, and gives the
  engine to the one that needs it.
- **Test:** "2 consoles in turns": both give the same pictures, memory and sound as one console alone. "second console" while
  the first one runs in its own thread.

### S2. The second controller had no effect

- **Reproduction:** `saturn-check features`, buttons: port 2 always answers "nothing connected" (`$F0`).
- **Cause:** the engine has 12 numbers for the controllers. The second port is number 6 only when the first port has a multitap (6
  controllers), and number 1 without (`MapPorts` in `smpc.c`).
- **Fix:** `SaturnCore::Impl::GetEnginePort`.

### S3. Opposite directions make the console see another type of controller

- **Reproduction:** all the buttons pressed at the same time: the console's I/O chip finds something else than a control pad, and the
  program gets other data.
- **Cause:** like on a real console. The type is computed from the same pins as the directions: "left and right" together change it.
- **Decision:** opposite directions are always ignored, and there is no setting to allow them.

### S4. The first high resolution picture after loading a state had lines of another picture

- **Reproduction:** save states of `picture704`: every other line of the first picture is wrong. While rewinding, this would be seen
  twice per second.
- **Cause:** interlaced pictures are made of 2 halves, drawn one after the other. The state doesn't have the previous half.
- **Fix:** `FillMissingField` in `SaturnGlue.c` uses the lines of the new half twice, for one picture.

### S5. The engine draws a cross at the position of the light gun

- MesenCE has its own cursor for light guns: the engine's one is turned off (`setting_gun_crosshair`).

### S6. Clang needs more than 10 minutes for the sound processor

- **Cause:** `m68k.c` includes the 65536 instructions of the 68000 in one function.
- **Solution:** Beetle Saturn has a second version in 2 parts for the compilers that can't handle the first one. `Interface/M68k.c`
  uses it (15 seconds). The code is the same.

### S7. Alignment of the caches on Windows

- **Problem:** with Microsoft's headers, Clang doesn't define `__GNUC__`: `MDFN_ALIGN` of `mednafen-types.h` did nothing, but the processor's
  cache is read with SSE instructions that need aligned addresses.
- **Fix:** in the patch: Clang uses the same definitions on Windows as on Linux.

### S8. The writes of the second processor weren't frozen when its cache is emulated completely

- **Reproduction:** `saturn-check features`, frozen memory with the setting "Processor cache: Accurate": the second processor changes frozen
  bytes.
- **Cause:** in this mode, the engine has other code for the memory accesses of this processor, without the table of functions that the
  frozen memory uses.
- **Fix:** in the patch: `SaturnDebug_FilterSlaveWrite` (and `SaturnDebug_FilterSlaveRead` for the debugger).

### S9. A game was a little different when the debugger's windows were open

- **Reproduction:** `debug.bin` for 2 frames from the same state, with and without the debugger's windows: the processors aren't at the same
  instruction at the end.
- **Cause:** Beetle Saturn is built with the option `_LOW_ACCURACY_`, which Mednafen doesn't have: some pairs of SH-2 instructions run as
  one. An interrupt or the other processor then comes one instruction later. The debugger must stop between the two
  instructions, so it can't do that.
- **Fix:** the option isn't used. The 11 other programs give the same results, and the speed is nearly the same (about 2 % slower, less
  than the variation between two measurements).
- **Test:** the five modes of `saturn-check programs`, and "windows opened and closed".

### S10. States saved in the middle of a frame

- MesenCE saves states while the debugger is stopped (step back, "save state" of the user), but the engine only expects this at the end of a
  frame: its parts have their own clocks, which start at 0 for each frame, and some of these clocks aren't in the states.
- **Solution:** before saving and before loading, all the parts of the console go to the same time, and this time becomes 0
  (`RebaseFrame` in `SaturnDebug.inc`, the same as what the engine does at the end of a frame). The state contains where the main
  processors were (delay slot, position in the frame); after loading it, the rest of the frame is run.
- The third processor (68000), and the second one when its cache is emulated completely, run in the middle of an instruction of the main
  one. When the debugger is stopped there, the console first goes to the next instruction of the main processor.
- States of the first version of the Saturn support (without the debugger) still load.

### S11. The address of an instruction in a delay slot

- The engine doesn't know it: when a jump is done, the processor's program counter already has the target, and the instruction after the jump
  is run before it. The debugger remembers the address of the instruction before (`Sh2Trace`). While it can't know it (it didn't see
  the jump), it doesn't stop there.

### S12. An empty file name stopped the program on Windows

- **Cause:** the engine asks for the name of its own save files, which MesenCE doesn't use. `fopen` with an empty name returns an error on Linux,
  but on Windows it ends the program.
- **Fix:** `MDFN_MakeFName` gives a name in a folder that doesn't exist.

### S13. 16 and 32-bit values were read in the order of other consoles

- See C20 in [md-verification-findings.md](md-verification-findings.md): the memory search window, the watch window, conditions
  (`{address}`) and Lua's `read16` and `read32` now use the byte order of the SH-2 and the 68000.

### S14. Addresses

- The windows show the addresses of the console's memory map for the Saturn's memories (`$06000000` for the work RAM...), like the other
  Saturn emulators, so that codes and notes for these can be used: memory viewer, memory search, breakpoints, labels, call stack,
  profiler. Labels, breakpoints and Lua scripts still contain the position in the memory, like for the other consoles: the windows
  convert it (`GetBaseAddress`, `GetPosition` and `ConvertAddress` in `MemoryTypeExtensions.cs`).

### S15. The debugger's window ended the program

- **Reproduction:** opening the debugger of an SH-2 on Windows (0xC0000005 in `MesenCore.dll`), and "disassembly of the complete memory map" of
  `saturn-check features` (segmentation fault with the old code). The disassembly of single functions, which was tested before, was right.
- **Cause:** the window shows what comes next in the memory map until it is full. The backup RAM and the frame buffer of VDP1 have no list of
  known instructions (`DebugUtilities::SupportsAccessInfo`), and `Disassembler::GetCachedInstruction` read it anyway.
- **Fix:** these memories don't contain known instructions. The test asks for the lines at the start, in the middle and at the end of
  every memory, and before them, with the 4 display settings, for the 3 processors.
- The test also found two errors in the code for all consoles, at the end of each block of 64 KB: an additional line after an
  instruction that ends exactly there, and no line at all for an address in the middle of the last instruction.

### S16. 1.5 million lines for the backup RAM

- **Reproduction:** a search in the disassembly never finds anything in the work RAM.
- **Cause:** the backup RAM is only connected to the odd bytes of the memory map. The disassembler made a block for each byte, and the
  search stops after 500,000 lines. It is the same for the Mega Drive's cartridges that have their battery-backed RAM on the odd bytes.
- **Fix:** the SH-2 and the 68000 only run code at even addresses: when an even address isn't mapped, the next byte is a part of the same
  empty block.
- The searches also skip the copies of the RAM (the work RAM is 32 times in the memory map) and the empty parts, for the Saturn and the DS:
  each line is found once, and a complete search takes 0.1 s instead of 1.5 s.

### S17. Constants shown as instructions

- **Reproduction:** the constants after the last function of `debug.s`, and the zeros after the program of the 68000, are shown as code.
- **Cause:** the disassembler stops at the end of a function (what comes next isn't always code), but not for the 68000, and not for the SH-2
  because the instruction after its jumps still runs (delay slot).
- **Fix:** the known code ends after a return of the 68000 (`RTS`, `RTE`, `RTR`), and after the delay slot of a jump or a return of the SH-2. The
  line that shows the end of a function is also after the delay slot now. This is also for the Mega Drive, the Sega CD and the 32X.

### S18. The status panel of the SH-2 debuggers was empty

- **Reproduction:** opening the debugger of an SH-2 (Saturn and 32X): the panel shows `Mesen.Debugger.StatusViews.Sh2StatusViewModel`.
- **Cause:** `DebuggerWindow.axaml` didn't say which view to use for the registers of the SH-2. It was already missing for the 32X.
- **Test:** `mise run test:ui-assets` checks this for each processor.

### S19. The next instruction wasn't shown when the window of another processor was opened

- **Reproduction:** the game is stopped in the debugger of the main SH-2, then the debugger of the second one or of the 68000 is opened: its next
  instruction is inside a block of unidentified bytes, without the yellow arrow.
- **Cause:** for the speed, the engine only tells the debugger about the instructions of a processor while a window needs them (also for the DS).
- **Fix:** while the game is stopped, the disassembler adds the next instruction of the processor to the known ones.
- **Test:** "windows opened and closed".
