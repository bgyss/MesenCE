#include "pch.h"
#include "Saturn/Debugger/SaturnTraceLogger.h"
#include "Saturn/SaturnConsole.h"

static TraceLogPpuState GetPpuState(SaturnConsole* console)
{
	uint32_t scanline = 0;
	uint32_t cycle = 0;
	console->GetCore()->GetScreenPosition(scanline, cycle);
	return { cycle, cycle, (int32_t)scanline, console->GetFrameCount() };
}

SaturnSh2TraceLogger::SaturnSh2TraceLogger(Debugger* debugger, IDebugger* cpuDebugger, SaturnConsole* console, CpuType cpuType) : Sh2TraceLogger(debugger, cpuDebugger, nullptr, cpuType)
{
	_console = console;
}

void SaturnSh2TraceLogger::LogPpuState()
{
	_ppuState[_currentPos] = GetPpuState(_console);
}

SaturnM68kTraceLogger::SaturnM68kTraceLogger(Debugger* debugger, IDebugger* cpuDebugger, SaturnConsole* console, CpuType cpuType) : MdM68kTraceLogger(debugger, cpuDebugger, nullptr, cpuType)
{
	_console = console;
}

void SaturnM68kTraceLogger::LogPpuState()
{
	_ppuState[_currentPos] = GetPpuState(_console);
}
