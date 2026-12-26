# Atari: verification and testing findings

This is the log of how the fork's Atari cores (`Core/Atari` and `Core/Lynx`) were checked, what the checks
found, and what is still open. They are new in this fork, so there is no "before" version: the findings are
the errors found while they were written, and the deliberate differences from the reference emulators.

Snapshot: 2026-12-25, x86-64 Linux.

## Atari 2600

### Summary

| # | Area | Result | Status |
|---|---|---|---|
| A1 | 6502 (`Core/Shared/Processors/M6502`) | 2,560,000 of 2,560,000 SingleStepTests `6502` tests: registers, RAM and the bus access of every cycle, decimal mode and unofficial instructions included | **Clean** |
| A2 | TIA + RIOT | 1,300 random cartridges run 60 frames in MesenCE and in Stella: every pixel, the 128 bytes of RAM and every sound sample are compared | **Clean** (exceptions explained below) |
| A3 | Bank switching | 47 variants (size, RAM) of 33 cartridge types, plus DPC, FE and the Supercharger, against Stella with random reads, writes and bank changes | **Clean** (differences listed below) |
| A4 | Detection | Cartridge type and controllers: same result as Stella on 2,052 files | **Clean** |
| A5 | Save states | 222 cartridges continue identically after a save and a load in a new console | **Clean** |
| A6 | Controllers, switches, cheats, freeze | `atari-check inputs` | **Clean** after one fix (A6 below) |
| A7 | Commercial games | None was available for these tests | **Open** |

### How to reproduce

