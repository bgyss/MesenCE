#pragma once
#include "pch.h"
#include "Shared/Processors/M65C02/M65C02Engine.h"

template<typename THost>
void M65C02Engine<THost>::Reset()
{
	_state = {};
	_state.PS = M6502Flags::Reserved | M6502Flags::Interrupt;
	_state.SP = 0xFD;
	_runIrq = false;
	_prevRunIrq = false;

	uint8_t low = Read(ResetVector);
	uint8_t high = Read(ResetVector + 1);
	_state.PC = low | (high << 8);
}

template<typename THost>
void M65C02Engine<THost>::Exec()
{
	Host()->OnInstruction();
	uint8_t opCode = Read<MemoryOperationType::ExecOpCode>(_state.PC);
	_state.PC++;
	ExecOpCode(opCode);

	if(_prevRunIrq) {
		ProcessInterrupt();
	}
}

template<typename THost>
void M65C02Engine<THost>::ProcessInterrupt()
{
	uint16_t originalPc = _state.PC;
	IgnoreNextByte();
	IgnoreNextByte();
	Push(_state.PC >> 8);
	Push((uint8_t)_state.PC);
	Push((_state.PS & ~M6502Flags::Break) | M6502Flags::Reserved);
	_state.PS = (_state.PS & ~M6502Flags::Decimal) | M6502Flags::Interrupt;

	uint8_t low = Read(IrqVector);
	uint8_t high = Read(IrqVector + 1);
	Jump(low | (high << 8));
	Host()->OnInterrupt(originalPc, _state.PC);
}

template<typename THost>
void M65C02Engine<THost>::EndCycle()
{
	//Interrupts are taken at the end of an instruction if they were detected before its last cycle
	_prevRunIrq = _runIrq;
	_runIrq = _state.IrqLine && !CheckFlag(M6502Flags::Interrupt);
}

template<typename THost>
template<MemoryOperationType type>
uint8_t M65C02Engine<THost>::Read(uint16_t addr)
{
	uint8_t value = Host()->template BusRead<type>(addr);
	EndCycle();
	return value;
}

template<typename THost>
template<MemoryOperationType type>
void M65C02Engine<THost>::Write(uint16_t addr, uint8_t value)
{
	Host()->template BusWrite<type>(addr, value);
	EndCycle();
}

template<typename THost>
uint8_t M65C02Engine<THost>::ReadOperand()
{
	uint8_t value = Read<MemoryOperationType::ExecOperand>(_state.PC);
	_state.PC++;
	return value;
}

template<typename THost>
uint16_t M65C02Engine<THost>::ReadOperandWord()
{
	uint8_t low = ReadOperand();
	uint8_t high = ReadOperand();
	return low | (high << 8);
}

template<typename THost>
void M65C02Engine<THost>::IgnoreNextByte()
{
	Host()->BusIgnoreNextByte(_state.PC);
	EndCycle();
}

template<typename THost>
void M65C02Engine<THost>::DummyRead(uint16_t addr)
{
	Read<MemoryOperationType::DummyRead>(addr);
}

template<typename THost>
uint16_t M65C02Engine<THost>::ReadZeroWord(uint8_t addr)
{
	uint8_t low = Read(addr);
	uint8_t high = Read((uint8_t)(addr + 1));
	return low | (high << 8);
}

template<typename THost>
void M65C02Engine<THost>::Push(uint8_t value)
{
	Write(0x100 | _state.SP, value);
	_state.SP--;
}

template<typename THost>
uint8_t M65C02Engine<THost>::Pull()
{
	_state.SP++;
	return Read(0x100 | _state.SP);
}

template<typename THost>
void M65C02Engine<THost>::DummyStackRead()
{
	DummyRead(0x100 | _state.SP);
}

template<typename THost>
void M65C02Engine<THost>::SetZeroNegative(uint8_t value)
{
	_state.PS = (_state.PS & ~(M6502Flags::Zero | M6502Flags::Negative)) | (value & M6502Flags::Negative) | (value == 0 ? M6502Flags::Zero : 0);
}

template<typename THost>
void M65C02Engine<THost>::Load(uint8_t& reg, uint8_t value)
{
	reg = value;
	SetZeroNegative(value);
}

template<typename THost>
uint16_t M65C02Engine<THost>::Zero()
{
	return ReadOperand();
}

