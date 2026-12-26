// check.cpp - Atari regression checks (mise run test:atari2600, mise run test:atari7800)
//
// atari-check carts DIR EXPECTED [--record]
//   Runs every cartridge listed in EXPECTED for 60 frames and compares the checksums of what it showed
//   (picture), stored (RAM) and played (sound) with the ones in the list. They were recorded when
//   MesenCE matched Stella (Atari 2600) or the k7800 circuit (Atari 7800) on these cartridges, see
//   docs/research/atari-verification-findings.md. --record writes a new list from the files in DIR.
//
// atari-check inputs DIR
//   Controllers, console switches, cheats and frozen memory, with DIR/inputs.a26 or DIR/inputs.a78.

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
#include "Atari/Atari7800MemoryManager.h"
#undef private
#undef protected
#include "Atari/AtariConsole.h"
#include "Atari/AtariCpu.h"
#include "Atari/AtariDefaultVideoFilter.h"
#include "Atari/AtariMaria.h"
#include "Atari/AtariMemoryManager.h"
#include "Atari/AtariPokey.h"
#include "Atari/AtariRiot.h"
#include "Atari/AtariTia.h"
#include "Atari/Carts/Atari7800Cart.h"
#include "Atari/Input/AtariControlDevice.h"
#include "Debugger/Debugger.h"
#include "Debugger/FrozenAddressManager.h"
#include "Debugger/MemoryDumper.h"
#include "Shared/BaseControlManager.h"
#include "Shared/CheatManager.h"
#include "Shared/EmuSettings.h"
#include "Shared/Interfaces/IInputProvider.h"
#include "Shared/MessageManager.h"
#include "Utilities/CRC32.h"
#include "Utilities/FolderUtilities.h"
#include "Utilities/HexUtilities.h"
#include "Utilities/VirtualFile.h"

namespace fs = std::filesystem;

static constexpr uint32_t FrameCount = 60;

class TestConsole
{
public:
	Emulator Emu;
	AtariConsole* Console = nullptr;

	TestConsole()
	{
		EmuSettings* settings = Emu.GetSettings();
		settings->SetFlag(EmulationFlags::TestMode);
		settings->SetFlag(EmulationFlags::MaximumSpeed);
		settings->GetPreferences().RewindBufferSize = 0;
		settings->GetPreferences().AutoSaveStateDelay = 0;

		Atari2600Config& cfg = GetConfig();
		cfg.RamPowerOnState = RamState::AllZeros;
		cfg.Port1.Type = ControllerType::AtariJoystick;
		cfg.Port2.Type = ControllerType::AtariJoystick;

		Atari7800Config& cfg7800 = GetConfig7800();
		cfg7800.RamPowerOnState = RamState::AllZeros;
		cfg7800.Port1.Type = ControllerType::Atari7800Joystick;
		cfg7800.Port2.Type = ControllerType::Atari7800Joystick;

		Emu.Initialize(false);
		Emu._isRunAheadFrame = true; //No video output
	}

	~TestConsole() { Emu.Release(); }

	Atari2600Config& GetConfig() { return Emu.GetSettings()->GetAtari2600Config(); }
	Atari7800Config& GetConfig7800() { return Emu.GetSettings()->GetAtari7800Config(); }
	bool Is7800() { return Console->GetModel() == AtariModel::Atari7800; }
	AtariVideo* GetVideo() { return Is7800() ? (AtariVideo*)Console->GetMaria() : Console->GetTia(); }

	bool Load(string path)
	{
		if(!Emu.LoadRom(VirtualFile(path), VirtualFile(), false) || Emu.GetConsoleType() != ConsoleType::Atari) {
			return false;
		}
		Console = (AtariConsole*)Emu.GetConsoleUnsafe();
		return true;
	}

	void RunFrame()
	{
		AtariVideo* video = GetVideo();
		uint32_t frame = video->GetFrameCount();
		while(frame == video->GetFrameCount()) {
			Console->GetCpu()->Exec();
		}
	}
};

struct CartResult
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

