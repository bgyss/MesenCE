"""Random picture and sound test cartridges for the Atari 2600.
Each one draws frames whose scanlines contain random (but valid) register accesses at random times,
and stores what it reads from the chips in RAM."""
import random

VSYNC, VBLANK, WSYNC, RSYNC = 0, 1, 2, 3
NUSIZ0, NUSIZ1, COLUP0, COLUP1, COLUPF, COLUBK, CTRLPF, REFP0, REFP1, PF0, PF1, PF2 = range(4, 16)
RESP0, RESP1, RESM0, RESM1, RESBL, AUDC0, AUDC1, AUDF0, AUDF1, AUDV0, AUDV1 = range(0x10, 0x1B)
GRP0, GRP1, ENAM0, ENAM1, ENABL, HMP0, HMP1, HMM0, HMM1, HMBL = range(0x1B, 0x25)
VDELP0, VDELP1, VDELBL, RESMP0, RESMP1, HMOVE, HMCLR, CXCLR = range(0x25, 0x2D)

GRAPHICS = [GRP0, GRP1, PF0, PF1, PF2, ENAM0, ENAM1, ENABL]
COLORS = [COLUP0, COLUP1, COLUPF, COLUBK]
CONFIG = [NUSIZ0, NUSIZ1, CTRLPF, REFP0, REFP1, VDELP0, VDELP1, VDELBL, RESMP0, RESMP1]
RESETS = [RESP0, RESP1, RESM0, RESM1, RESBL]
MOTION = [HMP0, HMP1, HMM0, HMM1, HMBL, HMCLR]
SOUND = [AUDC0, AUDC1, AUDF0, AUDF1, AUDV0, AUDV1]


