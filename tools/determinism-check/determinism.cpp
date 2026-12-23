// determinism.cpp - random-input determinism checks (property-based) for the consoles that run
// without firmware: NES, Game Boy, SNES, SMS/Game Gear/SG-1000, PC Engine, WonderSwan, Mega
// Drive and 32X.
//
// The input is a pure function of (seed, frame, port, button): every button is held for
// stretches whose length depends on the seed, Up+Down and Left+Right are never held together
// (a real pad can't), and only controller ports 1 and 2 are driven (never reset or power).
// For each ROM and seed, console A runs N frames from power-on with that input, and two
// properties are checked frame by frame on the full save state:
//
//   replay:    a fresh console, the same ROM and the same input reach the same state on every
//              frame. Fails on emulation that depends on anything but the ROM and the input:
//              uninitialised memory, state shared between console instances, host time. Power-on
//              RAM is set to zeros (it is random by default, by design).
//   save/load: at K random frames, a save state of A is loaded into a fresh console, which
//              then runs the rest of the frames with the same input. Fails on emulation state
//              missing from Serialize, which also breaks rewind, movies, netplay and the
//              history viewer.
//
// tools/savestate-roundtrip does the save/load check with no input; random input reaches menus,
// gameplay and mapper or bank paths a title screen never touches.
//
// A failure prints the seed and frame and the first differing state fields, then reruns the
// case without input to tell whether the input matters. Rerun one case with --seed S --runs 1.
//
// The console type is chosen by extension (.zip archives by their first ROM). Directories are
// searched recursively. Files that fail to load (e.g. BIOS needed) are skipped.
//
// Usage: determinism [--seed S] [--runs R] [--frames N] [--saves K] [--lines L] [--md-6button]
//                    [--verbose] [--list FILE] <rom | archive | dir> ...
// --list reads one path per line. --verbose prints each run's pad polls and final state hash.

#include "pch.h"
#include <filesystem>
#include <iostream>
#include <fstream>
// Test-tool-only access to Emulator::_isRunAheadFrame and _console (see main). Standard headers
// are already included via pch.h, so only MesenCE headers see this.
#define private public
#include "Shared/Emulator.h"
#undef private
#include "Shared/SaveStateManager.h"
#include "Shared/BaseControlManager.h"
#include "Shared/BaseControlDevice.h"
#include "Shared/Interfaces/IInputProvider.h"
#include "NES/NesConsole.h"
#include "Gameboy/Gameboy.h"
#include "SNES/SnesConsole.h"
#include "SMS/SmsConsole.h"
#include "PCE/PceConsole.h"
#include "WS/WsConsole.h"
#include "MD/MdConsole.h"
#include "Shared/EmuSettings.h"
#include "Utilities/Serializer.h"
#include "Utilities/VirtualFile.h"
#include "Utilities/ArchiveReader.h"
#include "Utilities/FolderUtilities.h"
#include "../savestate-roundtrip/state_compare.h"

namespace fs = std::filesystem;
using namespace StateCompare;

static uint64_t Mix(uint64_t a, uint64_t b, uint64_t c = 0, uint64_t d = 0)
{
	// splitmix64 over the combined words
	uint64_t x = a ^ (b * 0x9E3779B97F4A7C15ull) ^ (c * 0xC2B2AE3D27D4EB4Full) ^ (d * 0x165667B19E3779F9ull);
	x += 0x9E3779B97F4A7C15ull;
	x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
	x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
	return x ^ (x >> 31);
}

class RandomInput final : public IInputProvider
{
	IConsole* _console = nullptr;
	uint64_t _seed = 0;
	bool _enabled = true;

public:
	uint64_t Polls = 0;

	void Attach(IConsole* console, uint64_t seed, bool enabled)
	{
		_console = console;
		_seed = seed;
		_enabled = enabled;
		console->GetControlManager()->RegisterInputProvider(this);
	}

	void Detach()
	{
		if(_console) {
			_console->GetControlManager()->UnregisterInputProvider(this);
			_console = nullptr;
		}
	}

