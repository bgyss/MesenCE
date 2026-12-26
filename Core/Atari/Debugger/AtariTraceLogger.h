#pragma once
#include "pch.h"
#include "Debugger/BaseTraceLogger.h"
#include "Atari/AtariTypes.h"

class DisassemblyInfo;
class Debugger;
class AtariConsole;

class AtariTraceLogger : public BaseTraceLogger<AtariTraceLogger, AtariCpuState>
{
private:
	AtariConsole* _console = nullptr;

protected:
	RowDataType GetFormatTagType(string& tag) override;

public:
	AtariTraceLogger(Debugger* debugger, IDebugger* cpuDebugger, AtariConsole* console);

	void GetTraceRow(string& output, AtariCpuState& cpuState, TraceLogPpuState& ppuState, DisassemblyInfo& disassemblyInfo);
	void LogPpuState();

	__forceinline uint32_t GetProgramCounter(AtariCpuState& state) { return state.PC; }
	__forceinline uint64_t GetCycleCount(AtariCpuState& state) { return state.CycleCount; }
	__forceinline uint8_t GetStackPointer(AtariCpuState& state) { return (uint8_t)state.SP; }
};
