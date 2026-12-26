#if (defined(DUMMYCPU) && !defined(__DUMMYAtariCpu__H)) || (!defined(DUMMYCPU) && !defined(__AtariCpu__H))
	#ifdef DUMMYCPU
		#define __DUMMYAtariCpu__H
	#else
		#define __AtariCpu__H
	#endif

	#include "pch.h"
	#include "Atari/AtariTypes.h"
	#include "Shared/MemoryOperationType.h"
	#include "Shared/MemoryType.h"
	#include "Shared/Processors/M6502/M6502Engine.h"
	#include "Utilities/ISerializable.h"

class Emulator;
class AtariMemoryManager;

// Atari 2600 (6507), 5200 and 7800 (6502C): the shared NMOS 6502 plus the host interface
// (memory manager, debugger hooks).
class AtariCpu final : public M6502Engine<AtariCpu>, public ISerializable
{
	friend class M6502Engine<AtariCpu>;

private:
	Emulator* _emu = nullptr;
	AtariMemoryManager* _memoryManager = nullptr;

	// M6502Engine host interface
	template<MemoryOperationType type>
	__forceinline uint8_t BusRead(uint16_t addr);
	template<MemoryOperationType type>
	__forceinline void BusWrite(uint16_t addr, uint8_t value);
	__forceinline void OnInstruction();
	__forceinline void OnInterrupt(uint16_t originalPc, uint16_t handlerPc, bool nmi);

public:
	void Init(Emulator* emu, AtariMemoryManager* memoryManager);

	void Serialize(Serializer& s) override;

	#ifdef DUMMYCPU
private:
	uint32_t _memOpCounter = 0;
	MemoryOperationInfo _memOperations[20] = {};

public:
	void SetDummyState(AtariCpuState& state);
	uint32_t GetOperationCount();
	void LogMemoryOperation(uint32_t addr, uint8_t value, MemoryOperationType type);
	MemoryOperationInfo GetOperationInfo(uint32_t index);
	#endif
};
#endif