static bool RunCart(string path, CartResult& result)
{
	TestConsole test;
	if(!test.Load(path)) {
		return false;
	}

	std::ifstream file(path, std::ios::binary);
	result.Rom = GetChecksum(vector<char>((std::istreambuf_iterator<char>(file)), {}));

	vector<uint32_t> picture;
	vector<uint8_t> ram;
	vector<int16_t> sound;
	AtariVideo* video = test.GetVideo();
	test.Console->GetTia()->SetAudioObserver([&](int16_t sample) { sound.push_back(sample); });
	for(int i = 0; test.Is7800() && i < 2; i++) {
		AtariPokey* pokey = ((Atari7800MemoryManager*)test.Console->GetMemoryManager())->_cart->GetPokeyByIndex(i);
		if(pokey) {
			pokey->SetLevelObserver([&](uint32_t level) { sound.push_back((int16_t)level); });
		}
	}

	//The 2600's pixels are twice as wide
	uint32_t pixelWidth = test.Is7800() ? 1 : 2;
	ConsoleMemoryInfo workRam = test.Emu.GetMemory(MemoryType::AtariWorkRam);
	ConsoleMemoryInfo riotRam = test.Emu.GetMemory(MemoryType::AtariRiotRam);
	for(uint32_t i = 0; i < FrameCount; i++) {
		test.RunFrame();
		uint16_t* screen = video->GetScreenBuffer(true);
		for(uint32_t pixel = 0; pixel < video->GetScreenWidth() * video->GetScreenHeight(); pixel += pixelWidth) {
			picture.push_back(AtariDefaultVideoFilter::GetColor(test.Console->GetModel(), test.Console->GetTvSystem(), (uint8_t)screen[pixel]));
		}
		for(ConsoleMemoryInfo& memory : { std::ref(workRam), std::ref(riotRam) }) {
			ram.insert(ram.end(), (uint8_t*)memory.Memory, (uint8_t*)memory.Memory + memory.Size);
		}
	}
	result.Picture = GetChecksum(picture);
	result.Ram = GetChecksum(ram);
	result.Sound = GetChecksum(sound);
	return true;
}

static int CheckCarts(string folder, string listFile, bool record)
{
	if(record) {
		vector<fs::path> files;
		for(const fs::directory_entry& entry : fs::directory_iterator(folder)) {
			if((entry.path().extension() == ".a26" || entry.path().extension() == ".a78") && entry.path().stem() != "inputs") {
				files.push_back(entry.path());
			}
		}
		std::sort(files.begin(), files.end());

		std::ofstream out(listFile);
		out << "# Cartridge (written by gen.py), then the checksums (CRC32) of its ROM and of the pictures, the RAM and the sound of 60 frames\n";
		for(const fs::path& path : files) {
			CartResult result;
			if(!RunCart(path.string(), result)) {
				std::cerr << "could not load " << path << "\n";
				return 1;
			}
			out << path.filename().string() << result.ToString() << "\n";
		}
		std::cout << files.size() << " cartridges recorded\n";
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
		CartResult result;
		count++;
		if(!RunCart((fs::path(folder) / name).string(), result)) {
			std::cout << "FAIL " << name << ": not loaded\n";
			failures++;
		} else if(result.ToString() != line.substr(separator)) {
			std::cout << "FAIL " << name << ": ROM, picture, RAM, sound" << result.ToString() << ", expected" << line.substr(separator) << "\n";
			failures++;
		}
	}
	std::cout << (count - failures) << "/" << count << " cartridges: picture, RAM and sound as expected\n";
	return count > 0 && failures == 0 ? 0 : 1;
}

//Sets the state of the controllers instead of the player
class TestInput final : public IInputProvider
{
public:
	uint32_t Buttons[3] = {}; //Left port, right port, console switches
	MouseMovement Movement[2] = {}; //For the next frame
	MousePosition LightGun = {};

	bool SetInput(BaseControlDevice* device) override
	{
		int index = device->GetPort() < 2 ? device->GetPort() : 2;
		for(int i = 0; i < 12; i++) {
			if(Buttons[index] & (1 << i)) {
				device->SetBit(i);
			}
		}
		if(index < 2 && (Movement[index].dx || Movement[index].dy)) {
			device->SetMovement(Movement[index]);
			Movement[index] = {};
		}
		if(device->GetControllerType() == ControllerType::Atari7800LightGun) {
			device->SetCoordinates(LightGun);
		}
		return true;
	}
};

class BaseInputChecks
{
protected:
	int _failures = 0;

	TestConsole _test;
	TestInput _input;
	uint8_t _ram[0x20] = {}; //What the cartridge stores every frame

