"""Test cartridge for the controllers and the console's switches. Every frame, it stores in the RAM:
$90-$93  how long each paddle input took to charge, in pairs of lines (96: not charged)
$94      SWCHA with all its pins as inputs
$95-$96  INPT4 and INPT5
$97      SWCHB
$98-$9B  the keypads' rows, from the top. Bits 5-3: the left one's columns, bits 2-0: the right one's
"""
VSYNC, VBLANK, WSYNC = 0, 1, 2
INPT0 = 0x38
INPT4, INPT5 = 0x3C, 0x3D
SWCHA, SWACNT, SWCHB = 0x280, 0x281, 0x282


class Asm:
    def __init__(self, base):
        self.base = base
        self.code = bytearray()
        self.labels = {}
        self.branches = []

    def emit(self, *b):
        self.code += bytes(b)

    def label(self, name):
        self.labels[name] = len(self.code)

    def branch(self, op, name):
        self.branches.append((len(self.code) + 1, name))
        self.emit(op, 0)

    def store(self, value, addr):
        """LDA #value / STA addr"""
        self.emit(0xA9, value, *((0x85, addr) if addr < 0x100 else (0x8D, addr & 0xFF, addr >> 8)))

    def lines(self, count):
        """waits with the Y register"""
        name = f"wait{len(self.code)}"
        self.emit(0xA0, count)
        self.label(name)
        self.emit(0x85, WSYNC, 0x88)
        self.branch(0xD0, name)

    def finish(self):
        for pos, name in self.branches:
            offset = self.labels[name] - (pos + 1)
            assert -128 <= offset <= 127
            self.code[pos] = offset & 0xFF
        return self.code


def build():
    a = Asm(0xF000)
    a.emit(0x78, 0xD8, 0xA2, 0xFF, 0x9A, 0xA9, 0x00)  # SEI, CLD, LDX #$FF, TXS, LDA #0
    a.label("clear")
    a.emit(0x95, 0x00, 0xCA)  # STA 0,X / DEX
    a.branch(0xD0, "clear")

    a.label("frame")
    a.store(0x82, VBLANK)  # connects the paddles to the ground
    a.emit(0x85, WSYNC)
    a.store(0x02, VSYNC)
    a.lines(3)
    a.store(0x00, VSYNC)

    # joysticks, driving controllers, buttons, switches
    a.store(0x00, SWACNT)
    a.lines(2)
    a.emit(0xAD, SWCHA & 0xFF, SWCHA >> 8, 0x85, 0x94)
    a.emit(0xA5, INPT4, 0x85, 0x95, 0xA5, INPT5, 0x85, 0x96)
    a.emit(0xAD, SWCHB & 0xFF, SWCHB >> 8, 0x85, 0x97)

    # paddles: count the lines until each input is charged
    for i in range(4):
        a.store(0x00, 0xA0 + i)
    a.lines(30)
    a.store(0x00, VBLANK)
    a.emit(0xA0, 96)  # LDY #96
    a.label("line")
    a.emit(0x85, WSYNC, 0xA2, 3)  # LDX #3
    a.label("pot")
    a.emit(0xB5, INPT0)  # LDA INPT0,X
    a.branch(0x30, "charged")  # BMI
    a.emit(0xF6, 0xA0)  # INC $A0,X
    a.label("charged")
    a.emit(0xCA)
    a.branch(0x10, "pot")  # BPL
    a.emit(0x85, WSYNC, 0x88)
    a.branch(0xD0, "line")
    a.emit(0xA2, 3)
    a.label("copy")
    a.emit(0xB5, 0xA0, 0x95, 0x90, 0xCA)
    a.branch(0x10, "copy")

    # keypads: select each row, then read the 3 columns of both
    a.store(0xFF, SWACNT)
    for row in range(4):
        a.store(~(0x11 << row) & 0xFF, SWCHA)
        a.lines(7)
        a.store(0x00, 0x98 + row)
        for reg in (INPT0, INPT0 + 1, INPT4, INPT0 + 2, INPT0 + 3, INPT5):
            a.emit(0xA5, reg, 0x0A, 0x26, 0x98 + row)  # LDA reg / ASL / ROL result
    a.store(0xFF, SWCHA)
    frame = a.base + a.labels["frame"]
    a.emit(0x4C, frame & 0xFF, frame >> 8)

    code = a.finish()
    rom = bytearray(0x1000)
    rom[:len(code)] = code
    rom[0xFFA:] = bytes([0x00, 0xF0] * 3)
    return bytes(rom)
