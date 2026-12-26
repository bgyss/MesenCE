#!/usr/bin/env python3
"""Builds the Saturn test programs from src/ into programs.zip (needs sh-elf-gcc and its binutils, and MAME's chdman).

  python3 tests/Saturn/build.py [folder for the files]

The programs take the place of the console's BIOS (Sega's isn't needed, and isn't here). They all use the same disc, which has a
track with data and one with music. The disc is there in all the formats that the core can read.

The results are in the repository: this is only needed after a change in src/. Another version of the compiler can make
other programs, then the results in expected.txt must be recorded again.
"""
import math, os, struct, subprocess, sys, tempfile, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "src")

#Values of TEST in main.c
PROGRAMS = ["picture320", "picture352", "picture704", "picture640", "input", "backup", "disc", "sound", "processors", "writes", "memory", "debug"]

DATA_SECTORS = 400
MUSIC_SECTORS = 225 #3 seconds
SILENCE = 150 #sectors between the tracks, and before the first one


def build_program(index, folder):
	base = os.path.join(folder, "program")
	sources = [os.path.join(SRC, name) for name in ("start.s", "main.c") + (("debug.s",) if PROGRAMS[index] == "debug" else ())]
	flags = ["-m2", "-mb", "-O2", "-ffreestanding", "-nostdlib", "-fno-builtin", "-Wall", "-Wextra", "-Wno-main", "-DTEST=%d" % index]
	subprocess.run(["sh-elf-gcc", *flags, "-T", os.path.join(SRC, "test.ld"), *sources, "-lgcc", "-o", base + ".elf"], check=True)
	subprocess.run(["sh-elf-objcopy", "-O", "binary", base + ".elf", base + ".bin"], check=True)
	with open(base + ".bin", "rb") as f:
		program = f.read()
	assert len(program) <= 0x80000
	return program + b"\xFF" * (0x80000 - len(program))


def build_data(product, title, areas):
	"""Sectors of 2048 bytes. The first one is the header that says what the disc is."""
	header = bytearray(b" " * 0x100)
	for offset, text in ((0x00, "SEGA SEGASATURN "), (0x10, "MESENCE TESTS"), (0x20, product), (0x2A, "V1.000"), (0x30, "20261226"), (0x38, "CD-1/1"), (0x40, areas), (0x50, "JAM"), (0x60, title)):
		header[offset:offset + len(text)] = text.encode()
	data = bytearray(header) + bytes(2048 - len(header))
	for sector in range(1, DATA_SECTORS):
		data += struct.pack(">1024H", *[(sector * 0x101 + i * 7) & 0xFFFF for i in range(1024)])
	return bytes(data)


