"""Atari 7800 cartridges of every type: their program writes to random addresses of the cartridge (bank switching,
RAM, sound chips) and copies what it reads to the console's RAM, while the video chip shows other parts of it."""
import random

MSTAT, WSYNC, DPPH, DPPL, CHARBASE, CTRL = 0x28, 0x24, 0x2C, 0x30, 0x34, 0x3C

# name: (flags of the file's header, size)
TYPES = {
    "linear16": (0x0000, 0x4000),
    "linear32": (0x0000, 0x8000),
    "linear48": (0x0000, 0xC000),
    "linear32_ram": (0x0004, 0x8000),
    "linear32_mirror_ram": (0x0080, 0x8000),
    "linear48_pokey4000": (0x0001, 0xC000),
    "linear48_pokey450": (0x0040, 0xC000),
    "linear32_pokey800": (0x8000, 0x8000),
    "linear48_2pokeys": (0x0440, 0xC000),
    "supergame128": (0x0002, 0x20000),
    "supergame512": (0x0002, 0x80000),
    "supergame128_ram": (0x0006, 0x20000),
    "supergame128_ram_banks": (0x0022, 0x20000),
    "supergame128_bank6": (0x0012, 0x20000),
    "supergame128_pokey4000": (0x0003, 0x20000),
    "supergame128_ram_pokey450": (0x0046, 0x20000),
    "supergame144": (0x000A, 0x24000),
    "supergame272_pokey4000": (0x000B, 0x44000),
    "activision": (0x0100, 0x20000),
    "absolute": (0x0200, 0x10000),
    "banksets48": (0x2000, 0x18000),
    "banksets52": (0x2000, 0x1A000),
    "banksets52_pokey4000": (0x2001, 0x1A000),
    "banksets128": (0x2002, 0x40000),
    "banksets128_ram": (0x6002, 0x40000),
}

CODE = 0xF000
LISTS = 0x1900  # in RAM: the 2 display lists, then the list of display lists
LIST_LIST = 0x1980
RESULTS = 0x2200


def code_offset(size, flags):
    """where the code goes in the file: what is always at $F000"""
    if flags & 0x0100:
        return 0x1D000
    return (size // 2 if flags & 0x2000 else size) - 0x1000


def pokeys(flags):
    bases = []
    if flags & 0x0040:
        bases.append(0x0450)
    elif flags & 0x8000:
        bases.append(0x0800)
    elif flags & 0x0001:
        bases.append(0x4000)
    if flags & 0x0400:
        bases.append(0x0440)
    return bases


def write_addr(r, flags):
    if flags & 0x0100:
        return 0xFF80 + r.randrange(8)
    if flags & 0x4000 and r.random() < 0.4:
        return r.randrange(0xC000, 0xFF80)  # the video chip's RAM
    if r.random() < 0.4 and not flags & 0x0001:
        return r.randrange(0x4000, 0x8000)
    return r.randrange(0x8000, 0xC000)


def build(name, seed):
    flags, size = TYPES[name]
    r = random.Random(f"{name} {seed}")
    rom = bytearray(r.randbytes(size))
    code = bytearray()

    def store(value, addr):
        code.extend((0xA9, value, 0x85, addr) if addr < 0x100 else (0xA9, value, 0x8D, addr & 0xFF, addr >> 8))

    code += bytes([0x78, 0xD8, 0xA9, 0x07, 0x85, 0x01, 0xA2, 0xFF, 0x9A])
    store(0x7F, CTRL)
    for color in range(0x20, 0x40):
        if color == 0x20 or color & 3:
            store(r.randrange(256), color)
    store(r.randrange(0x40, 0xF0), CHARBASE)

    # 2 display lists with 6 objects, in every part of the cartridge, used by 24 zones of 8 lines
    data = []
    for i in range(12):
        addr = r.randrange(0x3000 if size == 0x1A000 else 0x4000, 0xF000)
        data += [addr & 0xFF, r.randrange(8) << 5 | 24, addr >> 8, r.randrange(150)]
        if i % 6 == 5:
            data += [0, 0]
    for i, value in enumerate(data):
        store(value, LISTS + i)
    for i in range(40):
        target = LISTS + (len(data) // 2 if i & 1 else 0)
        for j, value in enumerate((7, target >> 8, target & 0xFF)):
            store(value, LIST_LIST + i * 3 + j)

    # AUDCTL = 0, SKCTL = 3
    for base in pokeys(flags):
        store(0, base + 8)
        store(3, base + 15)

    store(LIST_LIST >> 8, DPPH)
    store(LIST_LIST & 0xFF, DPPL)
    code += bytes([0x24, MSTAT, 0x30, 0xFC, 0x24, MSTAT, 0x10, 0xFC])
    store(0x40, CTRL)
    loop = CODE + len(code)
    for i in range(120):
        k = r.random()
        if k < 0.35:
            store(r.randrange(256), write_addr(r, flags))
        elif k < 0.55 and pokeys(flags):
            base = r.choice(pokeys(flags))
            store(r.randrange(256) if r.random() < 0.5 else 0xA0 | r.randrange(16), base + r.randrange(9))
            code += bytes([0xAD, (base + 10) & 0xFF, base >> 8, 0x8D, i, RESULTS >> 8])  # random number
        elif k < 0.7:
            code += bytes([0x85, WSYNC])
        addr = r.randrange(0x3000 if size == 0x1A000 else 0x4000, CODE)
        code += bytes([0xAD, addr & 0xFF, addr >> 8, 0x8D, i, (RESULTS >> 8) + 1])  # LDA addr / STA result
    code += bytes([0x4C, loop & 0xFF, loop >> 8])
    assert len(code) < 0xF80

    offset = code_offset(size, flags)
    rom[offset:offset + len(code)] = code
    rom[offset + 0xFFA:offset + 0x1000] = bytes([CODE & 0xFF, CODE >> 8] * 3)
    return bytes(rom)
