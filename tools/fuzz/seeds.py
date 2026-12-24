#!/usr/bin/env python3
"""Build starting corpora for the libFuzzer harnesses (tools/fuzz/README.md).

    python3 -I tools/fuzz/seeds.py [--out bin/fuzz/corpus]

Sources, all local:
  - ROMs: the test ROMs extracted from MesenTests (bin/savestate-roms, `mise run test:savestate-all`
    makes it) and the synthetic Mega Drive cartridges (bin/md-synthetic, from tests/MD/synthetic/gen.py),
    up to 1 MiB each, at most 40 per system.
  - Save states: written by each fuzz_state_* binary itself (FUZZ_SEED_OUT).
  - Patches: an IPS, a UPS and a BPS patch built here against the harness's base buffer.
  - .cue sheets: hand-written ones naming the harness's track.bin and track.wav.
  - Archives: a .zip (zipfile) and, when the 7z command exists, a .7z.

The regression inputs in tests/fuzz/<target>/ are added to each corpus too.
"""
import argparse
import os
import random
import shutil
import struct
import subprocess
import sys
import zipfile
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXTS = {
    'nes': ('.nes',), 'snes': ('.sfc', '.smc'), 'gb': ('.gb', '.gbc'), 'pce': ('.pce',),
    'sms': ('.sms', '.gg', '.sg'), 'ws': ('.ws', '.wsc'), 'md': ('.md', '.gen'), '32x': ('.32x',),
}
MAX_SIZE = 1 << 20


def base_buffer():
    # The buffer tools/fuzz/fuzz_patch.cpp patches
    return bytes((i * 7 + (i >> 8)) & 0xFF for i in range(0x10000))


def ips_patch(base):
    out = bytearray(b'PATCH')
    for off, data in ((0x100, b'\x01\x02\x03\x04'), (0x8000, b'MESEN')):
        out += struct.pack('>I', off)[1:] + struct.pack('>H', len(data)) + data
    out += struct.pack('>I', 0x9000)[1:] + b'\x00\x00' + struct.pack('>H', 16) + b'\xAA'  # RLE record
    out += b'EOF'
    return bytes(out)


def vli(n):
    # beat/UPS variable-length integer
    out = bytearray()
    while True:
        x = n & 0x7F
        n >>= 7
        if n == 0:
            out.append(0x80 | x)
            return bytes(out)
        out.append(x)
        n -= 1


def ups_patch(base):
    target = bytearray(base)
    target[0x20:0x24] = b'UPS!'
    out = bytearray(b'UPS1') + vli(len(base)) + vli(len(target))
    out += vli(0x20) + bytes(a ^ b for a, b in zip(base[0x20:0x24], target[0x20:0x24])) + b'\x00'
    out += struct.pack('<I', zlib.crc32(base)) + struct.pack('<I', zlib.crc32(bytes(target)))
    out += struct.pack('<I', zlib.crc32(bytes(out)))
    return bytes(out)


def bps_patch(base):
    # SourceRead for everything, then a TargetRead of 4 bytes over the end
    target = bytearray(base[:-4]) + b'BPS!'
    out = bytearray(b'BPS1') + vli(len(base)) + vli(len(target)) + vli(0)
    out += vli(((len(base) - 4 - 1) << 2) | 0)  # SourceRead
    out += vli(((4 - 1) << 2) | 1) + b'BPS!'     # TargetRead
    out += struct.pack('<I', zlib.crc32(base)) + struct.pack('<I', zlib.crc32(bytes(target)))
    out += struct.pack('<I', zlib.crc32(bytes(out)))
    return bytes(out)


CUES = [
    'FILE "track.bin" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n',
    'FILE "track.bin" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n'
    'FILE "track.wav" WAVE\n  TRACK 02 AUDIO\n    PREGAP 00:02:00\n    INDEX 01 00:00:00\n',
    'FILE "track.bin" BINARY\n  TRACK 01 MODE1/2048\n    INDEX 01 00:00:00\n'
    '  TRACK 02 AUDIO\n    INDEX 00 00:00:30\n    INDEX 01 00:00:40\n',
]


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(data)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', default=os.path.join(ROOT, 'bin/fuzz/corpus'))
    args = ap.parse_args()
    out = args.out

    # ROMs
    sources = [os.path.join(ROOT, 'bin/savestate-roms'), os.path.join(ROOT, 'bin/md-synthetic')]
    found = {k: [] for k in EXTS}
    for src in sources:
        for d, _, files in os.walk(src):
            for f in files:
                p = os.path.join(d, f)
                for system, exts in EXTS.items():
                    if f.lower().endswith(exts) and os.path.getsize(p) <= MAX_SIZE:
                        found[system].append(p)
    rng = random.Random(1)
    for system, paths in found.items():
        paths.sort()
        for p in rng.sample(paths, min(40, len(paths))):
            dst = os.path.join(out, 'rom_' + system, os.path.basename(p))
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.copyfile(p, dst)
        print(f'rom_{system}: {min(40, len(paths))} ROMs')

    # Save states
    for system in ('nes', 'snes', 'gb', 'md'):
        exe = os.path.join(ROOT, 'bin/fuzz/fuzz_state_' + system)
        if os.path.exists(exe):
            env = dict(os.environ, FUZZ_SEED_OUT=os.path.join(out, 'state_' + system))
            subprocess.run([exe], env=env, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            print(f'state_{system}: seeds written')

    base = base_buffer()
    write(os.path.join(out, 'patch/seed.ips'), ips_patch(base))
    write(os.path.join(out, 'patch/seed.ups'), ups_patch(base))
    write(os.path.join(out, 'patch/seed.bps'), bps_patch(base))
    for i, cue in enumerate(CUES):
        write(os.path.join(out, f'cue/seed{i}.cue'), cue.encode())

    os.makedirs(os.path.join(out, 'archive'), exist_ok=True)
    payload = os.path.join(out, 'archive-payload.bin')
    write(payload, bytes(range(256)) * 16)
    with zipfile.ZipFile(os.path.join(out, 'archive/seed.zip'), 'w', zipfile.ZIP_DEFLATED) as z:
        z.write(payload, 'a.nes')
        z.writestr('b.txt', 'MesenCE')
    seven = shutil.which('7z') or shutil.which('7zz')
    if seven:
        dst = os.path.join(out, 'archive/seed.7z')
        if os.path.exists(dst):
            os.remove(dst)
        subprocess.run([seven, 'a', '-bd', '-y', dst, payload], check=True, stdout=subprocess.DEVNULL)
    os.remove(payload)

    # Regression inputs
    reg = os.path.join(ROOT, 'tests/fuzz')
    if os.path.isdir(reg):
        for target in os.listdir(reg):
            src = os.path.join(reg, target)
            if os.path.isdir(src):
                for f in os.listdir(src):
                    write(os.path.join(out, target, f), open(os.path.join(src, f), 'rb').read())
    print('corpora in', out)


if __name__ == '__main__':
    sys.exit(main())
