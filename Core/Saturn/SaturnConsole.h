#pragma once
#include "pch.h"
#include "BeetleSaturn/Interface/SaturnCore.h"
#include "Saturn/SaturnTypes.h"
#include "Shared/Interfaces/IConsole.h"
#include "Shared/SettingTypes.h"
#include "Utilities/SimpleLock.h"

class Emulator;
class SaturnControlManager;
class SaturnDebugger;

//Sega Saturn. The console itself is emulated by Beetle Saturn (BeetleSaturn folder)
class SaturnConsole final : public IConsole, public ISaturnCoreHost
{
private:
	//Time between the moments when the drive is opened and closed, when the disc is changed
	static constexpr uint32_t OpenDriveFrames = 120;

	Emulator* _emu = nullptr;

	unique_ptr<SaturnCore> _core;
	unique_ptr<SaturnControlManager> _controlManager;

	uint32_t _frameCount = 0;
	uint32_t* _frameBuffer = nullptr;
	FrameInfo _frameSize = {}; //Size in the buffer
	FrameInfo _pictureSize = {}; //Without the scale of the high resolution modes

	//The instructions that the processors are going to run (only up to date when the debugger needs them)
	SaturnInstruction _instructions[3] = {};
	bool _instructionHooks[3] = {};

	//Contents of the save files. Their name is the one of the first disc, whichever disc was opened.
	string _saveName;
	vector<uint8_t> _savedBackupRam;
	vector<uint8_t> _savedCartBackupRam;
	uint32_t _saveDelay = 0;

	//Disc that goes into the drive when the counter reaches 0
	string _nextDisc;
	uint32_t _openDriveCounter = 0;

	//The interface's thread asks for another disc, and shows the current one
	SimpleLock _discLock;
	string _romPath;
	string _requestedDisc;
	bool _hasDiscRequest = false;
	string _currentDisc;

	void LogDiscInfo(VirtualFile& romFile, const SaturnDiscInfo& info);
	void InitSettings(SaturnSettings& settings);
	void RegisterMemory();
	void RegisterMemory(SaturnMemoryId id, MemoryType type);

	bool NeedInstructionHooks(CpuType cpuType);
	void UpdateSettings();
	void UpdateFrameBuffer(const SaturnFrame& frame);
	void UpdateCheats();
	void ProcessDiscChange();
	void UpdateCurrentDisc();
	void ProcessDebuggerEndOfFrame();
	SaturnDebugger* GetDebugger(SaturnCpuId cpu);

public:
	static constexpr uint32_t ClocksPerDot = 244; //Of the 320-pixel modes

	static vector<string> GetSupportedExtensions() { return { ".cue", ".ccd", ".chd", ".m3u", ".toc" }; }
	static vector<string> GetSupportedSignatures() { return {}; }

	SaturnConsole(Emulator* emu);
	virtual ~SaturnConsole();

	Emulator* GetEmulator() { return _emu; }
	SaturnCore* GetCore() { return _core.get(); }

	static MemoryType GetMemoryType(SaturnMemoryId id);
	static SaturnMemoryId GetMemoryId(MemoryType type);
	static SaturnCpuId GetCpuId(CpuType type);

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
	string GetHash(HashType hashType) override;

	uint64_t GetMasterClock() override;
	uint32_t GetMasterClockRate() override;

	AudioTrackInfo GetAudioTrackInfo() override;
	void ProcessAudioPlayerAction(AudioPlayerActionParams p) override;

	//Discs of the game (files), the one that is in the drive, and the one that the user wants to put in it.
	//These functions can be used by any thread, without stopping the emulation.
	vector<string> GetDiscList();
	string GetCurrentDisc();
	void ChangeDisc(string path);

	AddressInfo GetAbsoluteAddress(uint32_t relAddress, CpuType cpuType);
	AddressInfo GetAbsoluteAddress(AddressInfo& relAddress) override;
	AddressInfo GetRelativeAddress(AddressInfo& absAddress, CpuType cpuType) override;

	//Addresses that a processor uses
	uint8_t DebugRead(uint32_t addr, CpuType cpuType);
	void DebugWrite(uint32_t addr, CpuType cpuType, uint8_t value);

	//Offsets in a memory
	uint8_t ReadMemory(MemoryType type, uint32_t offset);
	void WriteMemory(MemoryType type, uint32_t offset, uint8_t value);

	SaturnSh2State GetSh2State(CpuType cpuType);
	void SetSh2State(CpuType cpuType, SaturnSh2State& state);
	SaturnM68kState GetM68kState();
	void SetM68kState(SaturnM68kState& state);
	void SetProgramCounter(CpuType cpuType, uint32_t addr);
	const SaturnInstruction& GetInstruction(CpuType cpuType) { return _instructions[(int)GetCpuId(cpuType)]; }
	void UpdateInstructions();

	SaturnState GetState();
	void GetConsoleState(BaseState& state, ConsoleType consoleType) override;

	void ProcessNotification(ConsoleNotificationType type, void* parameter) override;

	void Serialize(Serializer& s) override;

	//Called by the engine
	void ProcessMemoryMoved() override;
	void ProcessLogMessage(bool isError, const char* message) override;
	void ProcessInstruction(SaturnCpuId cpu, uint32_t pc, uint16_t opCode) override;
	void ProcessInterrupt(SaturnCpuId cpu, uint32_t returnAddress, uint32_t address) override;
	void ProcessRead(SaturnCpuId cpu, uint32_t addr, uint32_t& value, uint8_t size, bool isDma) override;
	void ProcessWrite(SaturnCpuId cpu, uint32_t addr, uint32_t& value, uint8_t size, bool isDma) override;
};
