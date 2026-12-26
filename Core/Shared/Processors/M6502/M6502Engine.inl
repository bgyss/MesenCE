#pragma once
#include "pch.h"
#include "Shared/Processors/M6502/M6502Engine.h"

template<typename THost>
void M6502Engine<THost>::Reset(bool softReset)
{
	_state.IrqLine = false;
	_state.NmiLine = false;
	_state.Stopped = false;
	_prevNmiLine = false;
	_needNmi = false;
	_prevNeedNmi = false;
	_runIrq = false;
	_prevRunIrq = false;

	if(!softReset) {
		_state.CycleCount = 0;
		_state.A = 0;
		_state.X = 0;
		_state.Y = 0;
		_state.SP = 0;
		_state.PS = M6502Flags::Reserved;
	}

	//The reset sequence is an interrupt whose stack writes are turned into reads
	DummyRead(_state.PC);
	DummyRead(_state.PC);
	DummyStackRead();
	_state.SP--;
	DummyStackRead();
	_state.SP--;
	DummyStackRead();
	_state.SP--;
	_state.PS |= M6502Flags::Interrupt;
	uint8_t low = Read(ResetVector);
	uint8_t high = Read(ResetVector + 1);
	_state.PC = low | (high << 8);
}

template<typename THost>
void M6502Engine<THost>::Exec()
{
	if(_state.Stopped) {
		Read<MemoryOperationType::DummyRead>(0xFFFF);
		return;
	}

	Host()->OnInstruction();
	uint8_t opCode = Read<MemoryOperationType::ExecOpCode>(_state.PC);
	_state.PC++;
	ExecOpCode(opCode);

	if(_prevRunIrq || _prevNeedNmi) {
		ProcessInterrupt();
	}
}

template<typename THost>
void M6502Engine<THost>::ProcessInterrupt()
{
	uint16_t originalPc = _state.PC;
	DummyRead(_state.PC);
	DummyRead(_state.PC);
	Push(_state.PC >> 8);
	Push((uint8_t)_state.PC);

	//An NMI that occurs before the vector is selected takes over the IRQ sequence
	bool nmi = _needNmi;
	if(nmi) {
		_needNmi = false;
	}
	Push((_state.PS & ~M6502Flags::Break) | M6502Flags::Reserved);
	_state.PS |= M6502Flags::Interrupt;

	uint16_t vector = nmi ? NmiVector : IrqVector;
	if(nmi) {
		//Another NMI that occurs before the vector is read is lost
		_needNmi = false;
	}
	LoadVector(vector);
	Host()->OnInterrupt(originalPc, _state.PC, nmi);
}

template<typename THost>
void M6502Engine<THost>::LoadVector(uint16_t vector)
{
	bool needNmi = _needNmi;
	uint8_t low = Read(vector);
	uint8_t high = Read(vector + 1);
	_state.PC = low | (high << 8);

	if(!needNmi && _needNmi) {
		//The CPU ignores the NMI line while it reads a vector: it's checked again after that
		_needNmi = false;
		_prevNmiLine = false;
	}
}

template<typename THost>
void M6502Engine<THost>::EndCycle()
{
	_state.CycleCount++;

	//Interrupts are taken at the end of an instruction if they were detected before its last cycle
	_prevNeedNmi = _needNmi;
	if(!_prevNmiLine && _state.NmiLine) {
		_needNmi = true;
	}
	_prevNmiLine = _state.NmiLine;

	_prevRunIrq = _runIrq;
	_runIrq = _state.IrqLine && !CheckFlag(M6502Flags::Interrupt);
}

template<typename THost>
void M6502Engine<THost>::ProcessWaitCycle()
{
	EndCycle();
}

template<typename THost>
template<MemoryOperationType type>
uint8_t M6502Engine<THost>::Read(uint16_t addr)
{
	uint8_t value = Host()->template BusRead<type>(addr);
	EndCycle();
	return value;
}

template<typename THost>
template<MemoryOperationType type>
void M6502Engine<THost>::Write(uint16_t addr, uint8_t value)
{
	Host()->template BusWrite<type>(addr, value);
	EndCycle();
}

template<typename THost>
uint8_t M6502Engine<THost>::ReadOperand()
{
	uint8_t value = Read<MemoryOperationType::ExecOperand>(_state.PC);
	_state.PC++;
	return value;
}