	bool SetInput(BaseControlDevice* device) override
	{
		if(!_enabled || device->GetPort() > 1) {
			return false;
		}
		// Button names: the text state with every button pressed. Devices with coordinates
		// (mice, light guns) are left alone.
		string blank = device->GetTextState();
		if(blank.find(' ') != string::npos) {
			return false;
		}
		int count = 0;
		for(char c : blank) {
			count += c != ':';
		}
		for(int b = 0; b < count; b++) {
			device->SetBit((uint8_t)b);
		}
		string names = device->GetTextState();
		names.erase(std::remove(names.begin(), names.end(), ':'), names.end());
		device->ClearState();

		uint64_t frame = _console->GetFrameCount();
		uint8_t port = device->GetPort();
		vector<bool> pressed(count);
		for(int b = 0; b < count; b++) {
			uint64_t hold = 1 + Mix(_seed, port, b, 0xFFFFFFFFull) % 24;
			pressed[b] = (Mix(_seed, port, b, frame / hold) & 3) == 0;
		}
		size_t dir = names.rfind("UDLR");
		if(dir != string::npos) {
			if(pressed[dir] && pressed[dir + 1]) {
				pressed[dir + 1] = false;
			}
			if(pressed[dir + 2] && pressed[dir + 3]) {
				pressed[dir + 3] = false;
			}
		}
		for(int b = 0; b < count; b++) {
			device->SetBitValue((uint8_t)b, pressed[b]);
		}
		Polls++;
		return true;
	}
};

static string Ext(const string& p)
{
	string ext = fs::path(p).extension().string();
	std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
	return ext;
}

static const vector<string> RomExts = { ".nes", ".gb", ".gbc", ".sfc", ".smc", ".sms", ".gg", ".sg", ".pce", ".ws", ".wsc", ".md", ".gen", ".bin", ".32x" };

static shared_ptr<IConsole> MakeConsole(Emulator& emu, const string& name)
{
	string ext = Ext(name);
	if(ext == ".nes") {
		return std::make_shared<NesConsole>(&emu);
	} else if(ext == ".gb" || ext == ".gbc") {
		return std::make_shared<Gameboy>(&emu);
	} else if(ext == ".sfc" || ext == ".smc") {
		return std::make_shared<SnesConsole>(&emu);
	} else if(ext == ".sms" || ext == ".gg" || ext == ".sg") {
		return std::make_shared<SmsConsole>(&emu);
	} else if(ext == ".pce") {
		return std::make_shared<PceConsole>(&emu);
	} else if(ext == ".ws" || ext == ".wsc") {
		return std::make_shared<WsConsole>(&emu);
	} else if(ext == ".md" || ext == ".gen" || ext == ".bin" || ext == ".32x") {
		return std::make_shared<MdConsole>(&emu);
	}
	return nullptr;
}

struct Rom
{
	string Name;
	string InnerName;
	vector<uint8_t> Data;
};

static bool ReadRom(const fs::path& path, Rom& rom)
{
	rom.Name = path.parent_path().filename().string() + "/" + path.filename().string();
	if(Ext(path.string()) == ".zip" || Ext(path.string()) == ".7z") {
		unique_ptr<ArchiveReader> reader = ArchiveReader::GetReader(path.string());
		if(!reader) {
			return false;
		}
		for(const string& f : reader->GetFileList()) {
			if(std::find(RomExts.begin(), RomExts.end(), Ext(f)) != RomExts.end()) {
				rom.InnerName = f;
				return reader->ExtractFile(f, rom.Data);
			}
		}
		return false;
	}
	rom.InnerName = path.filename().string();
	std::ifstream in(path, std::ios::binary);
	rom.Data.assign(std::istreambuf_iterator<char>(in), {});
	return !rom.Data.empty();
}

static bool IsCandidate(const fs::path& p)
{
	string ext = Ext(p.string());
	return ext == ".zip" || ext == ".7z" || (ext != ".bin" && std::find(RomExts.begin(), RomExts.end(), ext) != RomExts.end());
}

// A save state with the NES mapper's equivalent page encodings made equal (see Canonicalize),
// reduced to a 64-bit hash so a long run needs no per-frame copies.
static uint64_t StateHash(const string& state)
{
	auto fields = ParseState(state);
	Canonicalize(fields);
	uint64_t h = 0xCBF29CE484222325ull;
	for(auto& [key, value] : fields) {
		for(const string* s : { &key, &value }) {
			for(unsigned char c : *s) {
				h = (h ^ c) * 0x100000001B3ull;
			}
			h = (h ^ 0xFF) * 0x100000001B3ull;
		}
	}
	return h;
}

class Checker
{
	Emulator& _emu;
	RandomInput _input;

public:
	explicit Checker(Emulator& emu) : _emu(emu) {}

