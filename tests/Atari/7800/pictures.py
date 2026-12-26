"""Random Atari 7800 programs (48 KB cartridges): display lists with every type of object, and code that uses the
RAM, the other chips, WSYNC and interrupts, and changes the colors and the modes in the middle of the picture."""
import random

ROM_START = 0x4000
DISPLAY_LISTS = 0x9000
LIST_LISTS = (0x8000, 0x8550, 0x8AA0)
CODE = 0xF000
INTERRUPT = 0xFE00

MSTAT, WSYNC, DPPH, DPPL, CHARBASE, CTRL = 0x28, 0x24, 0x2C, 0x30, 0x34, 0x3C
COLORS = [x for x in range(0x20, 0x40) if x == 0x20 or x & 3]
TIMERS = (0x94, 0x95, 0x96, 0x97)


class Cart:
    def __init__(self, seed):
        self.r = random.Random(seed)
        r = self.r
        self.rom = bytearray(r.randrange(256) if r.random() < 0.8 else 0 for _ in range(0x10000 - ROM_START))
        self.code = bytearray()
        self.lists = []
        self.ram_lists = []

    def put(self, addr, data):
        self.rom[addr - ROM_START:addr - ROM_START + len(data)] = bytes(data)

    def emit(self, *b):
        self.code += bytes(b)

    def store(self, value, addr):
        """LDA #value / STA addr (in the zero page)"""
        self.emit(0xA9, value, 0x85, addr)

    def header(self):
        """one object of a display list"""
        r = self.r
        width = -r.choice([1, 2, 3, 4, 8, 8, 12, 16, 20, 31, 32]) & 31
        addr = r.randrange(0x1800, 0x2800) if r.random() < 0.1 else r.randrange(ROM_START, 0xF800)
        pos = r.randrange(256) if r.random() < 0.1 else r.randrange(160)
        palette = r.randrange(8) << 5
        if r.random() < 0.55:
            return [addr & 0xFF, palette | (width or 31), addr >> 8, pos]
        mode = 0x40 | (0x80 if r.random() < 0.3 else 0) | (0x20 if r.random() < 0.5 else 0)
        return [addr & 0xFF, mode, addr >> 8, palette | width, pos]

    def make_lists(self):
        r = self.r
        amount = r.random()
        use_ram = r.random() < 0.6
        addr, ram_addr = DISPLAY_LISTS, 0x1900
        for i in range(24):
            count = r.choice([0, 1, 1, 2, 3, 4, 6, 8, 12, 20, 30]) if r.random() < amount else r.choice([0, 1, 2, 3])
            data = sum((self.header() for _ in range(count)), [])
            data += [r.randrange(256), 0 if r.random() < 0.7 else r.choice([0x20, 0x80, 0xA0])]
            if use_ram and i % 4 == 1 and len(data) < 60 and ram_addr < 0x1F00:
                self.lists.append(ram_addr)
                self.ram_lists.append((ram_addr, data))
                ram_addr += len(data)
            else:
                self.put(addr, data)
                self.lists.append(addr)
                addr += len(data)
        assert addr < 0xA000

        for start in LIST_LISTS:
            addr = start
            for _ in range(0x540 // 3):
                height = r.choice([1, 2, 4, 7, 8, 8, 8, 12, 16])
                flags = 0x80 if r.random() < 0.25 else 0
                if r.random() < 0.3:
                    flags |= r.choice([0x20, 0x40, 0x60])
                target = r.choice(self.lists)
                self.put(addr, [flags | (height - 1), target >> 8, target & 0xFF])
                addr += 3

    def copy_ram_lists(self):
        if self.ram_lists:
            data = b"".join(bytes(d) for _, d in self.ram_lists)
            for page in range((len(data) + 255) // 256):
                source, target = ROM_START + page * 0x100, self.ram_lists[0][0] + page * 0x100
                self.put(source, data[page * 256:page * 256 + 256])
                self.emit(0xA2, 0x00)  # LDX #0 / LDA source,X / STA target,X / INX / BNE
                self.emit(0xBD, source & 0xFF, source >> 8, 0x9D, target & 0xFF, target >> 8, 0xE8, 0xD0, 0xF7)

    def ram_addr(self):
        r = self.r
        k = r.random()
        if k < 0.5:
            return r.randrange(0x40, 0xF0)
        if k < 0.6:
            return r.randrange(0x140, 0x1A0)
        if k < 0.7:
            return r.choice([0x480, 0x580]) + r.randrange(0x80)
        return r.choice([r.randrange(0x2200, 0x2800), r.randrange(0x1F00, 0x2040)])

    def read_addr(self):
        r = self.r
        k = r.random()
        if k < 0.4:
            return self.ram_addr()
        if k < 0.5:
            return r.randrange(0x00, 0x20) | r.choice([0, 0, 0x100, 0x200, 0x300])
        if k < 0.55:
            return 0x284
        return r.randrange(ROM_START, 0x10000)

    def access(self, addr, zero_page_ops, absolute_ops):
        if addr < 0x100:
            self.emit(self.r.choice(zero_page_ops), addr)
        else:
            self.emit(self.r.choice(absolute_ops), addr & 0xFF, addr >> 8)

    def instruction(self, ctrl):
        r = self.r
        k = r.random()
        if k < 0.18:
            self.emit(r.choice([0xEA, 0xE8, 0xCA, 0xC8, 0x88, 0x0A, 0x4A, 0x2A, 0x6A, 0x18, 0x38, 0xAA, 0x8A, 0xA8, 0x98]))
        elif k < 0.32:
            self.emit(r.choice([0xA9, 0xA2, 0xA0, 0x69, 0xE9, 0x29, 0x09, 0x49, 0xC9, 0xE0, 0xC0]), r.randrange(256))
        elif k < 0.52:
            self.access(self.read_addr(), [0xA5, 0xA6, 0xA4, 0x65, 0xE5, 0x25, 0x05, 0x45, 0xC5, 0x24],
                        [0xAD, 0xAE, 0xAC, 0x6D, 0xED, 0x2D, 0x0D, 0x4D, 0xCD, 0x2C])
        elif k < 0.60:
            addr = r.randrange(ROM_START, INTERRUPT)
            self.emit(r.choice([0xBD, 0x7D, 0xDD, 0xB9, 0x59, 0x19]), addr & 0xFF, addr >> 8)
        elif k < 0.74:
            self.access(self.ram_addr(), [0x85, 0x86, 0x84], [0x8D, 0x8E, 0x8C])
        elif k < 0.80:
            self.access(self.ram_addr(), [0xE6, 0xC6, 0x06, 0x46, 0x26, 0x66], [0xEE, 0xCE, 0x0E, 0x4E, 0x2E, 0x6E])
        elif k < 0.84:
            self.emit(0x48, 0x68)
        elif k < 0.88:
            self.emit(r.choice([0x10, 0x30, 0x50, 0x70, 0x90, 0xB0, 0xD0, 0xF0]), 1, 0xEA)  # branch over a NOP
        elif k < 0.90:
            self.emit(0x85, WSYNC)
        elif k < 0.95:
            self.emit(r.choice([0x85, 0x86, 0x84]), r.choice(COLORS))
        elif k < 0.965:
            self.store(r.choice([ctrl, ctrl, ctrl ^ r.randrange(4), ctrl ^ 0x10, ctrl ^ 4, 0x60, 0x60 | r.randrange(32), ctrl ^ 0x80]), CTRL)
        elif k < 0.97:
            self.store(r.randrange(0x40, 0xF0), CHARBASE)
        elif k < 0.975:
            addr = r.choice(LIST_LISTS)
            self.store(addr >> 8, DPPH)
            self.store(addr & 0xFF, DPPL)
        elif k < 0.985:
            self.emit(0xA9, r.randrange(256), 0x8D, r.choice(TIMERS), 0x02)
        else:
            self.emit(0x24, MSTAT)

    def interrupt(self, ctrl):
        r = self.r
        main, self.code = self.code, bytearray()
        self.emit(0x48)
        for _ in range(r.randrange(8)):
            k = r.random()
            if k < 0.4:
                self.store(r.randrange(256), r.choice(COLORS))
            elif k < 0.6:
                self.emit(0x85, WSYNC)
            elif k < 0.7:
                self.store(r.randrange(256), r.choice([0x15, 0x17, 0x19]))  # sound
            elif k < 0.75:
                self.store(ctrl ^ r.randrange(4), CTRL)
            else:
                self.emit(0xE6, 0x90)
        self.emit(0x68, 0x40)
        self.put(INTERRUPT, self.code)
        self.code = main

    def build(self):
        r = self.r
        self.make_lists()

        # SEI, CLD, INPTCTRL = 7 (7800 mode, no BIOS), LDX #$FF, TXS, no DMA
        self.emit(0x78, 0xD8, 0xA9, 0x07, 0x85, 0x01, 0xA2, 0xFF, 0x9A)
        self.store(0x7F, CTRL)
        for color in COLORS:
            self.store(r.randrange(256), color)
        self.store(r.randrange(0x40, 0xF0), CHARBASE)
        self.store(LIST_LISTS[0] >> 8, DPPH)
        self.store(LIST_LISTS[0] & 0xFF, DPPL)
        self.copy_ram_lists()
        self.emit(0xA9, r.randrange(256), 0x8D, r.choice(TIMERS), 0x02)

        # starts the DMA in the vertical blank, then waits for the picture
        self.emit(0x24, MSTAT, 0x30, 0xFC, 0x24, MSTAT, 0x10, 0xFC)
        ctrl = 0x40 | r.randrange(4)
        for bit, chance in ((0x10, 0.5), (0x04, 0.3), (0x80, 0.1), (0x08, 0.3)):
            ctrl |= bit if r.random() < chance else 0
        self.store(ctrl, CTRL)
        self.emit(0x24, MSTAT, 0x30, 0xFC)

        loop = CODE + len(self.code)
        while len(self.code) < 0xD00:
            self.instruction(ctrl)
        self.emit(0x4C, loop & 0xFF, loop >> 8)
        assert len(self.code) < INTERRUPT - CODE
        self.put(CODE, self.code)
        self.interrupt(ctrl)
        self.put(0xFFFA, [INTERRUPT & 0xFF, INTERRUPT >> 8, CODE & 0xFF, CODE >> 8, CODE & 0xFF, CODE >> 8])
        return bytes(self.rom)


def build(seed):
    return Cart(seed).build()