template<typename THost>
uint16_t M6502Engine<THost>::ReadOperandWord()
{
	uint8_t low = ReadOperand();
	uint8_t high = ReadOperand();
	return low | (high << 8);
}

template<typename THost>
void M6502Engine<THost>::DummyRead(uint16_t addr)
{
	Read<MemoryOperationType::DummyRead>(addr);
}

template<typename THost>
uint16_t M6502Engine<THost>::ReadZeroWord(uint8_t addr)
{
	uint8_t low = Read(addr);
	uint8_t high = Read((uint8_t)(addr + 1));
	return low | (high << 8);
}

template<typename THost>
void M6502Engine<THost>::Push(uint8_t value)
{
	Write(0x100 | _state.SP, value);
	_state.SP--;
}

template<typename THost>
uint8_t M6502Engine<THost>::Pull()
{
	_state.SP++;
	return Read(0x100 | _state.SP);
}

template<typename THost>
void M6502Engine<THost>::DummyStackRead()
{
	DummyRead(0x100 | _state.SP);
}

template<typename THost>
void M6502Engine<THost>::SetZeroNegative(uint8_t value)
{
	_state.PS = (_state.PS & ~(M6502Flags::Zero | M6502Flags::Negative)) | (value & M6502Flags::Negative) | (value == 0 ? M6502Flags::Zero : 0);
}

template<typename THost>
void M6502Engine<THost>::Load(uint8_t& reg, uint8_t value)
{
	reg = value;
	SetZeroNegative(value);
}

template<typename THost>
uint16_t M6502Engine<THost>::Zero()
{
	return ReadOperand();
}

template<typename THost>
uint16_t M6502Engine<THost>::ZeroIndexed(uint8_t index)
{
	uint8_t addr = ReadOperand();
	DummyRead(addr);
	return (uint8_t)(addr + index);
}

template<typename THost>
uint16_t M6502Engine<THost>::Abs()
{
	return ReadOperandWord();
}

//The CPU first reads the address without the carry in its high byte. Reads that don't need it end there.
template<typename THost>
template<bool alwaysDummyRead>
void M6502Engine<THost>::ReadUnfixedAddress(uint16_t baseAddr, uint16_t addr)
{
	uint16_t unfixedAddr = (baseAddr & 0xFF00) | (addr & 0xFF);
	if constexpr(alwaysDummyRead) {
		DummyRead(unfixedAddr);
	} else if(addr != unfixedAddr) {
		DummyRead(unfixedAddr);
	}
}

template<typename THost>
template<bool alwaysDummyRead>
uint16_t M6502Engine<THost>::AbsIndexed(uint8_t index)
{
	uint16_t baseAddr = ReadOperandWord();
	uint16_t addr = baseAddr + index;
	ReadUnfixedAddress<alwaysDummyRead>(baseAddr, addr);
	return addr;
}

template<typename THost>
uint16_t M6502Engine<THost>::IndX()
{
	uint8_t zeroAddr = ReadOperand();
	DummyRead(zeroAddr);
	return ReadZeroWord(zeroAddr + _state.X);
}

template<typename THost>
template<bool alwaysDummyRead>
uint16_t M6502Engine<THost>::IndY()
{
	uint16_t baseAddr = ReadZeroWord(ReadOperand());
	uint16_t addr = baseAddr + _state.Y;
	ReadUnfixedAddress<alwaysDummyRead>(baseAddr, addr);
	return addr;
}

template<typename THost>
void M6502Engine<THost>::Adc(uint8_t value)
{
	uint8_t carry = _state.PS & M6502Flags::Carry;
	uint16_t sum = _state.A + value + carry;
	if(CheckFlag(M6502Flags::Decimal)) {
		//NMOS: Z comes from the binary sum, N and V from the sum before its high digit is adjusted
		uint8_t low = (_state.A & 0x0F) + (value & 0x0F) + carry;
		if(low > 9) {
			low = ((low + 6) & 0x0F) | 0x10;
		}
		uint16_t result = (_state.A & 0xF0) + (value & 0xF0) + low;
		SetFlag(M6502Flags::Zero, (uint8_t)sum == 0);
		SetFlag(M6502Flags::Negative, (result & 0x80) != 0);
		SetFlag(M6502Flags::Overflow, (~(_state.A ^ value) & (_state.A ^ result) & 0x80) != 0);
		if(result > 0x9F) {
			result += 0x60;
		}
		SetFlag(M6502Flags::Carry, result > 0xFF);
		_state.A = (uint8_t)result;
	} else {
		SetFlag(M6502Flags::Carry, sum > 0xFF);
		SetFlag(M6502Flags::Overflow, (~(_state.A ^ value) & (_state.A ^ sum) & 0x80) != 0);
		Load(_state.A, (uint8_t)sum);
	}
}

