// roundtrip.cpp - find emulation state that save states do not capture (NES, Game Boy,
// SNES, SMS/Game Gear/SG-1000, PC Engine, WonderSwan, Mega Drive).
//
// For each ROM:
//   1. console A: load the ROM, run W frames, take a save state S (the same
//      Serializer stream Emulator::Serialize uses).
//   2. A runs K more frames; its full state (Text serializer format) is recorded
//      after every frame.
//   3. console B: a *fresh* console loads the same ROM, loads S, and runs the
//      same K frames.  Its state is compared with A's after every frame.
// Anything that affects emulation but is not in the save state makes B diverge
// from A.  Such a bug also breaks rewind, netplay, movies and the history viewer.
// The first divergent frame and the first differing state fields are reported.
//
// No input is applied, so the ROMs must run on their own (test ROMs do).
//
// The console type is chosen by extension: .nes -> NesConsole, .gb/.gbc -> Gameboy,
// .sfc/.smc -> SnesConsole, .sms/.gg/.sg -> SmsConsole, .pce -> PceConsole,
// .ws/.wsc -> WsConsole, .md/.gen -> MdConsole. Directories are searched recursively.
// EmulationFlags::TestMode is set (as the CI test runner does), so power-on state that
// is otherwise random (e.g. the SMS VDP's start scanline) is fixed.
//
// Usage: roundtrip [--warmup W] [--frames K] [--lines N] <rom | dir> ...

#include "pch.h"
#include <filesystem>
#include <iostream>
#include <sstream>
#include <fstream>
#include <map>
// Test-tool-only access to Emulator::_isRunAheadFrame (see main). Standard headers
// are already included via pch.h, so only MesenCE headers see this.
#define private public
#include "Shared/Emulator.h"
#undef private
#include "Shared/SaveStateManager.h"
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
#include "Utilities/FolderUtilities.h"
#include "state_compare.h"

namespace fs = std::filesystem;
using namespace StateCompare;

static string Ext(const fs::path& p)
{
	string ext = p.extension().string();
	std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
	return ext;
}

static shared_ptr<IConsole> MakeConsole(Emulator& emu, const fs::path& rom)
{
	string ext = Ext(rom);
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
	} else if(ext == ".md" || ext == ".gen") {
		return std::make_shared<MdConsole>(&emu);
	}
	return nullptr;
}

static bool IsRom(const fs::path& p)
{
	static const vector<string> exts = { ".nes", ".gb", ".gbc", ".sfc", ".smc", ".sms", ".gg", ".sg", ".pce", ".ws", ".wsc", ".md", ".gen" };
	return std::find(exts.begin(), exts.end(), Ext(p)) != exts.end();
}

static vector<uint8_t> ReadFile(const fs::path& path)
{
	std::ifstream in(path, std::ios::binary);
	return vector<uint8_t>(std::istreambuf_iterator<char>(in), {});
}

int main(int argc, char* argv[])
{
	int warmup = 60, frames = 120, maxLines = 8;
	vector<fs::path> roms;
	for(int i = 1; i < argc; i++) {
		string a = argv[i];
		if(a == "--warmup" && i + 1 < argc) {
			warmup = std::stoi(argv[++i]);
		} else if(a == "--frames" && i + 1 < argc) {
			frames = std::stoi(argv[++i]);
		} else if(a == "--lines" && i + 1 < argc) {
			maxLines = std::stoi(argv[++i]);
		} else if(fs::is_directory(a)) {
			for(const auto& e : fs::recursive_directory_iterator(a)) {
				if(IsRom(e.path())) {
					roms.push_back(e.path());
				}
			}
		} else {
			roms.push_back(a);
		}
	}
	std::sort(roms.begin(), roms.end());
	if(roms.empty()) {
		std::cerr << "usage: roundtrip [--warmup W] [--frames K] [--lines N] <rom | dir> ...\n";
		return 2;
	}

	fs::path home = fs::temp_directory_path() / "mesen-roundtrip-home";
	fs::create_directories(home);
	FolderUtilities::SetHomeFolder(home.string());
	Emulator emu;
	emu.Initialize(false);
	emu.GetSettings()->SetFlag(EmulationFlags::TestMode);
	// Consoles here are driven directly (no emulation thread, no video decoder thread).
	// Run-ahead mode emulates frames fully but skips frame/audio output, which is what
	// a headless frame loop needs: otherwise VideoDecoder::UpdateFrame waits forever
	// for a decode thread that is not running.
	emu._isRunAheadFrame = true;

	int ok = 0, diverged = 0, skipped = 0;
	for(const fs::path& rom : roms) {
		string name = rom.parent_path().filename().string() + "/" + rom.filename().string();
		vector<uint8_t> romData = ReadFile(rom);
		VirtualFile fileA(romData.data(), romData.size(), rom.filename().string());
		shared_ptr<IConsole> consoleA = MakeConsole(emu, rom);
		IConsole& a = *consoleA;
		// Register the console being driven as the emulator's current console, as
		// Emulator::InitConsole does: some hardware (e.g. the MBC3 RTC) reads time via
		// Emulator::GetMasterClock(), which forwards to it.
		emu._console.reset(consoleA);
		if(a.LoadRom(fileA) != LoadRomResult::Success) {
			std::cout << "SKIP  " << name << " (load failed)\n";
			skipped++;
			continue;
		}
		for(int i = 0; i < warmup; i++) {
			a.RunFrame();
		}
		string snapshot = SaveState(a, SerializeFormat::Binary);
		vector<string> expected;
		expected.reserve(frames);
		for(int i = 0; i < frames; i++) {
			a.RunFrame();
			expected.push_back(SaveState(a, SerializeFormat::Binary));
		}

		VirtualFile fileB(romData.data(), romData.size(), rom.filename().string());
		shared_ptr<IConsole> consoleB = MakeConsole(emu, rom);
		IConsole& b = *consoleB;
		emu._console.reset(consoleB);
		if(b.LoadRom(fileB) != LoadRomResult::Success || !LoadState(b, snapshot)) {
			std::cout << "SKIP  " << name << " (state load failed)\n";
			skipped++;
			continue;
		}
		int badFrame = -1;
		string actual;
		for(int i = 0; i < frames; i++) {
			b.RunFrame();
			actual = SaveState(b, SerializeFormat::Binary);
			if(!SameBehaviour(expected[i], actual)) {
				badFrame = i;
				break;
			}
		}

		if(badFrame < 0) {
			ok++;
			continue;
		}
		diverged++;
		std::cout << "DIVERGE " << name << " at frame +" << (badFrame + 1) << " after load\n";
		std::cout << DiffFields(expected[badFrame], actual, maxLines);
	}
	// Drop the last console while the emulator's sound mixer still exists: some
	// consoles (e.g. SmsFmAudio) unregister from it in their destructor. The app does
	// the same through Emulator::Release() before destroying the Emulator.
	emu._console.reset();
	std::cout << "TOTAL: " << ok << " consistent, " << diverged << " diverged, " << skipped << " skipped (of " << roms.size()
				 << ")\n";
	return diverged ? 1 : 0;
}
