// check.cpp - Nintendo DS regression checks (mise run test:nds)
//
// nds-check programs DIR EXPECTED [--record]
//   Runs every program listed in EXPECTED for 60 frames and compares the checksums of what it showed (picture),
//   stored (RAM) and played (sound) with the ones in the list, then checks that the results are the same when the
//   3D pictures are drawn by another thread and when the debugger is used.
//   --record writes a new list from the files in DIR.
//
// nds-check features DIR [PART...]
//   Buttons, touch screen, cheats, frozen memory, memory viewer, saved data, save states, and the debugger's
//   windows while a game runs. Only runs the given parts: input, cheats, freeze, memory, files, states, thread.
//
// The programs are those of tests/NDS (programs.zip).

#include "pch.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <thread>
#include <unistd.h>
#define private public
#define protected public
#include "Shared/Emulator.h"
#include "Shared/BaseControlDevice.h"
#include "Shared/Video/VideoDecoder.h"
#include "NDS/NdsConsole.h"
#include "Debugger/DisassemblyInfo.h"
#include "Debugger/Breakpoint.h"
#undef private
#undef protected
#include "NDS/Input/NdsController.h"
#include "NDS/NdsControlManager.h"
#include "Debugger/Debugger.h"
#include "Debugger/IDebugger.h"
#include "Debugger/MemoryDumper.h"
#include "Debugger/MemoryAccessCounter.h"
#include "Shared/Audio/SoundMixer.h"
#include "Shared/BatteryManager.h"
#include "Shared/CheatManager.h"
#include "Shared/EmuSettings.h"
#include "Shared/Interfaces/IAudioProvider.h"
#include "Shared/Interfaces/IInputProvider.h"
#include "Shared/Interfaces/IKeyManager.h"
#include "Shared/KeyManager.h"
#include "Shared/NotificationManager.h"
#include "Shared/MessageManager.h"
#include "Shared/RewindManager.h"
#include "Shared/SaveStateManager.h"
#include "Utilities/CRC32.h"
#include "Utilities/FolderUtilities.h"
#include "Utilities/HexUtilities.h"
#include "Utilities/Serializer.h"
#include "Utilities/VirtualFile.h"

namespace fs = std::filesystem;

#include "instructions.h"

static constexpr uint32_t FrameCount = 60;

//Where the programs store their results in the main RAM (see tests/NDS/src/nds.h)
static constexpr uint32_t Result9 = 0x300000;
static constexpr uint32_t Result7 = 0x310000;

static vector<char> ReadFile(fs::path path)
{
	std::ifstream file(path, std::ios::binary);
	return vector<char>((std::istreambuf_iterator<char>(file)), {});
}

class TestConsole
{
private:
	static inline vector<EmuSettings*> _settings;

public:
	Emulator Emu;
	NdsConsole* Console = nullptr;

	TestConsole(bool threaded3D = false, bool videoOutput = false)
	{
		EmuSettings* settings = Emu.GetSettings();
		settings->SetFlag(EmulationFlags::TestMode);
		settings->SetFlag(EmulationFlags::MaximumSpeed);
		settings->GetPreferences().RewindBufferSize = 0;
		settings->GetPreferences().AutoSaveStateDelay = 0;
		settings->GetAudioConfig().DisableDynamicSampleRate = true;

		NdsConfig& cfg = GetConfig();
		cfg.Controller.Type = ControllerType::NdsController;
		cfg.EnableThreaded3D = threaded3D;

		Emu.Initialize(false);
		_settings.push_back(settings);
		KeyManager::SetSettings(settings);
		Emu._isRunAheadFrame = !videoOutput;
	}

	~TestConsole()
	{
		Emu.Release();

		//The key manager only knows the settings of one emulator: they must still exist when another console of this test is used
		_settings.erase(std::find(_settings.begin(), _settings.end(), Emu.GetSettings()));
		if(!_settings.empty()) {
			KeyManager::SetSettings(_settings.back());
		}
	}

	NdsConfig& GetConfig() { return Emu.GetSettings()->GetNdsConfig(); }

	bool Load(fs::path path, bool startThread = false)
	{
		if(!Emu.LoadRom(VirtualFile(path.string()), VirtualFile(), startThread) || Emu.GetConsoleType() != ConsoleType::Nds) {
			return false;
		}
		Console = (NdsConsole*)Emu.GetConsoleUnsafe();
		return true;
	}

	void Run(int frames = 3)
	{
		for(int i = 0; i < frames; i++) {
			Console->RunFrame();
		}
	}

	uint8_t* GetMemory(MemoryType type) { return (uint8_t*)Emu.GetMemory(type).Memory; }
	uint32_t Read32(uint32_t offset) { return *(uint32_t*)(GetMemory(MemoryType::NdsMainRam) + offset); }
	void Write32(uint32_t offset, uint32_t value) { *(uint32_t*)(GetMemory(MemoryType::NdsMainRam) + offset) = value; }

	//The debugger is only called before the instructions of the processors whose windows are open
	Debugger* InitDebugger(bool openArm9Window = true, bool openArm7Window = true)
	{
		Emu.InitDebugger();
		Emu.GetSettings()->SetDebuggerFlag(DebuggerFlags::NdsArm9DebuggerEnabled, openArm9Window);
		Emu.GetSettings()->SetDebuggerFlag(DebuggerFlags::NdsArm7DebuggerEnabled, openArm7Window);
		return Emu.InternalGetDebugger();
	}

	vector<uint32_t> GetPicture()
	{
		PpuFrameInfo frame = Console->GetPpuFrame();
		uint32_t* pixels = (uint32_t*)frame.FrameBuffer;
		return vector<uint32_t>(pixels, pixels + frame.Width * frame.Height);
	}
};

//Presses the buttons and touches the screen instead of the player
class TestInput final : public IInputProvider
{
public:
	uint32_t Buttons = 0; //Bits: NdsController::Buttons
	MousePosition Position = {};

