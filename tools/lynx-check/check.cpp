// check.cpp - Atari Lynx regression checks (mise run test:lynx)
//
// lynx-check programs DIR EXPECTED [--record]
//   Runs every program and cartridge listed in EXPECTED for 20 frames and compares the checksums of what it
//   showed (picture), stored (RAM) and played (sound) with the ones in the list. They were recorded when
//   MesenCE matched Gearlynx on these programs, see docs/research/atari-verification-findings.md.
//   --record writes a new list from the files in DIR.
//
// lynx-check inputs DIR
//   Buttons, rotated and left-handed consoles, cheats and frozen memory, with DIR/inputs*, and the saved
//   data of the cartridges in DIR.
//
// X.boot is the boot ROM to use with X.lnx.

#include "pch.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <unistd.h>
#define private public
#define protected public
#include "Shared/Emulator.h"
#include "Shared/BaseControlDevice.h"
#include "Lynx/LynxConsole.h"
#undef private
#undef protected
#include "Lynx/Input/LynxController.h"
#include "Lynx/LynxApu.h"
#include "Lynx/LynxControlManager.h"
#include "Lynx/LynxCpu.h"
#include "Lynx/LynxMemoryManager.h"
#include "Lynx/LynxMikey.h"
#include "Lynx/LynxSuzy.h"
#include "Lynx/LynxCart.h"
#include "Debugger/Debugger.h"
#include "Debugger/FrozenAddressManager.h"
#include "Debugger/MemoryDumper.h"
#include "Shared/CheatManager.h"
#include "Shared/EmuSettings.h"
#include "Shared/Interfaces/IInputProvider.h"
#include "Shared/Interfaces/IKeyManager.h"
#include "Shared/KeyManager.h"
#include "Shared/MemoryOperationType.h"
#include "Shared/MessageManager.h"
#include "Utilities/CRC32.h"
#include "Utilities/FolderUtilities.h"
#include "Utilities/HexUtilities.h"
#include "Utilities/VirtualFile.h"

namespace fs = std::filesystem;

static constexpr uint32_t FrameCount = 20;

static vector<char> ReadFile(fs::path path)
{
	std::ifstream file(path, std::ios::binary);
	return vector<char>((std::istreambuf_iterator<char>(file)), {});
}

class TestConsole
{
public:
	Emulator Emu;
	LynxConsole* Console = nullptr;

	TestConsole()
	{
		EmuSettings* settings = Emu.GetSettings();
		settings->SetFlag(EmulationFlags::TestMode);
		settings->SetFlag(EmulationFlags::MaximumSpeed);
		settings->GetPreferences().RewindBufferSize = 0;
		settings->GetPreferences().AutoSaveStateDelay = 0;

		LynxConfig& cfg = GetConfig();
		cfg.RamPowerOnState = RamState::AllZeros;
		cfg.Controller.Type = ControllerType::LynxController;

		Emu.Initialize(false);
		KeyManager::SetSettings(settings);
		Emu._isRunAheadFrame = true; //No video output
	}

	~TestConsole() { Emu.Release(); }

	LynxConfig& GetConfig() { return Emu.GetSettings()->GetLynxConfig(); }

	bool Load(fs::path path)
	{
		fs::path bootRom = fs::path(path).replace_extension(".boot");
		GetConfig().UseBootRom = fs::exists(bootRom);
		if(GetConfig().UseBootRom) {
			fs::copy_file(bootRom, fs::path(FolderUtilities::GetFirmwareFolder()) / "lynxboot.img", fs::copy_options::overwrite_existing);
		}
		if(!Emu.LoadRom(VirtualFile(path.string()), VirtualFile(), false) || Emu.GetConsoleType() != ConsoleType::Lynx) {
			return false;
		}
		Console = (LynxConsole*)Emu.GetConsoleUnsafe();
		return true;
	}
};

struct ProgramResult
{
	uint32_t Rom = 0;
	uint32_t Picture = 0;
	uint32_t Ram = 0;
	uint32_t Sound = 0;

	string ToString() const
	{
		std::ostringstream out;
		for(uint32_t value : { Rom, Picture, Ram, Sound }) {
			out << " " << HexUtilities::ToHex32(value);
		}
		return out.str();
	}
};

