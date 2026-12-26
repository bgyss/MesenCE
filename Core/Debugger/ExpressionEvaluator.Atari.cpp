#include "pch.h"
#include "Atari/Debugger/AtariDebugger.h"
#include "Atari/AtariTypes.h"
#include "Debugger/ExpressionEvaluator.h"

unordered_map<string, int64_t>& ExpressionEvaluator::GetAtariTokens()
{
	static unordered_map<string, int64_t> supportedTokens = {
		{ "a", EvalValues::RegA },
		{ "x", EvalValues::RegX },
		{ "y", EvalValues::RegY },
		{ "ps", EvalValues::RegPS },
		{ "sp", EvalValues::RegSP },
		{ "pc", EvalValues::RegPC },
		{ "irq", EvalValues::Irq },
		{ "nmi", EvalValues::Nmi },
		{ "frame", EvalValues::PpuFrameCount },
		{ "cycle", EvalValues::PpuCycle },
		{ "scanline", EvalValues::PpuScanline },
		{ "verticalblank", EvalValues::VerticalBlank },
		{ "pscarry", EvalValues::RegPS_Carry },
		{ "pszero", EvalValues::RegPS_Zero },
		{ "psinterrupt", EvalValues::RegPS_Interrupt },
		{ "psdecimal", EvalValues::RegPS_Decimal },
		{ "psoverflow", EvalValues::RegPS_Overflow },
		{ "psnegative", EvalValues::RegPS_Negative },
	};

	return supportedTokens;
}

int64_t ExpressionEvaluator::GetAtariTokenValue(int64_t token, EvalResultType& resultType)
{
	auto ppu = [this]() -> AtariVideoState {
		AtariVideoState ppu;
		((AtariDebugger*)_cpuDebugger)->GetPpuState(ppu);
		return ppu;
	};

	AtariCpuState& s = (AtariCpuState&)((AtariDebugger*)_cpuDebugger)->GetState();
	switch(token) {
		case EvalValues::RegA: return s.A;
		case EvalValues::RegX: return s.X;
		case EvalValues::RegY: return s.Y;
		case EvalValues::RegSP: return s.SP;
		case EvalValues::RegPS: return s.PS;
		case EvalValues::RegPC: return s.PC;
		case EvalValues::Nmi: return ReturnBool(s.NmiLine, resultType);
		case EvalValues::Irq: return ReturnBool(s.IrqLine, resultType);

		case EvalValues::PpuFrameCount: return ppu().FrameCount;
		case EvalValues::PpuCycle: return ppu().Cycle;
		case EvalValues::PpuScanline: return ppu().Scanline;
		case EvalValues::VerticalBlank: return ReturnBool(ppu().Vblank, resultType);

		case EvalValues::RegPS_Carry: return ReturnBool(s.PS & M6502Flags::Carry, resultType);
		case EvalValues::RegPS_Zero: return ReturnBool(s.PS & M6502Flags::Zero, resultType);
		case EvalValues::RegPS_Interrupt: return ReturnBool(s.PS & M6502Flags::Interrupt, resultType);
		case EvalValues::RegPS_Decimal: return ReturnBool(s.PS & M6502Flags::Decimal, resultType);
		case EvalValues::RegPS_Overflow: return ReturnBool(s.PS & M6502Flags::Overflow, resultType);
		case EvalValues::RegPS_Negative: return ReturnBool(s.PS & M6502Flags::Negative, resultType);

		default: return 0;
	}
}
