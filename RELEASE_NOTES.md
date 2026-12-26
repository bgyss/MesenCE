# MesenCE 2.2.1.2

For Windows 10 and 11 (64-bit). Unzip the file and start `Mesen.exe`.

## New console: Sega Saturn

- Discs as `.cue`, `.chd`, `.ccd` and `.m3u`. The BIOS of the console is needed: `mpr-17933.bin` (USA and Europe) or `sega_101.bin` (Japan). It can be in a zip file.
- Control pad, mouse and light gun for 2 players, saved games in the console's memory or in a cartridge, the RAM cartridges, and games with several discs (Game → Change Disc).
- Save states, rewind, movies and Action Replay cheats.
- Memory viewer with Freeze and Unfreeze, memory search, and the debugger for the 3 processors. The addresses are the ones of the console (06000000...), like in other Saturn emulators.

## New functions

- Memory search: right click on an address to freeze it, or to see it in the memory viewer.
- The BIOS of a console can be in a zip file.

## Corrected

- Genesis, Sega CD and 32X: 16 and 32-bit values have the correct order in the memory search and in the debugger.
- 32X: the debugger shows the registers of the SH-2 processors.
- Genesis, Sega CD and 32X: the debugger doesn't show data after the end of a function as if it was code.
- Genesis and 32X: the debugger shows which code has run, and the list of functions.

## Not yet

- Sega Saturn: other controllers (3D control pad, multitap...), and the debugger's windows for tiles, sprites, colors, events and registers.
- Nintendo DS: Wi-Fi, games that only work on the DSi, and the same windows of the debugger.
- Atari 2600: cartridges with an ARM processor.

The complete list, with all the details: [CHANGELOG.md](https://github.com/Suikoden4Fans/MesenCE/blob/master/CHANGELOG.md).

## Thanks

The Sega Saturn uses the core of [Beetle Saturn](https://github.com/libretro/beetle-saturn-libretro), which comes from [Mednafen](https://mednafen.github.io). The Genesis, Sega CD and 32X are the work of [Brian Gyss](https://github.com/bgyss/MesenCE). The Nintendo DS uses [melonDS](https://github.com/melonDS-emu/melonDS), the Atari 2600 uses parts of [Stella](https://github.com/stella-emu/stella), the Atari Lynx is based on [Gearlynx](https://github.com/drhelius/Gearlynx), and the Atari 7800 on the [k7800](https://github.com/MiSTer-devel/Atari7800_MiSTer) core. MesenCE is made by Sour and the [MesenCE contributors](https://github.com/nesdev-org/MesenCE). Please don't report problems of this version to them.