	virtual void RunChecks() = 0;

	void RunFrames(MemoryType type, uint32_t offset, int frames)
	{
		for(int i = 0; i < frames; i++) {
			_test.RunFrame();
		}
		memcpy(_ram, (uint8_t*)_test.Emu.GetMemory(type).Memory + offset, sizeof(_ram));
	}

	void Check(string name, bool passed)
	{
		std::cout << (passed ? "ok   " : "FAIL ") << name << "\n";
		_failures += passed ? 0 : 1;
	}

	uint8_t Read(uint16_t addr) { return _test.Console->GetMemoryManager()->Read<MemoryOperationType::Read>(addr); }

	void SetCheat(string text)
	{
		CheatCode code = {};
		code.Type = CheatType::AtariCustom;
		memcpy(code.Code, text.c_str(), text.size());
		_test.Emu.GetCheatManager()->SetCheats(&code, 1);
	}

public:
	virtual ~BaseInputChecks() {}

	int RunAll(string rom)
	{
		_test.GetConfig().AutoDetectControllers = false;
		_test.GetConfig7800().AutoDetectControllers = false;
		if(!_test.Load(rom)) {
			std::cout << "FAIL " << rom << ": not loaded\n";
			return 1;
		}
		_test.Emu.RegisterInputProvider(&_input);
		RunChecks();
		_test.Emu.UnregisterInputProvider(&_input);
		return _failures == 0 ? 0 : 1;
	}
};

class InputChecks final : public BaseInputChecks
{
private:
	void Run(int frames = 3) { RunFrames(MemoryType::AtariWorkRam, 0x10, frames); } //$90-$AF

	void SetControllers(ControllerType type)
	{
		Atari2600Config& cfg = _test.GetConfig();
		cfg.AutoDetectControllers = false;
		cfg.Port1.Type = type;
		cfg.Port2.Type = type;
		_input = {};
		_test.Console->GetControlManager()->UpdateControlDevices();
		Run();
	}

	void CheckJoysticks()
	{
		SetControllers(ControllerType::AtariJoystick);
		bool ok = _ram[4] == 0xFF && (_ram[5] & 0x80) && (_ram[6] & 0x80);
		for(int port = 0; port < 2; port++) {
			for(int i = 0; i < 4; i++) {
				//Up, down, left, right: SWCHA bits 4-7 (left port) and 0-3 (right port), 0 when pressed
				_input.Buttons[port] = 1 << i;
				Run();
				ok &= _ram[4] == (0xFF & ~(port == 0 ? 0x10 << i : 0x01 << i));
			}
			_input.Buttons[port] = 0x10;
			Run();
			ok &= _ram[4] == 0xFF && ((_ram[5] & 0x80) == 0) == (port == 0) && ((_ram[6] & 0x80) == 0) == (port == 1);
			_input.Buttons[port] = 0;
		}
		Check("joysticks: directions and fire", ok);
	}

	void CheckSwitches()
	{
		//SWCHB: 0 = reset, 1 = select, 3 = color (1) or black and white (0), 6-7 = difficulty A (1) or B (0)
		static constexpr struct
		{
			uint8_t Mask, Released, Pressed;
		} expected[5] = { { 0x02, 0x02, 0 }, { 0x01, 0x01, 0 }, { 0x08, 0x08, 0 }, { 0x40, 0, 0x40 }, { 0x80, 0, 0x80 } };
		SetControllers(ControllerType::AtariJoystick);
		bool ok = _ram[7] == 0x3F;
		for(int i = 0; i < 5; i++) {
			_input.Buttons[2] = 1 << i;
			Run();
			ok &= _ram[7] == ((0x3F & ~expected[i].Mask) | expected[i].Pressed);
		}
		_input.Buttons[2] = 0;
		Check("console switches", ok);
	}

