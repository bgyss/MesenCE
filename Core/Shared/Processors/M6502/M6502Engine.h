#pragma once
#include "pch.h"
#include "Shared/BaseState.h"
#include "Shared/MemoryOperationType.h"

namespace M6502Flags
{
	enum M6502Flags : uint8_t
	{
		Carry = 0x01,
		Zero = 0x02,
		Interrupt = 0x04,
		Decimal = 0x08,
		Break = 0x10,
		Reserved = 0x20,
		Overflow = 0x40,
		Negative = 0x80
	};
}

struct M6502State : BaseState
{
	uint64_t CycleCount;
	uint16_t PC;
	uint8_t SP;
	uint8_t A;
	uint8_t X;
	uint8_t Y;
	uint8_t PS;

	//Level of the IRQ and NMI lines (NMI is triggered when its line goes from false to true)
	bool IrqLine;
	bool NmiLine;

	//Set by the undocumented instructions that lock up the CPU until the next reset
	bool Stopped;
};

// NMOS 6502 (6502C/6507): every documented and undocumented instruction, decimal mode included, with
// one bus access per cycle (dummy accesses too), checked against SingleStepTests/65x02 "6502".
//
// THost (curiously recurring template) provides the bus and the debugger hooks:
//   template<MemoryOperationType type> uint8_t BusRead(uint16_t addr);
//   template<MemoryOperationType type> void BusWrite(uint16_t addr, uint8_t value);
//   void OnInstruction();                                                  before the opcode is fetched
//   void OnInterrupt(uint16_t originalPc, uint16_t handlerPc, bool nmi);   once the vector is loaded
// The host pauses the CPU (RDY/HALT pins) by running the other chips inside BusRead, and calls
// ProcessWaitCycle for each cycle of these pauses during which the CPU's clock isn't stopped.
template<typename THost>
class M6502Engine
{
protected:
	static constexpr uint16_t NmiVector = 0xFFFA;
	static constexpr uint16_t ResetVector = 0xFFFC;
	static constexpr uint16_t IrqVector = 0xFFFE;

	M6502State _state = {};

	bool _prevNmiLine = false;
	bool _needNmi = false;
	bool _prevNeedNmi = false;
	bool _runIrq = false;
	bool _prevRunIrq = false;

	__forceinline THost* Host() { return (THost*)this; }

	template<MemoryOperationType type = MemoryOperationType::Read>
	__forceinline uint8_t Read(uint16_t addr);
	template<MemoryOperationType type = MemoryOperationType::Write>
	__forceinline void Write(uint16_t addr, uint8_t value);
	__forceinline void EndCycle();

	__forceinline uint8_t ReadOperand();
	__forceinline uint16_t ReadOperandWord();
	__forceinline void DummyRead(uint16_t addr);
	__forceinline uint16_t ReadZeroWord(uint8_t addr);

	__forceinline void Push(uint8_t value);
	__forceinline uint8_t Pull();
	__forceinline void DummyStackRead();

	__forceinline bool CheckFlag(uint8_t flag) { return (_state.PS & flag) != 0; }
	__forceinline void SetFlag(uint8_t flag, bool enabled) { _state.PS = enabled ? (_state.PS | flag) : (_state.PS & ~flag); }
	__forceinline void SetZeroNegative(uint8_t value);
	__forceinline void Load(uint8_t& reg, uint8_t value);

	//Addressing modes: return the operand's address
	__forceinline uint16_t Zero();
	__forceinline uint16_t ZeroIndexed(uint8_t index);
	__forceinline uint16_t Abs();
	template<bool alwaysDummyRead>
	__forceinline void ReadUnfixedAddress(uint16_t baseAddr, uint16_t addr);
	template<bool alwaysDummyRead>
	__forceinline uint16_t AbsIndexed(uint8_t index);
	__forceinline uint16_t IndX();
	template<bool alwaysDummyRead>
	__forceinline uint16_t IndY();

	//Instructions
	__forceinline void Adc(uint8_t value);
	__forceinline void Sbc(uint8_t value);
	__forceinline void Compare(uint8_t reg, uint8_t value);
	__forceinline void Bit(uint8_t value);
	__forceinline uint8_t Asl(uint8_t value);
	__forceinline uint8_t Lsr(uint8_t value);
	__forceinline uint8_t Rol(uint8_t value);
	__forceinline uint8_t Ror(uint8_t value);
	__forceinline uint8_t Inc(uint8_t value);
	__forceinline uint8_t Dec(uint8_t value);
	__forceinline void And(uint8_t value) { Load(_state.A, _state.A & value); }
	__forceinline void Ora(uint8_t value) { Load(_state.A, _state.A | value); }
	__forceinline void Eor(uint8_t value) { Load(_state.A, _state.A ^ value); }

	//Read-modify-write: the 6502 writes the original value back before it writes the result
	template<uint8_t (M6502Engine::*op)(uint8_t)>
	__forceinline uint8_t Modify(uint16_t addr);
	template<uint8_t (M6502Engine::*op)(uint8_t)>
	__forceinline void ModifyAcc();
	__forceinline void Implied() { DummyRead(_state.PC); }

	__forceinline void Branch(bool taken);
	__forceinline void Brk();
	__forceinline void Jsr();
	__forceinline void Rts();
	__forceinline void Rti();
	__forceinline void JmpIndirect();

	//Undocumented instructions
	__forceinline void Arr(uint8_t value);
	__forceinline void StoreHighByteAnd(uint16_t baseAddr, uint8_t index, uint8_t value);
	__forceinline void Stop();

	__forceinline void ExecOpCode(uint8_t opCode);
	void ProcessInterrupt();
	void LoadVector(uint16_t vector);

public:
	__forceinline M6502State& GetState() { return _state; }
	__forceinline uint64_t GetCycleCount() { return _state.CycleCount; }

	void SetIrqLine(bool active) { _state.IrqLine = active; }
	void SetNmiLine(bool active) { _state.NmiLine = active; }

	//Must be called for each cycle that a read is delayed by (RDY pin): the interrupt lines are still checked
	void ProcessWaitCycle();

	void Reset(bool softReset);
	void Exec();
};
