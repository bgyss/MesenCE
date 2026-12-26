# Changelog

Changes in this project (Suikoden4Fans/MesenCE) since upstream MesenCE 2.2.1. Version 2.2.1-fork.1 is the release of
[bgyss/MesenCE](https://github.com/bgyss/MesenCE), which this project is based on. Each entry links to the
findings log that holds its evidence: the reproduction, the source for the intended behaviour, and
the test that keeps it fixed.

## 2.2.1.2

### New: Sega Saturn

- The core of Beetle Saturn, from Mednafen (in `BeetleSaturn/`): discs as `.cue`, `.ccd`, `.chd` and `.m3u`, games with several discs
  (Game → Change Disc), control pad, mouse and light gun, saves in the console's memory and in a cartridge, extended RAM
  cartridges, Action Replay cheats, save states, rewind, movies, memory viewer with freeze and unfreeze for 8 memories, memory
  search. The BIOS of the console is needed (`sega_101.bin` or `mpr-17933.bin`).
- The debugger for the 3 processors (both SH-2 and the 68000 of the sound): breakpoints, steps, step back, disassembly with the names
  of the registers, call stack, trace logger, profiler, watch and Lua scripts.
- The memory viewer, the memory search and the debugger show the addresses of the console's memory map (`$06000000`...), like the
  other Saturn emulators.
- Checked with programs written for it, on Linux and Windows:
  [saturn-verification-findings.md](docs/research/saturn-verification-findings.md).

### New

- Memory search: right click on an address to freeze it, to unfreeze it, or to see it in the memory viewer.
- The BIOS of a console can be in a zip file, and the message for a file with a wrong size also shows the size of this file.
- Debugger of the 32X's SH-2 processors: the registers, and the addresses used by the instructions with their values.

### Fixed

- Mega Drive, Sega CD and 32X: 16 and 32-bit values have the correct byte order in the memory search, the memory viewer's search,
  tooltips, watches, conditions and Lua (`read16`, `read32`, `write16`, `write32`). Scripts that changed the order themselves must
  not do it anymore ([md-verification-findings.md](docs/research/md-verification-findings.md), C20).
- Mega Drive and Sega CD: "Go to" → "Reset" and the interrupts in the debugger (C21), and the stack shown for the Sega CD's 68000.
- Mega Drive and 32X: the debugger shows which code has run, the percentage of the ROM, and the list of functions (C22).
- Memory viewer: searching an integer of any size finds the values that have 8 or 16 bits, too.
- Debugger of the Mega Drive, the Sega CD and the 32X: what comes after the end of a function isn't shown as code before it runs, and
  the battery-backed RAM of the cartridges doesn't fill the disassembly with one block for each byte
  ([saturn-verification-findings.md](docs/research/saturn-verification-findings.md), S16, S17).
- Debugger of the DS: "Find occurrences" lists each instruction once.
- Debugger of all consoles: no more additional line at the end of a block of 64 KB (S15).

## 2.2.1.1 (2026-12-26)

The first release of this project. A short version of this list is in [RELEASE_NOTES.md](RELEASE_NOTES.md).

### New: Atari 2600

- A new console core: 6507 (cycle by cycle, 2.56M SingleStepTests), TIA and RIOT, for NTSC, PAL, SECAM
  and PAL60 games; 47 variants of bank switching, the DPC chip and the Supercharger; joystick, paddles,
  driving controller and keypad, selected for each game; the debugger, cheats, save states, rewind,
  movies, netplay and Lua. The TIA, the cartridge types and their detection are ported from Stella.
- Checked against Stella frame by frame (picture, RAM and every sound sample) on generated cartridges:
  [atari-verification-findings.md](docs/research/atari-verification-findings.md).

### New: Atari 7800

- 6502C, MARIA, TIA and POKEY (1 or 2 chips), NTSC and PAL; SuperGame, Activision, Absolute and bank set
  cartridges; 2-button joystick, light gun and the console's switches; the same tools as for the 2600.
- Checked against the circuit of the k7800 core (run with Verilator), access by access and pixel by pixel.

### New: Atari Lynx

- 65C02 (2.53M SingleStepTests), Suzy and Mikey (ported from Gearlynx), cartridges with save RAM or EEPROM, no boot
  ROM needed; rotated games; the same tools as for the 2600.
- Checked against Gearlynx after every instruction of 3,850 generated programs. The speed of the memory follows
  recordings of a real console.

### New: Nintendo DS

- The core of melonDS (exact copies of its files, in `MelonDS/`): both screens, touch screen with the mouse, sound, saves;
  Action Replay cheats, save states, rewind, movies, Lua, memory viewer with freeze and unfreeze, memory search. No BIOS needed.
- The debugger for both processors (ARM9 and ARM7): breakpoints, steps, step back, disassembly, call stack, trace logger,
  profiler and watch.
- Checked with programs written for it, on Linux and Windows. Four problems of the engine that games would have shown are
  avoided (white screens in the second game, states loaded just after the start, wrong first picture after loading, the ARM7's
  division function): [nds-verification-findings.md](docs/research/nds-verification-findings.md).

### New

- Zipped Mega Drive games open.
- "Save As Uncompressed" and "Load As Uncompressed" for save states.
- Freeze and unfreeze for the Mega Drive's Work RAM in the memory viewer.
- "Check for updates" looks for this project's releases. Before, it would have replaced the application by the next version of
  the original MesenCE, which doesn't have the additional consoles. The version number has 4 parts: the version of MesenCE,
  and the number of this project's release.
- Help → About names the projects whose code was added, and the zip of a release contains their licenses.

### Fixed

- Windows: MesenCE no longer crashes at the start on a PC without a sound device.
- Mega Drive: the debugger windows of the Z80, of the Sega CD's 68000 and of the 32X's processors open (their pictures were
  missing), and the trace logger shows the registers of all these processors
  ([md-verification-findings.md](docs/research/md-verification-findings.md), C19).
- The help of the script window lists the processors and memories of all the consoles.
- Memory search: no error anymore when typing a 32-bit value ("Value was either too large or too small for an Int32"), and
  values above 2,147,483,647 work. With big memories (4 MB on the Nintendo DS), the window needs 1 GB less memory and doesn't
  slow down the application ([nds-verification-findings.md](docs/research/nds-verification-findings.md), N8).

## 2.2.1-fork.1 (2026-11-24)

The first release of this fork. Compared with upstream MesenCE 2.2.1 it adds three systems and
fixes emulation bugs found by differential tests, sanitizers and formal models.

### New: Mega Drive / Genesis

- A new console core: 68000 (ported from ares), Z80, VDP, YM2612 and PSG, for NTSC, PAL and
  Japanese consoles, with or without TMSS. Cartridges with battery RAM, serial EEPROM and the Sega
  mapper; 3- and 6-button pads, Team Player, Sega Mouse, Menacer and Justifier; Game Genie and Pro
  Action Replay cheats; the debugger, save states, rewind, movies, netplay and Lua.
- YM2612: Nuked-OPN2 (a cycle-accurate model of the chip die) is the default FM core; ymfm stays
  selectable as the faster option (Options → Mega Drive). Existing configurations keep the core they
  saved. ([findings C14, C15](docs/research/md-verification-findings.md))
- Sound balance: the PSG sits 2.8 dB lower against FM than in the first builds, matching Genesis
  Plus GX, PicoDrive and BlastEm (C16, C17). A DC blocker removes the YM2612's offset (C9).
- Accuracy fixes found by testing the whole library against Genesis Plus GX, PicoDrive and BlastEm
  (`mise run md-corpus`, [md-oracle-testing-strategy.md](docs/research/md-oracle-testing-strategy.md)):
  - The Z80's vertical-blank interrupt keeps its length (2,573 master clocks, measured in BlastEm)
    when a 68000 DMA stalls the bus (C13).
  - 68000 reads of the Z80 area without the Z80 bus return open bus, not `$FF` (Mega Games 3 in PAL,
    C10).
- Status: 1,119 of 1,130 cartridges in the local library agree with the reference emulators or
  differ for a reviewed reason (8, e.g. random attract modes); the 11 still flagged are listed in
  the findings.

### New: Sega CD / Mega-CD

- BIN/CUE discs with the Sega CD BIOS: sub CPU, program and word RAM, gate array, graphics chip, CD
  drive and controller, CD audio, RF5C164 PCM and backup RAM; Mode 1 cartridges (Flux) too. The sub
  CPU and its memory are in the debugger.
- All 31 discs tested reach their title screen, gameplay or FMV; 7 BIOS versions boot
  ([mcd-verification-findings.md](docs/research/mcd-verification-findings.md)).
- The PCM chip's level is halved to match the references (C12).
- Not yet supported: `.chd`, `.iso` + audio sets, the RAM cartridge, Sega CD 32X.

### New: 32X

- Both SH-2s (ported from ares, checked against 68,140 SingleStepTests), the 32X VDP and PWM sound.
  Runs with Sega's boot ROMs when present and MesenCE's replacement boot ROMs otherwise.
- 41 of 42 titles reach their title screen or gameplay with Sega's BIOS; Sega's Mars Check Program
  passes 159 of 161 tests ([32x-verification-findings.md](docs/research/32x-verification-findings.md)).
- Fixes since the 32X core was merged: SH-2 wait states and SDRAM burst timing from the
  Hardware Manual, the H32 picture, battery RAM through the bank window (36 Great Holes), PWM DC
  blocker and bus contention (C7-C9).

### Fixes in the other systems

- **NES:** OAM DMA restarted when a duplicated DMC DMA landed inside it (TLA+ model + test ROM);
  out-of-bounds reads in the HD Pack Builder (UBSan).
- **Game Boy:** `EI; HALT` with an interrupt pending returned past the HALT.
- **SNES / SA-1:** an extra cycle on read-modify-write instructions in emulation mode; SA-1
  vector-fetch cycles and NMI polling; three interrupt bugs on the 65816 and Z80.
- **GBA:** Thumb `PUSH` with an empty register list.
- **PC Engine:** decimal `SBC` with invalid BCD operands.
- **SPC700, Z80:** fixes from their SingleStepTests suites.

Logs: [docs/research/](docs/research/) (`*-verification-findings.md`).

### Tools and testing

- CPU test harnesses against the SingleStepTests suites (NES, Game Boy, SNES, SA-1, SPC700, Z80,
  GBA, PC Engine, 68000, SH-2), interrupt scenario harnesses, TLA+ models, save-state round trips,
  and recorded `.mtp` tests in `tests/` (all run by `mise` tasks; see [CLAUDE.md](CLAUDE.md)).
- `mesen-headless`: a native runner with bus traces, per-chip audio and state logs
  ([docs/headless.md](docs/headless.md)).
- CI runs ASan + UBSan over the whole Mega Drive console, including the vendored FM cores.
- Nix dev shell and `mise` tasks for building and testing.