	void CheckPaddles()
	{
		SetControllers(ControllerType::AtariPaddles);
		//All 4 paddles start at the same position. The first ones are read later: they can need one step less.
		int center = _ram[0];
		auto isCentered = [&](int paddle) { return _ram[paddle] == center || _ram[paddle] == center + 1; };
		bool ok = center > 20 && center < 90 && isCentered(1) && isCentered(2) && isCentered(3);

		//The first paddle to the right (less resistance: faster), the second one to the left
		_input.Movement[0] = { 50, -50 };
		Run();
		ok &= _ram[0] < center && _ram[1] > center + 1 && isCentered(2) && isCentered(3);

		_input.Movement[0] = { 5000, -5000 };
		Run();
		ok &= _ram[0] <= 1 && _ram[1] == 96;
		Check("paddles: positions (" + std::to_string(center) + " pairs of lines at the center)", ok);

		ok = _ram[4] == 0xFF;
		for(int port = 0; port < 2; port++) {
			for(int i = 0; i < 2; i++) {
				//SWCHA bits 7 and 6 (left port), 3 and 2 (right port)
				_input.Buttons[port] = 1 << i;
				Run();
				ok &= _ram[4] == (0xFF & ~((port == 0 ? 0x80 : 0x08) >> i));
			}
			_input.Buttons[port] = 0;
		}
		Check("paddles: fire buttons", ok);
	}

	void CheckDrivingControllers()
	{
		SetControllers(ControllerType::AtariDrivingController);
		static constexpr uint8_t grayCode[4] = { 0x03, 0x01, 0x00, 0x02 };
		bool ok = (_ram[4] & 0x33) == 0x33;
		for(int i = 1; i <= 8; i++) {
			//16 units per step, clockwise on the left port, counterclockwise on the right one
			_input.Movement[0] = { 16, 0 };
			_input.Movement[1] = { -16, 0 };
			Run();
			ok &= ((_ram[4] >> 4) & 0x03) == grayCode[i & 0x03] && (_ram[4] & 0x03) == grayCode[-i & 0x03];
		}
		_input.Buttons[1] = 0x01;
		Run();
		ok &= (_ram[5] & 0x80) && !(_ram[6] & 0x80);
		Check("driving controllers: both directions and fire", ok);
	}

	void CheckKeypads()
	{
		SetControllers(ControllerType::AtariKeypad);
		bool ok = true;
		for(int port = 0; port < 2; port++) {
			for(int key = 0; key < 12; key++) {
				_input.Buttons[port] = 1 << key;
				Run();
				for(int row = 0; row < 4; row++) {
					uint8_t expected = 0x3F;
					if(row == key / 3) {
						expected &= ~((port == 0 ? 0x20 : 0x04) >> (key % 3));
					}
					ok &= _ram[8 + row] == expected;
				}
			}
			_input.Buttons[port] = 0;
		}
		Check("keypads: the 24 keys", ok);
	}

	void CheckDetection()
	{
		//The controllers in the settings are replaced by the ones the game needs, if it is known
		Atari2600Config& cfg = _test.GetConfig();
		cfg.AutoDetectControllers = true;
		cfg.Port1.Type = ControllerType::None;
		cfg.Port2.Type = ControllerType::None;
		_test.Console->GetControlManager()->UpdateControlDevices();
		Run();
		Check("no controller connected", _ram[4] == 0xFF && _ram[0] == 96 && (_ram[5] & 0x80));
	}

	void CheckCheats()
	{
		uint8_t original = _test.Console->GetMemoryManager()->DebugRead(0xF800);
		SetCheat("F800:5A");
		bool ok = Read(0xF800) == 0x5A;
		SetCheat("1800:5B"); //Another address of the same byte
		ok &= Read(0xF800) == 0x5B;
		SetCheat("F800:5C:" + HexUtilities::ToHex(original));
		ok &= Read(0xF800) == 0x5C;
		SetCheat("F800:5D:" + HexUtilities::ToHex((uint8_t)(original + 1)));
		ok &= Read(0xF800) == original;
		_test.Emu.GetCheatManager()->ClearCheats();
		ok &= Read(0xF800) == original;
		Check("cheats: value, compare, mirrored address", ok);
	}

