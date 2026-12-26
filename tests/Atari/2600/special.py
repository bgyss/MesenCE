"""Test cartridges for the DPC chip, the FE type and the Supercharger (AR)."""
import random

import banks as b

SAFE = [v for v in range(256) if v not in (0x85, 0x8D, 0x8C, 0xAD, 0x0C, 0x2C, 0x9D, 0x99, 0x20, 0xA5, 0xBD, 0x0D, 0x33, 0x54, 0x4D, 0x43, 0x42, 0x44, 0x45, 0xD0, 0xA0)]


def start(g):
    g.emit(0x78, 0xD8, 0xB8, 0xA2, 0xFF, 0x9A, 0xA0, 0x00, 0xA9, 0x00, 0xA2, 0x80, 0x95, 0x00, 0xE8, 0xD0, 0xFB, 0x85, 0x01)


def frame(g, loop):
    g.emit(0xA9, 0x02, 0x85, 2, 0x85, 0, 0x85, 2, 0x85, 2, 0x85, 2, 0xA9, 0x00, 0x85, 0)
    g.emit(0xA2, 0xDC, 0x85, 2, 0xCA, 0xD0, 0xFB, 0x4C, loop & 0xFF, loop >> 8)


def dpc(seed):
    r = random.Random(f"dpc{seed}")
    g = b.Gen(r)
    g.plain = True
    start(g)
    for reg in range(0x40, 0x60):
        g.store(0xF000 + reg, r.randrange(256))
    for i in range(5, 8):  # music: low byte of the counter = top, volume on
        top = r.randrange(1, 60)
        g.store(0xF040 + i, top)
        g.store(0xF048 + i, r.randrange(0, top))
        g.store(0xF058 + i, 0x10)
        g.emit(0xAD, 0x04, 0xF0, 0x8D, 0x50 + i, 0xF0, 0xAD, 0x04, 0xF0)
    loop = 0xF200 + len(g.code)
    while len(g.code) < 0xB00:
        k = r.random()
        i = r.randrange(5)
        if k < 0.15:
            g.store(0xF040 + i, r.choice([r.randrange(256), r.randrange(1, 40)]))
        elif k < 0.25:
            g.store(0xF048 + i, r.choice([r.randrange(256), r.randrange(20)]))
        elif k < 0.35:
            g.store(0xF050 + i, r.randrange(256))
        elif k < 0.45:
            g.store(0xF058 + i, r.choice([r.randrange(8), r.randrange(8) | 0x10]))
        elif k < 0.6:
            g.read(0xF008 + r.randrange(5))
        elif k < 0.75:
            g.read(0xF010 + r.randrange(5))
        elif k < 0.85:
            g.read(0xF038 + r.randrange(5))
        elif k < 0.95:
            for _ in range(r.randrange(8)):
                g.emit(0xEA)
            g.read(0xF004 + r.randrange(4))
        elif k < 0.97:
            g.touch(0xFFF8 + r.randrange(2))
        else:
            g.read(0xFD00 + r.randrange(0x2F0))
    frame(g, loop)
    rom = bytearray(r.choice(SAFE) for _ in range(10240 + r.choice([0, 255])))
    for bank in (0, 0x1000):
        rom[bank + 0x200:bank + 0x200 + len(g.code)] = g.code
        rom[bank + 0xFFC:bank + 0xFFE] = bytes([0x00, 0xF2])
    return rom


def fe(seed):
    r = random.Random(f"fe{seed}")
    rom = bytearray(r.choice(SAFE) for _ in range(8192))
    # subroutines: 48 in each bank, some of them call one in the other bank
    for bank in range(2):
        hi = 0xF0 if bank == 0 else 0xD0
        for i in range(48):
            off = 0x900 + i * 16
            addr = r.randrange(0xC00, 0xF80)
            code = bytes([0xAD, addr & 0xFF, hi | addr >> 8])
            if r.random() < 0.3:
                code += bytes([0xEE, 0x80, 0x00])
            code += bytes([0x60])
            rom[bank * 0x1000 + off:bank * 0x1000 + off + len(code)] = code
    g = b.Gen(r)
    start(g)
    loop = 0xF000 + len(g.code)
    while len(g.code) < 0x800:
        k = r.random()
        if k < 0.7:
            t = 0x900 + r.randrange(48) * 16
            g.emit(0x20, t & 0xFF, r.choice([0xF0, 0xD0, 0xD0]) | t >> 8)
            g.keep()
        else:
            g.read(0xFC00 + r.randrange(0x380))
    frame(g, loop)
    rom[0:len(g.code)] = g.code
    rom[0x8F0:0x8F5] = bytes([0x20, 0x00, 0xD0, 0xC6, 0xC5])
    for bank in (0, 0x1000):
        # the console starts in either bank: this goes to the first one
        rom[bank + 0xFF4:bank + 0xFFA] = bytes([0xA2, 0xFF, 0x9A, 0x20, 0x00, 0xF0])
        rom[bank + 0xFFC:bank + 0xFFE] = bytes([0xF4, 0xFF])
    return rom


def ar(seed):
    r = random.Random(f"ar{seed}")
    g = b.Gen(r)
    g.plain = True
    start(g)
    loop = 0xF200 + len(g.code)
    while len(g.code) < 0x540:
        k = r.random()
        if k < 0.2:  # bank configuration (never the BIOS off/on with the code gone: the code is in the 3 banks)
            cfg = r.randrange(32)
            g.emit(0xCD, cfg, 0xF0, 0xCD, 0xF8, 0xFF)
        elif k < 0.6:  # write
            v = r.randrange(256)
            g.emit(0xA2, v, 0xDD, 0x00, 0xF0)
            g.emit(r.choice([0xEA, 0xEA, 0xCA]))
            t = r.choice([0xF100, 0xF900]) + r.randrange(0x100)
            g.emit(r.choice([0xCD, 0xAD, 0x8D, 0x2C]), t & 0xFF, t >> 8)
        else:
            g.read(r.choice([0xF100, 0xF900, 0xF900]) + r.randrange(0x100))
    # frame part with zero page writes only
    frame(g, loop)
    out = bytearray()
    loads = r.choice([1, 1, 2, 3])
    for n in range(loads):
        data = bytearray(r.randrange(256) for _ in range(0x2000))
        for bank in range(3):
            data[bank * 0x800 + 0x200:bank * 0x800 + 0x200 + len(g.code)] = g.code
        header = bytearray(0xFF for _ in range(256))
        header[0:2] = bytes([0x00, 0xF2])
        header[2] = r.randrange(8) << 2 | r.choice([1, 3])
        header[3] = 24
        header[5] = n
        header[6:8] = bytes([0x24, 0x02])
        header[4] = (0x55 - sum(header[0:4]) - sum(header[5:8])) & 0xFF
        for j in range(24):
            header[16 + j] = (j % 8) << 2 | j // 8
            page = data[j * 256:j * 256 + 256]
            header[64 + j] = (0x55 - sum(page) - header[16 + j]) & 0xFF
        out += data + header
    return out