template<typename THost>
uint16_t M65C02Engine<THost>::ZeroIndexed(uint8_t index)
{
	uint8_t addr = ReadOperand();
	DummyRead(addr);
	return (uint8_t)(addr + index);
}

template<typename THost>
uint16_t M65C02Engine<THost>::ZeroIndirect()
{
	return ReadZeroWord(ReadOperand());
}

template<typename THost>
uint16_t M65C02Engine<THost>::Abs()
{
	return ReadOperandWord();
}

//When the index crosses a page, the 65C02 reads the last byte of the instruction again
template<typename THost>
template<bool alwaysDummyRead>
uint16_t M65C02Engine<THost>::AbsIndexed(uint8_t index)
{
	uint16_t baseAddr = ReadOperandWord();
	uint16_t addr = baseAddr + index;
	if constexpr(alwaysDummyRead) {
		DummyRead(_state.PC - 1);
	} else if((addr ^ baseAddr) & 0xFF00) {
		DummyRead(_state.PC - 1);
	}
	return addr;
}

template<typename THost>
uint16_t M65C02Engine<THost>::IndX()
{
	uint8_t zeroAddr = ReadOperand();
	DummyRead(zeroAddr);
	return ReadZeroWord(zeroAddr + _state.X);
}

template<typename THost>
template<bool alwaysDummyRead>
uint16_t M65C02Engine<THost>::IndY()
{
	uint16_t baseAddr = ReadZeroWord(ReadOperand());
	uint16_t addr = baseAddr + _state.Y;
	if constexpr(alwaysDummyRead) {
		DummyRead(_state.PC - 1);
	} else if((addr ^ baseAddr) & 0xFF00) {
		DummyRead(_state.PC - 1);
	}
	return addr;
}

//Decimal mode takes one more cycle, during which the operand is read again
template<typename THost>
void M65C02Engine<THost>::Adc(uint16_t addr)
{
	uint8_t value = Read(addr);
	if(CheckFlag(M6502Flags::Decimal)) {
		DummyRead(addr);
	}
	Add(value);
}

template<typename THost>
void M65C02Engine<THost>::Sbc(uint16_t addr)
{
	uint8_t value = Read(addr);
	if(CheckFlag(M6502Flags::Decimal)) {
		DummyRead(addr);
	}
	Subtract(value);
}

template<typename THost>
void M65C02Engine<THost>::AddImmediate()
{
	uint8_t value = ReadOperand();
	if(CheckFlag(M6502Flags::Decimal)) {
		DummyRead(0x59);
	}
	Add(value);
}

template<typename THost>
void M65C02Engine<THost>::SubtractImmediate()
{
	uint8_t value = ReadOperand();
	if(CheckFlag(M6502Flags::Decimal)) {
		DummyRead(0x00);
	}
	Subtract(value);
}

template<typename THost>
void M65C02Engine<THost>::Add(uint8_t value)
{
	uint8_t carry = _state.PS & M6502Flags::Carry;
	uint16_t sum = _state.A + value + carry;
	if(CheckFlag(M6502Flags::Decimal)) {
		//CMOS: N and Z come from the decimal result, V from the sum before its high digit is adjusted
		uint8_t low = (_state.A & 0x0F) + (value & 0x0F) + carry;
		if(low > 9) {
			low = ((low + 6) & 0x0F) | 0x10;
		}
		uint16_t result = (_state.A & 0xF0) + (value & 0xF0) + low;
		SetFlag(M6502Flags::Overflow, (~(_state.A ^ value) & (_state.A ^ result) & 0x80) != 0);
		if(result > 0x9F) {
			result += 0x60;
		}
		sum = result;
	} else {
		SetFlag(M6502Flags::Overflow, (~(_state.A ^ value) & (_state.A ^ sum) & 0x80) != 0);
	}
	SetFlag(M6502Flags::Carry, sum > 0xFF);
	Load(_state.A, (uint8_t)sum);
}

template<typename THost>
void M65C02Engine<THost>::Subtract(uint8_t value)
{
	uint8_t borrow = CheckFlag(M6502Flags::Carry) ? 0 : 1;
	uint8_t a = _state.A;
	int16_t diff = a - value - borrow;
	SetFlag(M6502Flags::Overflow, ((a ^ value) & (a ^ diff) & 0x80) != 0);

	int16_t result = diff;
	if(CheckFlag(M6502Flags::Decimal)) {
		if(result < 0) {
			result -= 0x60;
		}
		if((a & 0x0F) - (value & 0x0F) - borrow < 0) {
			result -= 0x06;
		}
	}
	SetFlag(M6502Flags::Carry, diff >= 0);
	Load(_state.A, (uint8_t)result);
}