	// A fresh console with the ROM loaded and the input attached, or nullptr.
	shared_ptr<IConsole> Boot(const Rom& rom, uint64_t seed, bool withInput)
	{
		_input.Detach();
		shared_ptr<IConsole> console = MakeConsole(_emu, rom.InnerName);
		if(!console) {
			return nullptr;
		}
		// Register the console being driven as the emulator's current console, as
		// Emulator::InitConsole does: some hardware (e.g. the MBC3 RTC) reads time via
		// Emulator::GetMasterClock(), which forwards to it.
		_emu._console.reset(console);
		VirtualFile file(rom.Data.data(), rom.Data.size(), rom.InnerName);
		if(console->LoadRom(file) != LoadRomResult::Success) {
			return nullptr;
		}
		_input.Attach(console.get(), seed, withInput);
		return console;
	}

	uint64_t Polls() { return _input.Polls; }

	void Release()
	{
		_input.Detach();
		_emu._console.reset();
	}

	// Run frames [from, to) on a console, returning the state hash after each frame.
	// states (optional) keeps every frame's state, up to 256 MB, so a mismatch that doesn't recur
	// (state outside the console instance, uninitialised memory) can still be shown field by field.
	vector<uint64_t> Run(IConsole& c, int from, int to, std::map<int, string>* snapshots = nullptr, vector<string>* states = nullptr)
	{
		vector<uint64_t> hashes;
		size_t kept = 0;
		for(int f = from; f < to; f++) {
			c.RunFrame();
			string state = SaveState(c);
			hashes.push_back(StateHash(state));
			if(snapshots && snapshots->count(f + 1)) {
				(*snapshots)[f + 1] = state;
			}
			if(states && kept + state.size() <= ((size_t)256 << 20)) {
				kept += state.size();
				states->push_back(std::move(state));
			}
		}
		return hashes;
	}

	// The full state of a console booted from power-on (or from a snapshot) after frame target.
	string StateAt(const Rom& rom, uint64_t seed, bool withInput, const string* snapshot, int start, int target)
	{
		shared_ptr<IConsole> c = Boot(rom, seed, withInput);
		if(!c || (snapshot && !LoadState(*c, *snapshot))) {
			return "";
		}
		for(int f = start; f < target; f++) {
			c->RunFrame();
		}
		return SaveState(*c);
	}
};

static int FirstMismatch(const vector<uint64_t>& expected, size_t offset, const vector<uint64_t>& actual)
{
	for(size_t i = 0; i < actual.size(); i++) {
		if(expected[offset + i] != actual[i]) {
			return (int)i;
		}
	}
	return -1;
}

