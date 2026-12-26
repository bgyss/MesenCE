#pragma once
#include "pch.h"
#include "Shared/MemoryOperationType.h"
#include "Shared/Processors/M6502/M6502Engine.h"

// CMOS 6502 with Rockwell's bit instructions (R65C02), used by the Atari Lynx: every instruction, decimal
// mode included, with one bus access per cycle (dummy accesses too), checked against SingleStepTests/65x02
// "rockwell65c02".
//
// THost (curiously recurring template) provides the bus and the debugger hooks:
//   template<MemoryOperationType type> uint8_t BusRead(uint16_t addr);
//   template<MemoryOperationType type> void BusWrite(uint16_t addr, uint8_t value);
//   void BusIgnoreNextByte(uint16_t addr);                       reads the next byte of the program, without using it
//   void OnInstruction();                                        before the opcode is fetched
//   void OnInterrupt(uint16_t originalPc, uint16_t handlerPc);   once the vector is loaded
//   void OnJump();                                               when the next instruction isn't the following one
// and updates _state.CycleCount, since the duration of a cycle can vary.
template<typename THost>
class M65C02Engine
{
protected:
	static constexpr uint16_t ResetVector = 0xFFFC;
	static constexpr uint16_t IrqVector = 0xFFFE;

	M6502State _state = {};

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
	__forceinline void IgnoreNextByte();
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
	__forceinline uint16_t ZeroIndirect();
	__forceinline uint16_t Abs();
	template<bool alwaysDummyRead>
	__forceinline uint16_t AbsIndexed(uint8_t index);
	__forceinline uint16_t IndX();
	template<bool alwaysDummyRead>
	__forceinline uint16_t IndY();

	//Instructions
	__forceinline void Adc(uint16_t addr);
	__forceinline void Sbc(uint16_t addr);
	__forceinline void AddImmediate();
	__forceinline void SubtractImmediate();
	void Add(uint8_t value);
	void Subtract(uint8_t value);
	__forceinline void Compare(uint8_t reg, uint8_t value);
	__forceinline void Bit(uint8_t value);
	__forceinline uint8_t Asl(uint8_t value);
	__forceinline uint8_t Lsr(uint8_t value);
	__forceinline uint8_t Rol(uint8_t value);
	__forceinline uint8_t Ror(uint8_t value);
	__forceinline uint8_t Inc(uint8_t value);
	__forceinline uint8_t Dec(uint8_t value);
	__forceinline uint8_t Trb(uint8_t value);
	__forceinline uint8_t Tsb(uint8_t value);
	__forceinline void And(uint8_t value) { Load(_state.A, _state.A & value); }
	__forceinline void Ora(uint8_t value) { Load(_state.A, _state.A | value); }
	__forceinline void Eor(uint8_t value) { Load(_state.A, _state.A ^ value); }

	//Read-modify-write: the 65C02 reads the original value twice
	template<uint8_t (M65C02Engine::*op)(uint8_t)>
	__forceinline void Modify(uint16_t addr);
	template<uint8_t (M65C02Engine::*op)(uint8_t)>
	__forceinline void ModifyAcc();

	__forceinline void Branch(bool taken);
	__forceinline void Jump(uint16_t addr);
	__forceinline void BranchOnBit(uint8_t opCode);
	__forceinline void ChangeBit(uint8_t opCode);
	__forceinline void Brk();
	__forceinline void Jsr();
	__forceinline void Rts();
	__forceinline void Rti();
	__forceinline void JmpIndirect();
	__forceinline void JmpIndexedIndirect();

	__forceinline void ExecOpCode(uint8_t opCode);
	void ProcessInterrupt();

public:
	__forceinline M6502State& GetState() { return _state; }
	__forceinline uint64_t GetCycleCount() { return _state.CycleCount; }

	void SetIrqLine(bool active) { _state.IrqLine = active; }

	void Reset();
	void Exec();
};