	void CheckFreeze()
	{
		_test.GetConfig().Port1.Type = ControllerType::AtariJoystick;
		_test.Console->GetControlManager()->UpdateControlDevices();
		_test.Emu.InitDebugger();
		Debugger* debugger = _test.Emu.InternalGetDebugger();
		_test.Emu.GetSettings()->SetDebuggerFlag(DebuggerFlags::AtariDebuggerEnabled, true);
		MemoryDumper* memory = debugger->GetMemoryDumper();
		FrozenAddressManager* freezer = debugger->GetFrozenAddressManager(CpuType::Atari);

		//$94-$97 are written every frame: $95-$96 are frozen, one of them through the stack page
		memory->SetMemoryValue(MemoryType::AtariWorkRam, 0x15, 0x5A);
		memory->SetMemoryValue(MemoryType::AtariWorkRam, 0x16, 0xA5);
		memory->SetMemoryValue(MemoryType::AtariWorkRam, 0x17, 0x11);
		freezer->UpdateFrozenAddresses(0x95, 0x95, true);
		freezer->UpdateFrozenAddresses(0x196, 0x196, true);
		Run();
		bool ok = _ram[5] == 0x5A && _ram[6] == 0xA5 && _ram[7] == 0x3F;
		freezer->UpdateFrozenAddresses(0x95, 0x96, false);
		Run();
		ok &= _ram[5] != 0x5A && _ram[6] != 0xA5;
		Check("frozen memory", ok);
		_test.Emu.StopDebugger();
	}

protected:
	void RunChecks() override
	{
		CheckJoysticks();
		CheckSwitches();
		CheckPaddles();
		CheckDrivingControllers();
		CheckKeypads();
		CheckDetection();
		CheckCheats();
		CheckFreeze();
	}
};

class InputChecks7800 final : public BaseInputChecks
{
private:
	void Run(int frames = 3) { RunFrames(MemoryType::AtariWorkRam, 0x0A00, frames); } //$2200-$221F

	void SetControllers(ControllerType type)
	{
		Atari7800Config& cfg = _test.GetConfig7800();
		cfg.Port1.Type = type;
		cfg.Port2.Type = type;
		_input = {};
		_test.Console->GetControlManager()->UpdateControlDevices();
		Run();
	}

	void CheckJoysticks()
	{
		SetControllers(ControllerType::Atari7800Joystick);
		bool ok = _ram[8] == 0xFF;
		for(int i = 0; i < 6; i++) {
			//INPT0-3: 0 when released, INPT4-5: 1
			ok &= (_ram[i] & 0x80) == (i < 4 ? 0 : 0x80);
		}
		for(int port = 0; port < 2; port++) {
			for(int i = 0; i < 4; i++) {
				_input.Buttons[port] = 1 << i;
				Run();
				ok &= _ram[8] == (0xFF & ~(port == 0 ? 0x10 << i : 0x01 << i));
			}
			_input.Buttons[port] = 0;
		}
		Check("joysticks: directions", ok);

		ok = true;
		for(int port = 0; port < 2; port++) {
			for(int button = 0; button < 2; button++) {
				//INPT0 = left port's button 2, INPT1 = its button 1, INPT2-3: right port
				_input.Buttons[port] = 0x10 << button;
				Run();
				for(int i = 0; i < 4; i++) {
					ok &= (_ram[i] & 0x80) == (i == port * 2 + (1 - button) ? 0x80 : 0);
				}
				for(int i = 0; i < 2; i++) {
					//The 2600's button: only in the one-button mode
					ok &= (_ram[4 + i] & 0x80) && (_ram[6 + i] & 0x80) == (i == port ? 0 : 0x80);
				}
			}
			_input.Buttons[port] = 0;
		}
		Check("joysticks: both buttons, in the two-button and one-button modes", ok);
	}

	void CheckSwitches()
	{
		//SWCHB: 0 = reset, 1 = select, 3 = pause (0 when pressed), 6-7 = difficulty A (1) or B (0)
		static constexpr struct
		{
			uint8_t Mask, Pressed;
		} expected[5] = { { 0x02, 0 }, { 0x01, 0 }, { 0x08, 0 }, { 0x40, 0x40 }, { 0x80, 0x80 } };
		SetControllers(ControllerType::Atari7800Joystick);
		uint8_t released = _ram[9];
		bool ok = (released & 0xCB) == 0x0B;
		for(int i = 0; i < 5; i++) {
			_input.Buttons[2] = 1 << i;
			Run();
			ok &= _ram[9] == ((released & ~expected[i].Mask) | expected[i].Pressed);
		}
		_input.Buttons[2] = 0;
		Check("console switches", ok);
	}

