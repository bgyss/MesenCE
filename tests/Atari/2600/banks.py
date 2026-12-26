"""Test cartridges for each bank switching type of the Atari 2600.
Each one reads and writes random addresses of the cartridge, switching banks at random, and keeps the
values it read in the console's RAM. The code is copied to every bank that can appear where it runs."""
import random

WSYNC, VSYNC = 2, 0


class Gen:
    def __init__(self, rng):
        self.r = rng
        self.code = bytearray()
        self.slot = 0
        self.written = {}  # RAM area -> offsets that were written
        self.plain = False  # no page crossing reads (they can hit the RAM's write addresses)

    def emit(self, *b):
        self.code += bytes(x & 0xFF for x in b)

    def keep(self):
        """stores A in the next RAM slot"""
        self.emit(0x85, 0x90 + self.slot)
        self.slot = (self.slot + 1) % 0x50

    def read(self, addr):
        r = self.r
        k = r.random()
        if k < 0.75 or self.plain:
            self.emit(0xAD, addr & 0xFF, addr >> 8)
        elif k < 0.85:  # LDA abs,X
            x = r.randrange(256)
            base = (addr - x) & 0xFFFF
            self.emit(0xA2, x, 0xBD, base & 0xFF, base >> 8)
        elif k < 0.92:  # LDA (zp),Y
            y = r.randrange(256)
            base = (addr - y) & 0xFFFF
            self.emit(0xA9, base & 0xFF, 0x85, 0x82, 0xA9, base >> 8, 0x85, 0x83, 0xA0, y, 0xB1, 0x82)
        else:
            self.emit(0xA9, 0x00, 0x18, 0x6D, addr & 0xFF, addr >> 8)
        self.keep()

    def touch(self, addr):
        self.emit(self.r.choice([0xAD, 0x2C, 0x0C, 0xAD, 0x8D, 0xAE]), addr & 0xFF, addr >> 8)

    def store(self, addr, value):
        if addr < 0x100:
            self.emit(0xA9, value, 0x85, addr)
        else:
            self.emit(0xA9, value, 0x8D, addr & 0xFF, addr >> 8)


def high(r, addr):
    """a 13-bit cartridge address, through one of its mirrors"""
    return (addr & 0xFFF) | r.choice([0xF000, 0xF000, 0x1000, 0x3000, 0xD000, 0xB000])


def hotspots(first, count):
    def op(g):
        g.touch(high(g.r, first + g.r.randrange(count)))
    return op


