#pragma once
#include "pch.h"
#include "MD/Debugger/MdTraceLogger.h"
#include "MD/Debugger/Sh2TraceLogger.h"

class SaturnConsole;

//The same processors as the 32X and the Mega Drive, with another video chip

class SaturnSh2TraceLogger final : public Sh2TraceLogger
{
private:
	SaturnConsole* _console = nullptr;

public:
	SaturnSh2TraceLogger(Debugger* debugger, IDebugger* cpuDebugger, SaturnConsole* console, CpuType cpuType);

	void LogPpuState() override;
};

class SaturnM68kTraceLogger final : public MdM68kTraceLogger
{
private:
	SaturnConsole* _console = nullptr;

public:
	SaturnM68kTraceLogger(Debugger* debugger, IDebugger* cpuDebugger, SaturnConsole* console, CpuType cpuType);

	void LogPpuState() override;
};
