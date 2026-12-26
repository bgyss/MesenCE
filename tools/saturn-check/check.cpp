// check.cpp - Sega Saturn regression checks (mise run test:saturn)
//
// saturn-check programs DIR EXPECTED [--record]
//   Runs every program listed in EXPECTED and compares the checksums of what it showed (picture), stored (RAM) and
//   played (sound) with the ones in the list: normally, with the memory viewer, and with the debugger (which is called for
//   each instruction of the 3 processors). Also compares the "Accurate" mode of the cache with and without the debugger.
//   --record writes a new list from the files in DIR.
//
// saturn-check features DIR [PART...]
//   Buttons, mouse, light gun, cheats, frozen memory, memory viewer, saved data, files, discs, save states, several
//   consoles, a game that runs in its own thread, and the debugger.
//   Only runs the given parts: input, pictures, cheats, freeze, memory, files, discs, states, thread, debugger, addresses.
//
// The programs and the disc are those of tests/Saturn (programs.zip). The programs take the place of the console's BIOS.

#include "pch.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <thread>
#include <tuple>
#include <unistd.h>
#define private public
#define protected public
#include "Shared/Emulator.h"
#include "Shared/BaseControlDevice.h"
#include "Shared/Video/VideoDecoder.h"
#include "Saturn/SaturnConsole.h"
#include "Debugger/Breakpoint.h"
#undef private
#undef protected
#include "Saturn/Input/SaturnController.h"
#include "Saturn/Input/SaturnLightGun.h"
#include "Saturn/Input/SaturnMouse.h"
#include "Saturn/SaturnControlManager.h"
#include "Debugger/Debugger.h"
#include "Debugger/IDebugger.h"
#include "Debugger/MemoryDumper.h"
#include "Shared/Audio/SoundMixer.h"
#include "Shared/BatteryManager.h"
#include "Shared/CheatManager.h"
#include "Shared/EmuSettings.h"
#include "Shared/Interfaces/IAudioProvider.h"
#include "Shared/Interfaces/IInputProvider.h"
#include "Shared/Interfaces/IKeyManager.h"
#include "Shared/Interfaces/INotificationListener.h"
#include "Shared/KeyManager.h"
#include "Shared/MessageManager.h"
#include "Shared/NotificationManager.h"
#include "Shared/RewindManager.h"
#include "Shared/SaveStateManager.h"
#include "Utilities/CRC32.h"
#include "Utilities/FolderUtilities.h"
#include "Utilities/HexUtilities.h"
#include "Utilities/Serializer.h"
#include "Utilities/VirtualFile.h"

namespace fs = std::filesystem;

static vector<char> ReadFile(fs::path path)
{
	std::ifstream file(path, std::ios::binary);
	return vector<char>((std::istreambuf_iterator<char>(file)), {});
}

static void WriteFile(fs::path path, const vector<char>& data)
{
	std::ofstream file(path, std::ios::binary);
	file.write(data.data(), data.size());
}

static fs::path GetFirmwarePath()
{
	return fs::path(FolderUtilities::GetFirmwareFolder()) / "mpr-17933.bin";
}

class TestConsole
{
private:
	static inline vector<EmuSettings*> _settings;

public:
	Emulator Emu;
	SaturnConsole* Console = nullptr;

