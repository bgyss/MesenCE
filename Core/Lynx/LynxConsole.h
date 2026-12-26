#pragma once
#include "pch.h"
#include "Lynx/LynxGameInfo.h"
#include "Lynx/LynxTypes.h"
#include "Shared/Interfaces/IConsole.h"
#include "Shared/SettingTypes.h"

class Emulator;
class VirtualFile;
class LynxApu;
class LynxCart;
class LynxControlManager;
class LynxCpu;
class LynxMemoryManager;
class LynxMikey;
class LynxSuzy;

class LynxConsole final : public IConsole
{
private:
	//A frame can't be longer than this, even if the game stops the display
	static constexpr uint32_t MaxFrameLength = 450000;

	Emulator* _emu = nullptr;

	unique_ptr<LynxCpu> _cpu;
	unique_ptr<LynxSuzy> _suzy;
	unique_ptr<LynxMikey> _mikey;
	unique_ptr<LynxApu> _apu;
	unique_ptr<LynxCart> _cart;
	unique_ptr<LynxMemoryManager> _memoryManager;
	unique_ptr<LynxControlManager> _controlManager;

	LynxGameInfo _gameInfo = {};
	uint8_t* _workRam = nullptr;
	uint8_t* _bootRom = nullptr;

	void InitMikeyRegisters();
	void StartHomebrew(vector<uint8_t>& program);
	vector<uint8_t> LoadFirstProgram(vector<uint8_t>& data);

public:
	static vector<string> GetSupportedExtensions() { return { ".lnx", ".lyx", ".o" }; }
	static vector<string> GetSupportedSignatures() { return { "LYNX", "LNX2" }; }

	LynxConsole(Emulator* emu);
	virtual ~LynxConsole();

	Emulator* GetEmulator() { return _emu; }
	LynxCpu* GetCpu() { return _cpu.get(); }
	LynxSuzy* GetSuzy() { return _suzy.get(); }
	LynxMikey* GetMikey() { return _mikey.get(); }
	LynxCart* GetCart() { return _cart.get(); }
	LynxMemoryManager* GetMemoryManager() { return _memoryManager.get(); }

	LynxRotation GetRotation() { return _gameInfo.Rotation; }

	LoadRomResult LoadRom(VirtualFile& romFile) override;

	void Reset() override;
	void RunFrame() override;

	//Called when the default boot ROM reaches the parts that are done by the emulator
	void ProcessBootRomCall(uint16_t addr);

	//Called by Mikey when a picture is complete
	void ProcessEndOfFrame(uint16_t* frameBuffer, uint32_t& frameCount);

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
	void GetScreenRotationOverride(uint32_t& rotation) override;

	uint64_t GetMasterClock() override;
	uint32_t GetMasterClockRate() override;

	AudioTrackInfo GetAudioTrackInfo() override;
	void ProcessAudioPlayerAction(AudioPlayerActionParams p) override;

	AddressInfo GetAbsoluteAddress(uint32_t relAddress);
	AddressInfo GetAbsoluteAddress(AddressInfo& relAddress) override;
	AddressInfo GetRelativeAddress(AddressInfo& absAddress, CpuType cpuType) override;

	LynxState GetState();
	void GetConsoleState(BaseState& state, ConsoleType consoleType) override;

	void Serialize(Serializer& s) override;
};