int main(int argc, char* argv[])
{
	setvbuf(stdout, nullptr, _IOLBF, 0); //one line per ROM, readable while a long --list runs
	uint64_t seed = 1;
	int runs = 1, frames = 600, saves = 3, maxLines = 8;
	bool sixButton = false, verbose = false;
	vector<fs::path> inputs;
	for(int i = 1; i < argc; i++) {
		string a = argv[i];
		if(a == "--seed" && i + 1 < argc) {
			seed = std::stoull(argv[++i]);
		} else if(a == "--runs" && i + 1 < argc) {
			runs = std::stoi(argv[++i]);
		} else if(a == "--frames" && i + 1 < argc) {
			frames = std::stoi(argv[++i]);
		} else if(a == "--saves" && i + 1 < argc) {
			saves = std::stoi(argv[++i]);
		} else if(a == "--lines" && i + 1 < argc) {
			maxLines = std::stoi(argv[++i]);
		} else if(a == "--verbose") {
			verbose = true;
		} else if(a == "--md-6button") {
			sixButton = true;
		} else if(a == "--list" && i + 1 < argc) {
			std::ifstream list(argv[++i]);
			for(string line; std::getline(list, line);) {
				if(!line.empty()) {
					inputs.push_back(line);
				}
			}
		} else if(fs::is_directory(a)) {
			for(const auto& e : fs::recursive_directory_iterator(a)) {
				if(e.is_regular_file() && IsCandidate(e.path())) {
					inputs.push_back(e.path());
				}
			}
		} else {
			inputs.push_back(a);
		}
	}
	std::sort(inputs.begin(), inputs.end());
	if(inputs.empty() || frames < 2) {
		std::cerr << "usage: determinism [--seed S] [--runs R] [--frames N] [--saves K] [--lines L] [--md-6button] [--list FILE] <rom | archive | dir> ...\n";
		return 2;
	}

	fs::path home = fs::temp_directory_path() / "mesen-determinism-home";
	fs::create_directories(home);
	FolderUtilities::SetHomeFolder(home.string());
	Emulator emu;
	emu.Initialize(false);
	EmuSettings* settings = emu.GetSettings();
	settings->SetFlag(EmulationFlags::TestMode);
	// Consoles here are driven directly (no emulation thread, no video decoder thread); see
	// tools/savestate-roundtrip.
	emu._isRunAheadFrame = true;

	// Power-on RAM: all zeros, as the recorded tests use (Core/Shared/RecordedRomTest.cpp). The
	// default is random, by design, and would fail the replay check on every frame.
	settings->GetNesConfig().RamPowerOnState = RamState::AllZeros;
	settings->GetSnesConfig().RamPowerOnState = RamState::AllZeros;
	settings->GetGameboyConfig().RamPowerOnState = RamState::AllZeros;
	settings->GetPcEngineConfig().RamPowerOnState = RamState::AllZeros;
	settings->GetSmsConfig().RamPowerOnState = RamState::AllZeros;
	settings->GetCvConfig().RamPowerOnState = RamState::AllZeros;
	settings->GetMdConfig().RamPowerOnState = RamState::AllZeros;

	// Standard pads in ports 1 and 2 (the C++ defaults are "no controller"; the UI sets these)
	NesConfig nes = settings->GetNesConfig();
	nes.Port1.Type = nes.Port2.Type = ControllerType::NesController;
	settings->SetNesConfig(nes);
	SnesConfig snes = settings->GetSnesConfig();
	snes.Port1.Type = snes.Port2.Type = ControllerType::SnesController;
	settings->SetSnesConfig(snes);
	PcEngineConfig pce = settings->GetPcEngineConfig();
	pce.Port1.Type = ControllerType::PceController;
	settings->SetPcEngineConfig(pce);
	SmsConfig sms = settings->GetSmsConfig();
	sms.Port1.Type = sms.Port2.Type = ControllerType::SmsController;
	settings->SetSmsConfig(sms);
	MdConfig md = settings->GetMdConfig();
	md.Port1.Type = md.Port2.Type = sixButton ? ControllerType::MdController6Buttons : ControllerType::MdController3Buttons;
	settings->SetMdConfig(md);

	Checker checker(emu);
	int ok = 0, failed = 0, skipped = 0, known = 0;
	for(const fs::path& path : inputs) {
		Rom rom;
		if(!ReadRom(path, rom) || std::find(RomExts.begin(), RomExts.end(), Ext(rom.InnerName)) == RomExts.end()) {
			skipped++;
			continue;
		}
		bool romFailed = false, romSkipped = false, romKnown = false;
		for(int r = 0; r < runs && !romFailed && !romSkipped && !romKnown; r++) {
			uint64_t runSeed = seed + r;
			auto fail = [&](const string& what, int frame, const string& expected, const string& actual) {
				// Known, by design: the S3511A cartridge RTC (WonderSwan Bandai 2003, GBA) follows the host's
				// wall clock while running, so its fields change when a second passes between two runs
				// (robustness findings R4). Reported, not counted as a failure, when only RTC fields differ.
				bool hostClock = false;
				if(!expected.empty() && !actual.empty()) {
					std::istringstream all(DiffFields(expected, actual, 1 << 20));
					string line;
					hostClock = true;
					int lines = 0;
					while(std::getline(all, line)) {
						lines++;
						string key = line.substr(0, line.find(':'));
						if(key.find("Rtc.") == string::npos && key.find("rtc.") == string::npos) {
							hostClock = false;
						}
					}
					hostClock = hostClock && lines > 0;
				}
				(hostClock ? romKnown : romFailed) = true;
				std::cout << (hostClock ? "KNOWN " : "FAIL  ") << rom.Name << ": " << what << " differs at frame " << frame
							 << " (--seed " << runSeed << " --runs 1 --frames " << frames << " --saves " << saves << ")"
							 << (hostClock ? " - only the host-clock RTC differs (by design)" : "") << "\n";
				if(!expected.empty() && !actual.empty()) {
					std::cout << DiffFields(expected, actual, maxLines);
				}
			};

			// Console A: the reference run, with snapshots at the save points
			std::map<int, string> snapshots;
			for(int k = 0; k < saves; k++) {
				snapshots[1 + (int)(Mix(runSeed, 0x5A7E, k) % (uint64_t)(frames - 1))] = "";
			}
			shared_ptr<IConsole> a = checker.Boot(rom, runSeed, true);
			if(!a) {
				romSkipped = true;
				break;
			}
			uint64_t polls = checker.Polls();
			vector<string> statesA;
			vector<uint64_t> expected = checker.Run(*a, 0, frames, &snapshots, &statesA);
			a.reset();
			if(verbose) {
				std::cout << "      " << rom.Name << ": seed " << runSeed << ", " << (checker.Polls() - polls)
							 << " pad polls, final state " << std::hex << expected.back() << std::dec << "\n";
			}

			// Replay: power-on, same input
			shared_ptr<IConsole> c = checker.Boot(rom, runSeed, true);
			vector<string> statesC;
			vector<uint64_t> replay = checker.Run(*c, 0, frames, nullptr, &statesC);
			c.reset();
			int bad = FirstMismatch(expected, 0, replay);
			if(bad >= 0) {
				if((size_t)bad < statesA.size() && (size_t)bad < statesC.size()) {
					fail("replay", bad + 1, statesA[bad], statesC[bad]);
					// Does it recur? Two more power-on runs.
					string d = checker.StateAt(rom, runSeed, true, nullptr, 0, bad + 1);
					string e = checker.StateAt(rom, runSeed, true, nullptr, 0, bad + 1);
					std::cout << "    (fields above: the reference run vs the replay; two more power-on runs "
								 << (StateHash(d) == StateHash(e) ? "agree with each other" : "differ too") << ", and the second "
								 << (StateHash(d) == StateHash(statesA[bad]) ? "matches the reference" : (StateHash(d) == StateHash(statesC[bad]) ? "matches the replay" : "matches neither")) << ")\n";
				} else {
					fail("replay", bad + 1, checker.StateAt(rom, runSeed, true, nullptr, 0, bad + 1), checker.StateAt(rom, runSeed, true, nullptr, 0, bad + 1));
					std::cout << "    (the two dumps above are two more power-on runs; if they agree, the state that differs is"
									 " outside the save state)\n";
				}
				break;
			}

			// Save/load at each save point
			for(auto& [frame, snapshot] : snapshots) {
				shared_ptr<IConsole> b = checker.Boot(rom, runSeed, true);
				if(!b || !LoadState(*b, snapshot)) {
					fail("save/load (state load failed)", frame, "", "");
					break;
				}
				vector<uint64_t> after = checker.Run(*b, frame, frames);
				b.reset();
				bad = FirstMismatch(expected, frame, after);
				if(bad < 0) {
					continue;
				}
				int at = frame + bad + 1;
				fail("save/load from frame " + std::to_string(frame), at, checker.StateAt(rom, runSeed, true, nullptr, 0, at), checker.StateAt(rom, runSeed, true, &snapshot, frame, at));

				// Does it need the input? Rerun the same save point with input off throughout.
				std::map<int, string> plain = { { frame, "" } };
				shared_ptr<IConsole> a2 = checker.Boot(rom, runSeed, false);
				vector<uint64_t> exp2 = checker.Run(*a2, 0, frames, &plain);
				a2.reset();
				shared_ptr<IConsole> b2 = checker.Boot(rom, runSeed, false);
				bool loaded = b2 && LoadState(*b2, plain[frame]);
				int bad2 = loaded ? FirstMismatch(exp2, frame, checker.Run(*b2, frame, frames)) : -1;
				std::cout << (bad2 >= 0 ? "    also fails without input (frame " + std::to_string(frame + bad2 + 1) + ")\n" : "    passes without input: the input reaches the state that is lost\n");
				break;
			}
		}
		checker.Release();
		if(romSkipped) {
			std::cout << "SKIP  " << rom.Name << " (load failed)\n";
			skipped++;
		} else if(romFailed) {
			failed++;
		} else if(romKnown) {
			known++;
		} else {
			ok++;
		}
		std::cout.flush();
	}
	std::cout << "TOTAL: " << ok << " passed, " << failed << " failed, " << known << " known (host-clock RTC), " << skipped << " skipped (of " << inputs.size()
				 << "; seed " << seed << ", " << runs << " run(s) of " << frames << " frames, " << saves << " save points)\n";
	return failed ? 1 : 0;
}
