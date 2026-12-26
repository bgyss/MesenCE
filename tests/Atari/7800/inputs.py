"""Test cartridge for the controllers and the console's switches. Every frame, it stores in the RAM:
$2200-$2203  INPT0-INPT3 (the 2 buttons of each joystick)
$2204-$2205  INPT4 and INPT5, with the two-button mode of the joysticks
$2206-$2207  INPT4 and INPT5, with the one-button mode
$2208        SWCHA
$2209        SWCHB
$220A        light gun on the left port: number of the first line of the picture where it sees the beam (0: none)
$50, $180 and $490 are incremented every frame.
"""
INPT0, INPT4 = 0x08, 0x0C
MSTAT, WSYNC, CTRL = 0x28, 0x24, 0x3C
SWCHA, SWCHB, SWBCNT = 0x280, 0x282, 0x283
RESULTS = 0x2200
CODE = 0xF000


def build():
    code = bytearray([0x78, 0xD8, 0xA9, 0x07, 0x85, 0x01, 0xA2, 0xFF, 0x9A])  # SEI, CLD, INPTCTRL = 7, LDX #$FF, TXS

    def store(value, addr):
        code.extend((0xA9, value, 0x85, addr) if addr < 0x100 else (0xA9, value, 0x8D, addr & 0xFF, addr >> 8))

    def copy(source, target):
        code.extend((0xAD, source & 0xFF, source >> 8, 0x8D, target & 0xFF, target >> 8))

    store(0x60, CTRL)  # no picture
    store(0x14, SWBCNT)  # the pins that select the mode of the joysticks

    frame = CODE + len(code)
    code += bytes([0x24, MSTAT, 0x10, 0xFC])  # waits for the vertical blank
    store(0x00, SWCHB)  # two-button mode
    for i in range(6):
        copy(INPT0 + i, RESULTS + i)
    store(0x14, SWCHB)  # one-button mode
    for i in range(2):
        copy(INPT4 + i, RESULTS + 6 + i)
    copy(SWCHA, RESULTS + 8)
    copy(SWCHB, RESULTS + 9)
    code += bytes([0xE6, 0x50, 0xEE, 0x80, 0x01, 0xEE, 0x90, 0x04])  # INC

    code += bytes([0x24, MSTAT, 0x30, 0xFC])  # waits for the picture
    code += bytes([0xA2, 0x00])  # LDX #0
    line = len(code)
    code += bytes([0x85, WSYNC, 0xE8, 0xA0, 0x08])  # STA WSYNC / INX / LDY #8
    # BIT INPT4 / BPL found / DEY / BNE / CPX #240 / BNE line / LDX #0
    code += bytes([0x24, INPT4, 0x10, 0x09, 0x88, 0xD0, 0xF9, 0xE0, 240, 0xD0, (line - (len(code) + 11)) & 0xFF, 0xA2, 0x00])
    code += bytes([0x8E, 0x0A, RESULTS >> 8])  # found: STX result
    code += bytes([0x4C, frame & 0xFF, frame >> 8])

    rom = bytearray(0x4000)
    rom[0x3000:0x3000 + len(code)] = code
    rom[0x3FFA:] = bytes([CODE & 0xFF, CODE >> 8] * 3)
    return bytes(rom)
