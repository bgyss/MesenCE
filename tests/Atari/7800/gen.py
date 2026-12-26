"""Writes the Atari 7800 test cartridges: python3 gen.py OUT_DIR
They are all generated (no game data); expected.txt has the checksum of each one, and of what it
shows, stores and plays."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import banks
import inputs
import pictures


def add_header(rom, flags=0, controllers=(1, 1), pal=False):
    """the 128 bytes at the start of .a78 files"""
    header = bytearray(128)
    header[0] = 3
    header[1:17] = b"ATARI7800".ljust(16, b"\0")
    header[17:49] = b"MesenCE test".ljust(32, b"\0")
    header[49:53] = len(rom).to_bytes(4, "big")
    header[53:55] = flags.to_bytes(2, "big")
    header[55:57] = bytes(controllers)
    header[57] = 1 if pal else 0
    header[100:128] = b"ACTUAL CART DATA STARTS HERE"
    return bytes(header) + rom


# The display lists of these ones end up outside of any memory: what the console shows then isn't known
UNKNOWN = {6, 12, 18, 22, 85, 89, 90, 118}


def carts():
    for seed in range(130):
        if seed not in UNKNOWN:
            is_pal = seed >= 100
            yield f"picture_{'pal_' if is_pal else ''}{seed}.a78", add_header(pictures.build(seed), pal=is_pal)
    for name, (flags, _) in banks.TYPES.items():
        for seed in range(2):
            yield f"bank_{name}_{seed}.a78", add_header(banks.build(name, seed), flags)


if __name__ == "__main__":
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    for name, rom in carts():
        with open(os.path.join(out, name), "wb") as f:
            f.write(rom)
    with open(os.path.join(out, "inputs.a78"), "wb") as f:
        f.write(add_header(inputs.build()))
