#!/usr/bin/env python3
"""Copies the parts of melonDS that the Nintendo DS core uses, without changing them.

  vendor.py check                 compares src/ with the recorded hashes (SHA256SUMS)
  vendor.py copy <melonDS folder>  copies the files again from a checkout of melonDS and records their hashes

The list of files is computed: the sources below, and every header that they include.
"""
import hashlib, os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
TARGET = os.path.join(HERE, "src")
SUMS = os.path.join(HERE, "SHA256SUMS")

CPP = """AREngine ARM ARMInterpreter ARMInterpreter_ALU ARMInterpreter_Branch ARMInterpreter_LoadStore CP15 CRC32 DMA
DMA_Timings DSi DSi_AES DSi_Camera DSi_DSP DSi_I2C DSi_I2S DSi_NAND DSi_NDMA DSi_NWifi DSi_SD DSi_SPI_TSC FATIO FATStorage
GBACart GBACartMotionPak GPU GPU_Soft GPU2D GPU2D_Soft GPU3D GPU3D_Soft Mic NDS NDSCart ROMList FreeBIOS RTC Savestate SPI
SPI_Firmware SPU Utils Wifi WifiAP DSP_HLE/UcodeBase DSP_HLE/AACUcode DSP_HLE/G711Ucode DSP_HLE/GraphicsUcode
NDSCart/CartCommon NDSCart/CartRetail NDSCart/CartRetailNAND NDSCart/CartRetailIR NDSCart/CartRetailBT NDSCart/CartSD
NDSCart/CartHomebrew NDSCart/CartR4""".split()
C = "fatfs/ff fatfs/ffsystem fatfs/ffunicode sha1/sha1 tiny-AES-c/aes blip-buf/blip_buf".split()
# Tools and wrappers that the core doesn't use
TEAKRA_UNUSED = ("teakra_c.cpp", "disassembler.cpp", "disassembler_c.cpp", "parser.cpp", "test_generator.cpp")
# The same library is already in Utilities/Audio
LEFT_OUT = ("blip-buf/blip_buf.c",)


def list_files(root):
	result = []
	for folder, _, names in os.walk(root):
		result += [os.path.relpath(os.path.join(folder, n), root).replace(os.sep, "/") for n in names]
	return sorted(result)


def file_hash(path):
	with open(path, "rb") as f:
		return hashlib.sha256(f.read()).hexdigest()


def check():
	with open(SUMS) as f:
		expected = dict(reversed(line.rstrip("\n").split("  ", 1)) for line in f if line.strip())
	files = list_files(TARGET)
	problems = [f"missing: {f}" for f in expected if f not in files]
	problems += [f"not from melonDS: {f}" for f in files if f not in expected]
	problems += [f"modified: {f}" for f in files if f in expected and file_hash(os.path.join(TARGET, f)) != expected[f]]
	print("\n".join(problems) if problems else f"{len(files)} files: identical to melonDS's")
	return 1 if problems else 0


def copy(melonds):
	source = os.path.join(melonds, "src")
	files = [f + ".cpp" for f in CPP] + [f + ".c" for f in C]
	files += ["teakra/src/" + f for f in sorted(os.listdir(os.path.join(source, "teakra/src"))) if f.endswith(".cpp") and f not in TEAKRA_UNUSED]
	needed = set(files)
	for name in files:
		compiler = ["clang"] if name.endswith(".c") else ["clang++", "-std=c++17"]
		command = compiler + ["-MM", "-DGDBSTUB_ENABLED", "-I.", "-I" + os.path.join(HERE, "Interface"), "-Iteakra/include", "-Iteakra/src", name]
		output = subprocess.run(command, cwd=source, capture_output=True, text=True, check=True).stdout
		for path in output.replace("\\\n", " ").split()[1:]:
			path = os.path.normpath(os.path.join(source, path))
			if path.startswith(os.path.normpath(source) + os.sep):
				needed.add(os.path.relpath(path, source).replace(os.sep, "/"))
	for folder in ("teakra", "fatfs", "sha1", "tiny-AES-c", "blip-buf", "xxhash"):
		for name in os.listdir(os.path.join(source, folder)):
			if any(word in name.lower() for word in ("license", "copying", "readme")):
				needed.add(folder + "/" + name)
	needed -= set(LEFT_OUT)

	shutil.rmtree(TARGET, ignore_errors=True)
	for name in sorted(needed):
		os.makedirs(os.path.dirname(os.path.join(TARGET, name)), exist_ok=True)
		shutil.copyfile(os.path.join(source, name), os.path.join(TARGET, name))
	shutil.copyfile(os.path.join(melonds, "LICENSE"), os.path.join(HERE, "LICENSE"))
	with open(SUMS, "w", newline="\n") as f:
		for name in sorted(needed):
			f.write(f"{file_hash(os.path.join(TARGET, name))}  {name}\n")
	print(f"{len(needed)} files copied. New or removed source files must be changed in MelonDS.vcxproj, too.")
	return 0


if __name__ == "__main__":
	if len(sys.argv) == 2 and sys.argv[1] == "check":
		sys.exit(check())
	if len(sys.argv) == 3 and sys.argv[1] == "copy":
		sys.exit(copy(sys.argv[2]))
	sys.exit(__doc__)