class Rom:
    def __init__(self, rng, pal):
        self.r = rng
        self.pal = pal
        self.code = bytearray()
        self.base = 0xF000

    @property
    def pc(self):
        return self.base + len(self.code)

    def emit(self, *b):
        self.code += bytes(x & 0xFF for x in b)

    def sta(self, reg):
        self.emit(0x85, reg)

    def value(self, reg):
        r = self.r
        if reg in (GRP0, GRP1, PF0, PF1, PF2):
            return r.choice([0, 0xFF, 0xAA, 0x55, 0x18, 0x81, r.randrange(256), r.randrange(256), r.randrange(256)])
        if reg in (ENAM0, ENAM1, ENABL):
            return r.choice([0, 2, 2, 2, 0xFF, r.randrange(256)])
        if reg in (HMP0, HMP1, HMM0, HMM1, HMBL):
            return r.randrange(16) << 4 | r.choice([0, r.randrange(16)])
        if reg in (NUSIZ0, NUSIZ1):
            return r.choice([r.randrange(8), r.randrange(8) | r.randrange(4) << 4, r.randrange(256)])
        if reg in (RESMP0, RESMP1):
            return r.choice([0, 0, 0, 2])
        if reg in (VDELP0, VDELP1, VDELBL):
            return r.choice([0, 0, 1])
        if reg in (REFP0, REFP1):
            return r.choice([0, 8])
        return r.randrange(256)

    def write(self, reg):
        """one of several ways to write to a register"""
        r = self.r
        k = r.random()
        if k < 0.62:
            self.emit(0xA9, self.value(reg), 0x85, reg)  # LDA # / STA
        elif k < 0.72:
            self.emit(0xA2, self.value(reg), 0x86, reg)  # LDX # / STX
        elif k < 0.82:
            self.emit(0xA0, self.value(reg), 0x84, reg)
        elif k < 0.87:
            self.emit(0xA5, 0x80 + r.randrange(16), 0x85, reg)  # value from RAM (changes every frame)
        elif k < 0.90:
            self.emit(0x85, reg)  # whatever is in A
        elif k < 0.93:
            self.emit(0xA9, self.value(reg), 0x8D, reg, r.choice([0x00, 0x01, 0x04, 0x25]))  # STA abs, mirrors
        elif k < 0.95:
            self.emit(0xA2, r.randrange(4), 0xA9, self.value(reg), 0x95, reg)  # STA zp,X
        elif k < 0.97:
            self.emit(0xE6, reg)  # INC: reads, then writes twice
        else:
            self.emit(0x87, reg)  # SAX

    def random_op(self, visible=True):
        r = self.r
        k = r.random()
        if k < 0.26:
            self.write(r.choice(GRAPHICS))
        elif k < 0.38:
            self.write(r.choice(COLORS))
        elif k < 0.48:
            self.write(r.choice(CONFIG))
        elif k < 0.56:
            self.emit(r.choice([0x85, 0x86, 0x84, 0x85, 0x04]), r.choice(RESETS))
        elif k < 0.64:
            self.write(r.choice(MOTION))
        elif k < 0.68:
            self.emit(0x85, HMOVE)
        elif k < 0.73:
            self.write(r.choice(SOUND))
        elif k < 0.80:  # collisions, inputs
            self.emit(0xA5, r.choice([0x30, 0x00, 0x40]) | r.choice([0, 1, 2, 3, 4, 5, 6, 7, 0xC, 0xD, 0xE]), 0x85, 0x90 + r.randrange(0x60))
        elif k < 0.82:
            self.emit(0x85, CXCLR)
        elif k < 0.85:  # RIOT reads
            self.emit(0xAD, r.choice([0x80, 0x82, 0x84, 0x85, 0x86, 0x87, 0x8C, 0x94, 0x9D]), r.choice([0x02, 0x06, 0x0A]), 0x85, 0x90 + r.randrange(0x60))
        elif k < 0.87:  # RIOT timer
            self.emit(0xA9, r.randrange(256), 0x8D, 0x94 + r.randrange(4), 0x02)
        elif k < 0.875:
            self.emit(0xA9, r.choice([0, 0, 0, 0xFF, 0xF0]), 0x8D, r.choice([0x81, 0x80, 0x84, 0x85, 0x86, 0x87]), 0x02)
        elif k < 0.95:
            for _ in range(r.randrange(1, 4)):
                self.emit(*r.choice([(0xEA,), (0x24, 0x80), (0xEA, 0xEA), (0x48, 0x68), (0xC9, 0xC9), (0x04, 0x80)]))
        elif k < 0.97:
            self.emit(0xE6, 0x80 + r.randrange(14))
        elif k < 0.985:  # PHP with the stack pointer on a TIA register
            self.emit(0xBA, 0x86, 0x8F, 0xA2, r.choice([ENABL, ENAM1, ENAM0, GRP0]), 0x9A, 0xC9, r.randrange(256), 0x08, 0xA6, 0x8F, 0x9A)
        elif k < 0.99 and visible:
            self.emit(0xA9, r.choice([0x02, 0x42, 0x82]), 0x85, VBLANK)
        elif k < 0.995:
            self.emit(0xA9, r.choice([0x00, 0x40, 0x80]) if visible else 0x02, 0x85, VBLANK)
        else:
            self.emit(0x85, RSYNC if r.random() < 0.3 else CXCLR)

    def loop_lines(self, count, body):
        """count (8 bits, in $8E) times the given code"""
        self.emit(0xA9, count, 0x85, 0x8E)
        start = self.pc
        body()
        self.emit(0xC6, 0x8E, 0xF0, 0x03, 0x4C, start & 0xFF, start >> 8)

    def build(self):
        r = self.r
        # power on
        self.emit(0x78, 0xD8, 0xB8, 0xA0, 0x00, 0xA2, 0xFF, 0x9A, 0xA9, 0x00)
        self.emit(0x95, 0x00, 0xCA, 0xD0, 0xFB)
        self.emit(0xA9, r.randrange(256), 0x8D, 0x94 + r.randrange(4), 0x02)  # timer (its power on value is random)
        for i in range(16):
            self.emit(0xA9, r.randrange(256), 0x85, 0x80 + i)
        for reg in CONFIG + COLORS + GRAPHICS + SOUND + MOTION:
            if r.random() < 0.7:
                self.emit(0xA9, self.value(reg), 0x85, reg)
        frame = self.pc
        # vertical sync
        self.emit(0xA9, 0x02, 0x85, WSYNC, 0x85, VSYNC, 0x85, VBLANK)
        for _ in range(3):
            self.emit(0x85, WSYNC)
        self.emit(0xA9, 0x00, 0x85, VSYNC)
        # vertical blank
        for i in range(3):
            self.emit(0xE6, 0x80 + r.randrange(14))
        vblank = (45 if self.pal else 37) + r.choice([0, 0, 0, -3, 4])
        ops = r.randrange(0, 12)
        for _ in range(ops):
            self.random_op(False)
        self.emit(0x85, WSYNC)

        def wait():
            self.emit(0x85, WSYNC)
        self.loop_lines(max(1, vblank - ops // 4 - 1), wait)
        self.emit(0xA9, 0x00, 0x85, WSYNC, 0x85, VBLANK)
        # picture: blocks of random lines, each repeated a few times
        total = (228 if self.pal else 192) + r.choice([0, 0, 0, 1, -1, 8, -10])
        lines = 0
        while lines < total:
            if len(self.code) > 0xF00 - 160:
                self.loop_lines(total - lines, wait)
                break
            n = min(r.choice([1, 2, 3, 4, 6]), total - lines)
            repeat = min(r.choice([1, 2, 5, 8, 12, 20]), max(1, (total - lines) // n))
            size = r.randrange(2, 9)
            sync = r.random() < 0.85

            def block():
                for _ in range(n):
                    for _ in range(r.randrange(1, size + 1)):
                        self.random_op()
                    if sync or r.random() < 0.5:
                        self.emit(0x85, WSYNC)
                    if r.random() < 0.3:
                        self.emit(0x85, HMOVE)
            if repeat > 1:
                self.loop_lines(repeat, block)
            else:
                block()
            lines += n * repeat
        # overscan
        self.emit(0xA9, 0x02, 0x85, WSYNC, 0x85, VBLANK)
        self.loop_lines((36 if self.pal else 30) + r.choice([0, 0, 0, -2, 3]), wait)
        self.emit(0x4C, frame & 0xFF, frame >> 8)
        assert len(self.code) < 0xFF0, len(self.code)
        rom = self.code + bytes(r.randrange(256) for _ in range(0x1000 - len(self.code)))
        rom[0xFFA:0x1000] = bytes([0x00, 0xF0, 0x00, 0xF0, 0x00, 0xF0])
        return bytes(rom)



def build(seed, pal):
    rng = random.Random(seed)
    while True:
        try:
            return Rom(rng, pal).build()
        except AssertionError:  # too long: try the next one of the sequence
            pass