| Task | What it runs |
|---|---|
| `mise run test:m6502-cpu` | `tools/m6502-singlestep` on [SingleStepTests/65x02](https://github.com/SingleStepTests/65x02) `6502` (downloads about 1.1 GB into `bin/`) |
| `mise run test:atari2600` | Generates 221 cartridges (`tests/Atari/2600/gen.py`, no game data), compares the checksums of 60 frames of picture, RAM and sound with `tests/Atari/2600/expected.txt`, runs the input checks, and the save-state round trip |
| `mise run test:savestate -- <roms>` | The round trip accepts `.a26` files |

`expected.txt` was recorded from MesenCE when it matched Stella on these cartridges, so the task
needs no other emulator.

### Reference

[Stella](https://stella-emu.github.io) 8.0_pre (GPL v2 or later), built as a libretro core. The TIA
(`AtariTia`, `AtariTiaObjects.h`), the sound mixing, the frame detection, the cartridge types and the
signatures that identify them are ported from it; each file names its source. This means that A2 and
A3 show that the port is faithful. They are not an independent check of the hardware: an error in
Stella would be in both. The CPU, the RIOT, the memory map, the debugger and the input code are not
ports.

### A1. CPU

The engine is a template that runs one bus access per cycle, and is shared by the 2600 (6507) and
the 7800 (6502C "Sally"). `tools/m6502-singlestep` runs it on a flat 64 KB RAM. The
unstable instructions (`ANE`, `LXA`, `SHA`, `SHX`, `SHY`, `TAS`) give the values of the suite.

### A2. Picture and sound

`tests/Atari/2600/kernels.py` writes cartridges that draw frames with random, valid accesses to all
the TIA registers at random moments of the lines (objects, sizes, copies, positions, `HMOVE` at any
cycle, `RSYNC`, `VBLANK`, collisions, sound, `INC` on write-only registers, `PHP` with the stack on
the TIA), use the timer, and store what they read in RAM.

Results for 60 frames: 897 of 900 NTSC cartridges and 309 of 400 PAL cartridges are identical in every
pixel, byte and sample. The others differ for these reasons:

| Cartridges | Difference | Reason |
|---|---|---|
| 86 PAL | Sound only | Stella drops blocks of 262 samples when frames are longer than a TV frame, because its audio queue is full. All the other samples are the same ones |
| 5 PAL | Picture | One frame of three is 2 lines long. Stella shows the previous picture again, MesenCE shows a black one |
| 1 PAL (one of the 86) | 2 pixels | Stella repeats the picture of the previous line when no register has changed. Right after `RSYNC` this is wrong: an object that goes past the right edge continues at the left of the next line |
| 2 NTSC | RAM | Only when the joystick or a switch is held from the start: Stella applies it during the first frame, MesenCE before it |
| 1 NTSC | Not run | Random bytes make it look like the unsupported type GL |

### A3. Cartridges

`banks.py` and `special.py` write one cartridge per variant. Each one fills the ROM with random bytes,
does a few hundred random reads, writes and bank changes per frame (through mirrored addresses too),
and keeps what it reads in RAM.

Cartridges whose random bytes look like another type (they are detected as this type in both emulators)
or that read memory that nobody has written show the power-on values, which are random in Stella. The
others are identical, except for these differences, on purpose:

| Type | Stella 8.0_pre | MesenCE | Why |
|---|---|---|---|
| DPC | The chip's sound clock is 20 kHz / 1193191.67 Hz of the CPU's clock | 20 kHz / 1193181.67 Hz | The 2600's clock is 3579545 / 3 Hz. With Stella's number, the DPC cartridges are identical |
| DPC | The random number advances when the chip or a bank address is accessed | On every access to the cartridge | What the chip does, says the comment in Stella, which skips it to save time |
| 3E | A bank number that doesn't exist selects a wrong area | The number wraps around | The unused address lines are not connected |
| 3F | Reads and writes of `$00-$3F` don't reach the TIA | They do | The cartridge only listens to the bus |
| FC | A write to `$1FFC` doesn't change the bank | It does | Same latch as a read |
| 0840 | `$0880` doesn't reach the RIOT | It does | The cartridge only listens to the bus |
| RAM in the cartridge | Reading a write address gives a random value | It gives (and stores) the last value on the bus | No chip drives the bus |
| Picture | A line that isn't finished when the frame ends is discarded | It is kept | It was drawn |

Not supported, but recognized (a message gives the type): FA2, DPC+, CDF, BUS, CTY, ELF, MVC, MDM, GL,
4A50, TVBOY, EFF, DEVC. Most of them have an ARM processor that runs the game's own code.

### A4. TV format

In this order: the list of games (`Atari2600GameDatabase.inc`, generated from Stella's properties by
`tools/atari2600-database`), the name of the file (`(PAL)`, `(NTSC)`, `(SECAM)`, `PAL60`, `NTSC50`,
`PAL-M`..., with the rules of Stella), the text "PAL60" in the ROM, and last the number of lines of the
first 60 frames, with the console run in advance.

Found by the project's cartridges: MesenCE only knew the names in parentheses, so `kernel_pal_100.a26`
was PAL in Stella and depended on the number of lines in MesenCE. **Fixed**; `format_*.a26` checks the
names.

### A6. Controllers

`atari-check inputs` runs a cartridge that stores the state of all the controller lines in each line
of the picture, and checks: both joysticks, the five switches, the four paddles (position and button),
the driving controllers in both directions, the 24 keys of the keypads, no controller, cheat codes
(with and without a compare value, and at a mirrored address) and frozen memory.

- **Keypad one row late: fixed.** The lines `INPT0-3` were only updated when the CPU read them, so the
  charge of the line started from the wrong moment when the game selected another row. They are now
  updated when the game writes to port A.

### Not checked

- Commercial games (A7).
- The Supercharger with a tape recording (`.wav`): not supported. The files made of 8448-byte blocks are.
- Light gun, Trak-Ball, AtariVox, SaveKey, Kid Vid, CompuMate, MindLink and the other rare controllers: not supported.
- The random values of a real console at power-on: MesenCE has the same RAM options as its other consoles.

## Atari 7800

### Summary

| # | Area | Result | Status |
|---|---|---|---|
| B1 | MARIA, CPU timing, interrupts | 400 random NTSC cartridges (4 frames): every bus access of the CPU (address, value, moment), every interrupt and every pixel are compared with the k7800 circuit. 395 identical; the other 5 use display lists outside of any memory. The 122 pictures of the project's test (93 NTSC, 29 PAL) are identical during 60 frames | **Clean** |
| B2 | POKEY | 200 random programs of 200,000 cycles: level of the output, random numbers, interrupts, keyboard scanner. 200 identical | **Clean** |
| B3 | Cartridges | 167 combinations of type, size, RAM and sound chip against the circuit's `cart.sv`, with random reads, writes and DMA. 162 identical; the other 5 don't exist (listed below) | **Clean** |
| B4 | Programs | 36 samples of [7800basic](https://github.com/7800-devtools/7800basic) run, and show what their sources describe; the music programs play | **Clean** (checked by eye) |
| B5 | Save states | 173 test cartridges and the 36 samples continue identically after a save and a load in a new console | **Clean** |
| B6 | Controllers, switches, light gun, cheats, freeze | `atari-check inputs` | **Clean** after one fix (B6 below) |
| B7 | Commercial games | None was available for these tests | **Open** |

### How to reproduce

`mise run test:atari7800` generates 172 cartridges (`tests/Atari/7800/gen.py`, no game data), compares the
checksums of 60 frames of picture, RAM and sound with `expected.txt`, and runs the input checks and the
save-state round trip. `expected.txt` was recorded from MesenCE when the pictures matched the circuit, so
the task needs no simulator.

### Reference

The MiSTer core [Atari7800_MiSTer](https://github.com/MiSTer-devel/Atari7800_MiSTer) (k7800, by Jamie
Blanks, MIT) describes the console's chips at the level of the registers. MARIA, the bus and the CPU's
stops, POKEY (`rtl/Pokey`) and the cartridges (`rtl/cart.sv`) were translated to C++ with Verilator, and
run in lockstep with MesenCE. `AtariMaria`, `AtariPokey` and `Atari7800Cart` follow the same core (each file
names its source) and were corrected until they matched, so B1-B3 show that both agree. They are not
an independent check of the hardware: an error in the k7800 core would be in both.

### B1. MARIA and the CPU

`tests/Atari/7800/pictures.py` writes cartridges with random display lists (every type of object, in ROM
and RAM, with holes, characters of 1 or 2 bytes, all the read modes) and a random program that uses the
RAM, the TIA, the RIOT and its timer, `WSYNC` and interrupts, and changes the colors, the modes and the
lists in the middle of the picture. What the comparison showed:

- Lines have 454 clocks. MARIA asks for the bus at clock 440 when `CTRL` allows it. The bits of `CTRL`
  need 5 clocks: a later write changes the next line's DMA only.
- If the program disables the DMA between the request and the moment the CPU stops, there is no DMA, but
  the CPU still loses 1 or 2 cycles, and the last display list interrupt can occur again.
- Colors change 2 clocks after the write, the color kill bit 4, and the read mode 5. Nothing is drawn after
  clock 413.
- The CPU's bus keeps its last value during the DMA, and is slower after it if the last address was one of
  the slow chips.
- 6502: a taken branch that doesn't cross a page delays an NMI seen in its second cycle; the NMI line is
  ignored during the 2 reads of a vector; an NMI that occurs while the previous one saves the registers
  is lost.

The 5 cartridges that still differ change the address of the list of lists in the middle of a line, and end
up with display lists in `$0000-$17FF` or `$2800-$3FFF`, where nothing answers.

A first version of the comparison stopped too early on 252 of the 400 cartridges, because it checked the
address of the lists before the program had enabled the DMA. It now runs all of them to the end, which is
how the lost NMI was found.

### B2. POKEY

The noise generators, the dividers, the reload delays (3 or 6 cycles), the high-pass filters, the two-tone
mode, the interrupts and the keyboard scanner follow the circuit cycle by cycle. **Fixed** by the comparison:
registers change in the cycle that follows the write (after the channels that run at the CPU's speed, and
before the other ones), `STIMER` has the same reload delay as the channels, and the scanner stops at once when
`SKCTL` disables it. The levels of the output are the measurements of Avery Lee (Altirra Hardware Reference
Manual, appendix E). The serial port is not emulated: nothing is connected to it on this console.

### B3. Cartridges

Not identical, and left as they are:

| Combination | Circuit | MesenCE | Why |
|---|---|---|---|
| SuperGame of 64 KB with "bank 6 at $4000" | Reads past the end of the ROM | The bank number wraps around | There is no bank 6 |
| Bank sets of 2 x 32 KB (4 variants) | `$4000-$7FFF` shows the first bank | Nothing answers | Not documented; 32 KB cartridges have nothing there |

Not supported: Souper (a message says so), the YM2151, COVOX, Minnie and SN76489 sound chips, the High Score Cartridge and
the Expansion Module.

### B6. Controllers, cheats

`tests/Atari/7800/inputs.py` stores the state of the inputs in the RAM. Checked: the directions of both
joysticks, their 2 buttons in the two-button and the one-button modes, the five switches (Pause included), the light
gun at 9 positions of the screen, cheat codes and frozen memory.

- **Cheat codes for the zero page had no effect: fixed.** `$40-$FF` and `$140-$1FF` are other addresses of
  `$2040-$20FF` and `$2140-$21FF`. The code used the address of the cheat, the memory the other one.

### Not checked

- Commercial games (B7).
- The BIOS: games start directly, as after the BIOS.
- 2600 games in the 7800: they run in the 2600.
- The random values of the RAM at power-on: same options as the other consoles.

## Atari Lynx

### Summary

| # | Area | Result | Status |
|---|---|---|---|
| L1 | 65C02 (`Core/Shared/Processors/M65C02`) | 2,530,000 of 2,530,000 SingleStepTests `rockwell65c02` tests (253 opcodes): registers, RAM and the bus access of every cycle, decimal mode included. The other 3 opcodes depend on the maker of the chip (below) | **Clean** |
| L2 | Mikey, Suzy, memory | 2,800 random programs (5 frames) and 1,050 with random buttons (20 frames), in lockstep with Gearlynx: the clock, the registers, the timers, the sound channels, the serial port, the state of the sprite engine and the display after every instruction, the RAM and every pixel after every frame. 3,848 identical; the other 2 read the buttons in the instruction where they change | **Clean** |
| L3 | Cartridges, EEPROM | 1,000 random cartridges (sizes, LNX and LNX2 headers, banks, save RAM, `AUDIN`) and 120,000 EEPROM commands. All identical | **Clean** after one fix (L3 below) |
| L4 | Speed of the memory | Measured on recordings of a real Lynx II (below) | **Differs from the reference, on purpose** |
| L5 | Programs | cc65's samples and a small game with scaled, stretched and tilted sprites, collisions, buttons and text run, and show what their sources describe | **Clean** (checked by eye) |
| L6 | Save states | 805 programs, saved at 3 different moments, continue identically in a new console | **Clean** |
| L7 | Buttons, rotation, cheats, freeze, saved data | `lynx-check inputs` | **Clean** |
| L8 | Commercial games | None was available for these tests | **Open** |

### How to reproduce

| Task | What it runs |
|---|---|
| `mise run test:m65c02-cpu` | `tools/m6502-singlestep --cpu 65c02` on [SingleStepTests/65x02](https://github.com/SingleStepTests/65x02) `rockwell65c02` (downloads about 1.1 GB into `bin/`) |
| `mise run test:lynx` | Generates 190 programs, 51 cartridges and 3 button tests (`tests/Atari/Lynx/gen.py`, no game data), compares the checksums of 20 frames of picture, RAM and sound with `expected.txt`, runs `lynx-check inputs`, and the save-state round trip |

`expected.txt` was recorded from MesenCE when it matched the reference on these programs, so the task needs no
other emulator.

### Reference

[Gearlynx](https://github.com/drhelius/Gearlynx) (Ignacio Sanchez, GPL v3 or later), built as a library with the
changes listed in L4. Mikey (`LynxMikey`), Suzy (`LynxSuzy`) and the list of games that need more than their
header says (`LynxGameInfo.cpp`) are ported from it; each file names its source. So L2 and L3 show that the port
is faithful. They are not an independent check of the hardware: an error in Gearlynx would be in both. The CPU,
the memory's timing, the cartridge, the EEPROM, the boot ROM's replacement, the debugger and the input code are not
ports.

The first version of the sprite programs compared nothing: they never wrote `SDONEACK`, without which the CPU
doesn't sleep and no sprite is drawn. Counting the lines of the sprite engine that ran (41 of 1,094) showed it. The
programs used for L2 run 1,071 of them; the others are guards for impossible values.

### L1. Opcodes that depend on the maker

The Lynx's CPU is VLSI's version of the 65C02 with Rockwell's bit instructions. `$CB` and `$DB` take 1 byte and
1 cycle (`WAI` and `STP` only exist in WDC's version), and `$5C` 3 bytes and 8 cycles, as in Gearlynx and
[Felix](https://github.com/laoo/Felix), whose source quotes measurements for `$5C`. The files of the suite for
these opcodes come from another version, and are skipped.

### L3. EEPROM

`tests/Atari/Lynx/carts.py` sends valid and random commands to the 6 sizes of the 93Cx6 EEPROMs, with 8 and 16 bits.

- **Extra bits wrote the value again: fixed.** After the last bit of a write, more clocks went on filling the
  data register, and the next one wrote it. The command now ends with its last bit.

The time that a write takes isn't compared: Gearlynx has none, MesenCE uses 3 ms (judgment call: it depends on the chip).

### L4. Speed of the memory

The CPU's cycles take 5 clocks (16 MHz), or 4 in page mode. The documentation doesn't say when page mode is used,
and the emulators have different rules. Gearlynx's repository has recordings of the memory's pins (`RAS`, `CAS`,
`A0-A7`, at 100 MHz) of a real Lynx II while it runs games. They show each address, so also what the CPU does. In
the recordings `batman`, `crystal_mines`, `kracy_ace` and `lemmings`:

| Rule | Evidence |
|---|---|
| 4 clocks when the CPU reads the program, if the previous access was also a read of the program, in the same block of 16 bytes and not its last byte | In the 3 games that use page mode, 612,666 reads of the next byte and 11,095 reads of the same one (the byte that follows an instruction without an operand or a taken branch) take 4 clocks |
| Every other cycle takes 5, and the next read of the program too: data, stack, the internal cycles (they read the last byte of the instruction again), and the first read after any jump | After `RTS`, `JMP` or a taken branch, the first read always takes 5 clocks, even in the same block |
| `JSR` reads its third byte after it has pushed the return address: 5 clocks | Every `JSR` |
| While an interrupt is requested, two fast reads can't follow each other | In the interrupt handlers of the 4 games: 5, 4, 5, 4... until the program acknowledges the interrupt |
| Bit 7 of `MAPCTL` disables page mode | `kracy_ace` has almost no fast read. The documentation calls this bit "sequential disable" |
| Reading a register of Suzy takes 9 clocks, writing one 5, reading the cartridge 15 | Constant intervals in the 4 games |
| The display reads 8 bytes in 28 clocks, the refresh takes 4 | The groups of 16 and 1 accesses between those of the CPU |

MesenCE follows these rules. Gearlynx (commit `ccff0c3`) differs, so the copy used as reference was changed: internal cycles were
always 5 clocks and kept the page open, indexed reads that cross a page had no extra cycle, `JSR` took 27 clocks,
reading Suzy 8, page mode was off until the first write to `MAPCTL`, a second access to a register in one
instruction waited twice, and the interrupts were only checked at the start of the instructions. These recordings
don't say what each access was for: the rules are the simplest ones that explain them all, not documented facts.

### L7. Buttons, saved data

`tests/Atari/Lynx/inputs.py` stores the state of the buttons in the RAM. Checked: the 9 buttons, a left-handed player
(`SPRSYS` bit 3), the direction of the picture and of the buttons for games that are played with the console on
its side (both sides), cheat codes with and without a compare value, frozen memory, and the save RAM and
EEPROMs of 29 cartridges after the console was turned off and on.

### Not checked

- Commercial games (L8).
- The original boot ROM: it is optional, MesenCE has a replacement that decrypts the start of the cartridges. `signed.lnx`
  checks it with the signed loader of [cc65](https://cc65.github.io).
- ComLynx: nothing is connected to the serial port. Its registers and timing are emulated, and the console receives
  what it sends, as on the real one.
- SD card cartridges: not supported (a message says so).
- The screen's slow response: "Blend frames" shows the average of two frames.
