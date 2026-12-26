"""Writes the Atari Lynx test programs and cartridges: python3 gen.py OUT_DIR
They are all generated (no game data); expected.txt has the checksum of each one, and of what it shows,
stores and plays. X.boot is the boot ROM that starts the cartridge X.lnx (signed.lnx uses the default one)."""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import carts
import inputs
import programs

COUNTS = {"mix": 40, "sprites": 60, "timers": 20, "sound": 20, "serial": 20, "math": 15, "garbage": 15}


def files():
    for kind in programs.KINDS:
        for seed in range(COUNTS[kind]):
            yield f"{kind}_{seed}.o", programs.build(kind, seed)
    for seed in range(50):
        rom, boot = carts.build(seed)
        yield f"cart_{seed}.lnx", rom
        yield f"cart_{seed}.boot", boot

    yield "signed.lnx", carts.signed()

    code = inputs.build()
    yield "inputs.o", bytes([0x80, 0x08]) + struct.pack(">HH", 0x0200, len(code) + 10) + b"BS93" + code
    for name, rotation in (("right", 1), ("left", 2)):
        rom, boot = carts.wrap(code, rotation)
        yield f"inputs_{name}.lnx", rom
        yield f"inputs_{name}.boot", boot


if __name__ == "__main__":
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    for name, data in files():
        with open(os.path.join(out, name), "wb") as f:
            f.write(data)
