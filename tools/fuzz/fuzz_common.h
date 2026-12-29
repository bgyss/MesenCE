// fuzz_common.h - shared setup for the libFuzzer harnesses in tools/fuzz.
#pragma once
#include "pch.h"
#include <filesystem>
#include <csignal>
#include <unistd.h>
// Harness-only access to Emulator::_isRunAheadFrame and _console (as tools/savestate-roundtrip
// does). Standard headers are already included via pch.h, so only MesenCE headers see this.
#define private public
#include "Shared/Emulator.h"
#undef private
#include "Shared/EmuSettings.h"
#include "Shared/MessageManager.h"
#include "NES/NesConsole.h"
#include "Gameboy/Gameboy.h"
#include "SNES/SnesConsole.h"
#include "SMS/SmsConsole.h"
#include "PCE/PceConsole.h"
#include "WS/WsConsole.h"
#include "MD/MdConsole.h"
#include "Utilities/VirtualFile.h"
#include "Utilities/FolderUtilities.h"

namespace Fuzz
{

	// libc++'s hardening assertions end in __builtin_trap (SIGTRAP on arm64, SIGILL on x86-64).
	// libFuzzer has no SIGTRAP handler, so without this a failed bounds check kills the process with
	// no crash file or stack. Turn it into an abort, which libFuzzer reports and saves.
	inline void OnTrap(int)
	{
		const char msg[] = "==fuzz== SIGTRAP: a libc++ hardening assertion (out-of-bounds container access) or a trap\n";
		ssize_t ignored = write(2, msg, sizeof(msg) - 1);
		(void)ignored;
		abort();
	}
	inline const bool TrapHandlerInstalled = (signal(SIGTRAP, OnTrap), true);

	// One emulator for the whole fuzzing process, driven without its threads.
	inline Emulator& Emu()
	{
		static Emulator* emu = [] {
			std::filesystem::path home = std::filesystem::temp_directory_path() / "mesen-fuzz-home";
			std::filesystem::create_directories(home);
			FolderUtilities::SetHomeFolder(home.string());
			Emulator* e = new Emulator();
			e->Initialize(false);
			e->GetSettings()->SetFlag(EmulationFlags::TestMode);
			e->_isRunAheadFrame = true;
			return e;
		}();
		return *emu;
	}

	// The file extension a console's loader expects for this harness's system.
	inline string Extension(const string& system)
	{
		if(system == "nes") {
			return ".nes";
		}
		if(system == "snes") {
			return ".sfc";
		}
		if(system == "gb") {
			return ".gbc";
		}
		if(system == "pce") {
			return ".pce";
		}
		if(system == "sms") {
			return ".sms";
		}
		if(system == "ws") {
			return ".wsc";
		}
		if(system == "32x") {
			return ".32x";
		}
		return ".md";
	}

	inline shared_ptr<IConsole> MakeConsole(const string& system)
	{
		Emulator* emu = &Emu();
		if(system == "nes") {
			return std::make_shared<NesConsole>(emu);
		}
		if(system == "snes") {
			return std::make_shared<SnesConsole>(emu);
		}
		if(system == "gb") {
			return std::make_shared<Gameboy>(emu);
		}
		if(system == "pce") {
			return std::make_shared<PceConsole>(emu);
		}
		if(system == "sms") {
			return std::make_shared<SmsConsole>(emu);
		}
		if(system == "ws") {
			return std::make_shared<WsConsole>(emu);
		}
		return std::make_shared<MdConsole>(emu);
	}

	// Load data as a ROM into a fresh console registered as the emulator's current console
	// (some hardware reads time through Emulator::GetMasterClock). nullptr if the loader refused it.
	inline shared_ptr<IConsole> Load(const string& system, const uint8_t* data, size_t size)
	{
		shared_ptr<IConsole> console = MakeConsole(system);
		Emu()._console.reset(console);
		VirtualFile file(data, size, "fuzz" + Extension(system));
		if(console->LoadRom(file) != LoadRomResult::Success) {
			Emu()._console.reset();
			return nullptr;
		}
		return console;
	}

	// The console must be released while the emulator's sound mixer still exists (see
	// tools/savestate-roundtrip); the emulator itself lives until exit.
	inline void Release(shared_ptr<IConsole>& console)
	{
		console.reset();
		Emu()._console.reset();
	}

	// Frames to run after a successful load: FUZZ_FRAMES (default 0, loaders only).
	inline int Frames()
	{
		static int frames = [] {
			const char* v = getenv("FUZZ_FRAMES");
			return v ? atoi(v) : 0;
		}();
		return frames;
	}

	// A small valid ROM for each system, for the save-state harness.
	inline vector<uint8_t> MinimalRom(const string& system)
	{
		vector<uint8_t> rom;
		if(system == "nes") {
			// iNES, mapper 0: 16 KB PRG (an infinite loop at the reset vector), 8 KB CHR
			rom = { 'N', 'E', 'S', 0x1A, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
			vector<uint8_t> prg(0x4000, 0xEA);
			prg[0] = 0x4C;
			prg[1] = 0x00;
			prg[2] = 0xC0; // JMP $C000
			prg[0x3FFC] = 0x00;
			prg[0x3FFD] = 0xC0;
			prg[0x3FFA] = 0x00;
			prg[0x3FFB] = 0xC0;
			prg[0x3FFE] = 0x00;
			prg[0x3FFF] = 0xC0;
			rom.insert(rom.end(), prg.begin(), prg.end());
			rom.insert(rom.end(), 0x2000, 0);
		} else if(system == "snes") {
			// 32 KB LoROM: header at $7FC0, reset vector at $8000 (BRA -2)
			rom.assign(0x8000, 0);
			memcpy(&rom[0x7FC0], "MESEN FUZZ           ", 21);
			rom[0x7FD5] = 0x20;
			rom[0x7FD7] = 0x08;
			rom[0x7FDC] = 0xFF;
			rom[0x7FDD] = 0xFF; // checksum complement
			rom[0x7FFC] = 0x00;
			rom[0x7FFD] = 0x80;
			rom[0x0000] = 0x80;
			rom[0x0001] = 0xFE;
		} else if(system == "gb") {
			// 32 KB, no MBC: JR -2 at the entry point
			rom.assign(0x8000, 0);
			rom[0x100] = 0x18;
			rom[0x101] = 0xFE;
			memcpy(&rom[0x134], "MESENFUZZ", 9);
		} else {
			// 128 KB Mega Drive cartridge: "SEGA" header, an infinite loop at the entry point
			rom.assign(0x20000, 0);
			auto put32 = [&](size_t at, uint32_t v) {
				rom[at] = v >> 24;
				rom[at + 1] = v >> 16;
				rom[at + 2] = v >> 8;
				rom[at + 3] = v;
			};
			put32(0, 0x00FFFE00);
			put32(4, 0x00000200);
			memcpy(&rom[0x100], "SEGA MEGA DRIVE ", 16);
			put32(0x1A0, 0);
			put32(0x1A4, 0x1FFFF);
			rom[0x200] = 0x60;
			rom[0x201] = 0xFE; // BRA.S -2
		}
		return rom;
	}

} // namespace Fuzz