	TestConsole()
	{
		EmuSettings* settings = Emu.GetSettings();
		settings->SetFlag(EmulationFlags::TestMode);
		settings->SetFlag(EmulationFlags::MaximumSpeed);
		settings->GetPreferences().RewindBufferSize = 0;
		settings->GetPreferences().AutoSaveStateDelay = 0;
		settings->GetAudioConfig().DisableDynamicSampleRate = true;
		settings->GetAudioConfig().SampleRate = SaturnCore::AudioRate; //The sound isn't converted

		GetConfig().Port1.Type = ControllerType::SaturnController;
		GetConfig().Port2.Type = ControllerType::SaturnController;

		Emu.Initialize(false);
		_settings.push_back(settings);
		KeyManager::SetSettings(settings);
		Emu._isRunAheadFrame = true;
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

	SaturnConfig& GetConfig() { return Emu.GetSettings()->GetSaturnConfig(); }

	bool Load(fs::path path, bool startThread = false)
	{
		Console = nullptr;
		if(!Emu.LoadRom(VirtualFile(path.string()), VirtualFile(), startThread) || Emu.GetConsoleType() != ConsoleType::Saturn) {
			return false;
		}
		Console = (SaturnConsole*)Emu.GetConsoleUnsafe();
		return true;
	}

	//program: file that takes the place of the BIOS
	bool LoadProgram(fs::path program, fs::path disc, bool startThread = false)
	{
		fs::create_directories(GetFirmwarePath().parent_path());
		fs::copy_file(program, GetFirmwarePath(), fs::copy_options::overwrite_existing);
		return Load(disc, startThread);
	}

	void Run(int frames = 3)
	{
		for(int i = 0; i < frames; i++) {
			Console->RunFrame();
		}
	}

	//Without telling anyone (the bytes of each word are swapped in the console's memories)
	void WriteRaw(MemoryType type, uint32_t offset, uint8_t value) { ((uint8_t*)Emu.GetMemory(type).Memory)[offset ^ 1] = value; }

	uint8_t Read8(MemoryType type, uint32_t offset) { return Console->ReadMemory(type, offset); }
	uint32_t Read32(MemoryType type, uint32_t offset) { return (Read8(type, offset) << 24) | (Read8(type, offset + 1) << 16) | (Read8(type, offset + 2) << 8) | Read8(type, offset + 3); }

	//Where the programs store their results (RESULT in tests/Saturn/src/saturn.h)
	uint32_t GetResult(int index) { return Read32(MemoryType::SaturnWorkRamHigh, 0x10000 + index * 4); }

	bool RunUntilResult(int index, uint32_t value, int maxFrames)
	{
		for(int i = 0; i < maxFrames && GetResult(index) != value; i++) {
			Run(1);
		}
		return GetResult(index) == value;
	}

	Debugger* InitDebugger()
	{
		Emu.InitDebugger();
		return Emu.InternalGetDebugger();
	}

	//The debugger is only called for each instruction while a window needs it
	void OpenDebuggerWindows(bool isOpen)
	{
		for(DebuggerFlags flag : { DebuggerFlags::SaturnMasterDebuggerEnabled, DebuggerFlags::SaturnSlaveDebuggerEnabled, DebuggerFlags::SaturnM68kDebuggerEnabled }) {
			Emu.GetSettings()->SetDebuggerFlag(flag, isOpen);
		}
	}

	vector<uint32_t> GetPicture()
	{
		PpuFrameInfo frame = Console->GetPpuFrame();
		uint32_t* pixels = (uint32_t*)frame.FrameBuffer;
		return vector<uint32_t>(pixels, pixels + frame.Width * frame.Height);
	}
};

//Uses the controllers instead of the player
class TestInput final : public IInputProvider
{
public:
	uint32_t Buttons[2] = {}; //Bits: the "Buttons" of the devices
	MousePosition Position = {};
	MouseMovement Movement = {};

	bool SetInput(BaseControlDevice* device) override
	{
		for(int i = 0; i <= SaturnController::Buttons::R; i++) {
			if(Buttons[device->GetPort()] & (1 << i)) {
				device->SetBit(i);
			}
		}
		if(device->GetControllerType() == ControllerType::SaturnLightGun) {
			device->SetCoordinates(Position);
		} else if(device->GetControllerType() == ControllerType::SaturnMouse) {
			device->SetMovement(Movement);
		}
		return true;
	}
};

class SoundRecorder final : public IAudioProvider
{
public:
	vector<int16_t> Samples;
	uint32_t SampleRate = 0;

	void MixAudio(int16_t* out, uint32_t sampleCount, uint32_t sampleRate) override
	{
		Samples.insert(Samples.end(), out, out + sampleCount * 2);
		SampleRate = sampleRate;
	}
};

template<typename T>
static uint32_t GetChecksum(const vector<T>& data)
{
	return CRC32::GetCRC((uint8_t*)data.data(), data.size() * sizeof(T));
}

struct ProgramResult
{
	uint32_t Program = 0;
	uint32_t Picture = 0;
	uint32_t Ram = 0;
	uint32_t Sound = 0;

