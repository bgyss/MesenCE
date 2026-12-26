#!/usr/bin/env python3
"""Builds the Nintendo DS test programs from src/ into programs.zip (needs arm-none-eabi-gcc and its binutils).

  python3 tests/NDS/build.py [folder for the .nds files]

The results are in the repository: this is only needed after a change in src/. Another version of the compiler can make
other programs, then the results in expected.txt must be recorded again.
"""
import os, struct, subprocess, sys, tempfile, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "src")

#name: (ARM9 source, ARM7 source, address of the ARM7 program, game code, offset of the ARM9 program)
#"####" is a homebrew program. The cartridge of another code has save memory: 8 KB when the code is unknown.
PROGRAMS = {
	"screens": ("screens9", "screens7", 0x03800000, b"####", 0x200),
	"memory": ("memory9", "memory7", 0x037F8000, b"####", 0x200),
	"polygons": ("polygons9", "idle7", 0x03800000, b"####", 0x200),
	"tiles": ("tiles9", "idle7", 0x03800000, b"####", 0x200),
	"save": ("save9", "idle7", 0x03800000, b"XMST", 0x8000),
	"debug": ("debug9", "debug7", 0x03800000, b"####", 0x200),
}

LINKER_SCRIPT = """SECTIONS {
	. = %s;
	.text : { *(.init) *(.text*) *(.rodata*) }
	.data : { *(.data*) }
	. = ALIGN(4);
	__bss_start = .;
	.bss (NOLOAD) : { *(.bss*) *(COMMON) }
	. = ALIGN(4);
	__bss_end = .;
	/DISCARD/ : { *(.ARM*) *(.comment) *(.note*) }
}"""


def compile_program(source, cpu, address, start, folder):
	base = os.path.join(folder, source)
	with open(base + ".ld", "w") as f:
		f.write(LINKER_SCRIPT % hex(address))
	flags = ["-mcpu=" + cpu, "-marm", "-O2", "-ffreestanding", "-nostdlib", "-fno-builtin", "-Wall", "-Wno-array-bounds", "-Wno-misleading-indentation"]
	path = os.path.join(SRC, source + ".c")
	if not os.path.exists(path):
		path = os.path.join(SRC, source + ".s")
	subprocess.run(["arm-none-eabi-gcc", *flags, "-T", base + ".ld", os.path.join(SRC, start), path, "-lgcc", "-o", base + ".elf"], check=True)
	subprocess.run(["arm-none-eabi-objcopy", "-O", "binary", base + ".elf", base + ".bin"], check=True)
	with open(base + ".bin", "rb") as f:
		return f.read()


def crc16(data):
	crc = 0xFFFF
	for byte in data:
		crc ^= byte
		for _ in range(8):
			crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
	return crc


def build_rom(name, arm9, arm7, arm7_address, code, arm9_offset):
	arm9 += bytes(-len(arm9) % 0x200)
	arm7 += bytes(-len(arm7) % 0x200)
	arm7_offset = arm9_offset + len(arm9)
	end = arm7_offset + len(arm7)
	assert end <= 0x20000

	header = bytearray(0x200)
	header[0:12] = ("MESEN " + name.upper()).encode().ljust(12, b"\0")[:12]
	header[0x0C:0x10] = code
	header[0x10:0x12] = b"00"
	struct.pack_into("<4I", header, 0x20, arm9_offset, 0x02000000, 0x02000000, len(arm9))
	struct.pack_into("<4I", header, 0x30, arm7_offset, arm7_address, arm7_address, len(arm7))
	struct.pack_into("<4I", header, 0x40, end, 0, end, 0)
	struct.pack_into("<2I", header, 0x60, 0x00586000, 0x001808F8)
	struct.pack_into("<IHH", header, 0x68, 0, 0, 0x051E)
	struct.pack_into("<2I", header, 0x80, end, 0x4000)
	struct.pack_into("<H", header, 0x15C, crc16(header[0xC0:0x15C]))
	struct.pack_into("<H", header, 0x15E, crc16(header[0:0x15E]))
	rom = bytes(header) + bytes(arm9_offset - 0x200) + arm9 + arm7
	return rom + b"\xFF" * (0x20000 - len(rom))


def main():
	folder = sys.argv[1] if len(sys.argv) > 1 else None
	with tempfile.TemporaryDirectory() as temp, zipfile.ZipFile(os.path.join(HERE, "programs.zip"), "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
		for name, (source9, source7, address7, code, offset) in PROGRAMS.items():
			arm9 = compile_program(source9, "arm946e-s", 0x02000000, "start9.s", temp)
			arm7 = compile_program(source7, "arm7tdmi", address7, "start7.s", temp)
			rom = build_rom(name, arm9, arm7, address7, code, offset)
			archive.writestr(zipfile.ZipInfo(name + ".nds", (2026, 1, 1, 0, 0, 0)), rom, zipfile.ZIP_DEFLATED)
			if folder:
				os.makedirs(folder, exist_ok=True)
				with open(os.path.join(folder, name + ".nds"), "wb") as f:
					f.write(rom)
			print(f"{name}: ARM9 {len(arm9)} bytes, ARM7 {len(arm7)} bytes")


if __name__ == "__main__":
	main()
