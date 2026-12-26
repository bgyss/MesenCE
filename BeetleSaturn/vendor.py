#!/usr/bin/env python3
"""Copies the parts of Beetle Saturn that the Saturn core uses, and applies this project's few changes (patches/).

  vendor.py check                        checks that src/ is the original source plus the patches, and nothing else
  vendor.py copy <Beetle Saturn folder>  copies the files again from a checkout, applies the patches, records the hashes
  vendor.py diff <Beetle Saturn folder>  writes patches/mesen.patch again, from the differences between the checkout and src/

The list of files is computed: the sources below, and every file of Beetle Saturn that they include (on any system).
"""
import hashlib, os, re, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
TARGET = os.path.join(HERE, "src")
PATCH = os.path.join(HERE, "patches", "mesen.patch")
SUMS = os.path.join(HERE, "SHA256SUMS")

# Beetle Saturn's libretro.c, input.c, link_sci.c and save_writer.c are not used: Interface/ takes their place
SOURCES = """
calendar_rtc disc libretro_settings zip_reader
mednafen/cdstream mednafen/general mednafen/mempatcher mednafen/settings mednafen/state
mednafen/thread_eventcount mednafen/thread_eventcount_common mednafen/thread_queue
mednafen/hash/crc mednafen/hash/md5 mednafen/hash/sha256
mednafen/video/Deinterlacer
mednafen/hw_cpu/m68k/m68k mednafen/hw_cpu/m68k/m68k_instr_split0 mednafen/hw_cpu/m68k/m68k_instr_split1
mednafen/cdrom/CDAccess mednafen/cdrom/CDAccess_CCD mednafen/cdrom/CDAccess_CHD mednafen/cdrom/CDAccess_Image
mednafen/cdrom/CDUtility mednafen/cdrom/audioreader mednafen/cdrom/cdromif mednafen/cdrom/edc_crc32 mednafen/cdrom/galois
mednafen/cdrom/l-ec mednafen/cdrom/lec mednafen/cdrom/recover-raw
mednafen/ss/ss mednafen/ss/a64emit mednafen/ss/ak93c45 mednafen/ss/cart mednafen/ss/cdb mednafen/ss/db mednafen/ss/jitdump
mednafen/ss/mpeg mednafen/ss/scsp_dsp_jit mednafen/ss/scsp_dsp_jit_x86 mednafen/ss/scu_dsp_gen mednafen/ss/scu_dsp_jit
mednafen/ss/scu_dsp_jit_x86 mednafen/ss/scu_dsp_jmp mednafen/ss/scu_dsp_misc mednafen/ss/scu_dsp_mvi
mednafen/ss/sh7095_jit_x86 mednafen/ss/smpc mednafen/ss/smpc_iodevice mednafen/ss/sound mednafen/ss/stvio
mednafen/ss/vdp1 mednafen/ss/vdp1_line mednafen/ss/vdp1_poly mednafen/ss/vdp1_sprite mednafen/ss/vdp2
mednafen/ss/vdp2_render mednafen/ss/x86emit
mednafen/ss/cart/ar4mp mednafen/ss/cart/backup mednafen/ss/cart/bootrom mednafen/ss/cart/cs1ram mednafen/ss/cart/extram
mednafen/ss/cart/rom mednafen/ss/cart/stv mednafen/ss/cart/stv_5881
mednafen/tremor/bitwise mednafen/tremor/block mednafen/tremor/codebook mednafen/tremor/floor0 mednafen/tremor/floor1
mednafen/tremor/framing mednafen/tremor/info mednafen/tremor/mapping0 mednafen/tremor/mdct mednafen/tremor/registry
mednafen/tremor/res012 mednafen/tremor/sharedbook mednafen/tremor/synthesis mednafen/tremor/vorbisfile mednafen/tremor/window
libretro-common/compat/compat_posix_string libretro-common/compat/compat_strcasestr libretro-common/compat/compat_strl
libretro-common/compat/fopen_utf8
libretro-common/encodings/encoding_crc32 libretro-common/encodings/encoding_deflate libretro-common/encodings/encoding_huffman
libretro-common/encodings/encoding_rzstd libretro-common/encodings/encoding_utf libretro-common/encodings/encoding_xxh64
libretro-common/features/features_cpu
libretro-common/file/file_path libretro-common/file/file_path_io libretro-common/file/retro_dirent
libretro-common/formats/7z/r7z_lzma libretro-common/formats/chd/rchd libretro-common/formats/flac/rflac
libretro-common/formats/mp3/rmp3 libretro-common/formats/mpeg1/rmpeg1_ps libretro-common/formats/mpeg1/rmpeg1_video
libretro-common/lists/dir_list libretro-common/lists/string_list
libretro-common/memmap/memalign libretro-common/queues/retro_spsc libretro-common/rthreads/rthreads
libretro-common/streams/file_stream libretro-common/streams/file_stream_transforms
libretro-common/string/rstrtod libretro-common/string/stdstring libretro-common/time/rtime
libretro-common/vfs/vfs_implementation
""".split()
# Declarations that Interface/ gives to the files above
HEADERS = "input.h link_sci.h mednafen/save_writer.h".split()
INCLUDE_FOLDERS = (".", "mednafen", "mednafen/hw_cpu", "libretro-common/include")
LICENSES = "COPYING mednafen/tremor/COPYING".split()

INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.MULTILINE)


def file_hash(data):
	return hashlib.sha256(data).hexdigest()


def read(path):
	with open(path, "rb") as f:
		return f.read()


def list_files(root):
	result = []
	for folder, _, names in os.walk(root):
		result += [os.path.relpath(os.path.join(folder, n), root).replace(os.sep, "/") for n in names if not n.endswith(".o")]
	return sorted(result)


def needed_files(root):
	pending = [f + ".c" for f in SOURCES] + HEADERS
	needed = set()
	while pending:
		name = pending.pop()
		if name in needed:
			continue
		needed.add(name)
		text = read(os.path.join(root, name)).decode("latin-1")
		for include in INCLUDE.findall(text):
			for folder in (os.path.dirname(name),) + INCLUDE_FOLDERS:
				path = os.path.normpath(os.path.join(folder, include)).replace(os.sep, "/")
				if not path.startswith("..") and os.path.isfile(os.path.join(root, path)):
					pending.append(path)
					break
	return sorted(needed | set(LICENSES))


def patched_files():
	"""Names of the files that the patch changes"""
	return re.findall(r"^\+\+\+ b/(\S+)", read(PATCH).decode(), re.MULTILINE) if os.path.isfile(PATCH) else []


def apply_patch(root, reverse=False):
	if patched_files():
		subprocess.run(["patch", "-p1", "-s", "--binary", "--no-backup-if-mismatch"] + (["-R"] if reverse else []) + ["-i", PATCH], cwd=root, check=True)


def check():
	with open(SUMS) as f:
		expected = dict(reversed(line.rstrip("\n").split("  ", 1)) for line in f if line.strip())
	files = list_files(TARGET)
	problems = [f"missing: {f}" for f in expected if f not in files]
	problems += [f"not from Beetle Saturn: {f}" for f in files if f not in expected]

	# The hashes are those of the original files: take this project's changes out of the changed ones first
	changed = [f for f in patched_files() if f in files]
	with tempfile.TemporaryDirectory() as temp:
		for name in changed:
			os.makedirs(os.path.dirname(os.path.join(temp, name)), exist_ok=True)
			shutil.copyfile(os.path.join(TARGET, name), os.path.join(temp, name))
		try:
			apply_patch(temp, reverse=True)
		except subprocess.CalledProcessError:
			problems.append("patches/mesen.patch isn't the difference between the original files and src/")
		for name in files:
			path = os.path.join(temp if name in changed else TARGET, name)
			if name in expected and file_hash(read(path)) != expected[name]:
				problems.append(f"modified: {name}")
	print("\n".join(problems) if problems else f"{len(files)} files: Beetle Saturn's, {len(changed)} of them with the changes of patches/mesen.patch")
	return 1 if problems else 0


def copy(source):
	names = needed_files(source)
	shutil.rmtree(TARGET, ignore_errors=True)
	with open(SUMS, "w", newline="\n") as f:
		for name in names:
			os.makedirs(os.path.dirname(os.path.join(TARGET, name)), exist_ok=True)
			shutil.copyfile(os.path.join(source, name), os.path.join(TARGET, name))
			f.write(f"{file_hash(read(os.path.join(source, name)))}  {name}\n")
	apply_patch(TARGET)
	print(f"{len(names)} files copied. New or removed source files must be changed in BeetleSaturn.vcxproj, too.")
	return 0


def diff(source):
	result = b""
	for name in needed_files(source):
		if read(os.path.join(source, name)) != read(os.path.join(TARGET, name)):
			output = subprocess.run(["diff", "-u", "--label", "a/" + name, "--label", "b/" + name, os.path.join(source, name), os.path.join(TARGET, name)], capture_output=True)
			result += output.stdout
	os.makedirs(os.path.dirname(PATCH), exist_ok=True)
	with open(PATCH, "wb") as f:
		f.write(result)
	print(f"{len(patched_files())} changed files")
	return 0


if __name__ == "__main__":
	if len(sys.argv) == 2 and sys.argv[1] == "check":
		sys.exit(check())
	if len(sys.argv) == 3 and sys.argv[1] == "copy":
		sys.exit(copy(sys.argv[2]))
	if len(sys.argv) == 3 and sys.argv[1] == "diff":
		sys.exit(diff(sys.argv[2]))
	sys.exit(__doc__)