template<typename T>
static uint32_t GetChecksum(const vector<T>& data)
{
	return CRC32::GetCRC((uint8_t*)data.data(), data.size() * sizeof(T));
}

static bool RunProgram(fs::path path, ProgramResult& result)
{
	TestConsole test;
	if(!test.Load(path)) {
		return false;
	}
	result.Rom = GetChecksum(ReadFile(path));

	vector<uint16_t> picture;
	vector<uint8_t> ram;
	vector<uint64_t> sound;
	test.Console->_apu->SetOutputObserver([&](uint64_t clock, int16_t left, int16_t right) {
		sound.insert(sound.end(), { clock, (uint64_t)(uint16_t)left, (uint64_t)(uint16_t)right });
	});

	ConsoleMemoryInfo workRam = test.Emu.GetMemory(MemoryType::LynxWorkRam);
	for(uint32_t i = 0; i < FrameCount; i++) {
		test.Console->RunFrame();
		uint16_t* screen = test.Console->GetMikey()->GetScreenBuffer();
		picture.insert(picture.end(), screen, screen + LynxMikey::PixelCount);
		ram.insert(ram.end(), (uint8_t*)workRam.Memory, (uint8_t*)workRam.Memory + workRam.Size);
	}
	result.Picture = GetChecksum(picture);
	result.Ram = GetChecksum(ram);
	result.Sound = GetChecksum(sound);
	return true;
}

static vector<fs::path> GetPrograms(string folder)
{
	vector<fs::path> files;
	for(const fs::directory_entry& entry : fs::directory_iterator(folder)) {
		if((entry.path().extension() == ".o" || entry.path().extension() == ".lnx") && entry.path().stem().string().rfind("inputs", 0) != 0) {
			files.push_back(entry.path());
		}
	}
	std::sort(files.begin(), files.end());
	return files;
}

static int CheckPrograms(string folder, string listFile, bool record)
{
	if(record) {
		vector<fs::path> files = GetPrograms(folder);
		std::ofstream out(listFile);
		out << "# Program (written by gen.py), then the checksums (CRC32) of the file and of the pictures, the RAM and the sound of " << FrameCount << " frames\n";
		for(const fs::path& path : files) {
			ProgramResult result;
			if(!RunProgram(path, result)) {
				std::cerr << "could not load " << path << "\n";
				return 1;
			}
			out << path.filename().string() << result.ToString() << "\n";
		}
		std::cout << files.size() << " programs recorded\n";
		return 0;
	}

	std::ifstream list(listFile);
	string line;
	int count = 0;
	int failures = 0;
	while(std::getline(list, line)) {
		if(line.empty() || line[0] == '#') {
			continue;
		}
		size_t separator = line.find(' ');
		string name = line.substr(0, separator);
		ProgramResult result;
		count++;
		if(!RunProgram(fs::path(folder) / name, result)) {
			std::cout << "FAIL " << name << ": not loaded\n";
			failures++;
		} else if(result.ToString() != line.substr(separator)) {
			std::cout << "FAIL " << name << ": file, picture, RAM, sound" << result.ToString() << ", expected" << line.substr(separator) << "\n";
			failures++;
		}
	}
	std::cout << (count - failures) << "/" << count << " programs: picture, RAM and sound as expected\n";
	return count > 0 && failures == 0 ? 0 : 1;
}

//Presses the buttons instead of the player
class TestInput final : public IInputProvider
{
public:
	uint32_t Buttons = 0;

	bool SetInput(BaseControlDevice* device) override
	{
		for(int i = 0; i <= LynxController::Buttons::Pause; i++) {
			if(Buttons & (1 << i)) {
				device->SetBit(i);
			}
		}
		return true;
	}
};

//A keyboard with one pressed key at most
class TestKeyManager final : public IKeyManager
{
public:
	uint16_t PressedKey = 0;

	void RefreshState() override {}
	void UpdateDevices() override {}
	bool IsMouseButtonPressed(MouseButton button) override { return false; }
	bool IsKeyPressed(uint16_t keyCode) override { return keyCode != 0 && keyCode == PressedKey; }
	vector<uint16_t> GetPressedKeys() override { return {}; }
	string GetKeyName(uint16_t keyCode) override { return ""; }
	uint16_t GetKeyCode(string keyName) override { return 0; }
	bool SetKeyState(uint16_t scanCode, bool state) override { return false; }
	void ResetKeyState() override {}
	void SetDisabled(bool disabled) override {}
};

