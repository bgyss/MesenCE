// check.cpp - bytes of Work RAM that are frozen in the memory viewer (FrozenAddressManager) must hold
// against every kind of 68000 write, and only those bytes. The built-in cartridge below writes to
// Work RAM in a loop; each scenario fills the written bytes with a marker, freezes some of them, runs
// a few frames, then checks which bytes still hold the marker.
//
// Usage: md-freeze-check   (exit 1 on any mismatch)

#include "pch.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <unistd.h>
#define private public
#include "Shared/Emulator.h"
#undef private
#include "Shared/EmuSettings.h"
#include "Shared/MessageManager.h"
#include "Debugger/Debugger.h"
#include "Debugger/FrozenAddressManager.h"
#include "Debugger/MemoryDumper.h"
#include "Utilities/VirtualFile.h"
#include "Utilities/FolderUtilities.h"

namespace fs = std::filesystem;

// clang-format off
static constexpr uint16_t Program[] = {
	0x46FC, 0x2700,                 //       move.w  #$2700,sr
	0x7000,                         //       moveq   #0,d0
	0x13C0, 0x00FF, 0xE0A3,         //       move.b  d0,$FFE0A3 (the loop reads it)
	0x5280,                         // loop: addq.l  #1,d0
	0x1200, 0xE149, 0x1200,         //       d1.w = d0's low byte, twice
	0x3401, 0x4842, 0x3401, 0x2602, //       d2.l = d3.l = d0's low byte, four times
	0x33C1, 0x00FF, 0xE044,         //       move.w  d1,$FFE044
	0x13C0, 0x00FF, 0xE050,         //       move.b  d0,$FFE050
	0x13C0, 0x00FF, 0xE051,         //       move.b  d0,$FFE051
	0x23C2, 0x00FF, 0xE060,         //       move.l  d2,$FFE060
	0x33C1, 0x00E0, 0xE070,         //       move.w  d1,$E0E070 (another copy of Work RAM)
	0x13C0, 0x00F5, 0xE080,         //       move.b  d0,$F5E080 (another copy of Work RAM)
	0x48F9, 0x000C, 0x00FF, 0xE090, //       movem.l d2-d3,$FFE090
	0x5239, 0x00FF, 0xE0A3,         //       addq.b  #1,$FFE0A3
	0x31C1, 0xE0B0,                 //       move.w  d1,$E0B0.w
	0x6000, 0xFFB8,                 //       bra     loop
	0x4E73                          //       rte (every exception vector)
};
// clang-format on

static constexpr uint8_t Marker = 0xA5;
static const vector<uint32_t> WrittenBytes = { 0xE044, 0xE045, 0xE050, 0xE051, 0xE060, 0xE061, 0xE062, 0xE063, 0xE070, 0xE071, 0xE080, 0xE090, 0xE093, 0xE094, 0xE097, 0xE0A3, 0xE0B0, 0xE0B1 };

struct AddressRange
{
	uint32_t Start; //68000 addresses
	uint32_t End;
};

struct Scenario
{
	string Name;
	vector<AddressRange> Freeze;
	vector<AddressRange> Unfreeze;
	vector<uint32_t> Held; //Work RAM offsets that must keep the marker (all other written bytes must change)
};

static void WriteRom(string path)
{
	vector<uint8_t> rom(0x20000);
	auto write32 = [&](uint32_t addr, uint32_t value) {
		for(int i = 0; i < 4; i++) {
			rom[addr + i] = (uint8_t)(value >> (24 - i * 8));
		}
	};
	uint32_t rte = 0x200 + (uint32_t)sizeof(Program) - 2;
	for(uint32_t i = 0; i < 64; i++) {
		write32(i * 4, i == 0 ? 0xFFFFFE : (i == 1 ? 0x200 : rte));
	}
	string name = "SEGA GENESIS    ";
	std::copy(name.begin(), name.end(), rom.begin() + 0x100);
	write32(0x1A4, 0x1FFFF);
	write32(0x1A8, 0xFF0000);
	write32(0x1AC, 0xFFFFFF);
	rom[0x1F0] = 'U';
	for(size_t i = 0; i < std::size(Program); i++) {
		rom[0x200 + i * 2] = Program[i] >> 8;
		rom[0x201 + i * 2] = (uint8_t)Program[i];
	}
	std::ofstream(path, std::ios::binary).write((char*)rom.data(), rom.size());
}