	void CheckLightGun()
	{
		SetControllers(ControllerType::Atari7800LightGun);
		_input.LightGun = { -1, -1 };
		Run();
		bool ok = _ram[10] == 0;

		//The sensor sees the beam 14 lines above the point the gun is aimed at
		for(int y : { 40, 100, 180 }) {
			for(int x : { 40, 100, 300 }) {
				_input.LightGun = { (int16_t)x, (int16_t)y };
				Run();
				int line = _ram[10];
				ok &= line >= y - 14 && line <= y - 12;
			}
		}

		//The trigger is on the pin of the joystick's up direction
		_input.Buttons[0] = 0x01;
		Run();
		ok &= (_ram[8] & 0x10) != 0;
		_input.Buttons[0] = 0;
		Run();
		ok &= (_ram[8] & 0x10) == 0;
		Check("light gun: position and trigger", ok);
	}

	void CheckCheats()
	{
		uint8_t original = _test.Console->GetMemoryManager()->DebugRead(0xF800);
		SetCheat("F800:5A");
		bool ok = Read(0xF800) == 0x5A;
		SetCheat("F800:5C:" + HexUtilities::ToHex(original));
		ok &= Read(0xF800) == 0x5C;
		SetCheat("F800:5D:" + HexUtilities::ToHex((uint8_t)(original + 1)));
		ok &= Read(0xF800) == original;
		SetCheat("0050:5E"); //Zero page...
		ok &= Read(0x2050) == 0x5E; //...and another address of the same byte
		_test.Emu.GetCheatManager()->ClearCheats();
		ok &= Read(0xF800) == original;
		Check("cheats: value, compare, mirrored address", ok);
	}

	void CheckFreeze()
	{
		_test.Emu.InitDebugger();
		Debugger* debugger = _test.Emu.InternalGetDebugger();
		_test.Emu.GetSettings()->SetDebuggerFlag(DebuggerFlags::AtariDebuggerEnabled, true);
		MemoryDumper* memory = debugger->GetMemoryDumper();
		FrozenAddressManager* freezer = debugger->GetFrozenAddressManager(CpuType::Atari);

		//The program increments $50 (also at $2050), $180 and $490 (the RAM of another chip) every frame
		static constexpr struct
		{
			uint16_t Addr;
			MemoryType Type;
			uint32_t Offset;
		} counters[3] = { { 0x2050, MemoryType::AtariWorkRam, 0x850 }, { 0x180, MemoryType::AtariWorkRam, 0x980 }, { 0x490, MemoryType::AtariRiotRam, 0x10 } };
		bool ok = true;
		for(auto& counter : counters) {
			memory->SetMemoryValue(counter.Type, counter.Offset, 0x20);
			Run();
			ok &= memory->GetMemoryValue(counter.Type, counter.Offset) == 0x23;
			freezer->UpdateFrozenAddresses(counter.Addr, counter.Addr, true);
			Run();
			ok &= memory->GetMemoryValue(counter.Type, counter.Offset) == 0x23;
			freezer->UpdateFrozenAddresses(counter.Addr, counter.Addr, false);
			Run();
			ok &= memory->GetMemoryValue(counter.Type, counter.Offset) == 0x26;
		}
		Check("frozen memory", ok);
		_test.Emu.StopDebugger();
	}

protected:
	void RunChecks() override
	{
		CheckJoysticks();
		CheckSwitches();
		CheckLightGun();
		SetControllers(ControllerType::Atari7800Joystick);
		CheckCheats();
		CheckFreeze();
	}
};

int main(int argc, char** argv)
{
	vector<string> args(argv + 1, argv + argc);
	fs::path home = fs::temp_directory_path() / ("atari-check-" + std::to_string(getpid()));
	fs::create_directories(home);
	FolderUtilities::SetHomeFolder(home.string());
	MessageManager::SetOptions(false, false);

	int result = 2;
	if(args.size() >= 3 && args[0] == "carts") {
		result = CheckCarts(args[1], args[2], args.size() > 3 && args[3] == "--record");
	} else if(args.size() == 2 && args[0] == "inputs") {
		fs::path rom2600 = fs::path(args[1]) / "inputs.a26";
		fs::path rom7800 = fs::path(args[1]) / "inputs.a78";
		result = fs::exists(rom7800) ? InputChecks7800().RunAll(rom7800.string()) : InputChecks().RunAll(rom2600.string());
	} else {
		std::cerr << "usage: atari-check carts DIR EXPECTED [--record] | atari-check inputs DIR\n";
	}
	fs::remove_all(home);
	return result;
}
