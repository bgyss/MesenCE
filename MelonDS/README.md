# melonDS (Nintendo DS)

The Nintendo DS support uses the emulation core of [melonDS](https://github.com/melonDS-emu/melonDS), by Arisotura and the
melonDS team. License: GNU GPL v3 or later, the same as this project (`LICENSE`). Its own libraries (teakra, FatFs, sha1,
tiny-AES-c, blip_buf, xxHash) have their licenses next to their files.

- `src/`: **exact copies** of melonDS's files (commit `068ef39083b4983819ee4ee25c748ff4be59f049`, 10 December 2026). Only the
  files that the core needs are here.
- `Interface/`: this project's code around it.
  - `NdsCore`: the only class that the rest of the emulator uses (`Core/NDS` calls it).
  - `NdsEngine`: a class derived from melonDS's console. It gives the reads, writes and instructions of both processors to the
    debugger, and holds the frozen bytes of the memory viewer.
  - `NdsGdbStub`: takes the place of melonDS's connection to the GDB debugger, to be called before each instruction.
  - `NdsPlatform`: the functions that melonDS expects from the program that uses it (threads, files, microphone).
- `MelonDS.vcxproj`: built with the Clang compiler of Visual Studio ("C++ Clang tools for Windows"), because melonDS doesn't
  build with Microsoft's compiler. The rest of the emulator still uses Microsoft's compiler.

## Don't change `src/`

melonDS doesn't accept changes made with AI tools (see its `AGENTS.md`), and unmodified files are easier to update. Changes go to
`Interface/`. `python3 MelonDS/vendor.py check` (part of `mise run test:nds`) checks that the files are still the same as
melonDS's. Problems of this project aren't problems of melonDS: don't report them there.

## Update

1. `python3 MelonDS/vendor.py copy <folder of melonDS>`
2. Change the version in `Interface/version.h` and the commit in this file.
3. Add new source files to `MelonDS.vcxproj` (the `makefile` finds them by itself).
4. `mise run test:nds`, and a build on Windows.

## What is used

- Interpreter only, without the JIT compiler: every instruction and memory access can be seen by the debugger.
- Software renderer only.
- The replacement BIOS that comes with melonDS (`FreeBIOS`, copyright 2013 Gilead Kutnick): no files of a real console
  are needed.
- Not used: Wi-Fi connections, the DSi, GBA cartridges, SD cards.