class InputChecks final
{
private:
	//What the program does with the memory
	static constexpr uint16_t Joystick = 0x2E00;
	static constexpr uint16_t Switches = 0x2E01;
	static constexpr uint16_t SprSysValue = 0x2E20;

	int _failures = 0;
	TestKeyManager _keys;

	void Check(string name, bool passed)
	{
		std::cout << (passed ? "ok   " : "FAIL ") << name << "\n";
		_failures += passed ? 0 : 1;
	}

	static void Run(TestConsole& test, int frames = 3)
	{
		for(int i = 0; i < frames; i++) {
			test.Console->RunFrame();
		}
	}

	static uint8_t* GetRam(TestConsole& test) { return (uint8_t*)test.Emu.GetMemory(MemoryType::LynxWorkRam).Memory; }

	void CheckButtons(string folder)
	{
		TestConsole test;
		TestInput input;
		bool ok = test.Load(fs::path(folder) / "inputs.o");
		if(ok) {
			test.Emu.RegisterInputProvider(&input);
			uint8_t* ram = GetRam(test);
			Run(test);
			ok &= ram[Joystick] == 0 && ram[Switches] == 0;
			for(int i = 0; i <= LynxController::Buttons::Pause; i++) {
				//Bits 0-7: A, B, option 2, option 1, right, left, down, up
				input.Buttons = 1 << i;
				Run(test);
				ok &= ram[Joystick] == (uint8_t)input.Buttons && ram[Switches] == (i == LynxController::Buttons::Pause ? 1 : 0);
			}
			Check("buttons", ok);

			//Left-handed players hold the console upside down
			ok = true;
			ram[SprSysValue] = 0x08;
			for(int i = 0; i < LynxController::Buttons::Pause; i++) {
				input.Buttons = 1 << i;
				Run(test);
				int expected = i < LynxController::Buttons::Right ? i : (i ^ 1);
				ok &= ram[Joystick] == (1 << expected);
			}
			test.Emu.UnregisterInputProvider(&input);
		}
		Check("buttons of a left-handed player", ok);
	}

	void CheckRotation(string folder, string name, uint32_t expectedRotation, vector<int> expected)
	{
		static constexpr uint16_t keys[4] = { 1, 2, 3, 4 };
		TestConsole test;
		KeyMapping& mapping = test.GetConfig().Controller.Keys.Mapping1;
		mapping.Up = keys[0];
		mapping.Right = keys[1];
		mapping.Down = keys[2];
		mapping.Left = keys[3];

		uint32_t rotation = 0;
		bool ok = test.Load(fs::path(folder) / name);
		if(ok) {
			test.Console->GetScreenRotationOverride(rotation);
			ok &= rotation == expectedRotation;

			//The keys are in the player's directions, the console's buttons are turned like the picture
			uint8_t* ram = GetRam(test);
			for(int i = 0; i < 4; i++) {
				_keys.PressedKey = keys[i];
				Run(test);
				ok &= ram[Joystick] == (1 << expected[i]);
			}
			_keys.PressedKey = 0;
		}
		Check("picture and buttons of " + name, ok);
	}

	void SetCheat(TestConsole& test, string text)
	{
		CheatCode code = {};
		code.Type = CheatType::LynxCustom;
		memcpy(code.Code, text.c_str(), text.size());
		test.Emu.GetCheatManager()->SetCheats(&code, 1);
	}

	void CheckCheats(string folder)
	{
		TestConsole test;
		bool ok = test.Load(fs::path(folder) / "inputs.o");
		if(ok) {
			auto read = [&](uint16_t addr) { return test.Console->GetMemoryManager()->Read<MemoryOperationType::Read>(addr); };
			uint8_t original = read(0x0200);
			SetCheat(test, "0200:5A");
			ok &= read(0x0200) == 0x5A;
			SetCheat(test, "0200:5C:" + HexUtilities::ToHex(original));
			ok &= read(0x0200) == 0x5C;
			SetCheat(test, "0200:5D:" + HexUtilities::ToHex((uint8_t)(original + 1)));
			ok &= read(0x0200) == original;
			SetCheat(test, "0050:5E"); //Zero page
			ok &= read(0x0050) == 0x5E;
			test.Emu.GetCheatManager()->ClearCheats();
			ok &= read(0x0200) == original;
		}
		Check("cheats: value, compare, zero page", ok);
	}