template<typename THost>
void M65C02Engine<THost>::Compare(uint8_t reg, uint8_t value)
{
	SetFlag(M6502Flags::Carry, reg >= value);
	SetZeroNegative(reg - value);
}

template<typename THost>
void M65C02Engine<THost>::Bit(uint8_t value)
{
	_state.PS = (_state.PS & ~(M6502Flags::Zero | M6502Flags::Overflow | M6502Flags::Negative)) | (value & (M6502Flags::Overflow | M6502Flags::Negative)) | ((_state.A & value) == 0 ? M6502Flags::Zero : 0);
}

template<typename THost>
uint8_t M65C02Engine<THost>::Asl(uint8_t value)
{
	SetFlag(M6502Flags::Carry, (value & 0x80) != 0);
	value <<= 1;
	SetZeroNegative(value);
	return value;
}

template<typename THost>
uint8_t M65C02Engine<THost>::Lsr(uint8_t value)
{
	SetFlag(M6502Flags::Carry, (value & 0x01) != 0);
	value >>= 1;
	SetZeroNegative(value);
	return value;
}

template<typename THost>
uint8_t M65C02Engine<THost>::Rol(uint8_t value)
{
	uint8_t carry = _state.PS & M6502Flags::Carry;
	SetFlag(M6502Flags::Carry, (value & 0x80) != 0);
	value = (value << 1) | carry;
	SetZeroNegative(value);
	return value;
}

template<typename THost>
uint8_t M65C02Engine<THost>::Ror(uint8_t value)
{
	uint8_t carry = _state.PS & M6502Flags::Carry;
	SetFlag(M6502Flags::Carry, (value & 0x01) != 0);
	value = (value >> 1) | (carry << 7);
	SetZeroNegative(value);
	return value;
}

template<typename THost>
uint8_t M65C02Engine<THost>::Inc(uint8_t value)
{
	value++;
	SetZeroNegative(value);
	return value;
}

template<typename THost>
uint8_t M65C02Engine<THost>::Dec(uint8_t value)
{
	value--;
	SetZeroNegative(value);
	return value;
}

template<typename THost>
uint8_t M65C02Engine<THost>::Trb(uint8_t value)
{
	SetFlag(M6502Flags::Zero, (_state.A & value) == 0);
	return value & ~_state.A;
}

template<typename THost>
uint8_t M65C02Engine<THost>::Tsb(uint8_t value)
{
	SetFlag(M6502Flags::Zero, (_state.A & value) == 0);
	return value | _state.A;
}

template<typename THost>
template<uint8_t (M65C02Engine<THost>::*op)(uint8_t)>
void M65C02Engine<THost>::Modify(uint16_t addr)
{
	uint8_t value = Read(addr);
	DummyRead(addr);
	Write(addr, (this->*op)(value));
}

template<typename THost>
template<uint8_t (M65C02Engine<THost>::*op)(uint8_t)>
void M65C02Engine<THost>::ModifyAcc()
{
	IgnoreNextByte();
	_state.A = (this->*op)(_state.A);
}

template<typename THost>
void M65C02Engine<THost>::Jump(uint16_t addr)
{
	_state.PC = addr;
	Host()->OnJump();
}

template<typename THost>
void M65C02Engine<THost>::Branch(bool taken)
{
	int8_t offset = (int8_t)ReadOperand();
	if(taken) {
		IgnoreNextByte();
		uint16_t target = _state.PC + offset;
		if((target & 0xFF00) != (_state.PC & 0xFF00)) {
			DummyRead((_state.PC & 0xFF00) | (target & 0xFF));
		}
		Jump(target);
	}
}

//BBRx, BBSx
template<typename THost>
void M65C02Engine<THost>::BranchOnBit(uint8_t opCode)
{
	uint8_t addr = ReadOperand();
	uint8_t value = Read(addr);
	DummyRead(addr);
	bool isSet = (value & (1 << ((opCode >> 4) & 0x07))) != 0;
	int8_t offset = (int8_t)ReadOperand();
	if(isSet == ((opCode & 0x80) != 0)) {
		IgnoreNextByte();
		uint16_t target = _state.PC + offset;
		if((target & 0xFF00) != (_state.PC & 0xFF00)) {
			DummyRead(_state.PC);
		}
		Jump(target);
	}
}

