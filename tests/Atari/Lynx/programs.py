"""Random programs for the Atari Lynx: build(kind, seed) returns a .o file, which is loaded at $0200.

Each program sets the display and a few lists of sprites up, then does random things with the chips in a
loop: $2E00-$2EFF has what it read from their registers. An interrupt handler acknowledges the timers.

    $0200  program              $4000  sprite data
    $2E00  results              $6000, $8000 or $A000  collision buffer
    $2F00  random data          $A000, $C000  pictures
    $3000  sprite control blocks"""
import random
import struct

from asm import Asm

KINDS = ("mix", "sprites", "timers", "sound", "serial", "math", "garbage")
LOAD = 0x0200


class Program:
    def __init__(self, mode, seed):
        self.r = random.Random(f"lynx-{mode}-{seed}")
        self.mode = mode
        self.count = 0
        self.mem = bytearray(0x10000)
        r = self.r
        self.scratch = 0x0100 - 0x60
        self.screens = [0xA000, 0xC000]
        self.collision = r.choice([0x8000, 0x8000, 0x6000, 0xA000])
        self.sprite_data = 0x4000

    def name(self):
        self.count += 1
        return f"l{self.count}"

    # ---------- sprites
    def make_sprite_data(self):
        r = self.r
        addr = self.sprite_data
        quads = r.choice([1, 1, 1, 2, 4])
        literal = r.random() < 0.4
        bpp = r.randint(1, 4)
        height = r.choice([1, 2, 3, 5, 8, 12])
        width = r.choice([1, 4, 8, 11, 16, 20, 33])
        out = bytearray()
        for quad in range(quads):
            for _ in range(height):
                if literal:
                    data = bytes(r.getrandbits(8) for _ in range(max(1, width * bpp // 8 + r.randint(0, 1))))
                else:
                    bits = ""
                    pixels = 0
                    while pixels < width:
                        n = r.randint(1, 16)
                        if r.random() < 0.5:
                            bits += "1" + format(n - 1, "04b") + "".join(format(r.getrandbits(bpp), f"0{bpp}b") for _ in range(n))
                        else:
                            bits += "0" + format(n - 1, "04b") + format(r.getrandbits(bpp), f"0{bpp}b")
                        pixels += n
                    if r.random() < 0.7:
                        bits += "00000"
                    bits += "0" * (-len(bits) % 8)
                    data = bytes(int(bits[i:i + 8], 2) for i in range(0, len(bits), 8))
                    if r.random() < 0.2:
                        data = data[:-1] or data
                if len(data) > 250:
                    data = data[:250]
                out += bytes([len(data) + 1]) + data
            out += bytes([1 if quad < quads - 1 else 0])
        if addr + len(out) >= 0x5F00:
            return r.choice(self.sprites)[0], bpp, literal
        self.mem[addr:addr + len(out)] = out
        self.sprite_data += len(out)
        self.sprites.append((addr, bpp, literal))
        return addr, bpp, literal

    def make_scb(self, addr, next_addr):
        r = self.r
        sprite, bpp, literal = r.choice(self.sprites)
        if r.random() < 0.1:
            bpp = r.randint(1, 4)
        ctl0 = ((bpp - 1) << 6) | r.randint(0, 7)
        if r.random() < 0.3:
            ctl0 |= r.choice([0x10, 0x20, 0x30])
        if r.random() < 0.05:
            ctl0 |= 0x08
        reload_depth = r.choice([0, 1, 1, 2, 3])
        reuse_palette = r.random() < 0.3
        ctl1 = (0x80 if literal != (r.random() < 0.05) else 0) | (reload_depth << 4) | (0x08 if reuse_palette else 0) | r.choice([0, 0, 0, 1, 2, 3])
        if r.random() < 0.06:
            ctl1 |= 0x04  # skip
        if r.random() < 0.02:
            ctl1 |= 0x40
        coll = r.randint(0, 15) | (0x20 if r.random() < 0.4 else 0) | (r.getrandbits(1) << 7)
        x = r.choice([r.randint(-20, 170), r.randint(0, 159), r.randint(-300, 300)])
        y = r.choice([r.randint(-20, 110), r.randint(0, 101), r.randint(-300, 300)])
        x = (x + self.hoff) & 0xFFFF
        y = (y + self.voff) & 0xFFFF
        scb = bytes([ctl0, ctl1, coll]) + struct.pack("<HHHH", next_addr, sprite, x, y)
        def size():
            return r.choice([0x100, 0x100, 0x100, 0x200, 0x80, 0x180, r.randint(1, 0x400), r.randint(0, 0x900)])
        if reload_depth >= 1:
            scb += struct.pack("<HH", size(), size())
        if reload_depth >= 2:
            scb += struct.pack("<H", r.choice([0, 0x10, r.randint(0, 0x40), r.randint(-0x20, 0x20) & 0xFFFF]))
        if reload_depth >= 3:
            scb += struct.pack("<H", r.choice([0, 0x80, r.randint(0, 0x100), r.randint(-0x100, 0x100) & 0xFFFF]))
        if not reuse_palette:
            if r.random() < 0.5:
                scb += bytes([0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF])
            else:
                scb += bytes(r.getrandbits(8) for _ in range(8))
        self.mem[addr:addr + len(scb)] = scb
        return len(scb)

    def make_lists(self):
        r = self.r
        self.hoff = r.choice([0, 0, 100, 0x1000])
        self.voff = r.choice([0, 0, 50, 0x800])
        self.sprites = []
        for _ in range(r.randint(3, 12)):
            self.make_sprite_data()
        addr = 0x3000
        self.lists = []
        for _ in range(r.randint(1, 4)):
            self.lists.append(addr)
            count = r.randint(1, 6 if r.random() < 0.8 else 20)
            for i in range(count):
                size = self.make_scb(addr, 0 if i == count - 1 else 1)
                if i < count - 1:
                    next_addr = addr + size + r.choice([0, 0, 0, 3])
                    struct.pack_into("<H", self.mem, addr + 3, next_addr)
                addr += size + (next_addr - addr - size if i < count - 1 else 0)
        assert addr < 0x4000

    # ---------- code
    def alu(self, a):
        r = self.r
        z = lambda: self.scratch + r.randint(0, 0x3F)
        m = lambda: 0x2F00 + r.randint(0, 0xFF)
        for _ in range(r.randint(1, 8)):
            k = r.randint(0, 11)
            if k == 0:
                a.b(r.choice([0xA9, 0x69, 0xE9, 0x29, 0x09, 0x49, 0xC9, 0xA2, 0xA0, 0xE0, 0xC0, 0x89]), r.getrandbits(8))
            elif k == 1:
                a.b(r.choice([0xA5, 0x65, 0xE5, 0x25, 0x05, 0x45, 0xC5, 0xA6, 0xA4, 0x85, 0x86, 0x84, 0x06, 0x26, 0x46, 0x66, 0xE6, 0xC6, 0x24, 0x64, 0x04, 0x14]), z())
            elif k == 2:
                a.abs(r.choice([0xAD, 0x6D, 0xED, 0x2D, 0x0D, 0x4D, 0xCD, 0xAE, 0xAC, 0x8D, 0x8E, 0x8C, 0x0E, 0x2E, 0x4E, 0x6E, 0xEE, 0xCE, 0x2C, 0x9C, 0x0C, 0x1C]), m())
            elif k == 3:
                a.b(r.choice([0xAA, 0x8A, 0xA8, 0x98, 0xE8, 0xCA, 0xC8, 0x88, 0x18, 0x38, 0xB8, 0x0A, 0x2A, 0x4A, 0x6A, 0x1A, 0x3A, 0xEA]))
            elif k == 4:
                a.abs(r.choice([0xBD, 0x7D, 0xFD, 0x3D, 0x1D, 0x5D, 0xDD, 0xBC, 0x9D, 0x1E, 0x3E, 0x5E, 0x7E, 0xFE, 0xDE, 0x9E, 0x3C, 0xB9, 0x79, 0xF9, 0x39, 0x19, 0x59, 0xD9, 0xBE, 0x99]), 0x2E00 + r.randint(0, 0xFF))
            elif k == 5:
                a.b(0x48, 0x68)
            elif k == 6:
                a.b(0xDA, 0x5A, 0x7A, 0xFA)
            elif k == 7:
                n = self.name()
                a.rel(r.choice([0x10, 0x30, 0x50, 0x70, 0x90, 0xB0, 0xD0, 0xF0, 0x80]), n)
                for _ in range(r.randint(0, 3)):
                    a.b(r.choice([0xE8, 0xC8, 0x1A, 0xEA]))
                a.label(n)
            elif k == 8:
                if r.random() < 0.2:
                    a.b(0xF8)
                    a.b(r.choice([0x69, 0xE9]), r.getrandbits(8))
                    a.b(0xD8)
            elif k == 9:
                bit = r.randint(0, 7)
                a.b(r.choice([0x07, 0x87]) | (bit << 4), z())
            elif k == 10:
                n = self.name()
                a.b(r.choice([0x0F, 0x8F]) | (r.randint(0, 7) << 4), z())
                a.fixups.append((len(a.code), n, True))
                a.b(0)
                a.b(0xEA)
                a.label(n)
            elif k == 11:
                # indirect access, through a pointer
                a.b(0xA0, r.getrandbits(8))
                a.b(r.choice([0xB1, 0x91, 0xB2, 0x92, 0x71, 0xD1]), 0x90)
        if r.random() < 0.1:
            a.b(r.choice([0x03, 0x02, 0x44, 0x54, 0x5C, 0xDC, 0xCB, 0xDB, 0x13, 0x42, 0xFB]), 0xEA, 0xEA, 0xEA)

    def delay(self, a):
        r = self.r
        n = self.name()
        a.b(0xA2, r.choice([r.randint(1, 30), r.randint(1, 255)]))
        a.label(n)
        for _ in range(r.randint(0, 3)):
            a.b(r.choice([0xEA, 0x03, 0xC8]))
        a.b(0xCA)
        a.rel(0xD0, n)

    def timer_value(self, unit, reg):
        r = self.r
        if reg == 0:
            return r.choice([r.randint(0, 5), r.randint(0, 60), r.getrandbits(8)])
        if reg == 1:
            return r.choice([0x18, 0x98, 0x98, 0x58, 0x10, 0xD8, 0x88, 0x08, r.getrandbits(8)]) | r.randint(0, 7)
        return r.getrandbits(8)

    def timers(self, a):
        r = self.r
        unit = r.choice([1, 3, 5, 6, 7, 1, 3, 5, 6, 7, 2, 0]) if r.random() < 0.97 else 4
        if unit in (0, 2) and r.random() < 0.8:
            unit = 7
        reg = r.choice([0, 1, 1, 2, 3])
        if r.random() < 0.35:
            a.abs(r.choice([0xAD, 0xAE, 0x2C]), 0xFD00 + unit * 4 + reg)
            a.sta(0x2E00 + r.randint(0, 0xFF))
        else:
            if unit == 0:
                value = [r.choice([0x9E, 0x9E, 0x80, 0xB0, 0x78]), 0x18 | r.choice([0, 0x80]), r.getrandbits(8), 0][reg]
            elif unit == 2:
                value = [r.choice([0x68, 0x68, 0x69, 0x70, 0x60, 0x20]), 0x1F | r.choice([0, 0x80]), r.randint(0, 0x68), 0][reg]
            else:
                value = self.timer_value(unit, reg)
            a.poke(0xFD00 + unit * 4 + reg, value)

    def sound(self, a):
        r = self.r
        channel = r.randint(0, 3)
        reg = r.randint(0, 7)
        if r.random() < 0.25:
            a.abs(0xAD, 0xFD20 + channel * 8 + reg)
            a.sta(0x2E00 + r.randint(0, 0xFF))
        elif r.random() < 0.2:
            a.poke(r.choice([0xFD40, 0xFD41, 0xFD42, 0xFD43, 0xFD44, 0xFD50]), r.getrandbits(8))
        else:
            value = r.getrandbits(8)
            if reg == 5:
                value = r.choice([0x18, 0x98, 0x38, 0x58, 0x08, value]) | r.randint(0, 7)
            elif reg == 4:
                value = r.choice([r.randint(0, 20), value])
            a.poke(0xFD20 + channel * 8 + reg, value)

    def palette(self, a):
        r = self.r
        a.poke(0xFDA0 + r.randint(0, 31), r.getrandbits(8))

    def math(self, a):
        r = self.r
        if r.random() < 0.4:
            a.poke(0xFC92, r.choice([0x00, 0x80, 0x40, 0xC0]) | (0x04 if r.random() < 0.5 else 0) | self.sprsys)
        values = [r.choice([0, 1, 0x80, 0xFF, r.getrandbits(8)]) for _ in range(8)]
        if r.random() < 0.6:
            for i, reg in enumerate([0x52, 0x53, 0x54, 0x55]):
                if r.random() < 0.95:
                    a.poke(0xFC00 + reg, values[i])
        else:
            for i, reg in enumerate([0x56, 0x57, 0x60, 0x61, 0x62, 0x63]):
                if r.random() < 0.95:
                    a.poke(0xFC00 + reg, values[i])
        if r.random() < 0.7:
            n = self.name()
            a.label(n)
            a.abs(0x2C, 0xFC92)
            a.rel(0x30, n)
        for _ in range(r.randint(1, 4)):
            a.abs(0xAD, r.choice([0xFC52, 0xFC53, 0xFC54, 0xFC55, 0xFC60, 0xFC61, 0xFC62, 0xFC63, 0xFC6C, 0xFC6D, 0xFC6E, 0xFC6F, 0xFC92]))
            a.sta(0x2E00 + r.randint(0, 0xFF))
        if r.random() < 0.2:
            a.poke(r.choice([0xFC6C, 0xFC6D, 0xFC6E, 0xFC6F]), r.getrandbits(8))

    def sprites_go(self, a):
        r = self.r
        if r.random() < 0.3:
            screen = r.choice(self.screens)
            a.pokew(0xFC08, screen)
        if r.random() < 0.1:
            a.pokew(0xFC0A, self.collision)
        if r.random() < 0.15:
            a.pokew(0xFC04, (self.hoff + r.choice([0, 0, r.randint(-40, 40)])) & 0xFFFF)
            a.pokew(0xFC06, (self.voff + r.choice([0, 0, r.randint(-40, 40)])) & 0xFFFF)
        if r.random() < 0.05:
            a.pokew(r.choice([0xFC28, 0xFC2A, 0xFC24]), r.choice([0x7F, 0x80, 0, 0xFFFF, r.randint(0, 0x200)]))
        if r.random() < 0.08:
            self.sprsys = r.choice([0x00, 0x20, 0x10, 0x30, 0x08])
            a.poke(0xFC92, self.sprsys)
        a.pokew(0xFC10, r.choice(self.lists))
        a.poke(0xFC91, r.choice([1, 1, 1, 1, 5, 4 | 1]))
        k = r.random()
        if k < 0.55:
            n = self.name()
            a.label(n)
            a.abs(0x9C, 0xFD91)
            if r.random() < 0.3:
                a.b(0xEA)
            a.lda(1)
            a.abs(0x2C, 0xFC92)
            a.rel(0xD0, n)
            if r.random() < 0.7:
                a.abs(0x9C, 0xFD90)
        elif k < 0.7:
            n = self.name()
            a.label(n)
            a.abs(0xAD, 0xFC92)
            a.b(0x4A)
            a.rel(0xB0, n)
        elif k < 0.75:
            a.poke(0xFC92, 0x02 | self.sprsys)
        elif k < 0.85:
            a.abs(0x9C, 0xFD91)

    def cart(self, a):
        r = self.r
        k = r.randint(0, 4)
        if k == 0:
            for _ in range(r.randint(1, 8)):
                a.poke(0xFD8B, r.choice([0x00, 0x02, 0x10, 0x12]))
                a.poke(0xFD87, 0x03)
                a.poke(0xFD87, 0x02)
        elif k == 1:
            for _ in range(r.randint(1, 5)):
                a.abs(0xAD, r.choice([0xFCB2, 0xFCB2, 0xFCB3]))
                a.sta(0x2E00 + r.randint(0, 0xFF))
        elif k == 2:
            a.poke(0xFD8A, r.choice([0x03, 0x13, 0x1B, r.randint(0, 31)]))
        elif k == 3:
            a.poke(0xFD8B, r.getrandbits(5))
        else:
            a.poke(r.choice([0xFCB2, 0xFCB3]), r.getrandbits(8))

    def serial(self, a):
        r = self.r
        k = r.randint(0, 6)
        if k == 0:
            a.poke(0xFD8C, r.choice([0x00, 0x1D, 0x10, 0x18, 0x19, 0x0D, 0x05, 0x01, 0x08, 0x02, 0x06]) | (r.choice([0, 0x40, 0x80, 0xC0]) if r.random() < 0.4 else 0))
        elif k <= 2:
            a.poke(0xFD8D, r.getrandbits(8))
        elif k == 3:
            a.abs(0xAD, 0xFD8D)
            a.sta(0x2E00 + r.randint(0, 0xFF))
        elif k == 4:
            a.abs(0xAD, 0xFD8C)
            a.sta(0x2E00 + r.randint(0, 0xFF))
        elif k == 5:
            a.poke(0xFD10, r.choice([1, 2, 7, 12, 25, 51]))
            a.poke(0xFD11, r.choice([0x18, 0x18, 0x18, 0x19, 0x1A, 0x1B]))
        else:
            n = self.name()
            a.b(0xA2, r.randint(1, 60))
            a.label(n)
            a.abs(0xAD, 0xFD8C)
            a.b(0xCA)
            a.rel(0xD0, n)

    def misc(self, a):
        r = self.r
        k = r.randint(0, 9)
        if k == 0:
            a.pokew(0xFD94, r.choice(self.screens + [0x2000, r.getrandbits(16)]))
        elif k == 1:
            a.poke(0xFD92, r.choice([0x09, 0x09, 0x0D, 0x0B, 0x0F, 0x00, 0x08]))
        elif k == 2:
            a.abs(0xAD, r.choice([0xFD80, 0xFD81, 0xFD84, 0xFD85, 0xFD86, 0xFD87, 0xFD88, 0xFD89, 0xFD8A, 0xFD8B, 0xFD90, 0xFD91, 0xFD92, 0xFD93, 0xFD94, 0xFD9C, 0xFD98, 0xFDFF, 0xFD60, 0xFDC5]))
            a.sta(0x2E00 + r.randint(0, 0xFF))
        elif k == 3:
            a.abs(0xAD, 0xFC00 + r.choice([r.randint(0, 0x2F), r.randint(0x40, 0x6F), 0x80, 0x81, 0x82, 0x83, 0x88, 0x90, 0x91, 0x92, 0xB0, 0xB1, 0xC0, 0xC2, 0xC4, 0xFF, 0x3A, 0x75]))
            a.sta(0x2E00 + r.randint(0, 0xFF))
        elif k == 4:
            a.poke(0xFD80, r.getrandbits(8))
        elif k == 5:
            a.poke(0xFD81, r.choice([1 << r.randint(0, 7), r.getrandbits(8)]))
        elif k == 6:
            # access the memory behind the registers
            a.poke(0xFFF9, r.choice([0x0F, 0x0E, 0x0D, 0x8C, 0x4C, 0x0C]))
            a.poke(r.choice([0xFC92, 0xFD30, 0xFE10, 0xFFF8, 0xFFF0]), r.getrandbits(8))
            a.abs(0xAD, r.choice([0xFC92, 0xFD30, 0xFE10, 0xFFF8, 0xFFF9]))
            a.sta(0x2E00 + r.randint(0, 0xFF))
            a.poke(0xFFF9, r.choice([0x0C, 0x0C, 0x8C]))
        elif k == 7:
            a.b(r.choice([0x58, 0x78, 0x58]))
        elif k == 8:
            n = self.name()
            a.label(n)
            a.abs(0xAD, 0xFD0A)
            a.b(0xC9, r.randint(0, 0x60))
            a.rel(0xD0, n)
        elif k == 9 and r.random() < 0.3:
            a.poke(0xFC00 + r.choice([r.randint(0, 0x2F), r.randint(0x40, 0x51), 0x80, 0x81, 0x82, 0x83]), r.getrandbits(8))

    def build(self):
        r = self.r
        self.sprsys = 0
        self.make_lists()
        # data used by the programs
        for i in range(0x2E00, 0x3000):
            self.mem[i] = r.getrandbits(8)
        for i in range(0x8000, 0xE000):
            self.mem[i] = 0
        if r.random() < 0.5:
            for i in range(0x2000):
                self.mem[0xA000 + i] = r.getrandbits(8)

        a = Asm(LOAD)
        a.b(0x78, 0xD8, 0xA2, 0xFF, 0x9A)
        a.b(0xA2, 0x00)
        n = self.name()
        a.label(n)
        a.b(0x74, 0x00, 0xCA)
        a.rel(0xD0, n)
        a.b(0xA9, 0x00, 0x85, 0x90, 0xA9, 0x2E, 0x85, 0x91)
        a.pokew(0xFFFE, 0)
        vector = len(a.code)
        for i in range(32):
            a.poke(0xFDA0 + i, r.getrandbits(8))
        a.pokew(0xFD94, r.choice(self.screens))
        a.pokew(0xFC08, r.choice(self.screens))
        a.pokew(0xFC0A, self.collision)
        a.pokew(0xFC04, self.hoff)
        a.pokew(0xFC06, self.voff)
        if r.random() < 0.95:
            a.pokew(0xFC28, 0x007F)
            a.pokew(0xFC2A, 0x007F)
        a.pokew(0xFC24, r.choice([0, 1, 2, 5]))
        a.poke(0xFC83, r.choice([0xF3, 0xF3, 0xF3, r.getrandbits(8)]))
        a.poke(0xFC90, 1)
        a.abs(0x9C, 0xFD90)  # without this, the CPU doesn't sleep and no sprite is drawn
        a.poke(0xFD92, r.choice([0x09, 0x0D, 0x0D, 0x0F, 0x0B]))
        a.poke(0xFD8A, 0x03)
        if r.random() < 0.7:
            a.poke(0xFD09, 0x9F)
        if r.random() < 0.3:
            a.poke(0xFD01, 0x98)
        if r.random() < 0.8:
            a.b(0x58)

        blocks = {
            "mix": [(self.alu, 6), (self.delay, 1), (self.timers, 5), (self.sound, 3), (self.palette, 2), (self.math, 3), (self.sprites_go, 5), (self.cart, 1), (self.serial, 2), (self.misc, 3)],
            "sprites": [(self.alu, 1), (self.sprites_go, 6), (self.palette, 1), (self.misc, 1), (self.delay, 1)],
            "timers": [(self.alu, 1), (self.timers, 8), (self.delay, 2), (self.misc, 1)],
            "sound": [(self.sound, 8), (self.delay, 2), (self.timers, 1)],
            "serial": [(self.serial, 8), (self.delay, 2), (self.misc, 1)],
            "math": [(self.math, 8), (self.alu, 1), (self.sprites_go, 1)],
        }[self.mode]
        functions = [f for f, _ in blocks]
        weights = [w for _, w in blocks]
        a.label("main")
        limit = r.choice([0x300, 0x800, 0x1800])
        while len(a.code) < limit:
            r.choices(functions, weights)[0](a)
        a.abs(0x4C, "main")

        a.label("irq")
        a.b(0x48)
        a.abs(0xAD, 0xFD81)
        a.b(0x85, 0x80)
        if r.random() < 0.9:
            a.sta(0xFD80)
        else:
            a.poke(0xFD80, 0xFF)
        if r.random() < 0.5:
            a.b(0xE6, 0x81)
        if r.random() < 0.3:
            a.b(0xA5, 0x81)
            a.sta(0xFDA0 + r.randint(0, 31))
        if r.random() < 0.15:
            a.abs(0xAD, 0xFC92)
        if r.random() < 0.1:
            a.poke(0xFD8C, r.choice([0x08, 0x48, 0x88]))
        a.b(0x68, 0x40)
        code = a.finish()
        irq = a.labels["irq"]
        code[vector - 9] = irq & 0xFF
        code[vector - 4] = irq >> 8
        assert code[vector - 10] == 0xA9 and code[vector - 5] == 0xA9, code[vector - 12:vector].hex()
        assert LOAD + len(code) < 0x2E00
        self.mem[LOAD:LOAD + len(code)] = code
        return self.mem[LOAD:0xE000]

    def garbage(self):
        r = self.r
        self.make_lists()
        common = [0xA9, 0xA5, 0xAD, 0x8D, 0x85, 0x9D, 0xBD, 0xA2, 0xA0, 0xE8, 0xC8, 0xD0, 0xF0, 0x10, 0x30, 0x20, 0x60, 0x40, 0x48, 0x68, 0x58, 0x78]
        addr = LOAD
        while addr < 0x2E00:
            op = r.choice(common) if r.random() < 0.5 else r.getrandbits(8)
            self.mem[addr] = op
            if op & 0x0F in (0x0C, 0x0D, 0x0E) or op in (0x20, 0x99, 0xB9, 0x79, 0x59, 0x39, 0x19, 0xF9, 0xD9):
                k = r.random()
                if k < 0.35:
                    target = 0xFD00 + r.choice([r.randint(0, 0x3F), r.randint(0x80, 0xBF), r.getrandbits(8)])
                elif k < 0.6:
                    target = 0xFC00 + r.choice([r.randint(0, 0x2F), r.randint(0x40, 0x92), r.getrandbits(8)])
                elif k < 0.65:
                    target = 0xFFF9
                else:
                    target = r.getrandbits(16)
                if op in (0x4C, 0x20, 0x6C, 0x7C):
                    target = LOAD + r.randint(0, 0x2BFF)
                struct.pack_into("<H", self.mem, addr + 1, target)
                addr += 3
            else:
                self.mem[addr + 1] = r.getrandbits(8)
                addr += r.choice([1, 2, 2])
        for i in range(0x2E00, 0xE000):
            if self.mem[i] == 0 and r.random() < 0.3:
                self.mem[i] = r.getrandbits(8)
        return self.mem[LOAD:0xE000]


def build(kind, seed):
    program = Program(kind, seed)
    data = program.garbage() if kind == "garbage" else program.build()
    return bytes([0x80, 0x08]) + struct.pack(">HH", LOAD, len(data) + 10) + b"BS93" + data