def build_music():
	"""441 Hz on the left, 882 Hz on the right"""
	period = b"".join(struct.pack("<2h", round(8000 * math.sin(2 * math.pi * i / 100)), round(8000 * math.sin(2 * math.pi * i / 50))) for i in range(100))
	size = MUSIC_SECTORS * 2352
	return (period * (size // len(period) + 1))[:size]


def to_msf(sector):
	return "%02d:%02d:%02d" % (sector // 75 // 60, sector // 75 % 60, sector % 75)


def build_cue(data_name, music_name):
	return ('FILE "%s" BINARY\r\n  TRACK 01 MODE1/2048\r\n    INDEX 01 00:00:00\r\n'
		'FILE "%s" BINARY\r\n  TRACK 02 AUDIO\r\n    PREGAP 00:02:00\r\n    INDEX 01 00:00:00\r\n' % (data_name, music_name)).encode()


#CD-ROM sectors (ECMA-130): sync, address, data, checksum, and two kinds of error correction codes
def make_tables():
	edc = []
	for i in range(256):
		value = i
		for _ in range(8):
			value = (value >> 1) ^ (0xD8018001 if value & 1 else 0)
		edc.append(value)
	forward = [(i << 1) ^ (0x11D if i & 0x80 else 0) for i in range(256)]
	backward = [0] * 256
	for i, value in enumerate(forward):
		backward[i ^ value] = i
	return edc, forward, backward


EDC, ECC_FORWARD, ECC_BACKWARD = make_tables()


def to_bcd(value):
	return value // 10 * 16 + value % 10


def add_parity(sector, major_count, minor_count, major_step, minor_step, target):
	size = major_count * minor_count
	for major in range(major_count):
		index = (major >> 1) * major_step + (major & 1)
		a = b = 0
		for _ in range(minor_count):
			value = sector[12 + index]
			index += minor_step
			if index >= size:
				index -= size
			a = ECC_FORWARD[a ^ value]
			b ^= value
		a = ECC_BACKWARD[ECC_FORWARD[a] ^ b]
		sector[target + major] = a
		sector[target + major + major_count] = a ^ b


def build_raw_sector(data, address):
	sector = bytearray(2352)
	sector[0:12] = b"\x00" + b"\xFF" * 10 + b"\x00"
	sector[12:16] = bytes([to_bcd(address // 75 // 60), to_bcd(address // 75 % 60), to_bcd(address % 75), 1])
	sector[16:16 + 2048] = data
	edc = 0
	for byte in sector[:2064]:
		edc = (edc >> 8) ^ EDC[(edc ^ byte) & 0xFF]
	struct.pack_into("<I", sector, 2064, edc)
	add_parity(sector, 86, 24, 2, 86, 2076)
	add_parity(sector, 52, 43, 86, 88, 2248)
	return bytes(sector)


def crc16(data):
	crc = 0
	for byte in data:
		crc ^= byte << 8
		for _ in range(8):
			crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
	return crc ^ 0xFFFF


def build_clonecd(data, music):
	"""CloneCD files: the whole disc in raw sectors, the subchannels, and a text file that describes the disc"""
	music_start = DATA_SECTORS + SILENCE
	end = music_start + MUSIC_SECTORS
	image = b"".join(build_raw_sector(data[i * 2048:(i + 1) * 2048], i + 150) for i in range(DATA_SECTORS)) + bytes(SILENCE * 2352) + music

	subchannels = bytearray()
	for sector in range(end):
		track = 1 if sector < DATA_SECTORS else 2
		in_pregap = DATA_SECTORS <= sector < music_start
		relative = music_start - sector if in_pregap else sector - (0 if track == 1 else music_start)
		absolute = sector + 150
		q = bytearray([0x41 if track == 1 else 0x01, track, 0 if in_pregap else 1])
		q += bytes([to_bcd(relative // 75 // 60), to_bcd(relative // 75 % 60), to_bcd(relative % 75), 0])
		q += bytes([to_bcd(absolute // 75 // 60), to_bcd(absolute // 75 % 60), to_bcd(absolute % 75)])
		subchannels += (b"\xFF" if in_pregap else b"\x00") * 12 + q + struct.pack(">H", crc16(q)) + bytes(72)

	entries = [(0xA0, 0x04, 1 * 75 * 60 - 150), (0xA1, 0x00, 2 * 75 * 60 - 150), (0xA2, 0x00, end), (1, 0x04, 0), (2, 0x00, music_start)]
	text = "[CloneCD]\r\nVersion=3\r\n[Disc]\r\nTocEntries=%d\r\nSessions=1\r\nDataTracksScrambled=0\r\nCDTextLength=0\r\n[Session 1]\r\nPreGapMode=1\r\nPreGapSubC=0\r\n" % len(entries)
	for i, (point, control, sector) in enumerate(entries):
		position = sector + 150
		text += "[Entry %d]\r\nSession=1\r\nPoint=0x%02x\r\nADR=0x01\r\nControl=0x%02x\r\nTrackNo=0\r\nAMin=0\r\nASec=0\r\nAFrame=0\r\nALBA=-150\r\nZero=0\r\nPMin=%d\r\nPSec=%d\r\nPFrame=%d\r\nPLBA=%d\r\n" % (i, point, control, position // 75 // 60, position // 75 % 60, position % 75, sector)
	return text.encode(), image, bytes(subchannels)


def main():
	folder = sys.argv[1] if len(sys.argv) > 1 else None
	files = {}
	with tempfile.TemporaryDirectory() as temp:
		for index, name in enumerate(PROGRAMS):
			files[name + ".bin"] = build_program(index, temp)

		data = build_data("T-00001G  ", "MESENCE TEST DISC", "UE")
		music = build_music()
		files["disc.cue"] = build_cue("disc.iso", "music.raw")
		files["disc.iso"] = data
		files["music.raw"] = music
		files["clone.ccd"], files["clone.img"], files["clone.sub"] = build_clonecd(data, music)
		for name in ("disc.cue", "disc.iso", "music.raw"):
			with open(os.path.join(temp, name), "wb") as f:
				f.write(files[name])
		chd = os.path.join(temp, "compressed.chd")
		subprocess.run(["chdman", "createcd", "-i", os.path.join(temp, "disc.cue"), "-o", chd], check=True, stdout=subprocess.DEVNULL)
		with open(chd, "rb") as f:
			files["compressed.chd"] = f.read()

	with zipfile.ZipFile(os.path.join(HERE, "programs.zip"), "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
		for name, content in files.items():
			archive.writestr(zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0)), content, zipfile.ZIP_DEFLATED)
			if folder:
				os.makedirs(folder, exist_ok=True)
				with open(os.path.join(folder, name), "wb") as f:
					f.write(content)
	print(len(PROGRAMS), "programs,", os.path.getsize(os.path.join(HERE, "programs.zip")), "bytes")


if __name__ == "__main__":
	main()