//RMBx, SMBx
template<typename THost>
void M65C02Engine<THost>::ChangeBit(uint8_t opCode)
{
	uint8_t addr = ReadOperand();
	uint8_t value = Read(addr);
	DummyRead(addr);
	uint8_t bit = 1 << ((opCode >> 4) & 0x07);
	Write(addr, (opCode & 0x80) ? (value | bit) : (value & ~bit));
}

template<typename THost>
void M65C02Engine<THost>::Brk()
{
	ReadOperand();
	Push(_state.PC >> 8);
	Push((uint8_t)_state.PC);
	Push(_state.PS | M6502Flags::Break | M6502Flags::Reserved);
	_state.PS = (_state.PS & ~M6502Flags::Decimal) | M6502Flags::Interrupt;
	uint8_t low = Read(IrqVector);
	uint8_t high = Read(IrqVector + 1);
	Jump(low | (high << 8));
}

template<typename THost>
void M65C02Engine<THost>::Jsr()
{
	uint8_t low = ReadOperand();
	DummyStackRead();
	Push(_state.PC >> 8);
	Push((uint8_t)_state.PC);
	uint8_t high = ReadOperand();
	Jump(low | (high << 8));
}

template<typename THost>
void M65C02Engine<THost>::Rts()
{
	IgnoreNextByte();
	DummyStackRead();
	uint8_t low = Pull();
	uint8_t high = Pull();
	uint16_t addr = low | (high << 8);
	DummyRead(addr);
	Jump(addr + 1);
}

template<typename THost>
void M65C02Engine<THost>::Rti()
{
	IgnoreNextByte();
	DummyStackRead();
	_state.PS = (Pull() & ~M6502Flags::Break) | M6502Flags::Reserved;
	uint8_t low = Pull();
	uint8_t high = Pull();
	Jump(low | (high << 8));
}

template<typename THost>
void M65C02Engine<THost>::JmpIndirect()
{
	//Unlike the 6502, it takes the time to go to the next page when the pointer is at the end of one
	uint16_t pointer = ReadOperandWord();
	uint8_t low = Read(pointer);
	DummyRead((pointer & 0xFF00) | ((pointer + 1) & 0xFF));
	uint8_t high = Read(pointer + 1);
	Jump(low | (high << 8));
}

template<typename THost>
void M65C02Engine<THost>::JmpIndexedIndirect()
{
	uint16_t pointer = ReadOperandWord();
	DummyRead(_state.PC - 2);
	pointer += _state.X;
	uint8_t low = Read(pointer);
	uint8_t high = Read(pointer + 1);
	Jump(low | (high << 8));
}

