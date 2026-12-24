#!/usr/bin/env python3
"""NES multicart mappers whose own register shared a save-state key with MMC3's
(docs/research/robustness-verification-findings.md R4.3).

Writes two 32 KB iNES ROMs into the given folder, for the save-state round trip
(`mise run test:savestate-all` runs it on bin/savestate-roms/NES):

- mmc3_49_prgmode.nes (mapper 49): selects the multicart's PRG mode 1 with $6000 = $41, while
  MMC3's own PRG mode stays 0 ($8000 = $00). Before the fix both were saved as "prgMode" and a
  loaded state gave the multicart MMC3's value.
- bmc_gn45_wram.nes (mapper 366, NES 2.0): sets the GN-45 latch with a write to $60B0, while
  MMC3's own WRAM enable stays 0. Same bug, key "wramEnabled".

Each program does its writes, then loops. Usage: nes_multicart.py <output folder>
"""
import pathlib
import struct
import sys

PRG_SIZE = 0x8000  # 32 KB, mapped linearly at power-on; the code sits in the fixed last bank


def rom(header, program):
    prg = bytearray(PRG_SIZE)
    base = 0x6000  # $E000 is offset 0x6000 of the 32 KB image
    prg[base:base + len(program)] = program
    rti = base + 0x100
    prg[rti] = 0x40  # RTI for NMI and IRQ
    prg[0x7FFA:0x8000] = struct.pack("<HHH", 0xE100, 0xE000, 0xE100)
    return bytes(header) + bytes(prg)


def loop_at(program):
    here = 0xE000 + len(program)
    return program + bytes([0x4C, here & 0xFF, here >> 8])  # JMP *


def main():
    out = pathlib.Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)

    # Mapper 49: iNES 1.0, 2 x 16 KB PRG, CHR RAM
    header49 = bytearray(b"NES\x1a" + bytes(12))
    header49[4], header49[5] = 2, 0
    header49[6] = (49 & 0x0F) << 4
    header49[7] = 49 & 0xF0
    code49 = loop_at(bytes([
        0x78, 0xD8,              # SEI, CLD
        0xA9, 0x00, 0x8D, 0x00, 0x80,  # $8000 = $00: MMC3 PRG mode 0
        0xA9, 0x80, 0x8D, 0x01, 0xA0,  # $A001 = $80: WRAM on, so $6000 writes reach the multicart register
        0xA9, 0x41, 0x8D, 0x00, 0x60,  # $6000 = $41: block 1, multicart PRG mode 1
    ]))
    (out / "mmc3_49_prgmode.nes").write_bytes(rom(header49, code49))

    # Mapper 366 (GN-45): NES 2.0, 2 x 16 KB PRG, 8 KB PRG RAM, 8 KB CHR RAM
    mapper = 366
    header366 = bytearray(b"NES\x1a" + bytes(12))
    header366[4], header366[5] = 2, 0
    header366[6] = (mapper & 0x0F) << 4
    header366[7] = (mapper & 0xF0) | 0x08  # NES 2.0
    header366[8] = mapper >> 8
    header366[10] = 0x07  # 8 KB PRG RAM
    header366[11] = 0x07  # 8 KB CHR RAM
    code366 = loop_at(bytes([
        0x78, 0xD8,              # SEI, CLD
        0xA9, 0x00, 0x8D, 0x00, 0x80,  # $8000 = $00
        0xA9, 0x00, 0x8D, 0xB0, 0x60,  # write $60B0: block $30, latch the GN-45 (its WRAM enable)
    ]))
    (out / "bmc_gn45_wram.nes").write_bytes(rom(header366, code366))


if __name__ == "__main__":
    main()
