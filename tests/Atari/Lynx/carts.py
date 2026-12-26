"""Cartridges for the Atari Lynx: build(seed) returns a random one, with the boot ROM that starts it.

The original boot ROM only starts signed cartridges: boot_rom() returns one that copies the first 2.25 KB
of the cartridge to $0200, and jumps there. The random cartridges have different sizes, headers (LNX and
LNX2), banks, save RAM and EEPROMs. Their program selects random blocks, reads and writes them, and sends
commands to the EEPROM: $2D00-$2FFF has what it read.

signed() returns a cartridge that the original boot ROM and MesenCE's replacement start."""
import random
import struct

from asm import Asm

IODIR, IODAT, SYSCTL1 = 0xFD8A, 0xFD8B, 0xFD87
RCART0, RCART1 = 0xFCB2, 0xFCB3


def boot_rom(page_size):
    a = Asm(0xFE00)
    a.label("reset")
    a.b(0x78, 0xD8, 0xA2, 0xFF, 0x9A)
    a.poke(0xFD87, 0x02)
    a.poke(IODIR, 0x03)
    a.poke(IODAT, 0x00)
    a.pokew(0x0010, 0x0200)
    a.b(0x64, 0x12)  # block
    a.b(0xA9, 0x00, 0x85, 0x13)  # 256-byte parts read in this block
    a.b(0xA9, 0x00)
    a.abs(0x20, "select")
    a.label("part")
    a.b(0xA0, 0x00)
    a.label("loop")
    a.abs(0xAD, RCART0)
    a.b(0x91, 0x10, 0xC8)
    a.rel(0xD0, "loop")
    a.b(0xE6, 0x11)  # next 256 bytes
    a.b(0xA5, 0x11, 0xC9, 0x0A)
    a.rel(0xF0, "done")
    a.b(0xE6, 0x13)
    a.b(0xA5, 0x13, 0xC9, page_size // 256)
    a.rel(0xD0, "part")
    a.b(0x64, 0x13, 0xE6, 0x12, 0xA5, 0x12)
    a.abs(0x20, "select")
    a.rel(0x80, "part")
    a.label("done")
    a.abs(0x4C, 0x0200)
    a.label("select")
    select(a)
    rom = bytearray(b"\xFF" * 512)
    code = a.finish()
    rom[:len(code)] = code
    rom[0x1FA:0x200] = struct.pack("<HHH", 0x3000, a.labels["reset"], a.labels["reset"])
    return bytes(rom)


def select(a):
    a.b(0xA0, 0x02)
    a.abs(0x8C, SYSCTL1)
    a.b(0x38, 0x2A)
    a.label("s1")
    a.b(0xA2, 0x00)
    a.rel(0x90, "s2")
    a.b(0xA2, 0x02)
    a.label("s2")
    a.abs(0x8E, IODAT)
    a.b(0xA2, 0x03)
    a.abs(0x8E, SYSCTL1)
    a.abs(0x8C, SYSCTL1)
    a.b(0x0A)
    a.rel(0xD0, "s1")
    a.b(0x60)


class Cart:
    def __init__(self, seed):
        self.r = random.Random(f"lynx-cart-{seed}")
        self.count = 0

    def name(self):
        self.count += 1
        return f"c{self.count}"

    def send(self, a, bits):
        for b in bits:
            a.b(0xA9, 0x1B if b else 0x0B)
            a.abs(0x20, "bit")

    def eeprom(self, a):
        """One command: sometimes a valid one, sometimes not"""
        r = self.r
        address_bits = {0: 6, 1: 6, 2: 8, 3: 8, 4: 10, 5: 10}[self.eeprom_type & 7] + (1 if self.eeprom_type & 0x80 else 0)
        word_bits = 8 if self.eeprom_type & 0x80 else 16
        a.abs(0x20, "begin")
        if r.random() < 0.1:
            self.send(a, [0] * r.randint(1, 3))
        k = r.random()
        address = [r.getrandbits(1) if i >= address_bits - r.choice([2, 2, 10]) else 0 for i in range(address_bits)]
        if k < 0.25:
            self.send(a, [1, 0, 0, 1, 1] + [r.getrandbits(1) for _ in range(address_bits - 2)])
        elif k < 0.3:
            self.send(a, [1, 0, 0] + [r.getrandbits(1) for _ in range(address_bits)])
            if r.random() < 0.5:
                self.send(a, [r.getrandbits(1) for _ in range(word_bits)])
        elif k < 0.65:
            self.send(a, [1, 0, 1] + address + [r.getrandbits(1) for _ in range(word_bits)])
        elif k < 0.7:
            self.send(a, [1, 1, 1] + address)
        elif k < 0.95:
            self.send(a, [1, 1, 0] + address)
            a.poke(IODIR, 0x0A)
            a.b(0xA2, r.choice([word_bits, word_bits, word_bits + 4, word_bits * 2 + 1]))
            a.abs(0x20, "read")
            a.poke(IODIR, 0x1A)
        else:
            self.send(a, [r.getrandbits(1) for _ in range(r.randint(1, 30))])
        if r.random() < 0.6:
            # waits until it's ready
            a.abs(0x20, "begin")
            a.poke(IODIR, 0x0A)
            a.b(0xA2, r.choice([8, 40, 255]))
            a.abs(0x20, "wait")
            a.poke(IODIR, 0x1A)

    def build(self):
        r = self.r
        page = r.choice([256, 512, 1024, 1024, 2048])
        lnx2 = r.random() < 0.4
        self.eeprom_type = r.choice([0, 1, 2, 3, 4, 5]) if r.random() < 0.6 else 0
        if self.eeprom_type and r.random() < 0.3:
            self.eeprom_type |= 0x80
        if lnx2:
            banks = [0xC0 | (7 << 3) | (page.bit_length() - 5)]
            total = page * 256
            has_save = False
            for _ in range(3):
                kind = r.choice([0, 1, 2, 3])
                if kind == 1 and (self.eeprom_type or has_save):
                    kind = 0
                has_save |= kind == 1
                d = (kind << 6) | (r.randint(0, 7) << 3) | r.randint(3, 7) if kind else 0
                banks.append(d)
                if kind:
                    total += (2 << ((d >> 3) & 7)) * (16 << (d & 7))
            if r.random() < 0.2:
                total -= 100
            header = b"LNX2" + bytes(banks) + struct.pack("<H", 1) + b"Test".ljust(32, b"\0") + b"MesenCE".ljust(16, b"\0") + bytes([0, r.getrandbits(1), self.eeprom_type, 0, 0, 0])
        else:
            page1 = r.choice([0, 0, 256, 512, 1024, 2048])
            audin = r.random() < 0.4
            total = (page + page1) * 256 * (r.choice([1, 2]) if audin else 1)
            header = b"LYNX" + struct.pack("<HHH", page, page1, 1) + b"Test".ljust(32, b"\0") + b"MesenCE".ljust(16, b"\0") + bytes([0, 1 if audin else 0, self.eeprom_type, 0, 0, 0])
        assert len(header) == 64, len(header)

        a = Asm(0x0200)
        a.abs(0x4C, "main")
        a.label("select")
        select(a)
        # chip select low, then high (counter = 128)
        a.label("begin")
        a.poke(SYSCTL1, 3)
        a.poke(SYSCTL1, 2)
        a.b(0xA2, 63)
        a.label("b1")
        a.abs(0x9C, RCART0)
        a.abs(0x9C, RCART0)
        a.b(0xCA)
        a.rel(0x10, "b1")
        a.b(0x60)
        a.label("bit")
        a.sta(IODAT)
        for _ in range(4):
            a.abs(0x9C, RCART0)
        a.b(0x60)
        a.label("read")
        a.label("r1")
        for _ in range(4):
            a.abs(0x9C, RCART0)
        a.abs(0xAD, IODAT)
        a.abs(0x9D, 0x2E00)
        a.b(0xCA)
        a.rel(0xD0, "r1")
        a.b(0x60)
        a.label("wait")
        a.label("w1")
        a.b(0xA9, 0x10)
        a.abs(0x2C, IODAT)
        a.rel(0xD0, "w2")
        a.b(0xA0, 0x80)
        a.label("w3")
        a.b(0x88)
        a.rel(0xD0, "w3")
        a.b(0xCA)
        a.rel(0xD0, "w1")
        a.label("w2")
        a.b(0x60)

        a.label("main")
        a.poke(0xFFF9, 0x08)
        a.poke(0xFD00, 0x9E)
        a.poke(0xFD01, 0x18)
        a.poke(0xFD08, 0x68)
        a.poke(0xFD09, 0x1F)
        a.poke(IODIR, r.choice([0x03, 0x13, 0x1A, 0x1B]))
        a.label("again")
        while len(a.code) < 0x700:
            k = r.random()
            if self.eeprom_type and k < 0.5:
                self.eeprom(a)
            elif k < 0.7:
                a.b(0xA9, r.choice([r.getrandbits(8), r.randint(0, 7)]))
                a.abs(0x20, "select")
                if r.random() < 0.5:
                    a.poke(IODIR, r.choice([0x03, 0x13, 0x1B]))
                    a.poke(IODAT, r.choice([0x00, 0x10, 0x12]))
            elif k < 0.95:
                n = self.name()
                a.b(0xA2, r.choice([r.randint(1, 20), r.randint(1, 255)]))
                a.label(n)
                port = r.choice([RCART0, RCART1])
                kind = r.random()
                if kind < 0.7:
                    a.abs(0xAD, port)
                    a.abs(0x9D, 0x2D00 + r.randint(0, 0x100))
                elif kind < 0.9:
                    a.b(0x8A)
                    a.sta(port)
                else:
                    a.abs(0xEE, port)
                a.b(0xCA)
                a.rel(0xD0, n)
            else:
                a.poke(r.choice([IODIR, IODAT]), r.getrandbits(5))
                a.poke(SYSCTL1, r.choice([2, 3]))
        a.abs(0x4C, "again")
        code = a.finish()
        assert len(code) <= 0x800, len(code)
        rom = bytearray(r.randbytes(min(total, 0x4000)) * (total // min(total, 0x4000) + 1))[:total]
        rom[:len(code)] = code
        return header + rom, boot_rom(page)


def build(seed):
    return Cart(seed).build()


def wrap(code, rotation=0):
    """A cartridge with the given program (for $0200), and its boot ROM. rotation: 1 = the picture is turned to the right, 2 = to the left"""
    header = b"LYNX" + struct.pack("<HHH", 512, 0, 1) + b"Test".ljust(32, b"\0") + b"MesenCE".ljust(16, b"\0") + bytes([rotation, 0, 0, 0, 0, 0])
    return header + bytes(code).ljust(512 * 256, b"\xFF"), boot_rom(512)


# The signed start of the cartridges made with cc65 (libsrc/lynx/bootldr.s, Karri Kaksonen, 2011, zlib license):
# it copies the next 151 bytes to $FB68, and jumps there
SIGNED_LOADER = bytes.fromhex(
    "FFB6BB82D59F48CF23378E0738F5B630D62F12299F435B2EF5665CDB931A78555EC90D721BE9D84D2FE495C04F7F1B668BA7FC21")


def signed():
    a = Asm(0xFB68)
    for color, (green, blue_red) in enumerate([(0x00, 0x00), (0x0F, 0x00), (0x00, 0xF0), (0x00, 0x0F), (0x0F, 0xFF)]):
        a.poke(0xFDA0 + color, green)
        a.poke(0xFDB0 + color, blue_red)
    a.pokew(0xFD94, 0x4000)  # the displayed picture
    a.b(0xA2, 0x00)
    a.label("loop")  # 256 bytes of the cartridge, on 3 lines, then a pattern
    a.abs(0xAD, 0xFCB2)
    a.abs(0x9D, 0x4000)
    a.b(0x8A, 0x29, 0x33)
    a.abs(0x9D, 0x4100)
    a.abs(0x9D, 0x4400)
    a.b(0xE8)
    a.rel(0xD0, "loop")
    a.label("end")
    a.rel(0x80, "end")
    code = a.finish()
    assert len(code) <= 151, len(code)
    header = b"LYNX" + struct.pack("<HHH", 512, 0, 1) + b"Test".ljust(32, b"\0") + b"MesenCE".ljust(16, b"\0") + bytes(6)
    data = bytes(i % 5 * 0x11 for i in range(256))
    return header + (SIGNED_LOADER + bytes(code).ljust(151, b"\0") + data).ljust(512 * 256, b"\xFF")
