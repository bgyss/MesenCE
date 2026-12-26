#pragma once
#include <atomic>
#include <cstring>
#include "NDS.h"
#include "NDSCart.h"
#include "GPU.h"
#include "SPI.h"
#include "RTC.h"
#include "AREngine.h"
#include "NdsCore.h"

//The moment when a save state was made
enum class NdsStatePosition : uint32_t
{
	BetweenFrames,
	BeforeArm9Instruction,
	BeforeArm7Instruction
};

//Given to melonDS as its "userdata": the functions in NdsPlatform.cpp receive it
struct NdsPlatformContext
{
	INdsCoreHost* Host = nullptr;
	bool PoweredOff = false;
	bool SaveMemoryWritten = false;
	bool BlowInMicrophone = false;
	uint32_t MicrophoneNoise = 1;
};

//melonDS's console, with access to what the debugger needs
class NdsEngine final : public melonDS::NDS
{
private:
	using u8 = melonDS::u8;
	using u16 = melonDS::u16;
	using u32 = melonDS::u32;
	using u64 = melonDS::u64;

	struct FrozenTcmByte
	{
		uint8_t* Target;
		uint8_t Value;
	};

	INdsCoreHost* _host;

	//The memory accesses need more than what melonDS does (debugger, frozen memory)
	bool _filterReads = false;
	bool _filterWrites = false;

	bool _hookInstructions[2] = {};
	bool _hookAccesses = false;
	bool _hookModeChanged = false;

	//melonDS's functions can't continue a frame after the debugger loads another state: they are left with this exception
	struct FrameAborted
	{
	};

	bool _frameRunning = false;
	bool _abortFrame = false;
	NdsStatePosition _position = NdsStatePosition::BetweenFrames;

	//The first instruction after loading a state was already given to the host when the state was saved
	NdsStatePosition _skippedInstruction = NdsStatePosition::BetweenFrames;

	//One byte for each byte of memory (1 = frozen)
	std::vector<uint8_t> _frozen[(int)NdsMemoryId::Count];
	uint32_t _frozenCount = 0; //Except in the TCMs

	//The accesses to the TCMs can't be filtered: the frozen bytes are written again after each instruction
	std::vector<FrozenTcmByte> _frozenTcm;

	static constexpr u32 MainRamMask = 0x3FFFFF;

	__attribute__((always_inline)) static bool IsMainRam(u32 addr) { return (addr & 0xFF000000) == 0x02000000; }

	//The DS's BIOS can't be read by its own functions after $1204 when it's before that address. The division function of the
	//replacement BIOS is on both sides: it would never end.
	bool IsOwnBiosAccess(u32 addr) { return addr < 0x4000 && ARM7.R[15] < 0x4000; }

	//Accesses that aren't made by the instructions of the processor
	bool IsDmaAccess(int cpu)
	{
		if(cpu == 0) {
			return (CPUStop & melonDS::CPUStop_DMA9) != 0;
		} else {
			//The sound circuit reads the memory while the events are processed, when the processors are already up to date
			return (CPUStop & melonDS::CPUStop_DMA7) != 0 || SysTimestamp >= ARM7Target;
		}
	}

	template<typename T> T BaseRead(int cpu, u32 addr)
	{
		if constexpr(sizeof(T) == 1) {
			return cpu ? NDS::ARM7Read8(addr) : NDS::ARM9Read8(addr);
		} else if constexpr(sizeof(T) == 2) {
			return cpu ? NDS::ARM7Read16(addr) : NDS::ARM9Read16(addr);
		} else {
			if(cpu && IsOwnBiosAccess(addr)) {
				return *(u32*)&ARM7BIOS[addr & 0x3FFC];
			}
			return cpu ? NDS::ARM7Read32(addr) : NDS::ARM9Read32(addr);
		}
	}

	template<typename T> void BaseWrite(int cpu, u32 addr, T value)
	{
		if constexpr(sizeof(T) == 1) {
			cpu ? NDS::ARM7Write8(addr, value) : NDS::ARM9Write8(addr, value);
		} else if constexpr(sizeof(T) == 2) {
			cpu ? NDS::ARM7Write16(addr, value) : NDS::ARM9Write16(addr, value);
		} else {
			cpu ? NDS::ARM7Write32(addr, value) : NDS::ARM9Write32(addr, value);
		}
	}

	template<typename T> __attribute__((noinline)) T FilteredRead(int cpu, u32 addr)
	{
		T result;
		if(IsMainRam(addr)) {
			memcpy(&result, MainRAM + (addr & (MainRamMask & ~(u32)(sizeof(T) - 1))), sizeof(T));
		} else {
			result = BaseRead<T>(cpu, addr);
		}

		melonDS::ARM& arm = cpu ? (melonDS::ARM&)ARM7 : (melonDS::ARM&)ARM9;
		bool isDma = IsDmaAccess(cpu);
		if(!isDma && sizeof(T) > 1 && arm.R[15] - addr <= 4) {
			//The processor loads its next instructions
			return result;
		}

		uint32_t value = result;
		_host->ProcessRead((NdsCpuId)cpu, addr & ~(u32)(sizeof(T) - 1), value, sizeof(T), isDma);
		return (T)value;
	}