template<typename THost>
void M6502Engine<THost>::Sbc(uint8_t value)
{
	uint8_t borrow = CheckFlag(M6502Flags::Carry) ? 0 : 1;
	uint8_t a = _state.A;
	uint16_t diff = a - value - borrow;

	//NMOS: all flags come from the binary subtraction, in decimal mode too
	SetFlag(M6502Flags::Carry, diff < 0x100);
	SetFlag(M6502Flags::Overflow, ((a ^ value) & (a ^ diff) & 0x80) != 0);
	SetZeroNegative((uint8_t)diff);

	if(CheckFlag(M6502Flags::Decimal)) {
		int16_t low = (a & 0x0F) - (value & 0x0F) - borrow;
		if(low < 0) {
			low = ((low - 6) & 0x0F) - 0x10;
		}
		int16_t result = (a & 0xF0) - (value & 0xF0) + low;
		if(result < 0) {
			result -= 0x60;
		}
		_state.A = (uint8_t)result;
	} else {
		_state.A = (uint8_t)diff;
	}
}

template<typename THost>
void M6502Engine<THost>::Compare(uint8_t reg, uint8_t value)
{
	SetFlag(M6502Flags::Carry, reg >= value);
	SetZeroNegative(reg - value);
}

template<typename THost>
void M6502Engine<THost>::Bit(uint8_t value)
{
	_state.PS = (_state.PS & ~(M6502Flags::Zero | M6502Flags::Overflow | M6502Flags::Negative)) | (value & (M6502Flags::Overflow | M6502Flags::Negative)) | ((_state.A & value) == 0 ? M6502Flags::Zero : 0);
}

template<typename THost>
uint8_t M6502Engine<THost>::Asl(uint8_t value)
{
	SetFlag(M6502Flags::Carry, (value & 0x80) != 0);
	value <<= 1;
	SetZeroNegative(value);
	return value;
}

template<typename THost>
uint8_t M6502Engine<THost>::Lsr(uint8_t value)
{
	SetFlag(M6502Flags::Carry, (value & 0x01) != 0);
	value >>= 1;
	SetZeroNegative(value);
	return value;
}

template<typename THost>
uint8_t M6502Engine<THost>::Rol(uint8_t value)
{
	uint8_t carry = _state.PS & M6502Flags::Carry;
	SetFlag(M6502Flags::Carry, (value & 0x80) != 0);
	value = (value << 1) | carry;
	SetZeroNegative(value);
	return value;
}

template<typename THost>
uint8_t M6502Engine<THost>::Ror(uint8_t value)
{
	uint8_t carry = _state.PS & M6502Flags::Carry;
	SetFlag(M6502Flags::Carry, (value & 0x01) != 0);
	value = (value >> 1) | (carry << 7);
	SetZeroNegative(value);
	return value;
}

template<typename THost>
uint8_t M6502Engine<THost>::Inc(uint8_t value)
{
	value++;
	SetZeroNegative(value);
	return value;
}

template<typename THost>
uint8_t M6502Engine<THost>::Dec(uint8_t value)
{
	value--;
	SetZeroNegative(value);
	return value;
}

template<typename THost>
template<uint8_t (M6502Engine<THost>::*op)(uint8_t)>
uint8_t M6502Engine<THost>::Modify(uint16_t addr)
{
	uint8_t value = Read(addr);
	Write<MemoryOperationType::DummyWrite>(addr, value);
	value = (this->*op)(value);
	Write(addr, value);
	return value;
}

template<typename THost>
template<uint8_t (M6502Engine<THost>::*op)(uint8_t)>
void M6502Engine<THost>::ModifyAcc()
{
	Implied();
	_state.A = (this->*op)(_state.A);
}

