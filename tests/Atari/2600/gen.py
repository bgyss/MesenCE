"""Writes the Atari 2600 test cartridges: python3 gen.py OUT_DIR
They are all generated (no game data); expected.txt has the checksum of each one, and of what it
shows, stores and plays."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import banks
import inputs
import kernels
import special


# Seeds that give a cartridge that looks like its own type (the others use 0 and 1).
# The reference (Stella) stops matching when random bytes make it look like another type.
SEEDS = {"F8": (1, 2), "F6": (3, 4), "F0": (1, 2), "E7_16": (0, 2)}


def carts():
    # the TV format is detected from the number of lines, then from the name of the file
    for seed in range(80):
        yield f"lines262_{seed}.a26", kernels.build(seed, False)
    for seed in range(100, 130):
        yield f"lines312_{seed}.a26", kernels.build(seed, True)
    for tag in ("NTSC", "PAL", "SECAM", "PAL60", "SECAM-60", "NTSC50", "PAL-M", "PAL_N"):
        yield f"format_{tag}.a26", kernels.build(1000, False)
    for name in banks.ALL:
        for seed in SEEDS.get(name, (0, 1)):
            yield f"bank_{name}_{seed}.a26", banks.build(name, seed)
    for seed in range(3):
        yield f"bank_DPC_{seed}.a26", bytes(special.dpc(seed))
        yield f"bank_FE_{seed}.a26", bytes(special.fe(seed))
        yield f"bank_AR_{seed}.a26", bytes(special.ar(seed))


if __name__ == "__main__":
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    for name, rom in carts():
        with open(os.path.join(out, name), "wb") as f:
            f.write(rom)
    with open(os.path.join(out, "inputs.a26"), "wb") as f:
        f.write(inputs.build())