	template<typename T> __attribute__((noinline)) void FilteredWrite(int cpu, u32 addr, T newValue)
	{
		addr &= ~(u32)(sizeof(T) - 1);

		uint32_t value = newValue;
		if(_hookAccesses) {
			_host->ProcessWrite((NdsCpuId)cpu, addr, value, sizeof(T), IsDmaAccess(cpu));
		}

		if(_frozenCount > 0) {
			NdsAddress target = GetAbsoluteAddress(cpu, addr);
			if(target.Offset >= 0 && !_frozen[(int)target.Memory].empty()) {
				const uint8_t* frozen = &_frozen[(int)target.Memory][target.Offset];
				T flags;
				memcpy(&flags, frozen, sizeof(T));
				if(flags) {
					uint32_t size;
					uint8_t* memory = GetMemoryPointer(target.Memory, size) + target.Offset;
					uint8_t previous[sizeof(T)];
					memcpy(previous, memory, sizeof(T));
					BaseWrite<T>(cpu, addr, (T)value);
					for(size_t i = 0; i < sizeof(T); i++) {
						if(frozen[i]) {
							memory[i] = previous[i];
						}
					}
					return;
				}
			}
		}

		BaseWrite<T>(cpu, addr, (T)value);
	}

	void UpdateFilters()
	{
		_filterReads = _hookAccesses;
		_filterWrites = _hookAccesses || _frozenCount > 0;
		_hookModeChanged = true;
	}

	static NdsStatePosition GetPosition(NdsCpuId cpu) { return cpu == NdsCpuId::Arm7 ? NdsStatePosition::BeforeArm7Instruction : NdsStatePosition::BeforeArm9Instruction; }
	bool IsSecondHalf(NdsCpuId cpu, uint32_t addr, uint32_t opCode);
	void ProcessInstructionHook(int cpu);

	void ApplyHookMode()
	{
		//melonDS calls the functions in NdsGdbStub.cpp before each instruction only in this mode, it's slower
		_hookModeChanged = false;
		if(_hookInstructions[0] || _hookInstructions[1] || !_frozenTcm.empty()) {
			SetGdbArgs(melonDS::GDBArgs());
		} else {
			SetGdbArgs(std::nullopt);
		}
	}

public:
	//Some variables of melonDS have no start value (e.g. the brightness of the screens: they could stay white).
	//Filling the memory of a new console with zeros gives them one.
	static void* operator new(size_t size);
	static void operator delete(void* memory);

	NdsEngine(melonDS::NDSArgs&& args, NdsPlatformContext* context) : melonDS::NDS(std::move(args), context), _host(context->Host)
	{
	}

	u8 ARM9Read8(u32 addr) override
	{
		if(_filterReads) {
			return FilteredRead<u8>(0, addr);
		}
		return IsMainRam(addr) ? MainRAM[addr & MainRamMask] : NDS::ARM9Read8(addr);
	}

	u16 ARM9Read16(u32 addr) override
	{
		if(_filterReads) {
			return FilteredRead<u16>(0, addr);
		}
		return IsMainRam(addr) ? *(u16*)&MainRAM[addr & (MainRamMask & ~1)] : NDS::ARM9Read16(addr);
	}

	u32 ARM9Read32(u32 addr) override
	{
		if(_filterReads) {
			return FilteredRead<u32>(0, addr);
		}
		return IsMainRam(addr) ? *(u32*)&MainRAM[addr & (MainRamMask & ~3)] : NDS::ARM9Read32(addr);
	}

	void ARM9Write8(u32 addr, u8 val) override
	{
		if(_filterWrites) {
			FilteredWrite<u8>(0, addr, val);
		} else if(IsMainRam(addr)) {
			MainRAM[addr & MainRamMask] = val;
		} else {
			NDS::ARM9Write8(addr, val);
		}
	}

	void ARM9Write16(u32 addr, u16 val) override
	{
		if(_filterWrites) {
			FilteredWrite<u16>(0, addr, val);
		} else if(IsMainRam(addr)) {
			*(u16*)&MainRAM[addr & (MainRamMask & ~1)] = val;
		} else {
			NDS::ARM9Write16(addr, val);
		}
	}

	void ARM9Write32(u32 addr, u32 val) override
	{
		if(_filterWrites) {
			FilteredWrite<u32>(0, addr, val);
		} else if(IsMainRam(addr)) {
			*(u32*)&MainRAM[addr & (MainRamMask & ~3)] = val;
		} else {
			NDS::ARM9Write32(addr, val);
		}
	}

