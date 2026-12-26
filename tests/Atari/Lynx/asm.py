"""A minimal 65C02 assembler: instructions are given as bytes, and labels are resolved by finish()."""
import struct


class Asm:
    def __init__(self, org):
        self.org = org
        self.code = bytearray()
        self.labels = {}
        self.fixups = []

    @property
    def pc(self):
        return self.org + len(self.code)

    def b(self, *values):
        """bytes"""
        self.code += bytes(v & 0xFF for v in values)

    def label(self, name):
        self.labels[name] = self.pc

    def abs(self, opcode, target):
        """an instruction with a 16-bit operand: a number or a label"""
        self.b(opcode)
        if isinstance(target, str):
            self.fixups.append((len(self.code), target, False))
            target = 0
        self.b(target, target >> 8)

    def rel(self, opcode, target):
        """a branch to a label"""
        self.b(opcode)
        self.fixups.append((len(self.code), target, True))
        self.b(0)

    def lda(self, value):
        self.b(0xA9, value)

    def sta(self, addr):
        self.abs(0x8D, addr)

    def poke(self, addr, value):
        self.lda(value)
        self.sta(addr)

    def pokew(self, addr, value):
        self.poke(addr, value & 0xFF)
        self.poke(addr + 1, value >> 8)

    def finish(self):
        for pos, name, relative in self.fixups:
            target = self.labels[name]
            if relative:
                offset = target - (self.org + pos + 1)
                assert -128 <= offset <= 127, (name, offset)
                self.code[pos] = offset & 0xFF
            else:
                self.code[pos:pos + 2] = struct.pack("<H", target)
        return self.code