def make(name, r):
    """returns (size, code_places, code_base, code_room, data_ranges, ops, patches)"""
    ops, patches = [], []
    sc = name.endswith("SC")
    k = 1024
    base4 = lambda n: [i * 0x1000 for i in range(n)]
    code_base = 0xF200

    def ram_ops(read, write, size):
        def w(g):
            g.plain = True
            o = g.r.randrange(size)
            g.written.setdefault("ram", []).append(o)
            g.store(high(g.r, write + o), g.r.randrange(256))
        def rd(g):
            g.plain = True
            if g.written.get("ram"):
                g.read(high(g.r, read + g.r.choice(g.written["ram"])))
        return [w, w, rd, rd, rd]

    if name in ("2K", "2Ks"):
        size = 2 * k if name == "2K" else 1 * k
        return size, [0], 0xF000 + (0x1000 - size), 0x200 if size == 1 * k else 0x500, [(0x000, 0xFF0)], ops, patches
    if name == "4KSC":
        patches = [(0, bytes([0xFF] * 256)), (0xFFA, b"SC")]
        return 4 * k, [0], code_base, 0xB00, [(0x100, 0xFF0)], ram_ops(0x80, 0, 0x80), patches
    simple = {"F8": (2, 0xFF8), "F6": (4, 0xFF6), "F4": (8, 0xFF4), "EF": (16, 0xFE0), "DF": (32, 0xFC0), "BF": (64, 0xF80)}
    key = name[:-2] if sc else name
    if key in simple:
        n, hot = simple[key]
        ops = [hotspots(hot, n)] * 3
        if sc:
            ops += ram_ops(0x80, 0, 0x80)
            for i in range(n):
                b = bytes(r.randrange(256) for _ in range(128))
                patches.append((i * 0x1000, b + b))
        if key in ("EF", "DF", "BF"):
            tag = key.encode() + (b"SC" if sc else key.encode())
            patches.append((n * 0x1000 - 8, tag))
        return n * 4 * k, base4(n), code_base, 0xB00, [(0x100 if sc else 0, hot + (n if r.random() < 0.3 else 0))], ops, patches
    if name == "FA":
        return 12 * k, base4(3), code_base, 0xB00, [(0x200, 0xFF8)], [hotspots(0xFF8, 3)] * 3 + ram_ops(0x100, 0, 0x100), patches
    if name == "F0":
        return 64 * k, base4(16), code_base, 0xB00, [(0, 0xFF0)], [hotspots(0xFF0, 1)] * 3, patches
    if name == "JANE":
        def op(g):
            g.touch(high(g.r, g.r.choice([0xFF0, 0xFF1, 0xFF8, 0xFF9])))
        return 16 * k, base4(4), code_base, 0xB00, [(0, 0xFF0)], [op] * 3, [(0x120, bytes([0xAD, 0xF1, 0xFF, 0x60]))]
    if name.startswith("FC"):
        n = int(name[2:]) // 4
        def op(g):
            b = g.r.randrange(n)
            g.store(high(g.r, 0xFF8), b & 3)
            if n > 4 or g.r.random() < 0.3:
                g.store(high(g.r, 0xFF9), g.r.choice([b >> 2, b]))
            g.emit(0xAD, 0xFC, 0xFF)
        return n * 4 * k, base4(n), code_base, 0xB00, [(0, 0xFF0)], [op] * 3, [(0x120, bytes([0x8D, 0xF8, 0x1F, 0x4A, 0x4A, 0x8D]))]
    if name == "UA":
        def op(g):
            g.touch(g.r.choice([0x220, 0x240, 0x2C0, 0x2A0, 0xFA0, 0xFC0, 0x260, 0x320]))
        return 8 * k, base4(2), code_base, 0xB00, [(0, 0xFF8)], [op] * 3, [(0x120, bytes([0x8D, 0x40, 0x02]))]
    if name == "0840":
        def op(g):
            g.touch(g.r.choice([0x800, 0x840, 0x800, 0x840, 0xC00, 0xC40]))
        return 8 * k, base4(2), code_base, 0xB00, [(0, 0xFF8)], [op] * 3, [(0x120, bytes([0xAD, 0x00, 0x08, 0xAD, 0x00, 0x08]))]
    if name == "0FA0":
        def op(g):
            g.touch(g.r.choice([0x6A0, 0x6C0, 0xFA0, 0xFC0, 0x6E0]))
        return 8 * k, base4(2), code_base, 0xB00, [(0, 0xFF8)], [op] * 3, [(0x120, bytes([0x2C, 0xC0, 0x0F]))]
    if name.startswith("SB"):
        n = int(name[2:]) // 4
        def op(g):
            g.touch(0x800 | g.r.randrange(n))
        return n * 4 * k, base4(n), code_base, 0xB00, [(0, 0xFF0)], [op] * 3, patches
    if name == "X07":
        def op(g):
            g.touch(g.r.choice([0x80D, 0x81D, 0x82D, 0x83D, 0x84D, 0x8ED, 0x8FD, 0x87D, 0x8ED, 0x8FD, 0x00D + 0x800]) )
            if g.r.random() < 0.4:
                g.touch(g.r.choice([0x30, 0x70, 0x04, 0x44]))
        return 64 * k, base4(16), code_base, 0xB00, [(0, 0xFF0)], [op] * 3, [(0x120, bytes([0xAD, 0x0D, 0x08]))]
    if name in ("E0", "03E0"):
        if name == "E0":
            op = hotspots(0xFE0, 24)
            patches = [(0x120, bytes([0x8D, 0xE0, 0x1F]))]
        else:
            def op(g):
                g.touch(0x380 | g.r.randrange(0x80))
            patches = [(0x120, bytes([0x0D, 0xE0, 0x03, 0x0D]))]
        return 8 * k, [7 * 0x400], 0xFC00, 0x3C0, [(0, 0xC00)], [op] * 3, patches
    if name in ("E7_8", "E7_12", "E7_16"):
        n = {"E7_8": 4, "E7_12": 6, "E7_16": 8}[name]
        ops = [hotspots(0xFE0, 8)] * 3 + [hotspots(0xFE8, 4)]
        ops += ram_ops(0x900, 0x800, 0x100)
        def w(g):  # 1 KB of RAM: only while its bank is selected
            g.plain = True
            g.touch(high(g.r, 0xFE7))
            for _ in range(3):
                o = g.r.randrange(0x400)
                g.written.setdefault("1k", []).append(o)
                g.store(high(g.r, o), g.r.randrange(256))
            g.read(high(g.r, 0x400 + g.r.choice(g.written["1k"])))
            g.touch(high(g.r, 0xFE0 + g.r.randrange(4 if n > 4 else 3) + (0 if n > 4 else 4)))
        ops = [w] + [lambda g, a=a: setattr(g, "plain", True) or a(g) for a in ops]
        # the 4 x 256 bytes: written and read right after selecting one of them
        def w4(g):
            b = g.r.randrange(4)
            g.touch(high(g.r, 0xFE8 + b))
            for _ in range(2):
                o = g.r.randrange(0x100)
                g.written.setdefault(b, []).append(o)
                g.store(high(g.r, 0x800 + o), g.r.randrange(256))
            g.read(high(g.r, 0x900 + g.r.choice(g.written[b])))
        ops = [w, w4, w4] + [lambda g: setattr(g, "plain", True) or hotspots(0xFE4 if n == 4 else 0xFE0, 3 if n == 4 else 7)(g)] * 2
        sig = [0xAD, 0xE4, 0xFF] if n == 4 else [0xAD, 0xE2, 0xFF]
        return n * 2 * k, [n * 0x800 - 0x600], 0xFA00, 0x5C0, [(0, 0x800)], ops, [(0x120, bytes(sig))]
    if name.startswith("3F"):
        n = int(name[2:]) // 2
        def op(g):
            g.store(g.r.choice([0x3F, 0x3F, 0x3F, 0x2E, 0x3D]), g.r.randrange(256))
        return n * 2 * k, [n * 0x800 - 0x800], 0xF800, 0x780, [(0, 0x800)], [op] * 3, [(0x120, bytes([0x85, 0x3F, 0x85, 0x3F]))]
    if name.startswith("3E_") or name.startswith("3EX"):
        n = int(name[3:]) // 2
        ex = name.startswith("3EX")
        rambanks = 32
        def op(g):
            g.store(0x3F, g.r.randrange(n))
        def opram(g):
            g.plain = True
            b = g.r.randrange(patches[1][1][0] + 1 if ex else 32)
            g.store(0x3E, b)
            key = b
            for _ in range(3):
                o = g.r.randrange(0x400)
                g.written.setdefault(key, []).append(o)
                g.store(high(g.r, 0x400 + o), g.r.randrange(256))
            for _ in range(2):
                g.read(high(g.r, g.r.choice(g.written[key])))
            g.store(0x3F, g.r.randrange(n))
        if ex:
            patches = [(0x120, b"3EX3EX"), (n * 0x800 - 6, bytes([r.choice([7, 15, 63])]))]
        else:
            patches = [(0x120, bytes([0x85, 0x3F, 0x85, 0x3F, 0x85, 0x3E]))]
        return n * 2 * k, [n * 0x800 - 0x800], 0xF800, 0x780, [(0, 0x800)], [op, op, opram], patches
    if name.startswith("3EP"):
        n = int(name[3:])
        def op(g):
            g.store(0x3F, g.r.randrange(4) << 6 | g.r.randrange(n))
        def opram(g):
            g.plain = True
            s, b = g.r.randrange(3), g.r.randrange(64)
            g.store(0x3E, s << 6 | b)
            for _ in range(3):
                o = g.r.randrange(0x200)
                g.written.setdefault(b, []).append(o)
                g.store(high(g.r, s * 0x400 + 0x200 + o), g.r.randrange(256))
            for _ in range(2):
                g.read(high(g.r, s * 0x400 + g.r.choice(g.written[b])))
            g.store(0x3F, s << 6 | g.r.randrange(n))
        return n * k, [i * 0x400 for i in range(n)], 0xFC00, 0x280, [(0, 0xFF0)], [op, op, opram], [(0x2F0, b"TJ3E")]
    if name == "WD":
        def op(g):
            g.emit(g.r.choice([0xA5, 0x24, 0x04, 0xA6]), 0x30 + g.r.randrange(16))
            for _ in range(g.r.randrange(4)):
                g.emit(0xEA)
        return 8 * k, [i * 0x400 for i in range(8)], 0xFC00 + 0x80, 0x240, [(0x80, 0xFF0)], [op] * 3 + ram_ops(0, 0x40, 0x40), [(0x2F0, bytes([0xA5, 0x39, 0x4C]))]
    if name in ("CV2", "CV4"):
        n = int(name[2:])
        return n * k, [n * k - 0x800], 0xF800, 0x700, [(0x800, 0xFF0)], ram_ops(0, 0x400, 0x400), [(n * k - 0x100, bytes([0x9D, 0xFF, 0xF3]))]
    raise KeyError(name)