template<typename THost>
void M65C02Engine<THost>::ExecOpCode(uint8_t opCode)
{
	typedef M65C02Engine<THost> E;
	uint8_t& a = _state.A;
	uint8_t& x = _state.X;
	uint8_t& y = _state.Y;

	// clang-format off
	switch(opCode) {
		case 0x69: AddImmediate(); break;
		case 0x65: Adc(Zero()); break;
		case 0x75: Adc(ZeroIndexed(x)); break;
		case 0x6D: Adc(Abs()); break;
		case 0x7D: Adc(AbsIndexed<false>(x)); break;
		case 0x79: Adc(AbsIndexed<false>(y)); break;
		case 0x61: Adc(IndX()); break;
		case 0x71: Adc(IndY<false>()); break;
		case 0x72: Adc(ZeroIndirect()); break;

		case 0xE9: SubtractImmediate(); break;
		case 0xE5: Sbc(Zero()); break;
		case 0xF5: Sbc(ZeroIndexed(x)); break;
		case 0xED: Sbc(Abs()); break;
		case 0xFD: Sbc(AbsIndexed<false>(x)); break;
		case 0xF9: Sbc(AbsIndexed<false>(y)); break;
		case 0xE1: Sbc(IndX()); break;
		case 0xF1: Sbc(IndY<false>()); break;
		case 0xF2: Sbc(ZeroIndirect()); break;

		case 0x29: And(ReadOperand()); break;
		case 0x25: And(Read(Zero())); break;
		case 0x35: And(Read(ZeroIndexed(x))); break;
		case 0x2D: And(Read(Abs())); break;
		case 0x3D: And(Read(AbsIndexed<false>(x))); break;
		case 0x39: And(Read(AbsIndexed<false>(y))); break;
		case 0x21: And(Read(IndX())); break;
		case 0x31: And(Read(IndY<false>())); break;
		case 0x32: And(Read(ZeroIndirect())); break;

		case 0x09: Ora(ReadOperand()); break;
		case 0x05: Ora(Read(Zero())); break;
		case 0x15: Ora(Read(ZeroIndexed(x))); break;
		case 0x0D: Ora(Read(Abs())); break;
		case 0x1D: Ora(Read(AbsIndexed<false>(x))); break;
		case 0x19: Ora(Read(AbsIndexed<false>(y))); break;
		case 0x01: Ora(Read(IndX())); break;
		case 0x11: Ora(Read(IndY<false>())); break;
		case 0x12: Ora(Read(ZeroIndirect())); break;

		case 0x49: Eor(ReadOperand()); break;
		case 0x45: Eor(Read(Zero())); break;
		case 0x55: Eor(Read(ZeroIndexed(x))); break;
		case 0x4D: Eor(Read(Abs())); break;
		case 0x5D: Eor(Read(AbsIndexed<false>(x))); break;
		case 0x59: Eor(Read(AbsIndexed<false>(y))); break;
		case 0x41: Eor(Read(IndX())); break;
		case 0x51: Eor(Read(IndY<false>())); break;
		case 0x52: Eor(Read(ZeroIndirect())); break;

		case 0xC9: Compare(a, ReadOperand()); break;
		case 0xC5: Compare(a, Read(Zero())); break;
		case 0xD5: Compare(a, Read(ZeroIndexed(x))); break;
		case 0xCD: Compare(a, Read(Abs())); break;
		case 0xDD: Compare(a, Read(AbsIndexed<false>(x))); break;
		case 0xD9: Compare(a, Read(AbsIndexed<false>(y))); break;
		case 0xC1: Compare(a, Read(IndX())); break;
		case 0xD1: Compare(a, Read(IndY<false>())); break;
		case 0xD2: Compare(a, Read(ZeroIndirect())); break;

		case 0xE0: Compare(x, ReadOperand()); break;
		case 0xE4: Compare(x, Read(Zero())); break;
		case 0xEC: Compare(x, Read(Abs())); break;

		case 0xC0: Compare(y, ReadOperand()); break;
		case 0xC4: Compare(y, Read(Zero())); break;
		case 0xCC: Compare(y, Read(Abs())); break;

		case 0x89: SetFlag(M6502Flags::Zero, (a & ReadOperand()) == 0); break;
		case 0x24: Bit(Read(Zero())); break;
		case 0x34: Bit(Read(ZeroIndexed(x))); break;
		case 0x2C: Bit(Read(Abs())); break;
		case 0x3C: Bit(Read(AbsIndexed<false>(x))); break;

		case 0xA9: Load(a, ReadOperand()); break;
		case 0xA5: Load(a, Read(Zero())); break;
		case 0xB5: Load(a, Read(ZeroIndexed(x))); break;
		case 0xAD: Load(a, Read(Abs())); break;
		case 0xBD: Load(a, Read(AbsIndexed<false>(x))); break;
		case 0xB9: Load(a, Read(AbsIndexed<false>(y))); break;
		case 0xA1: Load(a, Read(IndX())); break;
		case 0xB1: Load(a, Read(IndY<false>())); break;
		case 0xB2: Load(a, Read(ZeroIndirect())); break;

		case 0xA2: Load(x, ReadOperand()); break;
		case 0xA6: Load(x, Read(Zero())); break;
		case 0xB6: Load(x, Read(ZeroIndexed(y))); break;
		case 0xAE: Load(x, Read(Abs())); break;
		case 0xBE: Load(x, Read(AbsIndexed<false>(y))); break;

		case 0xA0: Load(y, ReadOperand()); break;
		case 0xA4: Load(y, Read(Zero())); break;
		case 0xB4: Load(y, Read(ZeroIndexed(x))); break;
		case 0xAC: Load(y, Read(Abs())); break;
		case 0xBC: Load(y, Read(AbsIndexed<false>(x))); break;

		case 0x85: Write(Zero(), a); break;
		case 0x95: Write(ZeroIndexed(x), a); break;
		case 0x8D: Write(Abs(), a); break;
		case 0x9D: Write(AbsIndexed<true>(x), a); break;
		case 0x99: Write(AbsIndexed<true>(y), a); break;
		case 0x81: Write(IndX(), a); break;
		case 0x91: Write(IndY<true>(), a); break;
		case 0x92: Write(ZeroIndirect(), a); break;

		case 0x86: Write(Zero(), x); break;
		case 0x96: Write(ZeroIndexed(y), x); break;
		case 0x8E: Write(Abs(), x); break;

		case 0x84: Write(Zero(), y); break;
		case 0x94: Write(ZeroIndexed(x), y); break;
		case 0x8C: Write(Abs(), y); break;

		case 0x64: Write(Zero(), 0); break;
		case 0x74: Write(ZeroIndexed(x), 0); break;
		case 0x9C: Write(Abs(), 0); break;
		case 0x9E: Write(AbsIndexed<true>(x), 0); break;

		case 0x04: Modify<&E::Tsb>(Zero()); break;
		case 0x0C: Modify<&E::Tsb>(Abs()); break;
		case 0x14: Modify<&E::Trb>(Zero()); break;
		case 0x1C: Modify<&E::Trb>(Abs()); break;

		case 0x0A: ModifyAcc<&E::Asl>(); break;
		case 0x06: Modify<&E::Asl>(Zero()); break;
		case 0x16: Modify<&E::Asl>(ZeroIndexed(x)); break;
		case 0x0E: Modify<&E::Asl>(Abs()); break;
		case 0x1E: Modify<&E::Asl>(AbsIndexed<false>(x)); break;

		case 0x4A: ModifyAcc<&E::Lsr>(); break;
		case 0x46: Modify<&E::Lsr>(Zero()); break;
		case 0x56: Modify<&E::Lsr>(ZeroIndexed(x)); break;
		case 0x4E: Modify<&E::Lsr>(Abs()); break;
		case 0x5E: Modify<&E::Lsr>(AbsIndexed<false>(x)); break;

		case 0x2A: ModifyAcc<&E::Rol>(); break;
		case 0x26: Modify<&E::Rol>(Zero()); break;
		case 0x36: Modify<&E::Rol>(ZeroIndexed(x)); break;
		case 0x2E: Modify<&E::Rol>(Abs()); break;
		case 0x3E: Modify<&E::Rol>(AbsIndexed<false>(x)); break;

		case 0x6A: ModifyAcc<&E::Ror>(); break;
		case 0x66: Modify<&E::Ror>(Zero()); break;
		case 0x76: Modify<&E::Ror>(ZeroIndexed(x)); break;
		case 0x6E: Modify<&E::Ror>(Abs()); break;
		case 0x7E: Modify<&E::Ror>(AbsIndexed<false>(x)); break;

		case 0x1A: ModifyAcc<&E::Inc>(); break;
		case 0xE6: Modify<&E::Inc>(Zero()); break;
		case 0xF6: Modify<&E::Inc>(ZeroIndexed(x)); break;
		case 0xEE: Modify<&E::Inc>(Abs()); break;
		case 0xFE: Modify<&E::Inc>(AbsIndexed<true>(x)); break;

		case 0x3A: ModifyAcc<&E::Dec>(); break;
		case 0xC6: Modify<&E::Dec>(Zero()); break;
		case 0xD6: Modify<&E::Dec>(ZeroIndexed(x)); break;
		case 0xCE: Modify<&E::Dec>(Abs()); break;
		case 0xDE: Modify<&E::Dec>(AbsIndexed<true>(x)); break;

		case 0xE8: IgnoreNextByte(); Load(x, x + 1); break;
		case 0xC8: IgnoreNextByte(); Load(y, y + 1); break;
		case 0xCA: IgnoreNextByte(); Load(x, x - 1); break;
		case 0x88: IgnoreNextByte(); Load(y, y - 1); break;

		case 0xAA: IgnoreNextByte(); Load(x, a); break;
		case 0x8A: IgnoreNextByte(); Load(a, x); break;
		case 0xA8: IgnoreNextByte(); Load(y, a); break;
		case 0x98: IgnoreNextByte(); Load(a, y); break;
		case 0xBA: IgnoreNextByte(); Load(x, _state.SP); break;
		case 0x9A: IgnoreNextByte(); _state.SP = x; break;

		case 0x18: IgnoreNextByte(); SetFlag(M6502Flags::Carry, false); break;
		case 0x38: IgnoreNextByte(); SetFlag(M6502Flags::Carry, true); break;
		case 0x58: IgnoreNextByte(); SetFlag(M6502Flags::Interrupt, false); break;
		case 0x78: IgnoreNextByte(); SetFlag(M6502Flags::Interrupt, true); break;
		case 0xB8: IgnoreNextByte(); SetFlag(M6502Flags::Overflow, false); break;
		case 0xD8: IgnoreNextByte(); SetFlag(M6502Flags::Decimal, false); break;
		case 0xF8: IgnoreNextByte(); SetFlag(M6502Flags::Decimal, true); break;

		case 0x48: IgnoreNextByte(); Push(a); break;
		case 0xDA: IgnoreNextByte(); Push(x); break;
		case 0x5A: IgnoreNextByte(); Push(y); break;
		case 0x08: IgnoreNextByte(); Push(_state.PS | M6502Flags::Break | M6502Flags::Reserved); break;
		case 0x68: IgnoreNextByte(); DummyStackRead(); Load(a, Pull()); break;
		case 0xFA: IgnoreNextByte(); DummyStackRead(); Load(x, Pull()); break;
		case 0x7A: IgnoreNextByte(); DummyStackRead(); Load(y, Pull()); break;
		case 0x28: IgnoreNextByte(); DummyStackRead(); _state.PS = (Pull() & ~M6502Flags::Break) | M6502Flags::Reserved; break;

		case 0x10: Branch(!CheckFlag(M6502Flags::Negative)); break;
		case 0x30: Branch(CheckFlag(M6502Flags::Negative)); break;
		case 0x50: Branch(!CheckFlag(M6502Flags::Overflow)); break;
		case 0x70: Branch(CheckFlag(M6502Flags::Overflow)); break;
		case 0x80: Branch(true); break;
		case 0x90: Branch(!CheckFlag(M6502Flags::Carry)); break;
		case 0xB0: Branch(CheckFlag(M6502Flags::Carry)); break;
		case 0xD0: Branch(!CheckFlag(M6502Flags::Zero)); break;
		case 0xF0: Branch(CheckFlag(M6502Flags::Zero)); break;

		case 0x0F: case 0x1F: case 0x2F: case 0x3F: case 0x4F: case 0x5F: case 0x6F: case 0x7F:
		case 0x8F: case 0x9F: case 0xAF: case 0xBF: case 0xCF: case 0xDF: case 0xEF: case 0xFF:
			BranchOnBit(opCode);
			break;

		case 0x07: case 0x17: case 0x27: case 0x37: case 0x47: case 0x57: case 0x67: case 0x77:
		case 0x87: case 0x97: case 0xA7: case 0xB7: case 0xC7: case 0xD7: case 0xE7: case 0xF7:
			ChangeBit(opCode);
			break;

		case 0x00: Brk(); break;
		case 0x20: Jsr(); break;
		case 0x40: Rti(); break;
		case 0x60: Rts(); break;
		case 0x4C: Jump(Abs()); break;
		case 0x6C: JmpIndirect(); break;
		case 0x7C: JmpIndexedIndirect(); break;

		case 0xEA: IgnoreNextByte(); break;

		//Unused opcodes: they do nothing, but have different lengths
		case 0x02: case 0x22: case 0x42: case 0x62: case 0x82: case 0xC2: case 0xE2: ReadOperand(); break;
		case 0x44: Read(Zero()); break;
		case 0x54: case 0xD4: case 0xF4: Read(ZeroIndexed(x)); break;
		case 0xDC: case 0xFC: ReadOperandWord(); DummyRead(_state.PC - 1); break;

		case 0x5C:
			DummyRead(0xFF00 | (uint8_t)ReadOperandWord());
			for(int i = 0; i < 4; i++) {
				DummyRead(0xFFFF);
			}
			break;

		default:
			//The next instruction starts right after the opcode, before the interrupts are checked
			_prevRunIrq = false;
			break;
	}
	// clang-format on
}
