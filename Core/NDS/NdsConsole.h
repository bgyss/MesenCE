#pragma once
#include "pch.h"
#include "MelonDS/Interface/NdsCore.h"
#include "NDS/NdsTypes.h"
#include "Shared/Interfaces/IConsole.h"
#include "Shared/SettingTypes.h"

class Emulator;
class NdsControlManager;
class NdsDebugger;

//Nintendo DS. The console itself is emulated by melonDS (MelonDS folder)
class NdsConsole final : public IConsole, public INdsCoreHost
{
private:
	Emulator* _emu = nullptr;

	unique_ptr<NdsCore> _core;
	unique_ptr<NdsControlManager> _controlManager;

	uint32_t _frameCount = 0;
	uint32_t* _frameBuffer = nullptr;
	FrameInfo _frameSize = {};

	vector<int16_t> _audioBuffer;
	vector<uint8_t> _stateData;

	//The instructions that the ARM9 and the ARM7 are going to run (only up to date when the debugger needs them)
	NdsInstruction _instructions[2] = {};
	bool _instructionHooks[2] = {};

	bool _threaded3D = false;
	bool _powerOffMessageShown = false;
	uint32_t _saveDelay = 0;

	static bool IsEncrypted(vector<uint8_t>& romData);
	void LogRomInfo(vector<uint8_t>& romData, VirtualFile& romFile);
	void InitUserSettings(NdsUserSettings& settings);
	void RegisterMemory(NdsMemoryId id, MemoryType type);

	bool NeedInstructionHooks(CpuType cpuType);
	void UpdateSettings();
	void UpdateFrameBuffer();
	void UpdateCheats();
	void ProcessDebuggerEndOfFrame();
	NdsDebugger* GetDebugger(NdsCpuId cpu);

public:
	static constexpr uint32_t ScanlineCount = 263;
	static constexpr uint32_t ClocksPerDot = 6;
	static constexpr uint32_t ClocksPerLine = NdsCore::ClocksPerFrame / ScanlineCount;

	static vector<string> GetSupportedExtensions() { return { ".nds", ".srl", ".dsi", ".ids" }; }
	static vector<string> GetSupportedSignatures() { return {}; }

	NdsConsole(Emulator* emu);
	virtual ~NdsConsole();

	Emulator* GetEmulator() { return _emu; }
	NdsCore* GetCore() { return _core.get(); }

	static MemoryType GetMemoryType(NdsMemoryId id);
	static NdsMemoryId GetMemoryId(MemoryType type);
	static NdsCpuId GetCpuId(CpuType type) { return type == CpuType::NdsArm7 ? NdsCpuId::Arm7 : NdsCpuId::Arm9; }

	//The ARM9's BIOS is at $FFFF0000. The debugger's tools only support 28-bit addresses: it is shown at $0FFF0000, which is unused.
	static uint32_t ToDebuggerAddress(uint32_t addr) { return addr >= 0xFFFF0000 ? (addr & 0x0FFFFFFF) : addr; }
	static uint32_t FromDebuggerAddress(uint32_t addr) { return (addr & 0xFFFF0000) == 0x0FFF0000 ? (addr | 0xF0000000) : addr; }

	LoadRomResult LoadRom(VirtualFile& romFile) override;

	void Reset() override;
	void RunFrame() override;

	void SaveBattery() override;

	BaseControlManager* GetControlManager() override;
	ConsoleRegion GetRegion() override;
	ConsoleType GetConsoleType() override;
	vector<CpuType> GetCpuTypes() override;
	RomFormat GetRomFormat() override;
	double GetFps() override;
	PpuFrameInfo GetPpuFrame() override;
	uint32_t GetFrameCount() override;
	BaseVideoFilter* GetVideoFilter(bool getDefaultFilter) override;

	uint64_t GetMasterClock() override;
	uint32_t GetMasterClockRate() override;

	AudioTrackInfo GetAudioTrackInfo() override;
	void ProcessAudioPlayerAction(AudioPlayerActionParams p) override;

	AddressInfo GetAbsoluteAddress(uint32_t relAddress, CpuType cpuType);
	AddressInfo GetAbsoluteAddress(AddressInfo& relAddress) override;
	AddressInfo GetRelativeAddress(AddressInfo& absAddress, CpuType cpuType) override;

	uint8_t DebugRead(uint32_t addr, CpuType cpuType);
	void DebugWrite(MemoryType type, uint32_t offset, uint8_t value);

	NdsCpuState GetCpuState(CpuType cpuType);
	void SetCpuState(CpuType cpuType, NdsCpuState& state);
	void SetProgramCounter(CpuType cpuType, uint32_t addr, bool thumb);
	const NdsInstruction& GetInstruction(CpuType cpuType) { return _instructions[(int)GetCpuId(cpuType)]; }
	void UpdateInstructions();

	//Number of clocks since the start of the line
	uint32_t GetLineClock() { return (uint32_t)(_core->GetClock() % ClocksPerLine); }

	NdsState GetState();
	void GetConsoleState(BaseState& state, ConsoleType consoleType) override;

	void ProcessNotification(ConsoleNotificationType type, void* parameter) override;

	void Serialize(Serializer& s) override;

	//Called by the engine
	void ProcessInstruction(NdsCpuId cpu, const NdsInstruction& instruction) override;
	void ProcessInterrupt(NdsCpuId cpu, uint32_t returnAddress, uint32_t address) override;
	void ProcessRead(NdsCpuId cpu, uint32_t addr, uint32_t& value, uint8_t size, bool isDma) override;
	void ProcessWrite(NdsCpuId cpu, uint32_t addr, uint32_t& value, uint8_t size, bool isDma) override;
	void ProcessLogMessage(const char* message) override;
};
