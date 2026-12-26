#if (defined(DUMMYCPU) && !defined(__DUMMYLynxCpu__H)) || (!defined(DUMMYCPU) && !defined(__LynxCpu__H))
	#ifdef DUMMYCPU
		#define __DUMMYLynxCpu__H
	#else
		#define __LynxCpu__H
	#endif

	#include "pch.h"
	#include "Lynx/LynxTypes.h"
	#include "Shared/MemoryOperationType.h"
	#include "Shared/MemoryType.h"
	#include "Shared/Processors/M65C02/M65C02Engine.h"
	#include "Utilities/ISerializable.h"

class Emulator;
class LynxMemoryManager;

// The 65C02 inside Mikey
class LynxCpu final : public M65C02Engine<LynxCpu>, public ISerializable
{
	friend class M65C02Engine<LynxCpu>;

private:
	Emulator* _emu = nullptr;
	LynxMemoryManager* _memoryManager = nullptr;

	// M65C02Engine host interface
	template<MemoryOperationType type>
	__forceinline uint8_t BusRead(uint16_t addr);
	template<MemoryOperationType type>
	__forceinline void BusWrite(uint16_t addr, uint8_t value);
	__forceinline void BusIgnoreNextByte(uint16_t addr);
	__forceinline void OnInstruction();
	__forceinline void OnInterrupt(uint16_t originalPc, uint16_t handlerPc);
	__forceinline void OnJump();

public:
	void Init(Emulator* emu, LynxMemoryManager* memoryManager);

	//While Suzy uses the bus, the CPU sleeps until it's done, or until an interrupt occurs
	void SetHalted(bool halted) { _state.Stopped = halted; }
	bool IsHalted() { return _state.Stopped; }
	bool IsIrqLineActive() { return _state.IrqLine; }

	//Runs one instruction, then the other chips for the same time
	void Exec();

	void Serialize(Serializer& s) override;

	#ifdef DUMMYCPU
private:
	uint32_t _memOpCounter = 0;
	MemoryOperationInfo _memOperations[20] = {};

public:
	void SetDummyState(LynxCpuState& state);
	uint32_t GetOperationCount();
	void LogMemoryOperation(uint32_t addr, uint8_t value, MemoryOperationType type);
	MemoryOperationInfo GetOperationInfo(uint32_t index);
	#endif
};
#endif
