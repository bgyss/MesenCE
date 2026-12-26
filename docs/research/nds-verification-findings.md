# Nintendo DS: what was checked, and what was found

The console (`Core/NDS`) uses melonDS's core (`MelonDS/`, exact copies of its files, commit `068ef39`). This project doesn't
check the accuracy of melonDS itself: these checks are for everything around it (controls, save states, cheats, saved data,
memory viewer, frozen memory, speed), and for what melonDS expects from the program that uses it.

## How it is checked

`mise run test:nds`:

1. The files in `MelonDS/src` are the same as melonDS's (`MelonDS/vendor.py check`).
2. Six programs written for this (`tests/NDS`) run for 60 frames with random input. The checksums of each picture, of 8
   memories after each frame and of the sound must be the recorded ones: normally, with the 3D pictures drawn by another
   thread, with the memory viewer, with the debugger, and with garbage in newly allocated memory (N1).
3. `nds-check features`: the 12 buttons, touch positions (keys, mouse, both screen layouts), microphone, lid, Action Replay
   codes, frozen bytes, memory viewer, saved data, files that can't be used, save states, the debugger (below), and a game that
   runs in its own thread while another thread pauses it, changes memory, saves, loads and rewinds. The same checks also ran
   with AddressSanitizer.
4. `nds-check disassembly`: the text of 807 instructions (`tests/NDS/disassembly.txt`).
5. `savestate-roundtrip`: a state loaded in a new console gives the same complete state in each of the next frames.

The Windows build gives the same checksums as the Linux one (Clang on both; compared on 25 December 2026).

There are no commercial games in the tests.

## Findings

### N1. White screens in the second game: melonDS has variables without a start value

- **Reproduction:** run two consoles in the same process, or run one with `MALLOC_PERTURB_=170`: all the pictures of `screens`
  and `tiles` are white, or have another brightness, while RAM and sound are right.
- **Cause:** `GPU::MasterBrightnessA/B` and other members (valgrind lists reads in `Mic`, `NDS::Reset`, `NDS::ScheduleEvent` and
  `GPU::StartScanline`) are never set before they are read. New memory of the operating system is filled with zeros, which hides
  it until memory is used again.
