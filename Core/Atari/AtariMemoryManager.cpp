#include "pch.h"
#include "Atari/AtariMemoryManager.h"

AtariMemoryManager::AtariMemoryManager(Emulator* emu, AtariConsole* console, AtariCpu* cpu)
{
	_emu = emu;
	_console = console;
	_cheatManager = emu->GetCheatManager();
	_cpu = cpu;
	_cpuState = &cpu->GetState();
}