	bool SetInput(BaseControlDevice* device) override
	{
		if(device->GetControllerType() != ControllerType::NdsController) {
			return false;
		}

		for(int i = 0; i <= NdsController::Buttons::CloseLid; i++) {
			if(Buttons & (1 << i)) {
				device->SetBit(i);
			}
		}
		device->SetCoordinates(Position);
		return true;
	}

	void Touch(int16_t x, int16_t y)
	{
		Buttons = 1 << NdsController::Buttons::Touch;
		Position.X = x;
		Position.Y = y;
	}
};

class SoundRecorder final : public IAudioProvider
{
public:
	vector<int16_t> Samples;

	void MixAudio(int16_t* out, uint32_t sampleCount, uint32_t sampleRate) override
	{
		Samples.insert(Samples.end(), out, out + sampleCount * 2);
	}
};

template<typename T>
static uint32_t GetChecksum(const vector<T>& data)
{
	return CRC32::GetCRC((uint8_t*)data.data(), data.size() * sizeof(T));
}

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

enum class DebuggerWindows
{
	None,
	MemoryViewer,
	Arm9Debugger,
	BothDebuggers
};

static bool RunProgram(fs::path path, ProgramResult& result, bool threaded3D = false, DebuggerWindows windows = DebuggerWindows::None)
{
	//The programs start without saved data
	fs::remove_all(FolderUtilities::GetSaveFolder());

	TestConsole test(threaded3D);
	if(!test.Load(path)) {
		return false;
	}
	result.Rom = GetChecksum(ReadFile(path));

	if(windows != DebuggerWindows::None) {
		test.InitDebugger(windows >= DebuggerWindows::Arm9Debugger, windows == DebuggerWindows::BothDebuggers);
	}

	TestInput input;
	SoundRecorder sound;
	test.Emu.RegisterInputProvider(&input);
	test.Emu.GetSoundMixer()->RegisterAudioProvider(&sound);

	vector<uint32_t> pictures;
	vector<uint8_t> ram;
	for(uint32_t i = 0; i < FrameCount; i++) {
		if(i % 8 < 4) {
			input.Buttons = 1 << (i / 8);
		} else {
			input.Touch((i * 71) & 0xFF, (i * 53) % 192);
		}

		test.Console->RunFrame();

		if(windows != DebuggerWindows::None) {
			//The memory viewer also shows the registers: reading them must not change anything for the program
			for(uint32_t addr = 0x04000000; addr < 0x04001080; addr++) {
				test.Console->DebugRead(addr, CpuType::NdsArm9);
				test.Console->DebugRead(addr | 0x100000, CpuType::NdsArm9);
				test.Console->DebugRead(addr, CpuType::NdsArm7);
				test.Console->DebugRead(addr | 0x100000, CpuType::NdsArm7);
			}
		}

		vector<uint32_t> picture = test.GetPicture();
		pictures.push_back(GetChecksum(picture));
		for(MemoryType type : { MemoryType::NdsMainRam, MemoryType::NdsSharedWram, MemoryType::NdsArm7Wram, MemoryType::NdsItcm, MemoryType::NdsDtcm, MemoryType::NdsVideoRam, MemoryType::NdsPaletteRam, MemoryType::NdsSpriteRam }) {
			ConsoleMemoryInfo memory = test.Emu.GetMemory(type);
			uint32_t checksum = CRC32::GetCRC((uint8_t*)memory.Memory, memory.Size);
			ram.insert(ram.end(), (uint8_t*)&checksum, (uint8_t*)&checksum + 4);
		}
	}

	result.Picture = GetChecksum(pictures);
	result.Ram = GetChecksum(ram);
	result.Sound = GetChecksum(sound.Samples);

	test.Emu.GetSoundMixer()->UnregisterAudioProvider(&sound);
	test.Emu.UnregisterInputProvider(&input);
	if(windows != DebuggerWindows::None) {
		test.Emu.StopDebugger();
	}
	return true;
}