//Returns the written bytes that no longer hold the marker
static std::set<uint32_t> GetChangedBytes(string rom, Scenario& scenario, uint32_t frames)
{
	Emulator emu;
	emu.GetSettings()->SetFlag(EmulationFlags::TestMode);
	emu.GetSettings()->SetFlag(EmulationFlags::MaximumSpeed);
	MessageManager::SetOptions(false, false);
	emu.Initialize(false);
	emu._isRunAheadFrame = true; //no video decoder thread
	if(!emu.LoadRom(VirtualFile(rom), VirtualFile(), false)) {
		std::cerr << "could not load the test cartridge\n";
		exit(2);
	}
	emu.InitDebugger();
	Debugger* dbg = emu.InternalGetDebugger();
	FrozenAddressManager* frozen = dbg->GetFrozenAddressManager(CpuType::MdM68k);
	for(uint32_t addr : WrittenBytes) {
		dbg->GetMemoryDumper()->SetMemoryValue(MemoryType::MdWorkRam, addr, Marker);
	}
	for(AddressRange& range : scenario.Freeze) {
		frozen->UpdateFrozenAddresses(range.Start, range.End, true);
	}
	for(AddressRange& range : scenario.Unfreeze) {
		frozen->UpdateFrozenAddresses(range.Start, range.End, false);
	}
	emu.SetHeadlessMode(frames);
	emu.Run();

	std::set<uint32_t> changed;
	for(uint32_t addr : WrittenBytes) {
		if(dbg->GetMemoryDumper()->GetMemoryValue(MemoryType::MdWorkRam, addr) != Marker) {
			changed.insert(addr);
		}
	}
	emu.Release();
	return changed;
}

int main()
{
	//Isolated home folder (no user configuration)
	fs::path home = fs::temp_directory_path() / ("md-freeze-check-" + std::to_string(getpid()));
	fs::create_directories(home);
	FolderUtilities::SetHomeFolder(home.string());
	string rom = (home / "freeze.md").string();
	WriteRom(rom);

	vector<Scenario> scenarios = {
		{ "nothing frozen", {}, {}, {} },
		{ "even byte of a 16-bit write", { { 0xFFE044, 0xFFE044 } }, {}, { 0xE044 } },
		{ "odd byte of a 16-bit write", { { 0xFFE045, 0xFFE045 } }, {}, { 0xE045 } },
		{ "both bytes of a 16-bit write", { { 0xFFE044, 0xFFE045 } }, {}, { 0xE044, 0xE045 } },
		{ "8-bit write", { { 0xFFE050, 0xFFE050 } }, {}, { 0xE050 } },
		{ "middle of a 32-bit write", { { 0xFFE061, 0xFFE062 } }, {}, { 0xE061, 0xE062 } },
		{ "movem, read-modify-write, short address", { { 0xFFE090, 0xFFE093 }, { 0xFFE0A3, 0xFFE0A3 }, { 0xFFE0B0, 0xFFE0B0 } }, {}, { 0xE090, 0xE093, 0xE0A3, 0xE0B0 } },
		{ "writes through other copies of Work RAM", { { 0xFFE070, 0xFFE080 } }, {}, { 0xE070, 0xE071, 0xE080 } },
		{ "frozen through another copy of Work RAM", { { 0xE0E044, 0xE0E044 } }, {}, { 0xE044 } },
		{ "all of Work RAM", { { 0xFF0000, 0xFFFFFF } }, {}, WrittenBytes },
		{ "unfrozen again", { { 0xFFE044, 0xFFE063 } }, { { 0xFFE044, 0xFFE062 } }, { 0xE063 } },
	};

	int failures = 0;
	for(Scenario& scenario : scenarios) {
		//Two lengths: a written byte can happen to equal the marker when the run stops
		std::set<uint32_t> changed = GetChangedBytes(rom, scenario, 2);
		changed.merge(GetChangedBytes(rom, scenario, 3));

		std::set<uint32_t> expected(WrittenBytes.begin(), WrittenBytes.end());
		for(uint32_t addr : scenario.Held) {
			expected.erase(addr);
		}
		bool ok = changed == expected;
		failures += ok ? 0 : 1;
		std::cout << (ok ? "ok   " : "FAIL ") << scenario.Name << "\n";
		for(uint32_t addr : WrittenBytes) {
			if(changed.count(addr) != expected.count(addr)) {
				std::cout << "       $" << std::hex << std::uppercase << addr << std::dec << (changed.count(addr) ? " changed but is frozen\n" : " is stuck but isn't frozen\n");
			}
		}
	}

	std::error_code ec;
	fs::remove_all(home, ec);
	return failures ? 1 : 0;
}
