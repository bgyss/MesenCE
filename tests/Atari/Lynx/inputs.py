"""Test program for the buttons. Every frame, it stores in the RAM:
$2E00  JOYSTICK
$2E01  SWITCHES
$50, $0180 and $2E10 are incremented every frame, and $2E20 is copied to SPRSYS (bit 3: left-handed).
"""
from asm import Asm

JOYSTICK, SWITCHES, SPRSYS = 0xFCB0, 0xFCB1, 0xFC92
TIM0BKUP, TIM0CTLA, TIM2BKUP, TIM2CTLA = 0xFD00, 0xFD01, 0xFD08, 0xFD09
INTRST, INTSET = 0xFD80, 0xFD81
RESULTS = 0x2E00


def build():
    a = Asm(0x0200)
    a.b(0x78, 0xD8, 0xA2, 0xFF, 0x9A)  # SEI, CLD, LDX #$FF, TXS
    a.poke(0xFFF9, 0x0C)  # the vectors and the boot ROM's space are RAM
    # 105 lines of 159 microseconds, and an interrupt request at the end of the frame
    a.poke(TIM0BKUP, 0x9E)
    a.poke(TIM0CTLA, 0x18)
    a.poke(TIM2BKUP, 0x68)
    a.poke(TIM2CTLA, 0x9F)
    a.label("frame")
    a.lda(0x04)
    a.abs(0x2C, INTSET)  # BIT
    a.rel(0xF0, "frame")
    a.sta(INTRST)
    a.abs(0xAD, RESULTS + 0x20)  # LDA
    a.sta(SPRSYS)
    a.abs(0xAD, JOYSTICK)
    a.sta(RESULTS)
    a.abs(0xAD, SWITCHES)
    a.sta(RESULTS + 1)
    a.b(0xE6, 0x50)  # INC
    a.abs(0xEE, 0x0180)
    a.abs(0xEE, RESULTS + 0x10)
    a.abs(0x4C, "frame")
    return a.finish()