ALL = ["2K", "2Ks", "4KSC", "F8", "F8SC", "F6", "F6SC", "F4", "F4SC", "FA", "F0", "EF", "EFSC", "DF", "DFSC", "BF", "BFSC", "JANE", "FC8", "FC16", "FC32",
       "UA", "0840", "0FA0", "SB128", "SB256", "X07", "E0", "03E0", "E7_8", "E7_12", "E7_16", "3F_8", "3F_32", "3F_64", "3F_128", "3E_8", "3E_16", "3E_32",
       "3E_64", "3EX32", "3EX64", "3EP8", "3EP64", "WD", "CV2", "CV4"]


def build(name, seed):
    r = random.Random(f"{name}/{seed}")
    size, places, code_base, room, windows, ops, patches = make(name.replace("3F_", "3F"), r)
    g = Gen(r)
    g.emit(0x78, 0xD8, 0xB8, 0xA2, 0xFF, 0x9A, 0xA0, 0x00, 0xA9, 0x00, 0xA2, 0x80)
    g.emit(0x95, 0x00, 0xE8, 0xD0, 0xFB)  # clear the RAM
    tia = 0x40 if name.startswith("3F") else 0  # 3F: games use the mirrors of the TIA
    g.emit(0x85, tia | 0x01)
    if name.startswith("3EP"):
        for i in range(3):
            g.store(0x3F, i << 6 | i)
    loop = code_base + len(g.code)
    while len(g.code) < room - 60:
        if ops and r.random() < 0.55:
            r.choice(ops)(g)
        else:
            lo, hi = r.choice(windows)
            g.read(high(r, r.randrange(lo, hi)))
    # one frame of 262 lines
    ws, vs = tia | WSYNC, tia | VSYNC
    g.emit(0xA9, 0x02, 0x85, ws, 0x85, vs, 0x85, ws, 0x85, ws, 0x85, ws, 0xA9, 0x00, 0x85, vs)
    g.emit(0xA2, 0xDC, 0x85, ws, 0xCA, 0xD0, 0xFB)
    g.emit(0x4C, loop & 0xFF, loop >> 8)
    assert len(g.code) <= room, (name, len(g.code), room)
    # without the first bytes of the known signatures
    values = [v for v in range(256) if v not in (0x85, 0x8D, 0x8C, 0xAD, 0x0C, 0x2C, 0x9D, 0x99, 0x20, 0xA5, 0xBD, 0x0D, 0x33, 0x54, 0x4D, 0x43, 0x42, 0x44, 0x45, 0xD0, 0xA0)]
    rom = bytearray(r.choice(values) for _ in range(size))
    for off, data in patches:
        rom[off:off + len(data)] = data
    bank_size = 0x1000 if size >= 0x1000 else size
    for p in places:
        off = p + (code_base & 0xFFF) - ((code_base & 0xFFF) if name in ("E0", "03E0", "2K", "2Ks", "CV2", "CV4") or name.startswith(("E7", "3F", "3E")) else 0)
        if name == "WD":
            off = p + 0x80
        rom[off:off + len(g.code)] = g.code
    # reset vector in every 1 KB (whichever is at $FFFC when the console starts)
    for off in range(0x400 if name in ("3EP8", "3EP64", "WD", "2Ks") else (0x800 if size < 0x1000 else 0x1000), size + 1, 0x400 if name in ("3EP8", "3EP64", "WD", "2Ks") else (0x800 if size < 0x1000 else 0x1000)):
        rom[off - 4] = code_base & 0xFF
        rom[off - 3] = code_base >> 8
    return bytes(rom)