	string ToString() const
	{
		std::ostringstream out;
		for(uint32_t value : { Program, Picture, Ram, Sound }) {
			out << " " << HexUtilities::ToHex32(value);
		}
		return out.str();
	}
};

static constexpr MemoryType RamTypes[] = { MemoryType::SaturnWorkRamHigh, MemoryType::SaturnWorkRamLow, MemoryType::SaturnVdp1Ram, MemoryType::SaturnVdp1FrameBuffer, MemoryType::SaturnVdp2Ram, MemoryType::SaturnColorRam, MemoryType::SaturnSoundRam, MemoryType::SaturnBackupRam, MemoryType::SaturnCartRam };

static uint32_t GetRamChecksum(TestConsole& test)
{
	vector<uint32_t> checksums;
	for(MemoryType type : RamTypes) {
		ConsoleMemoryInfo memory = test.Emu.GetMemory(type);
		checksums.push_back(memory.Memory ? CRC32::GetCRC((uint8_t*)memory.Memory, memory.Size) : 0);
	}
	return GetChecksum(checksums);
}

//The disc's program needs more time: it waits for the drive
static uint32_t GetFrameCount(string program)
{
	return program == "disc.bin" ? 300 : 90;
}

enum class RunMode
{
	Normal,
	MemoryViewer,
	Debugger
};

static bool RunProgram(fs::path path, ProgramResult& result, RunMode mode = RunMode::Normal, bool accurateCache = false)
{
	//The programs start without saved data
	fs::remove_all(FolderUtilities::GetSaveFolder());

	TestConsole test;
	test.GetConfig().CacheMode = accurateCache ? SaturnConfigCacheMode::Accurate : SaturnConfigCacheMode::Auto;
	if(!test.LoadProgram(path, path.parent_path() / "disc.cue")) {
		return false;
	}
	result.Program = GetChecksum(ReadFile(path));

	if(mode != RunMode::Normal) {
		test.InitDebugger();
	}
	if(mode == RunMode::Debugger) {
		test.OpenDebuggerWindows(true);
	}

	TestInput input;
	SoundRecorder sound;
	test.Emu.RegisterInputProvider(&input);
	test.Emu.GetSoundMixer()->RegisterAudioProvider(&sound);

	vector<uint32_t> pictures;
	vector<uint32_t> ram;
	uint32_t frameCount = GetFrameCount(path.filename().string());
	for(uint32_t i = 0; i < frameCount; i++) {
		input.Buttons[0] = 1 << (i / 4 % 13);
		input.Buttons[1] = 1 << (i / 5 % 13);
		test.Console->RunFrame();

		if(mode == RunMode::MemoryViewer) {
			//Looking at the memory of the 3 processors must not change anything for the program
			MemoryDumper* memory = test.Emu.InternalGetDebugger()->GetMemoryDumper();
			vector<uint8_t> values(0x1000);
			for(uint32_t addr = 0; addr < 0x08000000; addr += 0x100000) {
				for(MemoryType type : { MemoryType::SaturnMasterMemory, MemoryType::SaturnSlaveMemory, MemoryType::SaturnM68kMemory }) {
					memory->GetMemoryValues(type, addr, addr + 0xFFF, values.data());
				}
			}
		}

		pictures.push_back(GetChecksum(test.GetPicture()));
		ram.push_back(GetRamChecksum(test));
	}

	result.Picture = GetChecksum(pictures);
	result.Ram = GetChecksum(ram);
	result.Sound = GetChecksum(sound.Samples);

	test.Emu.GetSoundMixer()->UnregisterAudioProvider(&sound);
	test.Emu.UnregisterInputProvider(&input);
	if(mode != RunMode::Normal) {
		test.Emu.StopDebugger();
	}
	return true;
}

static int CheckPrograms(string folder, string listFile, bool record)
{
	if(record) {
		vector<fs::path> files;
		for(const fs::directory_entry& entry : fs::directory_iterator(folder)) {
			if(entry.path().extension() == ".bin") {
				files.push_back(entry.path());
			}
		}
		std::sort(files.begin(), files.end());

		std::ofstream out(listFile);
		out << "# Program (tests/Saturn/src), then the checksums (CRC32) of the file and of the pictures, the RAM and the sound of 90 frames (disc.bin: 300)\n";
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
		static constexpr const char* modes[] = { "", " (with the memory viewer)", " (with the debugger)" };
		string expected = line.substr(separator);
		for(int i = 0; i < 5; i++) {
			//The last 2 runs are with the "Accurate" mode of the cache: the results are others, compare them with each other
			bool accurateCache = i >= 3;
			RunMode mode = accurateCache ? (i == 3 ? RunMode::Normal : RunMode::Debugger) : (RunMode)i;
			string modeName = modes[(int)mode] + string(accurateCache ? " (accurate cache)" : "");
			ProgramResult result;
			count++;
			if(!RunProgram(fs::path(folder) / name, result, mode, accurateCache)) {
				std::cout << "FAIL " << name << modeName << ": not loaded\n";
				failures++;
				continue;
			}
			if(i == 3) {
				expected = result.ToString();
			}
			if(result.ToString() != expected) {
				std::cout << "FAIL " << name << modeName << ": file, picture, RAM, sound" << result.ToString() << ", expected" << expected << "\n";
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
#include "features.h"

int main(int argc, char** argv)
{
	vector<string> args(argv + 1, argv + argc);
	fs::path home = fs::temp_directory_path() / ("saturn-check-" + std::to_string(getpid()));
	fs::create_directories(home);
	FolderUtilities::SetHomeFolder(home.string());
	MessageManager::SetOptions(false, false);

	int result = 2;
	if(args.size() >= 3 && args[0] == "programs") {
		result = CheckPrograms(args[1], args[2], args.size() > 3 && args[3] == "--record");
	} else if(args.size() >= 2 && args[0] == "features") {
		result = FeatureChecks(fs::absolute(args[1]), home).Run(vector<string>(args.begin() + 2, args.end()));
	} else {
		std::cerr << "usage: saturn-check programs DIR EXPECTED [--record] | saturn-check features DIR [PART...]\n";
	}
	fs::remove_all(home);
	return result;
}
