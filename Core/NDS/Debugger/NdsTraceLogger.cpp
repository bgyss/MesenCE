#include "pch.h"
#include "NDS/Debugger/NdsTraceLogger.h"
#include "NDS/NdsConsole.h"
#include "Debugger/DisassemblyInfo.h"
#include "Debugger/Debugger.h"
#include "Debugger/DebugTypes.h"
#include "Utilities/FastString.h"

NdsTraceLogger::NdsTraceLogger(Debugger* debugger, IDebugger* cpuDebugger, NdsConsole* console, CpuType cpuType) : BaseTraceLogger(debugger, cpuDebugger, cpuType)
{
	_ndsConsole = console;
}

RowDataType NdsTraceLogger::GetFormatTagType(string& tag)
{
	if(tag == "CPSR") {
		return RowDataType::CPSR;
	} else if(tag == "Mode") {
		return RowDataType::Mode;
	}

	for(int i = 0; i < 16; i++) {
		if(tag == "R" + std::to_string(i)) {
			return (RowDataType)((int)RowDataType::R0 + i);
		}
	}
	return RowDataType::Text;
}

void NdsTraceLogger::GetTraceRow(string& output, NdsCpuState& cpuState, TraceLogPpuState& ppuState, DisassemblyInfo& disassemblyInfo)
{
	for(RowPart& rowPart : _rowParts) {
		if(rowPart.DataType >= RowDataType::R0 && rowPart.DataType <= RowDataType::R15) {
			WriteIntValue(output, cpuState.R[(int)rowPart.DataType - (int)RowDataType::R0], rowPart);
			continue;
		}

		switch(rowPart.DataType) {
			case RowDataType::CPSR: {
				if(rowPart.DisplayInHex) {
					WriteIntValue(output, cpuState.CPSR.ToInt32(), rowPart);
				} else {
					bool showInactive = (rowPart.MinWidth > 0);
					auto getFlag = [=](bool active, const char* name, const char* inactiveName) { return active ? name : (showInactive ? inactiveName : ""); };

					FastString flags;
					flags.Write(getFlag(cpuState.CPSR.Negative, "N", "n"));
					flags.Write(getFlag(cpuState.CPSR.Zero, "Z", "z"));
					flags.Write(getFlag(cpuState.CPSR.Carry, "C", "c"));
					flags.Write(getFlag(cpuState.CPSR.Overflow, "V", "v"));
					flags.Write(getFlag(cpuState.CPSR.Thumb, "T", "t"));
					flags.Write(getFlag(cpuState.CPSR.FiqDisable, "F", "f"));
					flags.Write(getFlag(cpuState.CPSR.IrqDisable, "I", "i"));
					WriteStringValue(output, flags.ToString(), rowPart);
				}
				break;
			}

			case RowDataType::Mode: {
				string mode = "???";
				switch(cpuState.CPSR.Mode) {
					case GbaCpuMode::User: mode = "USR"; break;
					case GbaCpuMode::Fiq: mode = "FIQ"; break;
					case GbaCpuMode::Irq: mode = "IRQ"; break;
					case GbaCpuMode::Supervisor: mode = "SVC"; break;
					case GbaCpuMode::Abort: mode = "ABT"; break;
					case GbaCpuMode::Undefined: mode = "UND"; break;
					case GbaCpuMode::System: mode = "SYS"; break;
				}
				WriteStringValue(output, mode, rowPart);
				break;
			}

			default: ProcessSharedTag(rowPart, output, cpuState, ppuState, disassemblyInfo); break;
		}
	}
}

void NdsTraceLogger::LogPpuState()
{
	uint32_t clock = _ndsConsole->GetLineClock();
	_ppuState[_currentPos] = { clock / NdsConsole::ClocksPerDot, clock, (int32_t)_ndsConsole->GetCore()->GetScanline(), _ndsConsole->GetFrameCount() };
}