template<typename THost>
void M6502Engine<THost>::Branch(bool taken)
{
	int8_t offset = (int8_t)ReadOperand();
	if(taken) {
		//A taken branch that doesn't cross a page delays an interrupt detected during its second cycle
		bool delayNmi = _needNmi && !_prevNeedNmi;
		if(delayNmi) {
			_needNmi = false;
		}
		if(_runIrq && !_prevRunIrq) {
			_runIrq = false;
		}
		DummyRead(_state.PC);
		_needNmi |= delayNmi;

		uint16_t target = _state.PC + offset;
		if((target & 0xFF00) != (_state.PC & 0xFF00)) {
			DummyRead((_state.PC & 0xFF00) | (target & 0xFF));
		}
		_state.PC = target;
	}
}

template<typename THost>
void M6502Engine<THost>::Brk()
{
	uint16_t originalPc = _state.PC - 1;
	ReadOperand();
	Push(_state.PC >> 8);
	Push((uint8_t)_state.PC);

	bool nmi = _needNmi;
	if(nmi) {
		_needNmi = false;
	}
	Push(_state.PS | M6502Flags::Break | M6502Flags::Reserved);
	_state.PS |= M6502Flags::Interrupt;

	uint16_t vector = nmi ? NmiVector : IrqVector;
	if(nmi) {
		//Another NMI that occurs before the vector is read is lost
		_needNmi = false;
	}
	LoadVector(vector);
	if(nmi) {
		Host()->OnInterrupt(originalPc, _state.PC, true);
	}

	//The first instruction of the handler always runs before another interrupt is taken
	_prevNeedNmi = false;
}

template<typename THost>
void M6502Engine<THost>::Jsr()
{
	uint8_t low = ReadOperand();
	DummyStackRead();
	Push(_state.PC >> 8);
	Push((uint8_t)_state.PC);
	uint8_t high = ReadOperand();
	_state.PC = low | (high << 8);
}

template<typename THost>
void M6502Engine<THost>::Rts()
{
	Implied();
	DummyStackRead();
	uint8_t low = Pull();
	uint8_t high = Pull();
	_state.PC = low | (high << 8);
	DummyRead(_state.PC);
	_state.PC++;
}

template<typename THost>
void M6502Engine<THost>::Rti()
{
	Implied();
	DummyStackRead();
	_state.PS = (Pull() & ~M6502Flags::Break) | M6502Flags::Reserved;
	uint8_t low = Pull();
	uint8_t high = Pull();
	_state.PC = low | (high << 8);
}

template<typename THost>
void M6502Engine<THost>::JmpIndirect()
{
	//The pointer's high byte is read from the same page when the pointer is at the end of a page
	uint16_t pointer = ReadOperandWord();
	uint8_t low = Read(pointer);
	uint8_t high = Read((pointer & 0xFF00) | ((pointer + 1) & 0xFF));
	_state.PC = low | (high << 8);
}

template<typename THost>
void M6502Engine<THost>::Arr(uint8_t value)
{
	value &= _state.A;
	uint8_t result = (value >> 1) | ((_state.PS & M6502Flags::Carry) << 7);
	SetZeroNegative(result);
	SetFlag(M6502Flags::Overflow, ((result ^ (result << 1)) & 0x40) != 0);
	if(CheckFlag(M6502Flags::Decimal)) {
		if((value & 0x0F) + (value & 0x01) > 5) {
			result = (result & 0xF0) | ((result + 6) & 0x0F);
		}
		bool carry = (value & 0xF0) + (value & 0x10) > 0x50;
		if(carry) {
			result += 0x60;
		}
		SetFlag(M6502Flags::Carry, carry);
	} else {
		SetFlag(M6502Flags::Carry, (result & 0x40) != 0);
	}
	_state.A = result;
}

template<typename THost>
void M6502Engine<THost>::StoreHighByteAnd(uint16_t baseAddr, uint8_t index, uint8_t value)
{
	//SHA/SHX/SHY/TAS: the value is ANDed with the address' high byte + 1, and also replaces the high
	//byte of the address when the index crosses a page
	uint16_t addr = baseAddr + index;
	DummyRead((baseAddr & 0xFF00) | (addr & 0xFF));
	value &= (baseAddr >> 8) + 1;
	if((addr & 0xFF00) != (baseAddr & 0xFF00)) {
		addr = (addr & 0xFF) | (value << 8);
	}
	Write(addr, value);
}