- **Fix (in this project's code):** `NdsEngine::operator new` fills the memory with zeros. GCC could remove that
  (`-flifetime-dse`), so its builds use `-fno-lifetime-dse`. valgrind then finds nothing in the five programs.
- **Test:** `nds-check programs` compares runs in one process, and runs again with `MALLOC_PERTURB_=170`.

### N2. A state loaded just after the start stops the game: the shared RAM's mapping isn't restored

- **Reproduction:** `savestate-roundtrip` on `memory.nds`: 76 bytes of the shared RAM differ in the first frame.
- **Cause:** `NDS::DoSavestate` reads `WRAMCnt`, then calls `MapSharedWRAM(WRAMCnt)`, which returns at once when the value is
  equal to `WRAMCnt`. When the console had another mapping before (e.g. just after the start), the processors use the wrong
  half of the shared RAM. The ARM7's program is often there.
- **Fix:** `NdsEngine::LoadState` changes the mapping, then loads the state again, because the processors have already used the
  old addresses.
- **Test:** `memory.nds` has its ARM7 program in the shared RAM and changes the mapping: `nds-check` (save states) and
  `savestate-roundtrip` fail without the fix.

### N3. The first picture after loading a state is wrong

- **Reproduction:** compare the pictures after loading a state with the ones after saving it: the first one has the 3D picture
  of before, and no sprites on the first line. While rewinding, 3D games would blink twice per second.
- **Cause:** melonDS draws the 3D picture and the sprites of line 0 before the frame starts, and doesn't store them.
- **Fix:** `NdsEngine::DrawStartOfFrame` draws them again after loading. The thread for 3D pictures is stopped while the state is
  loaded, because its data changes.
- **Test:** `nds-check` (save states) compares every picture.

### N4. Rewinding stopped the emulation for 2 frames, twice per second

- **Measurement** (2-core virtual machine): 8 ms to save a state of 6.6 MB, 17 to 24 ms to compress it, on the emulation thread,
  every 30 frames.
- **Fix:** states above 2 MB are compressed by another thread (`RewindData`). About 9 ms stay on the emulation thread. The
  other systems have smaller states: nothing changes for them.
- **Test:** `nds-check` (running game: rewind) goes back and compares the program's own frame counter.

### N5. Cheats only work in the ARM7's vertical blank interrupt

Not a bug: like the real Action Replay, melonDS applies the codes when the game's ARM7 receives this interrupt. The first
test program didn't use interrupts, and its cheats did nothing. `idle7.c` uses the interrupt, like the games.

### N6. MesenCE crashed at the start on a PC without a sound device (Windows)

- **Reproduction:** start any version (also the ones before the DS) on a GitHub Windows machine, which has no sound device: access
  violation in `MesenCore.dll`. With `--noaudio` it starts.
- **Cause:** `WasapiSoundManager::InitializeAudio` went on with a null device after `GetDefaultAudioEndpoint` had failed.
- **Fix:** it returns, and the emulator runs without sound.

### N7. The ARM7's division function never ended with the replacement BIOS

- **Reproduction:** the ARM7 program of `debug.nds` calls `SWI 9` (division): it stays in the BIOS for ever, and its loop
  counter stays at 0.
- **Cause:** like the DS, melonDS lets the ARM7 read the BIOS below `$1204` only from code that is itself below this address. In
  the replacement BIOS, the division function is on both sides, and reads its own constants.
- **Fix (in this project's code):** `NdsEngine::IsOwnBiosAccess`: the BIOS can read itself. Games still can't read it.
- **Test:** `nds-check` (programs and debugger) with `debug.nds`.

### N8. Memory search: an error with 32-bit values (all consoles), and more than 1 GB of memory for the main RAM

- **Reproduction (Windows):** Debug → Memory Search, format "Unsigned", size "32-bit", "Specific value", type 99: "Value was
  either too large or too small for an Int32". Reported by a user with a DS game, but the console doesn't matter; "Hex" has the
  same problem. With a DS game, opening the window also takes 1.4 GB of memory and more than one core of the processor, and
  each search about 50 MB more.
- **Cause:** the text box converted the maximum (4,294,967,295) to the type of the value, an `int`. This code is in the original
  project. The window also had one object for each address, and updated all of them 30 times per second: 4 million for the main
  RAM. The addresses that didn't match were kept in sets, which "Undo" copied for each search.
- **Fix:** `MesenNumericTextBox` compares a value with its limits without converting them, and also writes its text again when only
  the format changes (99 was then read as hexadecimal 99). The value of the search is a 64-bit number, and keeps the same bits
  when the size or the format changes. The list (`VirtualList`) only creates the rows that are displayed, and the search keeps the
  addresses that match. ROMs of more than 8 MB (up to 512 MB) aren't read again for each frame.
- **Result (Windows):** 0.4 GB instead of 1.4 GB, more than half of it for the core's access counters (40 bytes for each address).
  The application's windows answer in less than 1 ms instead of 10. When the user types an address in the list, it is shown after
  0.3 seconds.
- **Test:** `mise run test:ui-number-box` does the same steps with the text box's code, for each type, limit, size and format. With the
  previous code it finds this error.

## The debugger

melonDS can call a function before each instruction, for its connection with GDB. This project gives it an own version of these
functions (`NdsGdbStub.cpp`), without changing melonDS's files. They are only used while a window needs them (debugger, trace
logger, profiler, scripts with memory callbacks), for each processor. When both processors are always busy, a frame takes 5 ms
normally, 10 ms with the memory viewer, 15 ms with the ARM9's debugger and 32 ms with both debuggers (2-core virtual machine).

What is checked, and against what:

- **Which memory an instruction uses** (`nds-check features ... instructions`): the engine doesn't tell when the ARM9 uses its
  own memory (ITCM and DTCM), so this is predicted from the instruction, before it runs. 4 x 200,000 random instructions (ARM and
  Thumb, both processors) run on the engine's processors: address, size, direction and number of the accesses must be the
  predicted ones, and jumps must be the ones that the disassembler reports.
- **Disassembler** (`NdsDisUtils`, ARMv5TE): compared once with GNU objdump on 173,127 ARM and 79,392 Thumb instructions with
  random opcodes. Only opcodes that ARM leaves undefined and the names' style are different. 807 of them are checked by `test:nds`.
- **Everything that the windows use** (`nds-check features ... debugger`, on `debug.nds`, which runs in its own thread like in the
  application): steps into, over and out of ARM and Thumb functions, calls through registers, software interrupts and
  interrupts, also between the two halves of a Thumb call; the call stack; breakpoints on instructions and on accesses to the
  main RAM, the DTCM and registers, with conditions; steps by frame and by line; changed registers and next instructions, also
  from ARM to Thumb; step back; the trace; the disassembly, also after the code in the RAM has changed; a Lua script with
  callbacks for instructions and accesses of both processors.
- **The values of the registers** (`$04000000`) are read without the effects that reading has for the console: the programs of
  `nds-check` give the same pictures, RAM and sound when all the registers are read after each frame. Registers that games can
  only write, the 3D engine's status and the FIFOs are shown as 0.
- **Save states in the middle of a frame:** with the debugger, a state is saved between two instructions, not only at the end of a
  frame. After loading it, both processors must run the same 180 instructions, and the memories must be the same after 3 frames.
  States saved at 7 different lines are also loaded without the debugger: the pictures and the memories of the next 20 frames
  must be the same, also with the thread for 3D pictures. The first version started this thread in the middle of the frame: it
  counts the lines that are ready, and all the next pictures could show lines of the previous one.
- **Step back while no window needs the instructions** (for example from the trace logger, while both processors' logs are off):
  "step back" loads an older state and runs until the instruction before, but the functions that are called before each
  instruction were off then, so the console never stopped. They are now also used while a step back runs
  (`NdsConsole::NeedInstructionHooks`). `nds-check` does one with the windows of both processors closed.

## Judgment calls

- melonDS's replacement BIOS is always used, with settings for language, name, color and birthday, so that no files of a real
  console are needed. A few programs that need the real BIOS don't work.
- Only the interpreter is used, not the JIT compiler: the memory viewer and the debugger must see every access.
- The debugger shows the two halves of a Thumb `BL`/`BLX` as one instruction.
- The ARM9's BIOS is shown at `$0FFF0000` (`$FFFF0000` on the console): the debugger's tools use addresses of up to 28 bits.
- The memory viewer only colors the code that a processor runs while a window that needs its instructions is open.
- "Step back" keeps the states of the last 8 instructions (they are big): longer series of steps back take more time.
- The access colors of the memory viewer cost time: a game runs at 50 to 80 % of its maximum speed while a debugger window is open.
- The state contains 4 of the 16 MB of melonDS's main RAM: the rest only exists on the DSi.
- The save file is written 60 frames after the game's last write to its save memory, not only when the game is closed.
- A few files are copies of the cartridge whose first 2 KB of the program are still encrypted. The key is in the real BIOS, so
  they can't work: a message says so. They are recognized by the header's checksum of `$4000-$7FFF`, which is the one of the
  encrypted data.
- Freezing works on the main RAM, the shared RAM, the ARM7's RAM and the two TCMs, for writes of any size by both processors and
  by DMA. The TCMs are written again before each instruction, because melonDS doesn't use its bus functions for them.

## Not done

- The windows for tiles, tile maps, sprites, colors, events and registers.
- An assembler (the GBA doesn't have one either).
- Lua scripts can't change the value of an access to the ARM9's own memory (ITCM, DTCM) in a callback.
- Wi-Fi, DSi, GBA cartridges in the second slot, the real BIOS and firmware.
