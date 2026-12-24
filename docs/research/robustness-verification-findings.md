# Robustness verification findings: loaders and determinism

Findings from two property-based tools that cover every system:

- **Loader fuzzing** (`tools/fuzz`, [README](../../tools/fuzz/README.md)): libFuzzer feeds
  generated files to the code that reads ROMs, save states, patches, `.cue` sheets and archives,
  under UBSan and standard-library bounds checks. Property: no input crashes, hangs, exhausts
  memory or triggers undefined behaviour. Regression inputs: `tests/fuzz/<target>/`, replayed by
  `mise run test:fuzz`.
- **Random-input determinism** (`tools/determinism-check`, `mise run test:determinism`): random
  controller input, a pure function of (seed, frame, port, button). Properties, checked on a hash
  of the save state after every frame:
  - *replay*: a fresh console with the same ROM and input reaches the same state on every frame;
  - *save/load*: a save state taken at a random frame, loaded into a fresh console, continues
    exactly like the original.

  The save-state round trip (`test:savestate`) checks the second property with no input; random
  input reaches menus, game modes and mapper states that attract mode doesn't.

Each fix below carries a `MesenCE:` comment naming the harness that found it.

## R1: loader fuzzing, first round (2026-12-23)

Every harness ran 240 s, with seeds from the MesenTests ROMs, `tests/MD/synthetic`, built-in
patches, `.cue` sheets and archives (`tools/fuzz/seeds.py`). `fuzz_cue`, `fuzz_rom_gb`,
`fuzz_rom_nes`, `fuzz_rom_pce`, `fuzz_rom_ws` and `fuzz_state_md` found nothing. The rest found
these. Each regression input fails on the old code (checked by building the harness without the
fix) and passes on the fixed code.

### R1.1 Mega Drive and 32X: an odd reset PC ended the process

- **Input:** a cartridge whose reset vector (longword at 4) is odd. Regression input:
  `tests/fuzz/rom_md/odd-reset-pc.bin` (and `rom_32x`).
- **Cause:** `M68kCore::Reset()` fills the prefetch queue from the reset PC. An odd address
  raises an address error, which the core implements as a C++ exception (`AddressErrorAbort`)
  caught by the instruction loop. During reset nothing caught it, so the emulator called
  `std::terminate`. `mesen-headless` exited with "uncaught exception of type AddressErrorAbort".
- **Source:** MC68000 User's Manual 6.3.9: an address or bus error during reset processing is a
  double bus fault, and the processor halts.
- **Fix:** `Reset()` catches the abort and halts the CPU (`_halted`, the same state a double
  fault mid-run reaches).
- **Test:** `tests/fuzz/rom_md/odd-reset-pc.bin`, and the scenario "odd reset PC: address error
  during reset halts the CPU" in `mise run test:m68k-cpu` (`--scenarios`). The old core fails
  the scenario.

### R1.2 Master System: a 512-byte file emptied the ROM

- **Input:** a 512-byte `.sms` file (`tests/fuzz/rom_sms/header-only-512-bytes.bin`).
- **Cause:** `SmsConsole::LoadRom` strips a 512-byte copier header when the size is 512 mod 1024.
  On a 512-byte file that left an empty ROM; `log2(0)` gave -infinity, and converting it to
  `uint32_t` is undefined (UBSan: "-inf is outside the range of representable values").
- **Fix:** strip the header only when something follows it.

### R1.3 SNES: a header ROM size byte of 32 or more

- **Input:** a LoROM header with ROM size byte $EA
  (`tests/fuzz/rom_snes/rom-size-byte-234.bin`).
- **Cause:** `BaseCartridge::DisplayCartInfo` logged `0x400 << RomSize`; a shift by 234 is
  undefined.
- **Fix:** log "invalid header value" for values above 21 (4 GB). Only the log line used the
  byte; the cartridge size comes from the file.

### R1.4 UPS and BPS patches: a long size number

- **Input:** a UPS patch whose size field has no terminating byte for 5+ bytes
  (`tests/fuzz/patch/ups-long-number.bin`).
- **Cause:** `ReadBase128Number` shifted a 32-bit `int` by 35 and more (undefined).
- **Fix:** shift in 64 bits, and reject numbers longer than 8 groups (56 bits, beyond any size
  the patcher could allocate). Same code in `BpsPatcher`.