template<typename THost>
void M6502Engine<THost>::Stop()
{
	_state.Stopped = true;
	DummyRead(_state.PC);
	DummyRead(0xFFFF);
	DummyRead(0xFFFE);
	DummyRead(0xFFFE);
}

template<typename THost>
void M6502Engine<THost>::ExecOpCode(uint8_t opCode)
{
	typedef M6502Engine<THost> E;
	uint8_t& a = _state.A;
	uint8_t& x = _state.X;
	uint8_t& y = _state.Y;

	// clang-format off
	switch(opCode) {
		case 0x69: Adc(ReadOperand()); break;
		case 0x65: Adc(Read(Zero())); break;
		case 0x75: Adc(Read(ZeroIndexed(x))); break;
		case 0x6D: Adc(Read(Abs())); break;
		case 0x7D: Adc(Read(AbsIndexed<false>(x))); break;
		case 0x79: Adc(Read(AbsIndexed<false>(y))); break;
		case 0x61: Adc(Read(IndX())); break;
		case 0x71: Adc(Read(IndY<false>())); break;

		case 0xE9: case 0xEB: Sbc(ReadOperand()); break;
		case 0xE5: Sbc(Read(Zero())); break;
		case 0xF5: Sbc(Read(ZeroIndexed(x))); break;
		case 0xED: Sbc(Read(Abs())); break;
		case 0xFD: Sbc(Read(AbsIndexed<false>(x))); break;
		case 0xF9: Sbc(Read(AbsIndexed<false>(y))); break;
		case 0xE1: Sbc(Read(IndX())); break;
		case 0xF1: Sbc(Read(IndY<false>())); break;

		case 0x29: And(ReadOperand()); break;
		case 0x25: And(Read(Zero())); break;
		case 0x35: And(Read(ZeroIndexed(x))); break;
		case 0x2D: And(Read(Abs())); break;
		case 0x3D: And(Read(AbsIndexed<false>(x))); break;
		case 0x39: And(Read(AbsIndexed<false>(y))); break;
		case 0x21: And(Read(IndX())); break;
		case 0x31: And(Read(IndY<false>())); break;

		case 0x09: Ora(ReadOperand()); break;
		case 0x05: Ora(Read(Zero())); break;
		case 0x15: Ora(Read(ZeroIndexed(x))); break;
		case 0x0D: Ora(Read(Abs())); break;
		case 0x1D: Ora(Read(AbsIndexed<false>(x))); break;
		case 0x19: Ora(Read(AbsIndexed<false>(y))); break;
		case 0x01: Ora(Read(IndX())); break;
		case 0x11: Ora(Read(IndY<false>())); break;

		case 0x49: Eor(ReadOperand()); break;
		case 0x45: Eor(Read(Zero())); break;
		case 0x55: Eor(Read(ZeroIndexed(x))); break;
		case 0x4D: Eor(Read(Abs())); break;
		case 0x5D: Eor(Read(AbsIndexed<false>(x))); break;
		case 0x59: Eor(Read(AbsIndexed<false>(y))); break;
		case 0x41: Eor(Read(IndX())); break;
		case 0x51: Eor(Read(IndY<false>())); break;

		case 0xC9: Compare(a, ReadOperand()); break;
		case 0xC5: Compare(a, Read(Zero())); break;
		case 0xD5: Compare(a, Read(ZeroIndexed(x))); break;
		case 0xCD: Compare(a, Read(Abs())); break;
		case 0xDD: Compare(a, Read(AbsIndexed<false>(x))); break;
		case 0xD9: Compare(a, Read(AbsIndexed<false>(y))); break;
		case 0xC1: Compare(a, Read(IndX())); break;
		case 0xD1: Compare(a, Read(IndY<false>())); break;

		case 0xE0: Compare(x, ReadOperand()); break;
		case 0xE4: Compare(x, Read(Zero())); break;
		case 0xEC: Compare(x, Read(Abs())); break;

		case 0xC0: Compare(y, ReadOperand()); break;
		case 0xC4: Compare(y, Read(Zero())); break;
		case 0xCC: Compare(y, Read(Abs())); break;

		case 0x24: Bit(Read(Zero())); break;
		case 0x2C: Bit(Read(Abs())); break;

		case 0xA9: Load(a, ReadOperand()); break;
		case 0xA5: Load(a, Read(Zero())); break;
		case 0xB5: Load(a, Read(ZeroIndexed(x))); break;
		case 0xAD: Load(a, Read(Abs())); break;
		case 0xBD: Load(a, Read(AbsIndexed<false>(x))); break;
		case 0xB9: Load(a, Read(AbsIndexed<false>(y))); break;
		case 0xA1: Load(a, Read(IndX())); break;
		case 0xB1: Load(a, Read(IndY<false>())); break;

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

		case 0x86: Write(Zero(), x); break;
		case 0x96: Write(ZeroIndexed(y), x); break;
		case 0x8E: Write(Abs(), x); break;

		case 0x84: Write(Zero(), y); break;
		case 0x94: Write(ZeroIndexed(x), y); break;
		case 0x8C: Write(Abs(), y); break;

		case 0x0A: ModifyAcc<&E::Asl>(); break;
		case 0x06: Modify<&E::Asl>(Zero()); break;
		case 0x16: Modify<&E::Asl>(ZeroIndexed(x)); break;
		case 0x0E: Modify<&E::Asl>(Abs()); break;
		case 0x1E: Modify<&E::Asl>(AbsIndexed<true>(x)); break;

		case 0x4A: ModifyAcc<&E::Lsr>(); break;
		case 0x46: Modify<&E::Lsr>(Zero()); break;
		case 0x56: Modify<&E::Lsr>(ZeroIndexed(x)); break;
		case 0x4E: Modify<&E::Lsr>(Abs()); break;
		case 0x5E: Modify<&E::Lsr>(AbsIndexed<true>(x)); break;

		case 0x2A: ModifyAcc<&E::Rol>(); break;
		case 0x26: Modify<&E::Rol>(Zero()); break;
		case 0x36: Modify<&E::Rol>(ZeroIndexed(x)); break;
		case 0x2E: Modify<&E::Rol>(Abs()); break;
		case 0x3E: Modify<&E::Rol>(AbsIndexed<true>(x)); break;

		case 0x6A: ModifyAcc<&E::Ror>(); break;
		case 0x66: Modify<&E::Ror>(Zero()); break;
		case 0x76: Modify<&E::Ror>(ZeroIndexed(x)); break;
		case 0x6E: Modify<&E::Ror>(Abs()); break;
		case 0x7E: Modify<&E::Ror>(AbsIndexed<true>(x)); break;

		case 0xE6: Modify<&E::Inc>(Zero()); break;
		case 0xF6: Modify<&E::Inc>(ZeroIndexed(x)); break;
		case 0xEE: Modify<&E::Inc>(Abs()); break;
		case 0xFE: Modify<&E::Inc>(AbsIndexed<true>(x)); break;

		case 0xC6: Modify<&E::Dec>(Zero()); break;
		case 0xD6: Modify<&E::Dec>(ZeroIndexed(x)); break;
		case 0xCE: Modify<&E::Dec>(Abs()); break;
		case 0xDE: Modify<&E::Dec>(AbsIndexed<true>(x)); break;

		case 0xE8: Implied(); Load(x, x + 1); break;
		case 0xC8: Implied(); Load(y, y + 1); break;
		case 0xCA: Implied(); Load(x, x - 1); break;
		case 0x88: Implied(); Load(y, y - 1); break;

		case 0xAA: Implied(); Load(x, a); break;
		case 0x8A: Implied(); Load(a, x); break;
		case 0xA8: Implied(); Load(y, a); break;
		case 0x98: Implied(); Load(a, y); break;
		case 0xBA: Implied(); Load(x, _state.SP); break;
		case 0x9A: Implied(); _state.SP = x; break;

		case 0x18: Implied(); SetFlag(M6502Flags::Carry, false); break;
		case 0x38: Implied(); SetFlag(M6502Flags::Carry, true); break;
		case 0x58: Implied(); SetFlag(M6502Flags::Interrupt, false); break;
		case 0x78: Implied(); SetFlag(M6502Flags::Interrupt, true); break;
		case 0xB8: Implied(); SetFlag(M6502Flags::Overflow, false); break;
		case 0xD8: Implied(); SetFlag(M6502Flags::Decimal, false); break;
		case 0xF8: Implied(); SetFlag(M6502Flags::Decimal, true); break;

		case 0x48: Implied(); Push(a); break;
		case 0x08: Implied(); Push(_state.PS | M6502Flags::Break | M6502Flags::Reserved); break;
		case 0x68: Implied(); DummyStackRead(); Load(a, Pull()); break;
		case 0x28: Implied(); DummyStackRead(); _state.PS = (Pull() & ~M6502Flags::Break) | M6502Flags::Reserved; break;

		case 0x10: Branch(!CheckFlag(M6502Flags::Negative)); break;
		case 0x30: Branch(CheckFlag(M6502Flags::Negative)); break;
		case 0x50: Branch(!CheckFlag(M6502Flags::Overflow)); break;
		case 0x70: Branch(CheckFlag(M6502Flags::Overflow)); break;
		case 0x90: Branch(!CheckFlag(M6502Flags::Carry)); break;
		case 0xB0: Branch(CheckFlag(M6502Flags::Carry)); break;
		case 0xD0: Branch(!CheckFlag(M6502Flags::Zero)); break;
		case 0xF0: Branch(CheckFlag(M6502Flags::Zero)); break;

		case 0x00: Brk(); break;
		case 0x20: Jsr(); break;
		case 0x40: Rti(); break;
		case 0x60: Rts(); break;
		case 0x4C: _state.PC = Abs(); break;
		case 0x6C: JmpIndirect(); break;

		case 0xEA: Implied(); break;

		//Undocumented instructions
		case 0x1A: case 0x3A: case 0x5A: case 0x7A: case 0xDA: case 0xFA: Implied(); break;
		case 0x80: case 0x82: case 0x89: case 0xC2: case 0xE2: ReadOperand(); break;
		case 0x04: case 0x44: case 0x64: Read(Zero()); break;
		case 0x14: case 0x34: case 0x54: case 0x74: case 0xD4: case 0xF4: Read(ZeroIndexed(x)); break;
		case 0x0C: Read(Abs()); break;
		case 0x1C: case 0x3C: case 0x5C: case 0x7C: case 0xDC: case 0xFC: Read(AbsIndexed<false>(x)); break;

		//LAX
		case 0xA7: Load(a, Read(Zero())); x = a; break;
		case 0xB7: Load(a, Read(ZeroIndexed(y))); x = a; break;
		case 0xAF: Load(a, Read(Abs())); x = a; break;
		case 0xBF: Load(a, Read(AbsIndexed<false>(y))); x = a; break;
		case 0xA3: Load(a, Read(IndX())); x = a; break;
		case 0xB3: Load(a, Read(IndY<false>())); x = a; break;

		//SAX
		case 0x87: Write(Zero(), a & x); break;
		case 0x97: Write(ZeroIndexed(y), a & x); break;
		case 0x8F: Write(Abs(), a & x); break;
		case 0x83: Write(IndX(), a & x); break;

		//SLO
		case 0x07: Ora(Modify<&E::Asl>(Zero())); break;
		case 0x17: Ora(Modify<&E::Asl>(ZeroIndexed(x))); break;
		case 0x0F: Ora(Modify<&E::Asl>(Abs())); break;
		case 0x1F: Ora(Modify<&E::Asl>(AbsIndexed<true>(x))); break;
		case 0x1B: Ora(Modify<&E::Asl>(AbsIndexed<true>(y))); break;
		case 0x03: Ora(Modify<&E::Asl>(IndX())); break;
		case 0x13: Ora(Modify<&E::Asl>(IndY<true>())); break;

		//RLA
		case 0x27: And(Modify<&E::Rol>(Zero())); break;
		case 0x37: And(Modify<&E::Rol>(ZeroIndexed(x))); break;
		case 0x2F: And(Modify<&E::Rol>(Abs())); break;
		case 0x3F: And(Modify<&E::Rol>(AbsIndexed<true>(x))); break;
		case 0x3B: And(Modify<&E::Rol>(AbsIndexed<true>(y))); break;
		case 0x23: And(Modify<&E::Rol>(IndX())); break;
		case 0x33: And(Modify<&E::Rol>(IndY<true>())); break;

		//SRE
		case 0x47: Eor(Modify<&E::Lsr>(Zero())); break;
		case 0x57: Eor(Modify<&E::Lsr>(ZeroIndexed(x))); break;
		case 0x4F: Eor(Modify<&E::Lsr>(Abs())); break;
		case 0x5F: Eor(Modify<&E::Lsr>(AbsIndexed<true>(x))); break;
		case 0x5B: Eor(Modify<&E::Lsr>(AbsIndexed<true>(y))); break;
		case 0x43: Eor(Modify<&E::Lsr>(IndX())); break;
		case 0x53: Eor(Modify<&E::Lsr>(IndY<true>())); break;

		//RRA
		case 0x67: Adc(Modify<&E::Ror>(Zero())); break;
		case 0x77: Adc(Modify<&E::Ror>(ZeroIndexed(x))); break;
		case 0x6F: Adc(Modify<&E::Ror>(Abs())); break;
		case 0x7F: Adc(Modify<&E::Ror>(AbsIndexed<true>(x))); break;
		case 0x7B: Adc(Modify<&E::Ror>(AbsIndexed<true>(y))); break;
		case 0x63: Adc(Modify<&E::Ror>(IndX())); break;
		case 0x73: Adc(Modify<&E::Ror>(IndY<true>())); break;

		//DCP
		case 0xC7: Compare(a, Modify<&E::Dec>(Zero())); break;
		case 0xD7: Compare(a, Modify<&E::Dec>(ZeroIndexed(x))); break;
		case 0xCF: Compare(a, Modify<&E::Dec>(Abs())); break;
		case 0xDF: Compare(a, Modify<&E::Dec>(AbsIndexed<true>(x))); break;
		case 0xDB: Compare(a, Modify<&E::Dec>(AbsIndexed<true>(y))); break;
		case 0xC3: Compare(a, Modify<&E::Dec>(IndX())); break;
		case 0xD3: Compare(a, Modify<&E::Dec>(IndY<true>())); break;

		//ISC
		case 0xE7: Sbc(Modify<&E::Inc>(Zero())); break;
		case 0xF7: Sbc(Modify<&E::Inc>(ZeroIndexed(x))); break;
		case 0xEF: Sbc(Modify<&E::Inc>(Abs())); break;
		case 0xFF: Sbc(Modify<&E::Inc>(AbsIndexed<true>(x))); break;
		case 0xFB: Sbc(Modify<&E::Inc>(AbsIndexed<true>(y))); break;
		case 0xE3: Sbc(Modify<&E::Inc>(IndX())); break;
		case 0xF3: Sbc(Modify<&E::Inc>(IndY<true>())); break;

		//ANC, ALR, ARR, SBX, LAS
		case 0x0B: case 0x2B: And(ReadOperand()); SetFlag(M6502Flags::Carry, (a & 0x80) != 0); break;
		case 0x4B: a &= ReadOperand(); a = Lsr(a); break;
		case 0x6B: Arr(ReadOperand()); break;
		case 0xCB: {
			uint8_t value = ReadOperand();
			uint8_t result = (a & x) - value;
			SetFlag(M6502Flags::Carry, (a & x) >= value);
			Load(x, result);
			break;
		}
		case 0xBB: Load(a, Read(AbsIndexed<false>(y)) & _state.SP); x = a; _state.SP = a; break;

		//ANE and LAX #imm depend on the chip and its temperature: $EE is the most common constant
		case 0x8B: Load(a, (a | 0xEE) & x & ReadOperand()); break;
		case 0xAB: Load(a, (a | 0xEE) & ReadOperand()); x = a; break;

		//SHA, SHX, SHY, TAS
		case 0x9F: StoreHighByteAnd(ReadOperandWord(), y, a & x); break;
		case 0x93: StoreHighByteAnd(ReadZeroWord(ReadOperand()), y, a & x); break;
		case 0x9E: StoreHighByteAnd(ReadOperandWord(), y, x); break;
		case 0x9C: StoreHighByteAnd(ReadOperandWord(), x, y); break;
		case 0x9B: _state.SP = a & x; StoreHighByteAnd(ReadOperandWord(), y, a & x); break;

		//STP
		case 0x02: case 0x12: case 0x22: case 0x32: case 0x42: case 0x52: case 0x62: case 0x72:
		case 0x92: case 0xB2: case 0xD2: case 0xF2:
			Stop();
			break;
	}
	// clang-format on
}