	void CheckFreeze(string folder)
	{
		TestConsole test;
		bool ok = test.Load(fs::path(folder) / "inputs.o");
		if(ok) {
			Run(test);
			test.Emu.InitDebugger();
			Debugger* debugger = test.Emu.InternalGetDebugger();
			test.Emu.GetSettings()->SetDebuggerFlag(DebuggerFlags::LynxDebuggerEnabled, true);
			MemoryDumper* memory = debugger->GetMemoryDumper();
			FrozenAddressManager* freezer = debugger->GetFrozenAddressManager(CpuType::Lynx);

			//The program increments these bytes every frame
			for(uint16_t addr : { 0x0050, 0x0180, 0x2E10 }) {
				memory->SetMemoryValue(MemoryType::LynxWorkRam, addr, 0x20);
				Run(test);
				ok &= memory->GetMemoryValue(MemoryType::LynxWorkRam, addr) == 0x23;
				freezer->UpdateFrozenAddresses(addr, addr, true);
				Run(test);
				ok &= memory->GetMemoryValue(MemoryType::LynxWorkRam, addr) == 0x23;
				freezer->UpdateFrozenAddresses(addr, addr, false);
				Run(test);
				ok &= memory->GetMemoryValue(MemoryType::LynxWorkRam, addr) == 0x26;
			}
			test.Emu.StopDebugger();
		}
		Check("frozen memory", ok);
	}

	void CheckSavedData(string folder)
	{
		//The save RAM and the EEPROM have to be the same when the cartridge is used again
		int count = 0;
		bool ok = true;
		for(fs::path& path : GetPrograms(folder)) {
			if(path.extension() != ".lnx") {
				continue;
			}

			vector<uint8_t> data;
			for(int i = 0; i < 2; i++) {
				TestConsole test;
				ok &= test.Load(path);
				ConsoleMemoryInfo memory = ok ? test.Emu.GetMemory(MemoryType::LynxSaveRam) : ConsoleMemoryInfo {};
				if(memory.Size == 0) {
					break;
				}
				vector<uint8_t> start((uint8_t*)memory.Memory, (uint8_t*)memory.Memory + memory.Size);
				if(i == 1) {
					ok &= start == data;
					break;
				}
				Run(test, FrameCount);
				data.assign((uint8_t*)memory.Memory, (uint8_t*)memory.Memory + memory.Size);
				if(data == start) {
					break;
				}
				count++;
				test.Console->SaveBattery();
			}
		}
		Check("saved data of " + std::to_string(count) + " cartridges", ok && count > 0);
	}

public:
	int RunAll(string folder)
	{
		KeyManager::RegisterKeyManager(&_keys);
		CheckButtons(folder);
		CheckRotation(folder, "inputs_right.lnx", 90, { LynxController::Buttons::Left, LynxController::Buttons::Up, LynxController::Buttons::Right, LynxController::Buttons::Down });
		CheckRotation(folder, "inputs_left.lnx", 270, { LynxController::Buttons::Right, LynxController::Buttons::Down, LynxController::Buttons::Left, LynxController::Buttons::Up });
		CheckCheats(folder);
		CheckFreeze(folder);
		CheckSavedData(folder);
		KeyManager::RegisterKeyManager(nullptr);
		return _failures == 0 ? 0 : 1;
	}
};

int main(int argc, char** argv)
{
	vector<string> args(argv + 1, argv + argc);
	fs::path home = fs::temp_directory_path() / ("lynx-check-" + std::to_string(getpid()));
	fs::create_directories(home);
	FolderUtilities::SetHomeFolder(home.string());
	MessageManager::SetOptions(false, false);

	int result = 2;
	if(args.size() >= 3 && args[0] == "programs") {
		result = CheckPrograms(args[1], args[2], args.size() > 3 && args[3] == "--record");
	} else if(args.size() == 2 && args[0] == "inputs") {
		result = InputChecks().RunAll(args[1]);
	} else {
		std::cerr << "usage: lynx-check programs DIR EXPECTED [--record] | lynx-check inputs DIR\n";
	}
	fs::remove_all(home);
	return result;
}