static int CheckPrograms(string folder, string listFile, bool record)
{
	if(record) {
		vector<fs::path> files;
		for(const fs::directory_entry& entry : fs::directory_iterator(folder)) {
			if(entry.path().extension() == ".nds") {
				files.push_back(entry.path());
			}
		}
		std::sort(files.begin(), files.end());

		std::ofstream out(listFile);
		out << "# Program (tests/NDS/src), then the checksums (CRC32) of the file and of the pictures, the RAM and the sound of " << FrameCount << " frames\n";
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

	struct Mode
	{
		const char* Name;
		bool Threaded3D;
		DebuggerWindows Windows;
	};
	static constexpr Mode modes[] = {
		{ "", false, DebuggerWindows::None },
		{ " (3D pictures drawn by another thread)", true, DebuggerWindows::None },
		{ " (with the memory viewer)", true, DebuggerWindows::MemoryViewer },
		{ " (with the ARM9's debugger)", true, DebuggerWindows::Arm9Debugger },
		{ " (with both debuggers)", true, DebuggerWindows::BothDebuggers }
	};

	int count = 0;
	int failures = 0;
	std::ifstream list(listFile);
	string line;
	while(std::getline(list, line)) {
		if(line.empty() || line[0] == '#') {
			continue;
		}
		size_t separator = line.find(' ');
		string name = line.substr(0, separator);
		for(const Mode& mode : modes) {
			ProgramResult result;
			count++;
			if(!RunProgram(fs::path(folder) / name, result, mode.Threaded3D, mode.Windows)) {
				std::cout << "FAIL " << name << mode.Name << ": not loaded\n";
				failures++;
			} else if(result.ToString() != line.substr(separator)) {
				std::cout << "FAIL " << name << mode.Name << ": file, picture, RAM, sound" << result.ToString() << ", expected" << line.substr(separator) << "\n";
				failures++;
			}
		}
	}
	std::cout << (count - failures) << "/" << count << " runs: picture, RAM and sound as expected\n";
	return count > 0 && failures == 0 ? 0 : 1;
}

//A keyboard and a mouse
class TestKeyManager final : public IKeyManager
{
public:
	std::set<uint16_t> PressedKeys;

	void RefreshState() override {}
	void UpdateDevices() override {}
	bool IsMouseButtonPressed(MouseButton button) override { return false; }
	bool IsKeyPressed(uint16_t keyCode) override { return PressedKeys.count(keyCode) > 0; }
	vector<uint16_t> GetPressedKeys() override { return {}; }
	string GetKeyName(uint16_t keyCode) override { return ""; }
	uint16_t GetKeyCode(string keyName) override { return 0; }
	bool SetKeyState(uint16_t scanCode, bool state) override { return false; }
	void ResetKeyState() override {}
	void SetDisabled(bool disabled) override {}
};

#include "debugger.h"

//Saves a state when the debugger stops, then lets the game run
class StateSaver final : public INotificationListener
{
private:
	TestConsole& _test;

public:
	std::stringstream State;

	StateSaver(TestConsole& test) : _test(test) {}

	void ProcessNotification(ConsoleNotificationType type, void* parameter) override
	{
		if(type == ConsoleNotificationType::CodeBreak && State.str().empty()) {
			_test.Emu.Serialize(State, false, 1);
			_test.Emu.InternalGetDebugger()->Run();
		}
	}
};

class FeatureChecks final
{
private:
	int _failures = 0;
	fs::path _folder;
	TestKeyManager _keys;

	void Check(string name, bool passed)
	{
		std::cout << (passed ? "ok   " : "FAIL ") << name << std::endl;
		_failures += passed ? 0 : 1;
	}

	void CheckButtons()
	{
		//Bits that the program finds in the registers: A, B, select, start, right, left, up, down, R, L, X, Y
		static constexpr NdsController::Buttons order[12] = {
			NdsController::A, NdsController::B, NdsController::Select, NdsController::Start, NdsController::Right, NdsController::Left, NdsController::Up, NdsController::Down, NdsController::R, NdsController::L, NdsController::X, NdsController::Y
		};

		TestConsole test;
		TestInput input;
		bool ok = test.Load(_folder / "screens.nds");
		if(!ok) {
			Check("screens.nds", false);
			return;
		}

		test.Emu.RegisterInputProvider(&input);
		test.Run(20);
		ok &= test.Read32(Result9 + 0x28) == 0;
		for(int i = 0; i < 12; i++) {
			input.Buttons = 1 << order[i];
			test.Run();
			ok &= test.Read32(Result9 + 0x28) == (1u << i);
		}
		Check("buttons", ok);

		ok = true;
		for(auto [x, y] : { std::pair<int, int>(0, 0), { 255, 191 }, { 255, 0 }, { 0, 191 }, { 128, 96 }, { 37, 150 } }) {
			input.Touch(x, y);
			test.Run();
			ok &= test.Read32(Result7 + 0x08) == 1;
			ok &= std::abs((int)test.Read32(Result7 + 0x0C) - x) <= 1 && std::abs((int)test.Read32(Result7 + 0x10) - y) <= 1;
		}
		input.Buttons = 0;
		test.Run();
		ok &= test.Read32(Result7 + 0x08) == 0;
		Check("touch screen", ok);

		std::set<uint32_t> levels;
		for(int i = 0; i < 20; i++) {
			test.Run(1);
			levels.insert(test.Read32(Result7 + 0x14));
		}
		ok = levels.size() == 1;
		input.Buttons = 1 << NdsController::Microphone;
		for(int i = 0; i < 20; i++) {
			test.Run(1);
			levels.insert(test.Read32(Result7 + 0x14));
		}
		Check("microphone", ok && levels.size() > 10);

		ok = test.Read32(Result7 + 0x18) == 0;
		input.Buttons = 1 << NdsController::CloseLid;
		test.Run();
		ok &= test.Read32(Result7 + 0x18) == 1;
		input.Buttons = 0;
		test.Run();
		ok &= test.Read32(Result7 + 0x18) == 0;
		Check("closed console", ok);
		test.Emu.UnregisterInputProvider(&input);
	}

	void CheckMouse()
	{
		//The left mouse button is key 1. The position is a part of the whole picture: the touch screen is its second half.
		TestConsole test;
		KeyMapping& mapping = test.GetConfig().Controller.Keys.Mapping1;
		mapping.U = 1;
		mapping.A = 2;

		bool ok = test.Load(_folder / "screens.nds");
		if(ok) {
			auto setMouse = [&](double x, double y, bool pressed) {
				KeyManager::SetMousePosition(&test.Emu, x, y);
				if(pressed) {
					_keys.PressedKeys.insert(1);
				} else {
					_keys.PressedKeys.erase(1);
				}
				test.Run();
			};
			auto isTouched = [&](int x, int y) {
				return test.Read32(Result7 + 0x08) == 1 && std::abs((int)test.Read32(Result7 + 0x0C) - x) <= 1 && std::abs((int)test.Read32(Result7 + 0x10) - y) <= 1;
			};
			auto isReleased = [&]() { return test.Read32(Result7 + 0x08) == 0; };

			test.Run(20);
			for(NdsScreenLayout layout : { NdsScreenLayout::Vertical, NdsScreenLayout::Horizontal }) {
				bool horizontal = layout == NdsScreenLayout::Horizontal;
				test.GetConfig().ScreenLayout = layout;
				test.Emu.GetVideoDecoder()->_baseFrameSize = horizontal ? FrameInfo { 512, 192 } : FrameInfo { 256, 384 };
				PpuFrameInfo frame = {};
				test.Run(1);
				frame = test.Console->GetPpuFrame();
				ok &= frame.Width == (horizontal ? 512u : 256u) && frame.Height == (horizontal ? 192u : 384u);

				//A position on the touch screen, from 0 to 1 -> a position on the picture
				auto touchAt = [&](double x, double y, bool pressed) {
					if(horizontal) {
						setMouse(0.5 + x / 2, y, pressed);
					} else {
						setMouse(x, 0.5 + y / 2, pressed);
					}
				};

				touchAt(0.25, 0.5, false);
				ok &= isReleased();
				touchAt(0.25, 0.5, true);
				ok &= isTouched(64, 96);
				touchAt(0.75, 0.25, true);
				ok &= isTouched(192, 48);

				//The stylus leaves the screen while it's down: it stays at the border
				touchAt(0.5, -0.5, true);
				ok &= horizontal || isTouched(128, 0);
				touchAt(0.5, 0.5, false);
				ok &= isReleased();

				//A click on the other screen does nothing, even when the mouse moves to the touch screen after
				touchAt(horizontal ? -0.5 : 0.5, horizontal ? 0.5 : -0.5, true);
				ok &= isReleased();
				touchAt(0.5, 0.5, true);
				ok &= horizontal ? isTouched(128, 96) || isReleased() : isTouched(128, 96) || isReleased();
				touchAt(0.5, 0.5, false);

				//Outside of the window
				setMouse(-1, -1, true);
				ok &= isReleased();
				setMouse(-1, -1, false);
			}

			_keys.PressedKeys.insert(2);
			test.Run();
			ok &= test.Read32(Result9 + 0x28) == 1;
			_keys.PressedKeys.clear();
		}
		Check("mouse and keyboard, both screen layouts", ok);
	}

	static bool SetCheats(TestConsole& test, vector<string> lines)
	{
		vector<CheatCode> codes;
		for(string line : lines) {
			line.erase(std::remove(line.begin(), line.end(), ' '), line.end());
			CheatCode code = {};
			code.Type = CheatType::NdsActionReplay;
			memcpy(code.Code, line.c_str(), std::min(line.size(), sizeof(code.Code) - 1));
			InternalCheatCode converted = {};
			if(!test.Emu.GetCheatManager()->GetConvertedCheat(code, converted)) {
				return false;
			}
			codes.push_back(code);
		}
		test.Emu.GetCheatManager()->SetCheats(codes);
		test.Console->ProcessNotification(ConsoleNotificationType::CheatsChanged, nullptr);
		return true;
	}

	void CheckCheats()
	{
		TestConsole test;
		bool ok = test.Load(_folder / "tiles.nds");
		if(ok) {
			auto clear = [&]() { memset(test.GetMemory(MemoryType::NdsMainRam) + 0x200000, 0, 0x100); };

			//Writes of 32, 16 and 8 bits
			clear();
			ok &= SetCheats(test, { "02200000 12345678", "12200004 0000ABCD", "22200006 000000EF" });
			test.Run();
			ok &= test.Read32(0x200000) == 0x12345678 && test.Read32(0x200004) == 0x00EFABCD;

			//A condition that is true, then one that is false. The terminator ends it for the next cheat.
			clear();
			ok &= SetCheats(test, { "52200010 00000000", "02200014 00000001", "D2000000 00000000", "52200010 00000001", "02200018 00000002", "D2000000 00000000", "0220001C 00000003", "D2000000 00000000" });
			test.Run();
			ok &= test.Read32(0x200014) == 1 && test.Read32(0x200018) == 0 && test.Read32(0x20001C) == 3;

			//A pointer: writes at [$02200020] + 8
			clear();
			*(uint32_t*)(test.GetMemory(MemoryType::NdsMainRam) + 0x200020) = 0x02200040;
			ok &= SetCheats(test, { "62200020 00000000", "B2200020 00000000", "00000008 0000CAFE", "D2000000 00000000" });
			test.Run();
			ok &= test.Read32(0x200048) == 0xCAFE;

			//Turned off
			ok &= SetCheats(test, {});
			clear();
			test.Run();
			ok &= test.Read32(0x200048) == 0;

			//Not a code
			for(string line : { "02200000", "02200000 1234567", "0220000G 12345678", "" }) {
				ok &= !SetCheats(test, { line });
			}
		}
		Check("cheats (Action Replay)", ok);
	}

	void CheckFrozenMemory()
	{
		struct Block
		{
			const char* Name;
			MemoryType Type;
			uint32_t Offset;

			//The same memory at the address of a processor
			CpuType Cpu;
			uint32_t Address;
		};

		//The program changes each byte of these blocks in every frame, with all the types of writes
		static constexpr uint32_t blockSize = 0x50;
		static constexpr Block blocks[] = {
			{ "main RAM, ARM9", MemoryType::NdsMainRam, 0x300000, CpuType::NdsArm9, 0x02300000 },
			{ "main RAM, ARM9, other address", MemoryType::NdsMainRam, 0x300100, CpuType::NdsArm7, 0x02300100 },
			{ "main RAM, ARM7", MemoryType::NdsMainRam, 0x310000, CpuType::NdsArm9, 0x02710000 },
			{ "shared RAM, ARM9", MemoryType::NdsSharedWram, 0x4100, CpuType::NdsArm9, 0x03000100 },
			{ "shared RAM, ARM7", MemoryType::NdsSharedWram, 0x0800, CpuType::NdsArm7, 0x03000800 },
			{ "ARM7 RAM", MemoryType::NdsArm7Wram, 0xC000, CpuType::NdsArm7, 0x0380C000 },
			{ "ITCM", MemoryType::NdsItcm, 0x1000, CpuType::NdsArm9, 0x01FF9000 },
			{ "DTCM", MemoryType::NdsDtcm, 0x0100, CpuType::NdsArm9, 0x0B000100 },
		};

		//See GetNdsFreezeOffset in UI/Interop/MemoryTypeExtensions.cs
		auto getUiAddress = [](const Block& block, uint32_t offset) {
			switch(block.Type) {
				case MemoryType::NdsMainRam: return 0xC0000000 | (block.Offset + offset);
				case MemoryType::NdsSharedWram: return 0xC1000000 | (block.Offset + offset);
				case MemoryType::NdsArm7Wram: return 0xC2000000 | (block.Offset + offset);
				case MemoryType::NdsItcm: return 0xC3000000 | (block.Offset + offset);
				default: return 0xC4000000 | (block.Offset + offset);
			}
		};

		TestConsole test;
		if(!test.Load(_folder / "memory.nds")) {
			Check("memory.nds", false);
			return;
		}
		Debugger* debugger = test.InitDebugger();
		MemoryDumper* memory = debugger->GetMemoryDumper();
		test.Run(20);

		for(const Block& block : blocks) {
			bool ok = true;
			uint8_t* data = test.GetMemory(block.Type) + block.Offset;
			auto isFrozen = [&](CpuType cpu, uint32_t address) {
				bool frozen = false;
				debugger->GetCpuDebugger(cpu)->GetFrozenState(address, address, &frozen);
				return frozen;
			};

			//Bytes 0 and 13: not used by the program (padding)
			for(uint32_t i = 0; i < blockSize; i++) {
				if(i >= 0x0C && i < 0x10) {
					continue;
				}

				bool useCpuAddress = i & 1;
				CpuType cpu = useCpuAddress ? block.Cpu : CpuType::NdsArm9;
				uint32_t address = useCpuAddress ? block.Address + i : getUiAddress(block, i);

				uint8_t value = 0x80 + i;
				memory->SetMemoryValue(block.Type, block.Offset + i, value);
				debugger->GetCpuDebugger(cpu)->UpdateFrozenAddresses(address, address, true);
				ok &= isFrozen(cpu, address) && isFrozen(CpuType::NdsArm9, getUiAddress(block, i));
				test.Run(2);
				ok &= data[i] == value;

				//The other bytes still change
				for(uint32_t j = 0; j < blockSize; j++) {
					ok &= j == i || (j >= 0x0C && j < 0x10) || data[j] == data[i < 4 ? 8 : 0];
				}

				//A frozen value can still be changed in the memory viewer
				memory->SetMemoryValue(block.Type, block.Offset + i, value ^ 0x55);
				test.Run(2);
				ok &= data[i] == (value ^ 0x55);

				debugger->GetCpuDebugger(cpu)->UpdateFrozenAddresses(address, address, false);
				ok &= !isFrozen(cpu, address);
				test.Run(2);
				ok &= data[i] == data[i < 4 ? 8 : 0];
			}

			//A whole block
			memory->SetMemoryValue(block.Type, block.Offset, 0x77);
			vector<uint8_t> expected(data, data + blockSize);
			debugger->GetCpuDebugger(CpuType::NdsArm9)->UpdateFrozenAddresses(getUiAddress(block, 0), getUiAddress(block, blockSize - 1), true);
			test.Run(3);
			ok &= memcmp(data, expected.data(), blockSize) == 0;
			debugger->GetCpuDebugger(CpuType::NdsArm9)->UpdateFrozenAddresses(getUiAddress(block, 0), getUiAddress(block, blockSize - 1), false);
			test.Run(3);
			ok &= data[0] == data[8] && data[0] != 0x77;
			Check(string("frozen memory: ") + block.Name, ok);
		}

		//Nothing stays frozen when the debugger is closed
		uint8_t* data = test.GetMemory(MemoryType::NdsMainRam) + 0x300000;
		debugger->GetCpuDebugger(CpuType::NdsArm9)->UpdateFrozenAddresses(0xC0300000, 0xC030000F, true);
		test.Run();
		uint8_t before = data[0];
		test.Emu.StopDebugger();
		test.Run();
		Check("frozen memory: released with the debugger", data[0] != before);
	}

	void CheckMemoryViewer()
	{
		TestConsole test;
		if(!test.Load(_folder / "tiles.nds")) {
			Check("tiles.nds", false);
			return;
		}
		Debugger* debugger = test.InitDebugger();
		MemoryDumper* memory = debugger->GetMemoryDumper();
		test.Run(20);

		//The memory of both processors, and what they have in common
		bool ok = true;
		for(uint32_t i = 0; i < 0x2000; i += 7) {
			uint8_t value = memory->GetMemoryValue(MemoryType::NdsMainRam, i);
			ok &= value == memory->GetMemoryValue(MemoryType::NdsArm9Memory, 0x02000000 + i);
			ok &= value == memory->GetMemoryValue(MemoryType::NdsArm7Memory, 0x02000000 + i);
		}
		memory->SetMemoryValue(MemoryType::NdsArm9Memory, 0x02200000, 0x12);
		memory->SetMemoryValue(MemoryType::NdsArm7Memory, 0x02200001, 0x34);
		memory->SetMemoryValue(MemoryType::NdsMainRam, 0x200002, 0x56);
		ok &= (test.Read32(0x200000) & 0xFFFFFF) == 0x563412;
		AddressInfo address = debugger->GetAbsoluteAddress({ 0x02200002, MemoryType::NdsArm9Memory });
		ok &= address.Type == MemoryType::NdsMainRam && address.Address == 0x200002;
		address = debugger->GetRelativeAddress(address, CpuType::NdsArm7);
		ok &= address.Type == MemoryType::NdsArm7Memory && address.Address == 0x02200002;
		ok &= memory->GetMemorySize(MemoryType::NdsMainRam) == 0x400000 && memory->GetMemorySize(MemoryType::NdsPrgRom) == 0x20000;
		ok &= memory->GetMemoryValue(MemoryType::NdsPrgRom, 0) == 'M';
		Check("memory viewer: values", ok);

		//Changes to the palette, the tiles and the sprites can be seen, at once
		auto isChanged = [&](MemoryType type, uint32_t offset, uint8_t value) {
			std::stringstream state;
			test.Emu.Serialize(state, false, 0);
			test.Run(1);
			vector<uint32_t> before = test.GetPicture();
			test.Emu.Deserialize(state, SaveStateManager::FileFormatVersion, false);
			memory->SetMemoryValue(type, offset, value);
			test.Run(1);
			return before != test.GetPicture();
		};
		Check("memory viewer: palette", isChanged(MemoryType::NdsPaletteRam, 0x0000, 0x1F) && isChanged(MemoryType::NdsPaletteRam, 0x0400, 0x1F));
		Check("memory viewer: video RAM", isChanged(MemoryType::NdsVideoRam, 0x00022, 0x33) && isChanged(MemoryType::NdsVideoRam, 0x40022, 0x33));

		//Accesses are counted, for the colors of the memory viewer
		vector<AddressCounters> counters(4);
		debugger->GetMemoryAccessCounter()->GetAccessCounts(0x300000, 4, MemoryType::NdsMainRam, counters.data());
		uint32_t writeCount = counters[0].WriteCounter;
		test.Run(10);
		debugger->GetMemoryAccessCounter()->GetAccessCounts(0x300000, 4, MemoryType::NdsMainRam, counters.data());
		Check("memory viewer: access counters", counters[0].WriteCounter == writeCount + 10 && counters[0].ReadCounter > 0);
		test.Emu.StopDebugger();
	}

	void CheckSavedData()
	{
		bool ok = true;
		uint32_t expected = 0xFFFFFFFF;
		for(int i = 0; i < 3; i++) {
			TestConsole test;
			ok &= test.Load(_folder / "save.nds");
			if(!ok) {
				break;
			}
			ok &= test.Emu.GetMemory(MemoryType::NdsSaveRam).Size == 0x2000;
			test.Run(FrameCount);
			ok &= test.Read32(Result9) == expected;
			expected++;
			ok &= test.Read32(Result9 + 4) == expected + (i == 0 ? 1 : 0) && test.Read32(Result9 + 8) == ~test.Read32(Result9 + 4) && test.Read32(Result9 + 12) == 0x600D;
			expected = test.Read32(Result9 + 4);
			test.Console->SaveBattery();
		}
		fs::path file = fs::path(FolderUtilities::GetSaveFolder()) / "save.sav";
		ok &= fs::exists(file) && fs::file_size(file) == 0x2000;
		Check("saved data (.sav)", ok);
	}

	void CheckFiles()
	{
		//The file is written soon after the game has saved, not only when the game is closed
		fs::path saveFile = fs::path(FolderUtilities::GetSaveFolder()) / "save.sav";
		fs::remove(saveFile);
		{
			TestConsole test;
			bool ok = test.Load(_folder / "save.nds");
			if(ok) {
				test.Run(30);
				ok &= !fs::exists(saveFile);
				test.Run(60);
				ok &= fs::exists(saveFile) && fs::file_size(saveFile) == 0x2000;
			}
			Check("saved data: written while the game runs", ok);
		}

		//Files that can't work: too small, only for the DSi, encrypted
		vector<char> rom = ReadFile(_folder / "tiles.nds");
		auto canLoad = [&](vector<char> data) {
			fs::path file = fs::path(FolderUtilities::GetHomeFolder()) / "changed.nds";
			std::ofstream(file, std::ios::binary).write(data.data(), data.size());
			TestConsole test;
			return test.Load(file);
		};
		bool ok = canLoad(rom);
		ok &= !canLoad(vector<char>(rom.begin(), rom.begin() + 0x800));

		vector<char> data = rom;
		data[0x12] = 3;
		ok &= !canLoad(data);

		data = rom;
		data[0x21] = 0x40; //The program starts at $4000
		ok &= canLoad(data);

		uint32_t random = 1;
		for(int i = 0x4000; i < 0x4800; i++) {
			random = random * 1103515245 + 12345;
			data[i] = (char)(random >> 16);
		}
		ok &= canLoad(data); //Wrong checksum
		uint16_t crc = 0xFFFF;
		for(int i = 0x4000; i < 0x8000; i++) {
			crc ^= (uint8_t)data[i];
			for(int j = 0; j < 8; j++) {
				crc = (crc >> 1) ^ ((crc & 1) ? 0xA001 : 0);
			}
		}
		data[0x6C] = (char)crc;
		data[0x6D] = (char)(crc >> 8);
		ok &= !canLoad(data);
		memcpy(data.data() + 0x4000, "\xFF\xDE\xFF\xE7\xFF\xDE\xFF\xE7", 8);
		ok &= canLoad(data);
		Check("files that can't be used", ok);
	}

	//Checksums of each picture and of the RAMs
	vector<uint32_t> GetResult(TestConsole& test, int frameCount = 20)
	{
		vector<uint32_t> result;
		for(int i = 0; i < frameCount; i++) {
			test.Run(1);
			result.push_back(GetChecksum(test.GetPicture()));
			for(MemoryType type : { MemoryType::NdsMainRam, MemoryType::NdsSharedWram, MemoryType::NdsArm7Wram, MemoryType::NdsItcm, MemoryType::NdsDtcm }) {
				ConsoleMemoryInfo memory = test.Emu.GetMemory(type);
				result.push_back(CRC32::GetCRC((uint8_t*)memory.Memory, memory.Size));
			}
			result.push_back((uint32_t)test.Console->GetMasterClock());
		}
		return result;
	}

	void CheckDebuggerStates()
	{
		//The debugger saves states in the middle of a frame. They are then loaded without the debugger.
		for(string name : { "screens.nds", "polygons.nds", "tiles.nds" }) {
			for(int line : { 1, 100, 191, 200, 214, 216, 262 }) {
				TestConsole test;
				if(!test.Load(_folder / name)) {
					Check(name, false);
					return;
				}
				Debugger* debugger = test.InitDebugger();
				shared_ptr<StateSaver> saver(new StateSaver(test));
				test.Emu.GetNotificationManager()->RegisterNotificationListener(saver);
				test.Run(33);
				debugger->Step(CpuType::NdsArm9, line, StepType::SpecificScanline, BreakSource::PpuStep);
				vector<uint32_t> expected = GetResult(test);
				bool ok = !saver->State.str().empty();

				//The lines above this one aren't in the state: ignore the first picture
				expected[0] = 0;

				for(bool threaded3D : { false, true }) {
					TestConsole other(threaded3D);
					ok &= other.Load(_folder / name);
					other.Run(10);
					saver->State.clear();
					saver->State.seekg(0);
					ok &= other.Emu.Deserialize(saver->State, SaveStateManager::FileFormatVersion, false) == DeserializeResult::Success;
					vector<uint32_t> result = GetResult(other);
					result[0] = 0;
					if(result != expected) {
						size_t index = std::mismatch(result.begin(), result.end(), expected.begin()).first - result.begin();
						std::cout << "  line " << line << (threaded3D ? ", 3D pictures drawn by another thread" : "") << ": first difference in frame " << (index / 7) << ", value " << (index % 7) << "\n";
						ok = false;
					}
				}
				test.Emu.StopDebugger();
				if(!ok || line == 262) {
					Check("save states: " + name + ", saved with the debugger at line " + (ok ? "1 to 262" : std::to_string(line)), ok);
				}
			}
		}
	}

	void CheckOpenedAndClosedDebugger()
	{
		//The 3D pictures are drawn by another thread, except while the debugger's windows are open
		TestConsole reference;
		TestConsole test(true);
		bool ok = reference.Load(_folder / "polygons.nds") && test.Load(_folder / "polygons.nds");
		vector<uint32_t> expected = GetResult(reference, 60);
		vector<uint32_t> result;
		for(int i = 0; i < 20; i++) {
			if(i % 4 == 1) {
				test.InitDebugger();
			} else if(i % 4 == 3) {
				test.Emu.StopDebugger();
			}
			vector<uint32_t> part = GetResult(test, 3);
			result.insert(result.end(), part.begin(), part.end());
		}
		Check("debugger opened and closed: same pictures and RAM", ok && result == expected);
	}

	void CheckSaveStates()
	{
		for(string name : { "screens.nds", "memory.nds", "polygons.nds", "tiles.nds", "save.nds" }) {
			TestConsole test(true);
			bool ok = test.Load(_folder / name);
			if(ok) {
				test.Run(33);
				std::stringstream state;
				test.Emu.Serialize(state, false, 1);
				vector<uint32_t> expected = GetResult(test);

				//In the same console, then in a new one
				ok &= test.Emu.Deserialize(state, SaveStateManager::FileFormatVersion, false) == DeserializeResult::Success;
				ok &= GetResult(test) == expected;

				TestConsole other;
				state.clear();
				state.seekg(0);
				ok &= other.Load(_folder / name);
				ok &= other.Emu.Deserialize(state, SaveStateManager::FileFormatVersion, false) == DeserializeResult::Success;
				ok &= GetResult(other) == expected;
			}
			Check("save states: " + name, ok);
		}
		CheckDebuggerStates();
		CheckOpenedAndClosedDebugger();
	}

	template<typename T>
	static bool WaitFor(T condition, int milliseconds = 60000)
	{
		for(int i = 0; i < milliseconds; i += 5) {
			if(condition()) {
				return true;
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		return false;
	}

	void CheckInstructions()
	{
		InstructionChecker checker;
		if(!checker.Init(ReadFile(_folder / "tiles.nds"))) {
			Check("tiles.nds", false);
			return;
		}
		Check("debugger: ARM9, 200000 random ARM instructions", checker.Run(NdsCpuId::Arm9, false, 200000) == 0);
		Check("debugger: ARM9, 200000 random Thumb instructions", checker.Run(NdsCpuId::Arm9, true, 200000) == 0);
		Check("debugger: ARM7, 200000 random ARM instructions", checker.Run(NdsCpuId::Arm7, false, 200000) == 0);
		Check("debugger: ARM7, 200000 random Thumb instructions", checker.Run(NdsCpuId::Arm7, true, 200000) == 0);
	}

	void CheckDebugger()
	{
		DebuggerChecker checker([this](string name, bool passed) { Check(name, passed); });
		checker.Run(_folder / "debug.nds");
	}

	void CheckRunningGame()
	{
		//Like the application: the game runs in its own thread, and the windows are used by another one
		TestConsole test(true, true);
		test.Emu.GetSettings()->ClearFlag(EmulationFlags::MaximumSpeed);
		if(!test.Load(_folder / "memory.nds", true)) {
			Check("memory.nds", false);
			return;
		}

		auto isRunning = [&]() {
			uint32_t frame = test.Emu.GetFrameCount();
			return WaitFor([&]() { return test.Emu.GetFrameCount() > frame + 5; });
		};
		auto isStopped = [&]() {
			//The current frame is completed first
			auto frameDone = [&]() {
				uint32_t frame = test.Emu.GetFrameCount();
				std::this_thread::sleep_for(std::chrono::milliseconds(200));
				return test.Emu.GetFrameCount() == frame;
			};
			return WaitFor(frameDone, 100);
		};

		bool ok = isRunning();
		test.Emu.Pause();
		ok &= isStopped() && test.Emu.IsPaused();
		test.Emu.Resume();
		ok &= isRunning();
		Check("running game: pause", ok);

		Debugger* debugger = test.InitDebugger();
		ok = isRunning();
		test.Emu.Pause();
		ok &= isStopped() && test.Emu.IsPaused();

		//Values can be changed while the game is paused, and frozen
		MemoryDumper* memory = debugger->GetMemoryDumper();
		memory->SetMemoryValue(MemoryType::NdsMainRam, 0x300000, 0x99);
		ok &= memory->GetMemoryValue(MemoryType::NdsMainRam, 0x300000) == 0x99;
		debugger->GetCpuDebugger(CpuType::NdsArm9)->UpdateFrozenAddresses(0xC0300000, 0xC0300000, true);
		ok &= isStopped();
		test.Emu.Resume();
		ok &= isRunning() && !test.Emu.IsPaused();
		ok &= memory->GetMemoryValue(MemoryType::NdsMainRam, 0x300000) == 0x99;
		Check("running game: pause with the debugger", ok);

		//Many changes from another thread while the game runs
		ok = true;
		for(int i = 0; i < 100; i++) {
			bool freeze = (i & 1) == 0;
			uint32_t offset = (i / 2) & 0x3F;
			debugger->GetCpuDebugger(CpuType::NdsArm9)->UpdateFrozenAddresses(0xC0300000 + offset, 0xC0300000 + offset, freeze);
			debugger->GetCpuDebugger(CpuType::NdsArm9)->UpdateFrozenAddresses(0xC4000100 + offset, 0xC4000100 + offset, freeze);
			memory->SetMemoryValue(MemoryType::NdsMainRam, 0x300000 + offset, i);
		}
		ok &= isRunning();

		//Save states
		string stateFile = (fs::path(FolderUtilities::GetHomeFolder()) / "test.mss").string();
		ok &= test.Emu.GetSaveStateManager()->SaveState(stateFile);
		uint32_t frame = test.Emu.GetFrameCount();
		ok &= isRunning() && isRunning();
		ok &= test.Emu.GetSaveStateManager()->LoadState(stateFile);
		ok &= test.Emu.GetFrameCount() < frame + 10;
		ok &= isRunning();
		Check("running game: changes and save states", ok);

		test.Emu.StopDebugger();
		ok = isRunning();
		Check("running game: debugger closed", ok);

		//The value that the program stores is the number of frames: it must match after going back in time
		test.Emu.GetSettings()->GetPreferences().RewindBufferSize = 100;
		uint32_t startFrame = test.Emu.GetFrameCount();
		ok = WaitFor([&]() { return test.Emu.GetFrameCount() > startFrame + 300; });
		auto getDifference = [&]() {
			auto lock = test.Emu.AcquireLock();
			return (uint8_t)(test.Read32(Result7) - test.Emu.GetFrameCount());
		};
		uint8_t difference = getDifference();
		uint32_t lastFrame = test.Emu.GetFrameCount();
		test.Emu.GetRewindManager()->StartRewinding();
		//The console runs the frames before they are shown (backwards): it is up to 2 seconds ahead of the picture
		ok &= WaitFor([&]() { return test.Emu.GetFrameCount() < lastFrame - 200; });
		test.Emu.GetRewindManager()->StopRewinding();
		ok &= WaitFor([&]() { return !test.Emu.GetRewindManager()->IsRewinding(); });
		uint32_t currentFrame = test.Emu.GetFrameCount();
		ok &= currentFrame < lastFrame - 50 && getDifference() == difference && isRunning() && getDifference() == difference;
		test.Emu.GetSettings()->GetPreferences().RewindBufferSize = 0;
		Check("running game: rewind", ok);
		ok = isRunning();
		frame = test.Emu.GetFrameCount();

		//Power cycle, then another game
		test.InitDebugger();
		test.Emu.ReloadRom(true);
		ok &= isRunning() && test.Emu.GetFrameCount() < frame;
		ok &= test.Load(_folder / "tiles.nds", true) && isRunning();
		test.Emu.StopDebugger();
		ok &= isRunning();
		test.Emu.Stop(false);
		Check("running game: power cycle and other game", ok);
	}

public:
	FeatureChecks(fs::path folder) : _folder(folder) {}

	int Run(const vector<string>& parts)
	{
		auto run = [&](const char* name, void (FeatureChecks::*check)()) {
			if(parts.empty() || std::find(parts.begin(), parts.end(), name) != parts.end()) {
				(this->*check)();
			}
		};

		KeyManager::RegisterKeyManager(&_keys);
		run("input", &FeatureChecks::CheckButtons);
		run("input", &FeatureChecks::CheckMouse);
		run("cheats", &FeatureChecks::CheckCheats);
		run("freeze", &FeatureChecks::CheckFrozenMemory);
		run("memory", &FeatureChecks::CheckMemoryViewer);
		run("files", &FeatureChecks::CheckSavedData);
		run("files", &FeatureChecks::CheckFiles);
		run("states", &FeatureChecks::CheckSaveStates);
		run("instructions", &FeatureChecks::CheckInstructions);
		run("debugger", &FeatureChecks::CheckDebugger);
		run("thread", &FeatureChecks::CheckRunningGame);
		KeyManager::RegisterKeyManager(nullptr);
		return _failures == 0 ? 0 : 1;
	}
};

//Compares the text of the instructions in a list. --record: writes the current text in the list
static int CheckDisassembly(string listFile, bool record)
{
	vector<string> lines;
	{
		std::ifstream list(listFile);
		string line;
		while(std::getline(list, line)) {
			lines.push_back(line);
		}
	}

	int count = 0;
	int failures = 0;
	for(string& line : lines) {
		if(line.empty() || line[0] == '#') {
			continue;
		}

		string mode;
		uint32_t address, opCode;
		std::istringstream stream(line);
		stream >> mode >> std::hex >> address >> opCode;
		string start = line.substr(0, (size_t)stream.tellg() + 1);
		string text = start + InstructionChecker::Disassemble(opCode, mode == "T", address, CpuType::NdsArm9);
		count++;
		if(record) {
			line = text;
		} else if(text != line) {
			std::cout << "FAIL " << text << ", expected " << line.substr(start.size()) << "\n";
			failures++;
		}
	}

	if(record) {
		std::ofstream list(listFile);
		for(string& line : lines) {
			list << line << "\n";
		}
	}
	std::cout << (count - failures) << "/" << count << (record ? " instructions recorded\n" : " instructions: text as expected\n");
	return count > 0 && failures == 0 ? 0 : 1;
}

int main(int argc, char** argv)
{
	vector<string> args(argv + 1, argv + argc);
	fs::path home = fs::temp_directory_path() / ("nds-check-" + std::to_string(getpid()));
	fs::create_directories(home);
	FolderUtilities::SetHomeFolder(home.string());
	MessageManager::SetOptions(false, false);

	int result = 2;
	if(args.size() >= 3 && args[0] == "programs") {
		result = CheckPrograms(args[1], args[2], args.size() > 3 && args[3] == "--record");
	} else if(args.size() >= 2 && args[0] == "features") {
		result = FeatureChecks(args[1]).Run(vector<string>(args.begin() + 2, args.end()));
	} else if(args.size() >= 2 && args[0] == "disassembly") {
		result = CheckDisassembly(args[1], args.size() > 2 && args[2] == "--record");
	} else {
		std::cerr << "usage: nds-check programs DIR EXPECTED [--record] | nds-check features DIR [PART...] | nds-check disassembly LIST [--record]\n";
	}
	fs::remove_all(home);
	return result;
}
