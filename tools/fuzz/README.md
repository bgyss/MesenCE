# Loader fuzzing

libFuzzer harnesses for the code that reads files MesenCE did not write: ROM images, save
states, patches, `.cue` sheets and archives. Findings are logged in
[docs/research/robustness-verification-findings.md](../../docs/research/robustness-verification-findings.md).

| Harness | Input | Code under test |
|---|---|---|
| `fuzz_rom_<system>` (`nes`, `snes`, `gb`, `pce`, `sms`, `ws`, `md`, `32x`) | a ROM file | the console's `LoadRom`: headers, game database, mapper or cartridge setup, battery RAM; with `FUZZ_FRAMES=N`, N frames |
| `fuzz_state_<system>` (`nes`, `snes`, `gb`, `md`) | a save-state stream, compressed or not | `Serializer::LoadFrom` and the console's `Serialize`, then one frame, on a small built-in ROM |
| `fuzz_patch` | an IPS, UPS or BPS patch | `IpsPatcher`, `UpsPatcher`, `BpsPatcher` (picked by magic bytes, as `VirtualFile::ApplyPatch` does) |
| `fuzz_cue` | a `.cue` sheet | `CdReader::LoadCue` (PC Engine CD, Sega CD), then sector reads |
| `fuzz_archive` | a `.zip` or `.7z` | `ArchiveReader::GetReader`, file listing and extraction |

Save states are untrusted input: users share them, and in netplay the server sends them.

## Build and run

```sh
make -f tools/fuzz/Makefile -j8              # SAN=undefined (default) or SAN=address,undefined
python3 -I tools/fuzz/seeds.py               # starting corpora in bin/fuzz/corpus/<target>
tools/fuzz/run.sh --time 300 --jobs 4        # every harness for 5 minutes, 4 at a time
tools/fuzz/run.sh --time 3600 rom_md cue     # chosen harnesses
tools/fuzz/run.sh --regress                  # replay tests/fuzz/<target>/* once (mise run test:fuzz)
```

The build compiles the core, Utilities and SevenZip with coverage instrumentation into
`bin/fuzz/obj-<sanitizers>/`, apart from the normal build's in-tree objects. Crashes are saved to
`bin/fuzz/crashes/<target>/`, logs to `bin/fuzz/logs/<target>.log`. To reproduce one:
`bin/fuzz/fuzz_<target> <crash file>`.

`seeds.py` takes ROMs from `bin/savestate-roms` (extracted from MesenTests by
`mise run test:savestate-all`) and `bin/md-synthetic` (`tests/MD/synthetic/gen.py`), asks each
`fuzz_state_*` binary to write seed states (`FUZZ_SEED_OUT=dir`), and builds patches, `.cue`
sheets and archives itself.

## Sanitizers and checks

- **UBSan** with `-fno-sanitize-recover=all`, using the same ignore list as the CI sanitizer job
  (`.github/sanitizers/ubsan-ignorelist.txt`).
- **Standard-library bounds checks**: `_LIBCPP_HARDENING_MODE_FAST` (libc++) and
  `_GLIBCXX_ASSERTIONS` (libstdc++) catch out-of-bounds `vector`/`string` indexing, which UBSan
  does not. A failed libc++ check ends in a trap; the harnesses turn SIGTRAP into an abort so
  libFuzzer saves the input.
- **ASan** (`SAN=address,undefined`) on Linux. With the Nix clang on recent macOS every ASan
  binary hangs at startup (an empty `main()` never returns after "libc interceptors
  initialized"), so local runs use UBSan and the bounds checks, and heap overflows outside
  containers are only caught on Linux.

## Regression inputs

Each input that once crashed a harness, after its fix, goes in `tests/fuzz/<target>/` with a
name that says what it covers. `mise run test:fuzz` builds the harnesses and replays them.

The replay also checks the ROM harnesses for leaks: it loads each one's inputs, and seeded
mutations of them, 300 and then 3000 times, and fails if memory grows by more than 16 MB. A leak
of 48 KB per SMS load (robustness findings R3.3) showed up as 61 → 169 MB. Set
`FUZZ_LEAK_CHECK=0` to skip it, as the ASan CI job does (ASan's quarantine grows memory by
design).

`run.sh` without `--regress` exits 1 when a run saves a crash, timeout or out-of-memory input.
libFuzzer's `slow-unit-*` reports are kept but don't count.