### R1.5 Save states: a value size near 4 GB

- **Input:** save states whose value-size field is near 2^32 (`tests/fuzz/state_gb/` and
  `state_snes/value-size-wraps.bin`). libFuzzer reported timeouts.
- **Cause:** `Serializer::LoadFrom` checked `i + valueSize > size` in 32 bits. The sum wrapped
  around, so the check passed and `i` moved backwards: an endless loop, or a value recorded past
  the end of the buffer and read when the console loaded it. Also `_data[i + 3] << 24` shifted an
  `int` into the sign bit (undefined) for bytes of $80 and more.
- **Why it matters:** save states come from users and, in netplay, from the server.
- **Fix:** compare `valueSize > size - i`; cast the top byte to `uint32_t` before shifting.

### R1.6 NES save states: an out-of-range MemoryAccessType

- **Input:** `tests/fuzz/state_nes/invalid-memory-access-type.bin`.
- **Cause:** the CPU memory map's access types are saved as `MemoryAccessType`, an unscoped enum
  with no fixed underlying type, whose valid values are -1 to 3. Loading any other value was
  undefined (UBSan: "load of value 2883587, which is not a valid value for type
  MemoryAccessType").
- **Fix:** `enum MemoryAccessType : int`, the size it already had: every `int` is then a valid
  value, and the save-state format is unchanged.

### R1.7 Zip archives: an entry that declares a huge size

- **Input:** a 512-byte zip (`tests/fuzz/archive/zip-huge-declared-size.bin`); libFuzzer
  reported more than 6 GB allocated.
- **Cause:** `ZipReader::ExtractFile` called `mz_zip_reader_extract_file_to_heap`, which allocates
  the size the central directory declares. `GetFileList` used a name from `file_stat` even when
  the call failed (uninitialised).
- **Fix:** look the entry up and refuse entries over 1 GB (`ZipReader::MaxEntrySize`; the largest
  ROMs are 64 MB); skip entries whose `file_stat` fails.

### R1.8 7z archives: a file name of 1000+ characters overflowed the heap

- **Input:** a 7z whose entry name is 1,200 characters (`tests/fuzz/archive/long-name.7z`, made
  with `7z a -si<name>`). Found while checking the archive readers alongside R1.7. On the old
  code `fuzz_archive` stops on it with a libc++ bounds-check trap.
- **Cause:** `SZReader` read entry names with `SzArEx_GetFileNameUtf16` into a fixed buffer of
  2,000 bytes (1,000 UTF-16 units). The function writes the whole name: a heap overflow.
- **Fix:** `SZReader::GetEntryName` asks for the name's length first and sizes the buffer from
  it.

### R1.9 `.cue` sheets: no FILE, no TRACK, missing fields

Found by `fuzz_cue` before it ran: the harness's first empty input crashed.

- **Inputs:** `tests/fuzz/cue/empty.cue`, `file-without-track.cue`, `index-without-time.cue`,
  `pregap-without-time.cue`.
- **Cause:** `CdReader::LoadCue` (PC Engine CD and Sega CD) indexed `disc.Tracks[size() - 1]`
  and each file's last track with no check that they existed; `PREGAP` and `INDEX` read their
  fields with no check of the field count.
- **Fix:** reject a sheet with no FILE, a FILE with no TRACK, and PREGAP/INDEX lines with
  missing fields, logging why.

### R1.10 Sega CD save states: a deferred-write count past the queue

- **Found by:** reading `McdUnit::Serialize` while writing the TLA+ model (mcd findings S6).
- **Cause:** `_deferredCount` came straight from the save state, and `ApplyDeferredWrites` read
  that many entries from the fixed queue.
- **Fix:** a count above `MaxDeferredWrites` loads as an empty queue.

## R2: patches, second round (2026-12-23)

With R1.4 fixed, `fuzz_patch` got past the size fields. A 5-second smoke run of `run.sh` and
two longer runs (4 and 5 minutes) found the rest of the patchers' trust in the patch. All six
inputs are in `tests/fuzz/patch/`. On the code before R1 each fails the harness (a libc++ bounds
trap or a UBSan error), except `ups-huge-output-size.bin`, which takes 16 s and 807 MB.

| Input | Patcher | What the old code did |
|---|---|---|
| `ups-output-smaller-than-input.bin` | UPS | copied the whole input into an output the patch declared smaller: a heap overflow |
| `ups-write-past-output.bin` | UPS | `output[pos] ^= x` with no bound on `pos` |
| `bps-source-read-past-input.bin` | BPS | SourceRead read `input[outputOffset]` past the end of the input |
| `ips-empty-rle-at-end.bin` | IPS | an RLE record of 0 bytes at the end of the output took `&output[size()]` |
| `ups-huge-output-size.bin` | UPS | a 28-byte patch declaring a 2-byte input and an 807 MB output: allocated, zero-filled and CRC'd it, then failed the input CRC check |

- **Fixes:**
  - UPS and BPS reject a patch whose declared input size isn't the input's size, before
    allocating. The input CRC check at the end already rejected such patches (Flips and beat
    check the size too); now it's rejected before allocating.
  - Declared output sizes over 1 GB are refused (`MaxOutputSize`, the bound `ZipReader` uses).
  - UPS copies only as much of the input as fits and bounds every write.
  - BPS bounds SourceRead by the input, and TargetRead stops at the end of the patch.
  - IPS fills RLE records through iterators.
- **Judgment call:** the 1 GB bound. The largest ROMs MesenCE loads are 64 MB. Reviewed and
  kept by the maintainer (2026-12-24).
- **`run.sh`:** fuzzing now exits 1 when a run saves a crash, timeout or out-of-memory input.
  libFuzzer's slow-unit reports (over 10 s) are kept but don't fail the run: `-timeout=30`
  catches hangs.

## R3: second round over all harnesses (2026-12-23)

Every harness ran 240 s again, on the fixed code. `cue`, `archive`, `patch`, `rom_gb`, `rom_pce`,
`rom_ws`, `rom_md`, `rom_32x`, `state_md`, `state_nes` and `state_snes` found nothing new.

### R3.1 NES: iNES and NSF files shorter than their header

- **Input:** a 15-byte file starting `NES\x1a` (`tests/fuzz/rom_nes/ines-15-bytes.bin`; UBSan:
  bus error in `CRC32::crc32_16bytes`).
- **Cause:** `RomLoader` only requires 15 bytes, but `iNesLoader` copies a 16-byte header. Its
  data size then wraps around to about 4 GB, and the CRC of the PRG/CHR data reads far past the
  buffer. `NsfLoader` has the same gap: it reads a 128-byte header from any file and copies
  `size - 0x80` bytes of PRG.
- **Fix:** both loaders reject files shorter than their header.
- **Test:** `ines-15-bytes.bin` crashes the old harness. `nsf-shorter-than-header.bin` (20 bytes)
  doesn't fail under UBSan: its 108-byte over-read needs ASan, so the Linux CI job is the one
  that covers it.

### R3.2 SNES: BS-X memory packs under 1 KB

- **Input:** `tests/fuzz/rom_snes/bsx-pack-under-1k.bin` (UBSan: "-inf is outside the range of
  representable values of type 'unsigned char'", `BsxMemoryPack.cpp:19`).
- **Cause:** the pack size register is computed as `log2(size >> 10)`, which is -infinity for
  packs under 1 KB. That includes the empty pack MesenCE creates when the BS-X BIOS is loaded
  directly, so this ran on every such load, not only on fuzzed input.
- **Fix:** 0 for packs under 1 KB. That's what both arm64 and x86-64 produced for the undefined
  conversion, so behaviour is unchanged.

### R3.3 Master System / Game Gear: each load leaked 48 KB

- **Found by:** `rom_sms` running out of memory (4 GB) after about 90,000 loads. Memory grew
  steadily; no single input was large.
- **Cause:** `SmsPsg` had no destructor. Its sample buffer and two `blip_buf`s (about 48 KB)
  leaked on every SMS, GG or SG load, in normal use as well. `SmsMemoryManager` never freed the
  BIOS copy either.
- **Fix:** `SmsPsg::~SmsPsg` frees them, as `PcePsg` and `GbApu` do; `SmsMemoryManager` frees
  `_biosRom`.
- **Test:** `run.sh --regress` now also loads each ROM harness's inputs, and seeded mutations of
  them, 300 and then 3000 times. Memory may not grow by more than 16 MB. Without the fix
  `rom_sms` fails (61 → 169 MB); with it, memory stays flat (50 → 50 MB).

### R3.4 Game Boy save states: an APU channel timer of 0 hung the emulator

- **Input:** `tests/fuzz/state_gb/apu-timer-zero.bin` (libFuzzer timeout, in `GbApu::Run`).
- **Cause:** `GbApu::Run` advances all channels by the smallest channel timer. A disabled
  channel never reloads its timer, so a timer of 0 from a save state meant steps of 0 clocks
  forever. A square or wave frequency of 2048 or more (registers hold 11 bits) gives the same
  result through `(2048 - Frequency) * n`.
- **Fix:** when a state is loaded, each channel masks its frequency to 11 bits and turns a timer
  of 0 into 1. A running channel never holds either value (every timer reload is at least 2), so
  valid states load unchanged. The check runs on load, not in the per-clock loop.

## R4: third round, and the determinism checker on 844 ROMs (2026-12-23)

### R4.1 Save states whose clocks disagree: Game Boy APU and NES PPU hangs

The third fuzzing round (240 s per harness, all fixes above in place) found nothing in the ROM,
patch, `.cue` or archive harnesses. It found two more save-state timeouts, both from one pattern:
a component that catches up to the CPU's clock, loaded from a state whose own clock is far behind.

- **Game Boy** (`tests/fuzz/state_gb/apu-clock-far-behind.bin`): `GbApu::Run` runs
  `GetApuCycleCount() - _prevClockCount` clocks, up to 4 billion. Worse, `_clockCounter` (the blip
  buffer time of the next audio change) grew with them, and `blip_add_delta` doesn't check its
  time against the buffer size: an out-of-bounds write. A loaded `_clockCounter` past the buffer's
  capacity did the same directly.
  - **Fix:** after a state is loaded, `Gameboy::Serialize` sets `_prevClockCount` to the APU cycle
    count. Saving runs the APU first, so in every saved state they are already equal. A loaded
    `_clockCounter` past the blip buffer's capacity (`blip_clocks_needed(MaxSamples)`) becomes 0.
- **NES** (`tests/fuzz/state_nes/ppu-clock-far-behind.bin`): `NesPpu::Run` catches up to the CPU's
  master clock one PPU cycle at a time.
  - **Fix:** after a state is loaded, a PPU clock more than 1000 master clocks behind the CPU's is
    moved up to it. Saved states have them within a few clocks.
- Both repairs run only when a state is loaded and change only states no running console saves.
  They add nothing to the emulation loop.

### R4.2 Determinism checker: 844 ROMs

`test:determinism`, 600 frames of random input from seed 1 and 3 save points per ROM:

- 150 Mega Drive and 40 32X titles: all pass.
- 44 NES `[!]` dumps and 610 MesenTests ROMs (all systems but GBA):
  - first run: 646 pass, 8 fail (R4.3 and R4.4);
  - after the R4.3 fix: 650 pass, 0 fail, and 4 `KNOWN` (R4.4: whichever WonderSwan ROMs a
    second happened to pass during).
- An earlier batch, with power-on RAM left random (the default), failed at frame 1 on NES, SNES,
  GB, WS and PCE. The checker now zeroes power-on RAM, as recorded tests do.

### R4.3 NES mappers 49 and GN-45: a loaded state lost a multicart register

- **Found by:** the save/load property on *Super HIK 4-in-1* (mapper 49): a state saved at
  frame 4 ran 2 CPU cycles ahead after loading, with or without input.
  `tools/savestate-roundtrip` reproduces it with no input: `mapper.prgMode: expected 1, actual 0`.
- **Cause:** `MMC3_49` declared its own `_prgMode`, hiding `MMC3::_prgMode`. Both were saved
  under the key `prgMode`. A release build writes both values and, on load, keeps the first
  (debug builds throw "Duplicate key"), so the multicart's mode got MMC3's value. Also,
  `MMC3::Serialize` maps the banks before the subclass loads its own fields, and nothing mapped
  them again. A sweep of every NES mapper class for members that hide a base-class member found
  one more: `BmcGn45::_wramEnabled`.
- **Fix:** rename both members (`_multicartPrgMode`, `_multicartWramEnabled`), and remap the
  banks after loading. A state saved by an older build loads these two fields as 0. Before the
  fix they loaded MMC3's value, so such states were already wrong.
- **Test:** `tests/savestate/nes_multicart.py` builds two 32 KB ROMs that set each multicart
  register (mapper 49's PRG mode, GN-45's latch) while leaving MMC3's same-named field at 0.
  `mise run test:savestate-all` round-trips them. A core without the fix diverges on both
  (`mapper.prgMode: expected 1, actual 0`, `mapper.wramEnabled: expected 1, actual 0`). The
  commercial ROM passes too, but it isn't redistributable.

### R4.4 WonderSwan Bandai 2003 carts: the RTC follows the host clock (by design, not changed)

- **Found by:** the replay property, intermittently, on 7 to 12 of the 14 WonderSwan test ROMs
  (they declare the Bandai 2003 mapper, which has an RTC). The only differing field was
  `cartRtc.lastUpdateTime`, the host time in seconds, which changes when a second passes
  between two runs. The checker now keeps every frame's state, so it can show such a one-off
  difference field by field. Two more runs afterwards agreed, which had hidden it.
- **Cause:** `S3511ARtc` (WonderSwan Bandai 2003 and WonderWitch, GBA carts) reads
  `system_clock` whenever the game reads the clock. The Game Boy's MBC3 RTC counts emulated time
  while running instead, and uses host time only for the time between sessions.
- **Consequence:** for those carts, a movie or a netplay session isn't reproducible once the game
  reads the clock. Test ROMs that never read it are unaffected apart from that field.
- **Judgment call, not changed:** this is upstream's design, and changing it (emulated time while
  running, host time between sessions, as MBC3 does) would change how those carts keep time. The
  checker reports a difference limited to RTC fields as `KNOWN` and doesn't count it as a
  failure.
- **Decision (maintainer, 2026-12-24):** keep following the host clock. The `KNOWN`
  classification stays.

## R5: the first Linux CI run (ASan + UBSan, clang 18, x86-64) (2026-12-23)

The `fuzz-regress` workflow's first run replayed the same regression inputs on Linux and failed
5 of 11 targets. All five are undefined behaviour that the local build (Nix clang 21, arm64,
macOS) doesn't report: glibc declares `memcpy`'s pointers `nonnull`, 7z takes its unaligned
path only on x86, and clang 21 doesn't flag a negative left shift. The inputs were already in
`tests/fuzz`, so they are the regression tests; the job is the reproduction.

- **`memcpy` with a null pointer and 0 bytes** (undefined in C and C++ before C2y):
  `Serializer::StreamArray` loading an array that has no memory (`BaseMapper::Serialize` with
  no CHR RAM, `state_nes`); `VirtualFile` built from an empty buffer (`cue/empty.cue`); the
  empty BS-X pack (`rom_snes/bsx-pack-under-1k.bin`). Each copy now runs only for a size above 0.
- **7z header words loaded through misaligned `UInt32*`/`UInt64*`** (`SzArEx_Open2`,
  `archive`): `SevenZip/CpuArch.h` defines `MY_CPU_LE_UNALIGN` on x86 and dereferences casts.
  For GCC and clang the `GetUi*`/`SetUi*` macros now go through `aligned(1), may_alias`
  typedefs, which still compile to a single load or store. MSVC keeps the original macros.
- **Left shift of a negative value in `blip_read_samples`** (`state_gb/apu-clock-far-behind.bin`):
  the high-pass filter computed `sum -= s << 6`, and `s` is negative whenever the filtered
  output is below zero. That is undefined before C++20. It is now `s * (1 << 6)`, the same
  instruction. Any system's audio can reach it; the crafted state reached it first.
- **Tooling:** `run.sh --regress` printed the last 20 lines of a failure, which cut off the
  error line. It now prints the failing input and the start of the sanitizer report, and the
  workflow uploads the logs.

Checks after the fixes: `test:fuzz` (local), `test:ci` 612/612 and 12/12, and the workflow on
Linux.

### Not addressed

- **`.mss` file header:** `SaveStateManager::LoadState` reads a name length from the file and
  allocates it unchecked. The harnesses enter after the header (`Serializer::LoadFrom`), so this
  is untested. Noted for the next round.
- **ASan:** not run locally (it hangs at startup on this Mac's toolchain, see the README), so heap
  overflows outside standard containers show up only in the Linux workflow (R5).
