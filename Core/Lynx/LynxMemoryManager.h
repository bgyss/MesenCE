#pragma once
#include "pch.h"
#include "Lynx/LynxTypes.h"
#include "Shared/CheatManager.h"
#include "Shared/Emulator.h"
#include "Shared/MemoryOperationType.h"
#include "Utilities/ISerializable.h"

class LynxCart;
class LynxConsole;
class LynxCpu;
class LynxMikey;
class LynxSuzy;

// The CPU's address space is 64 KB of RAM. The registers and the boot ROM hide its last KB, unless the game disables them.
// Also keeps track of the time: the other chips run after each instruction of the CPU.
class LynxMemoryManager final : public ISerializable
{
public:
	static constexpr uint32_t WorkRamSize = 0x10000;

private:
	static constexpr uint16_t SuzyStart = 0xFC00;
	static constexpr uint16_t MikeyStart = 0xFD00;
	static constexpr uint16_t BootRomStart = 0xFE00;
	static constexpr uint16_t MapCtlAddress = 0xFFF9;

	enum class Area : uint8_t
	{
		Ram,
		Suzy,
		Mikey,
		BootRom,
		MapCtl
	};

	Emulator* _emu = nullptr;
	LynxConsole* _console = nullptr;
	CheatManager* _cheatManager = nullptr;
	LynxCpu* _cpu = nullptr;
	LynxCpuState* _cpuState = nullptr;
	LynxSuzy* _suzy = nullptr;
	LynxMikey* _mikey = nullptr;
	LynxCart* _cart = nullptr;

	LynxMemoryManagerState _state = {};
	uint8_t* _workRam = nullptr;
	uint8_t* _bootRom = nullptr;
	bool _hasDefaultBootRom = false;

	uint64_t _masterClock = 0;
	uint32_t _clocks = 0; //Since the last time the other chips were run
	uint32_t _mikeyClocks = 0; //Mikey may already have processed some of them
	uint32_t _displayDmaClocks = 0;

	//The CPU's accesses take 5 clocks, or 4 when it reads consecutive bytes of the program in the same 16-byte block
	bool _isPageOpen = false;
	bool _isFetchFast = false;

	Area GetArea(uint16_t addr);

	__forceinline void AddFetchCycle(uint16_t addr)
	{
		//While an interrupt is requested, this is only possible every other time
		_isFetchFast = _isPageOpen && !(_isFetchFast && _cpuState->IrqLine);
		_clocks += _isFetchFast ? 4 : 5;
		_isPageOpen = (addr & 0x0F) != 0x0F && !(_state.MapCtl & 0x80);
	}

	template<MemoryOperationType type>
	__forceinline void AddCycle(uint16_t addr)
	{
		if constexpr(type == MemoryOperationType::ExecOpCode || type == MemoryOperationType::ExecOperand) {
			AddFetchCycle(addr);
		} else {
			_clocks += 5;
			_isPageOpen = false;
		}
	}

	void SyncMikey();
	uint8_t ReadHighMemory(uint16_t addr, MemoryOperationType type);
	void WriteHighMemory(uint16_t addr, uint8_t value);

public:
	LynxMemoryManager(Emulator* emu, LynxConsole* console, uint8_t* workRam, uint8_t* bootRom, bool hasDefaultBootRom);

	void Init(LynxCpu* cpu, LynxSuzy* suzy, LynxMikey* mikey, LynxCart* cart);

	template<MemoryOperationType type>
	__forceinline uint8_t Read(uint16_t addr)
	{
		AddCycle<type>(addr);
		if constexpr(type == MemoryOperationType::DummyRead) {
			//The CPU doesn't use the bus during these cycles
			return 0;
		} else {
			uint8_t value = addr < SuzyStart ? _workRam[addr] : ReadHighMemory(addr, type);
			if(_cheatManager->HasCheats<CpuType::Lynx>()) {
				_cheatManager->ApplyCheat<CpuType::Lynx>(addr, value);
			}
			_emu->ProcessMemoryRead<CpuType::Lynx>(addr, value, type);
			return value;
		}
	}

	template<MemoryOperationType type>
	__forceinline void Write(uint16_t addr, uint8_t value)
	{
		AddCycle<type>(addr);
		if(_emu->ProcessMemoryWrite<CpuType::Lynx>(addr, value, type)) {
			if(addr < SuzyStart) {
				_workRam[addr] = value;
			} else {
				WriteHighMemory(addr, value);
			}
		}
	}

	//The CPU also reads the next byte during the instructions that have no operand
	void IgnoreNextByte(uint16_t addr) { AddFetchCycle(addr); }

	void CloseMemoryPage() { _isPageOpen = false; }
	void ProcessHaltedCpu() { _clocks += 8; }

	//The CPU has to wait while the memory is refreshed
	void AddRefresh(uint32_t clocks)
	{
		_clocks += clocks;
		_isPageOpen = false;
	}

	//The display reads the memory, which delays the CPU or the sprites
	void AddDisplayDma(uint32_t clocks)
	{
		_displayDmaClocks += clocks;
		_isPageOpen = false;
	}

	void RunChips();

	uint64_t GetMasterClock() { return _masterClock + _clocks; }

	//Clocks used by the current instruction, which Mikey doesn't know about yet
	uint32_t GetUnprocessedClocks() { return _clocks > _mikeyClocks ? (_clocks - _mikeyClocks) : 0; }

	uint8_t DebugRead(uint16_t addr);
	void DebugWrite(uint16_t addr, uint8_t value);
	bool IsRegister(uint16_t addr);

	void SetMapCtl(uint8_t value) { _state.MapCtl = value; }
	LynxMemoryManagerState& GetState() { return _state; }

	AddressInfo GetAbsoluteAddress(uint16_t addr);
	int32_t GetRelativeAddress(AddressInfo& absAddress);

	void Serialize(Serializer& s) override;
};
