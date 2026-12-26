#pragma once
#include "pch.h"
#include "Debugger/BaseTraceLogger.h"
#include "NDS/NdsTypes.h"

class DisassemblyInfo;
class Debugger;
class NdsConsole;

class NdsTraceLogger : public BaseTraceLogger<NdsTraceLogger, NdsCpuState>
{
private:
	NdsConsole* _ndsConsole = nullptr;

protected:
	RowDataType GetFormatTagType(string& tag) override;

public:
	NdsTraceLogger(Debugger* debugger, IDebugger* cpuDebugger, NdsConsole* console, CpuType cpuType);

	void GetTraceRow(string& output, NdsCpuState& cpuState, TraceLogPpuState& ppuState, DisassemblyInfo& disassemblyInfo);
	void LogPpuState();

	__forceinline uint32_t GetProgramCounter(NdsCpuState& state) { return state.Pipeline.Execute.Address; }
	__forceinline uint64_t GetCycleCount(NdsCpuState& state) { return state.CycleCount; }
	__forceinline uint8_t GetStackPointer(NdsCpuState& state) { return (uint8_t)state.R[13]; }
};
