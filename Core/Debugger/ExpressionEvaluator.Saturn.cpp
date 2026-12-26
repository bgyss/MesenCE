#include "pch.h"
#include "Debugger/ExpressionEvaluator.h"
#include "Saturn/Debugger/SaturnDebugger.h"
#include "Saturn/SaturnTypes.h"

//The same processors as the 32X and the Mega Drive
unordered_map<string, int64_t>& ExpressionEvaluator::GetSaturnTokens()
{
	return _cpuType == CpuType::SaturnM68k ? GetMdM68kTokens() : GetSh2Tokens();
}

int64_t ExpressionEvaluator::GetSaturnTokenValue(int64_t token, EvalResultType& resultType)
{
	SaturnDebugger* debugger = (SaturnDebugger*)_cpuDebugger;
	auto ppu = [=]() -> SaturnPpuState {
		SaturnPpuState state;
		debugger->GetPpuState(state);
		return state;
	};

	switch(token) {
		case EvalValues::PpuFrameCount: return ppu().FrameCount;
		case EvalValues::PpuCycle: return ppu().Cycle;
		case EvalValues::PpuScanline: return ppu().Scanline;
	}

	if(_cpuType == CpuType::SaturnM68k) {
		SaturnM68kState& s = (SaturnM68kState&)debugger->GetState();
		if(token >= EvalValues::R0 && token <= EvalValues::R7) {
			return s.D[token - EvalValues::R0];
		} else if(token >= EvalValues::R8 && token <= EvalValues::R15) {
			return s.A[token - EvalValues::R8];
		}

		switch(token) {
			case EvalValues::RegSP: return s.A[7];
			case EvalValues::RegSR: return s.SR;
			case EvalValues::RegPC: return s.PC;
			default: return 0;
		}
	}

	SaturnSh2State& s = (SaturnSh2State&)debugger->GetState();
	if(token >= EvalValues::R0 && token <= EvalValues::R15) {
		return s.R[token - EvalValues::R0];
	}

	switch(token) {
		case EvalValues::RegSP: return s.R[15];
		case EvalValues::RegSR: return s.SR;
		case EvalValues::RegPC: return s.PC;
		case EvalValues::RegPR: return s.PR;
		case EvalValues::RegGBR: return s.GBR;
		case EvalValues::RegVBR: return s.VBR;
		case EvalValues::RegMACH: return s.MACH;
		case EvalValues::RegMACL: return s.MACL;
		default: return 0;
	}
}
