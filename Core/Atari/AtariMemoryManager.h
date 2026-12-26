#pragma once
#include "pch.h"
#include "Atari/AtariCpu.h"
#include "Atari/AtariTypes.h"
#include "Debugger/DebugTypes.h"
#include "Shared/CheatManager.h"
#include "Shared/Emulator.h"
#include "Shared/MemoryOperationType.h"
#include "Utilities/ISerializable.h"

class AtariConsole;

// Common part of the Atari consoles' memory managers: the CPU's side. Each console decides what is
// connected to the bus, and runs its other chips for each cycle of the CPU.
class AtariMemoryManager : public ISerializable
{
protected:
	Emulator* _emu = nullptr;
	AtariConsole* _console = nullptr;
	CheatManager* _cheatManager = nullptr;
	AtariCpu* _cpu = nullptr;
	AtariCpuState* _cpuState = nullptr;
	uint8_t _openBus = 0;

	//Runs the other chips for 1 CPU cycle, up to the moment when the CPU accesses the bus
	virtual void ExecCpuCycle(uint16_t addr) = 0;

	//Same as ExecCpuCycle, for as many cycles as the CPU has to wait before it can read
	virtual void ExecReadCycles(uint16_t addr) = 0;

	virtual uint8_t ReadBus(uint16_t addr) = 0;
	virtual void WriteBus(uint16_t addr, uint8_t value) = 0;

	//Address used by cheats and frozen bytes for a byte that can be accessed through several addresses
	virtual uint16_t GetUniqueAddress(uint16_t addr) { return addr; }

public:
	AtariMemoryManager(Emulator* emu, AtariConsole* console, AtariCpu* cpu);
	virtual ~AtariMemoryManager() {}

	template<MemoryOperationType type>
	__forceinline uint8_t Read(uint16_t addr)
	{
		ExecReadCycles(addr);

		uint8_t value = ReadBus(addr);
		if(_cheatManager->HasCheats<CpuType::Atari>()) {
			_cheatManager->ApplyCheat<CpuType::Atari>(GetUniqueAddress(addr), value);
		}
		_openBus = value;
		_emu->ProcessMemoryRead<CpuType::Atari>(addr, value, type);
		return value;
	}

	template<MemoryOperationType type>
	__forceinline void Write(uint16_t addr, uint8_t value)
	{
		//The CPU's writes can't be delayed
		ExecCpuCycle(addr);
		_openBus = value;
		if(_emu->ProcessMemoryWrite<CpuType::Atari>(addr, value, type)) {
			WriteBus(addr, value);
		}
	}

	virtual uint8_t DebugRead(uint16_t addr) = 0;
	virtual void DebugWrite(uint16_t addr, uint8_t value) = 0;

	//Whether the address belongs to one of the console's chips (used by the event viewer)
	virtual bool IsRegister(uint16_t addr) = 0;

	virtual AddressInfo GetAbsoluteAddress(uint16_t addr) = 0;
	virtual int32_t GetRelativeAddress(AddressInfo& absAddress) = 0;
};