	u8 ARM7Read8(u32 addr) override
	{
		if(_filterReads) {
			return FilteredRead<u8>(1, addr);
		}
		return IsMainRam(addr) ? MainRAM[addr & MainRamMask] : NDS::ARM7Read8(addr);
	}

	u16 ARM7Read16(u32 addr) override
	{
		if(_filterReads) {
			return FilteredRead<u16>(1, addr);
		} else if((addr & 0xFF800000) == 0x03800000) {
			//Most of the ARM7's code is there
			return *(u16*)&ARM7WRAM[addr & 0xFFFE];
		}
		return IsMainRam(addr) ? *(u16*)&MainRAM[addr & (MainRamMask & ~1)] : NDS::ARM7Read16(addr);
	}

	u32 ARM7Read32(u32 addr) override
	{
		if(_filterReads) {
			return FilteredRead<u32>(1, addr);
		} else if((addr & 0xFF800000) == 0x03800000) {
			return *(u32*)&ARM7WRAM[addr & 0xFFFC];
		} else if(IsMainRam(addr)) {
			return *(u32*)&MainRAM[addr & (MainRamMask & ~3)];
		}
		return IsOwnBiosAccess(addr) ? *(u32*)&ARM7BIOS[addr & 0x3FFC] : NDS::ARM7Read32(addr);
	}

	void ARM7Write8(u32 addr, u8 val) override
	{
		if(_filterWrites) {
			FilteredWrite<u8>(1, addr, val);
		} else if(IsMainRam(addr)) {
			MainRAM[addr & MainRamMask] = val;
		} else {
			NDS::ARM7Write8(addr, val);
		}
	}

	void ARM7Write16(u32 addr, u16 val) override
	{
		if(_filterWrites) {
			FilteredWrite<u16>(1, addr, val);
		} else if(IsMainRam(addr)) {
			*(u16*)&MainRAM[addr & (MainRamMask & ~1)] = val;
		} else {
			NDS::ARM7Write16(addr, val);
		}
	}

	void ARM7Write32(u32 addr, u32 val) override
	{
		if(_filterWrites) {
			FilteredWrite<u32>(1, addr, val);
		} else if(IsMainRam(addr)) {
			*(u32*)&MainRAM[addr & (MainRamMask & ~3)] = val;
		} else {
			NDS::ARM7Write32(addr, val);
		}
	}

	//Called by melonDS before each instruction, see NdsGdbStub.cpp
	void ProcessInstruction(int cpu)
	{
		for(FrozenTcmByte& entry : _frozenTcm) {
			*entry.Target = entry.Value;
		}
		if(_hookInstructions[cpu]) {
			ProcessInstructionHook(cpu);
		}
	}

	//Returns false when a state was loaded before the frame was complete
	bool RunFrame();
	bool IsFrameAborted() { return _abortFrame; }

	melonDS::ARM& GetCpu(NdsCpuId cpu) { return cpu == NdsCpuId::Arm7 ? (melonDS::ARM&)ARM7 : (melonDS::ARM&)ARM9; }
	NdsInstruction GetNextInstruction(NdsCpuId cpu);

	bool WasInstructionProcessed(NdsCpuId cpu)
	{
		NdsStatePosition position = GetPosition(cpu);
		return _skippedInstruction == position || (_frameRunning && _position == position);
	}

	uint64_t GetCpuClock(NdsCpuId cpu) { return cpu == NdsCpuId::Arm7 ? ARM7Timestamp : ARM9Timestamp; }

	uint64_t GetCurrentClock()
	{
		return std::max<uint64_t>(SysTimestamp, CurCPU ? ARM7Timestamp : (ARM9Timestamp >> ARM9ClockShift));
	}

	uint8_t* GetMemoryPointer(NdsMemoryId id, uint32_t& size);
	NdsAddress GetAbsoluteAddress(int cpu, uint32_t addr);
	int64_t GetRelativeAddress(int cpu, NdsAddress address);

	//Value of a 32-bit register, without the effects that reading it has for the console. Returns false when it can't be read.
	bool PeekRegister(int cpu, uint32_t addr, uint32_t& value);

	void SetHooks(bool arm9Instructions, bool arm7Instructions, bool accesses);
	void SetFrozen(NdsMemoryId id, uint32_t offset, uint32_t count, bool frozen);
	void GetFrozen(NdsMemoryId id, uint32_t offset, uint32_t count, bool* out);
	void DebugWrite(NdsMemoryId id, uint32_t offset, uint8_t value);

	//The values of the frozen bytes in the TCMs changed (save state loaded)
	void RefreshFrozenTcm();

	NdsStatePosition GetStatePosition() { return _position; }
	bool LoadState(uint8_t* data, uint32_t size, NdsStatePosition position);

	//After loading a state: draws again what melonDS has already drawn for the next lines (the 3D picture and the sprites
	//of the next line). It isn't in the state: the first picture would be wrong.
	void DrawNextLines(bool useRenderThread);
};
