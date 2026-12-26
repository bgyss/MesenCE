#include "pch.h"
#include "NDS/Debugger/NdsDebugger.h"
#include "NDS/Debugger/NdsDisUtils.h"
#include "NDS/Debugger/NdsTraceLogger.h"
#include "NDS/Input/NdsController.h"
#include "NDS/NdsConsole.h"
#include "GBA/Debugger/GbaAssembler.h"
#include "Debugger/BreakpointManager.h"
#include "Debugger/CallstackManager.h"
#include "Debugger/CodeDataLogger.h"
#include "Debugger/DebugBreakHelper.h"
#include "Debugger/Debugger.h"
#include "Debugger/Disassembler.h"
#include "Debugger/DisassemblyInfo.h"
#include "Debugger/MemoryAccessCounter.h"
#include "Shared/BaseControlManager.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Shared/MemoryOperationType.h"

NdsDebugger::NdsDebugger(Debugger* debugger, CpuType cpuType) : IDebugger(debugger->GetEmulator())
{
	_debugger = debugger;
	_emu = debugger->GetEmulator();
	_console = (NdsConsole*)debugger->GetConsole();
	_core = _console->GetCore();
	_cpuType = cpuType;
	_cpuMemoryType = DebugUtilities::GetCpuMemoryType(cpuType);

	_disassembler = debugger->GetDisassembler();
	_memoryAccessCounter = debugger->GetMemoryAccessCounter();
	_settings = _emu->GetSettings();

	_traceLogger.reset(new NdsTraceLogger(debugger, this, _console, cpuType));
	_callstackManager.reset(new CallstackManager(debugger, this));
	_breakpointManager.reset(new BreakpointManager(debugger, this, cpuType, nullptr));
	_step.reset(new StepRequest());
	_assembler.reset(new GbaAssembler(debugger->GetLabelManager()));
}

NdsDebugger::~NdsDebugger()
{
	//Nothing stays frozen when the debugger's windows are closed
	for(int i = 0; i < (int)NdsMemoryId::Count; i++) {
		_core->SetFrozen((NdsMemoryId)i, 0, UINT32_MAX, false);
	}
}

void NdsDebugger::Reset()
{
	_callstackManager->Clear();
	ResetPrevOpCode();
}

void NdsDebugger::ProcessInstruction()
{
	const NdsInstruction& instruction = _console->GetInstruction(_cpuType);
	uint32_t pc = instruction.Address;
	uint32_t opCode = instruction.OpCode;
	uint8_t flags = instruction.Thumb ? NdsDisUtils::ThumbFlag : 0;

	if(NdsDisUtils::GetOpSize(opCode, flags) == 2) {
		ProcessInstruction<2>(pc, opCode, flags);
	} else {
		ProcessInstruction<4>(pc, opCode, flags);
	}
}

//Second half of a BL or BLX instruction: it was already processed with the first half
void NdsDebugger::ProcessSecondHalf()
{
	uint32_t pc = _console->GetInstruction(_cpuType).Address;
	if(IsStepBack() || IsInsidePreviousInstruction(pc)) {
		return;
	}

	//There was an interrupt between the two halves
	if(pc != _nextProgramCounter) {
		AddressInfo addressInfo = _console->GetAbsoluteAddress(pc, _cpuType);
		ProcessCallStackUpdates(addressInfo, pc);
	}

	uint32_t opCode = 0;
	for(int i = 0; i < 4; i++) {
		opCode |= _console->DebugRead(pc - 2 + i, _cpuType) << (i * 8);
	}
	SetPreviousInstruction(pc - 2, opCode, NdsDisUtils::ThumbFlag);
}

template<uint8_t accessWidth>
void NdsDebugger::ProcessInstruction(uint32_t pc, uint32_t opCode, uint8_t flags)
{
	AddressInfo addressInfo = _console->GetAbsoluteAddress(pc, _cpuType);
	MemoryOperationInfo operation(pc, opCode, MemoryOperationType::ExecOpCode, _cpuMemoryType);
	InstructionProgress.LastMemOperation = operation;
	InstructionProgress.StartCycle = _core->GetClock();

	if(addressInfo.Address >= 0) {
		_memoryAccessCounter->ProcessMemoryExec<accessWidth>(addressInfo, InstructionProgress.StartCycle);
		_disassembler->BuildCache(addressInfo, flags, _cpuType);
	}

	if(pc != _nextProgramCounter || _step->BreakAddress == (int64_t)pc) {
		ProcessCallStackUpdates(addressInfo, pc);
	}

	SetPreviousInstruction(pc, opCode, flags);

	_step->ProcessCpuExec();
	ProcessTimeSteps();
	_debugger->ProcessBreakConditions<accessWidth>(_cpuType, *_step.get(), _breakpointManager.get(), operation, addressInfo);

	if(_core->IsFrameAborted()) {
		//A state was loaded while the debugger was stopped: this instruction won't be run
		return;
	}

	if(_traceLogger->IsEnabled()) {
		NdsCpuState state = _console->GetCpuState(_cpuType);
		DisassemblyInfo disInfo = _disassembler->GetDisassemblyInfo(addressInfo, pc, _prevFlags, _cpuType);
		_traceLogger->Log(state, disInfo, operation, addressInfo);
	}

	if(_cpuType == CpuType::NdsArm9) {
		ProcessTcmAccesses(pc, opCode, flags);
		InstructionProgress.LastMemOperation = operation;
	}
}

//The ARM9's accesses to its own memory (TCM) don't use the bus: the engine doesn't tell when they are made.
//They are processed just before the instruction.
void NdsDebugger::ProcessTcmAccesses(uint32_t pc, uint32_t opCode, uint8_t flags)
{
	NdsMemoryAccess access;
	const uint32_t* regs = _core->GetRegisterValues(NdsCpuId::Arm9);
	if(!NdsDisUtils::GetMemoryAccess(opCode, flags, NdsConsole::FromDebuggerAddress(pc), regs, _core->GetCpsr(NdsCpuId::Arm9), true, access)) {
		return;
	}

	uint16_t registers = access.Registers;
	for(int i = 0; i < access.Count; i++, access.Address += access.Size) {
		int reg = 0;
		while(!(registers & (1 << reg)) && reg < 15) {
			reg++;
		}
		registers &= ~(1 << reg);

		AddressInfo addressInfo = _console->GetAbsoluteAddress(access.Address, _cpuType);
		if(addressInfo.Type != MemoryType::NdsItcm && addressInfo.Type != MemoryType::NdsDtcm) {
			continue;
		}

		uint32_t value = reg == 15 ? pc + access.PcOffset : regs[reg];
		switch(access.Size) {
			case 1: ProcessTcmAccess<1>(access.Address, value & 0xFF, access.IsRead, access.IsWrite); break;
			case 2: ProcessTcmAccess<2>(access.Address, value & 0xFFFF, access.IsRead, access.IsWrite); break;
			case 4: ProcessTcmAccess<4>(access.Address, value, access.IsRead, access.IsWrite); break;
		}
	}
}

template<uint8_t accessWidth>
void NdsDebugger::ProcessTcmAccess(uint32_t addr, uint32_t value, bool isRead, bool isWrite)
{
	if(isRead) {
		uint32_t memoryValue = 0;
		for(int i = 0; i < accessWidth; i++) {
			memoryValue |= _console->DebugRead(addr + i, _cpuType) << (i * 8);
		}
		_debugger->ProcessMemoryRead<CpuType::NdsArm9, accessWidth>(addr, memoryValue, MemoryOperationType::Read);
	}
	if(isWrite) {
		_debugger->ProcessMemoryWrite<CpuType::NdsArm9, accessWidth>(addr, value, MemoryOperationType::Write);
	}
}

template<uint8_t accessWidth>
void NdsDebugger::ProcessRead(uint32_t addr, uint32_t value, MemoryOperationType type)
{
	AddressInfo addressInfo = _console->GetAbsoluteAddress(addr, _cpuType);
	MemoryOperationInfo operation(addr, value, type, _cpuMemoryType);
	InstructionProgress.LastMemOperation = operation;

	if(addressInfo.Address >= 0) {
		_memoryAccessCounter->ProcessMemoryRead<accessWidth>(addressInfo, _core->GetClock());
	}

	if(_traceLogger->IsEnabled()) {
		_traceLogger->LogNonExec(operation, addressInfo);
	}

	_instructionRunning = true;
	_debugger->ProcessBreakConditions<accessWidth>(_cpuType, *_step.get(), _breakpointManager.get(), operation, addressInfo);
	_instructionRunning = false;
}

template<uint8_t accessWidth>
void NdsDebugger::ProcessWrite(uint32_t addr, uint32_t value, MemoryOperationType type)
{
	AddressInfo addressInfo = _console->GetAbsoluteAddress(addr, _cpuType);
	MemoryOperationInfo operation(addr, value, type, _cpuMemoryType);
	InstructionProgress.LastMemOperation = operation;

	_instructionRunning = true;
	_debugger->ProcessBreakConditions<accessWidth>(_cpuType, *_step.get(), _breakpointManager.get(), operation, addressInfo);
	_instructionRunning = false;

	if(addressInfo.Address >= 0) {
		_disassembler->InvalidateCache(addressInfo, _cpuType);
		_memoryAccessCounter->ProcessMemoryWrite<accessWidth>(addressInfo, _core->GetClock());
	}

	if(_traceLogger->IsEnabled()) {
		_traceLogger->LogNonExec(operation, addressInfo);
	}
}

void NdsDebugger::Run()
{
	_step.reset(new StepRequest());
	_stepClock = 0;
	_stepFrameCount = 0;
}

void NdsDebugger::Step(int32_t stepCount, StepType type)
{
	StepRequest step(type);
	_stepClock = 0;
	_stepFrameCount = 0;

	switch(type) {
		case StepType::Step: step.StepCount = stepCount; break;
		case StepType::StepOut: step.BreakAddress = _callstackManager->GetReturnAddress(); break;
		case StepType::StepOver:
			if(NdsDisUtils::IsJumpToSub(_prevOpCode, _prevFlags)) {
				step.BreakAddress = _prevProgramCounter + NdsDisUtils::GetOpSize(_prevOpCode, _prevFlags);
			} else {
				//For any other instruction, step over is the same as step into
				step.StepCount = 1;
			}
			break;

		//These stop before the first instruction that is run after the given time
		case StepType::PpuStep: _stepClock = _core->GetClock() + (uint64_t)stepCount * NdsConsole::ClocksPerDot; break;
		case StepType::PpuScanline: _stepClock = _core->GetClock() + (uint64_t)stepCount * NdsConsole::ClocksPerLine; break;

		case StepType::SpecificScanline:
			step.BreakScanline = stepCount;
			if(_core->GetScanline() == (uint32_t)stepCount) {
				//Already on this line: stop on the one of the next frame
				_stepClock = _core->GetClock() + NdsConsole::ClocksPerLine;
			}
			break;

		//Stops at the end of a frame, when the picture is complete
		case StepType::PpuFrame: _stepFrameCount = stepCount; break;
	}

	_step.reset(new StepRequest(step));
}

void NdsDebugger::ProcessTimeSteps()
{
	if(_step->HasScanlineBreakRequest()) {
		if(InstructionProgress.StartCycle >= _stepClock && _core->GetScanline() == (uint32_t)_step->BreakScanline) {
			_step->Break(BreakSource::PpuStep);
		}
	} else if(_stepClock > 0 && InstructionProgress.StartCycle >= _stepClock) {
		_stepClock = 0;
		_step->Break(BreakSource::PpuStep);
	}
}

void NdsDebugger::ProcessEndOfFrame(bool hasInstructionHooks)
{
	AllowChangeProgramCounter = true;
	InstructionProgress.CurrentCycle = 0;

	if(!IsStepBack()) {
		if(_stepFrameCount > 0) {
			_stepFrameCount--;
			if(_stepFrameCount == 0) {
				_step->Break(BreakSource::PpuStep);
			}
		}

		if(!hasInstructionHooks || _core->IsHalted(NdsConsole::GetCpuId(_cpuType))) {
			//The end of the frame counts as an instruction when the debugger isn't called for the real ones
			_step->ProcessCpuExec();
		}

		if((int)_step->BreakNeeded) {
			_debugger->SleepUntilResume(_cpuType, _step->GetBreakSource());
		}
	}

	if(_debugger->HasBreakRequest()) {
		_debugger->SleepUntilResume(_cpuType, BreakSource::Unspecified);
	}

	AllowChangeProgramCounter = false;
}

StepBackConfig NdsDebugger::GetStepBackConfig()
{
	uint32_t clockRate = _cpuType == CpuType::NdsArm9 ? 2 : 1;
	return {
		_core->GetCpuClock(NdsConsole::GetCpuId(_cpuType)),
		clockRate * NdsConsole::ClocksPerLine,
		clockRate * NdsCore::ClocksPerFrame,
		//The states are big (6.6 MB): only keep those of the last instructions
		clockRate * 24,
		8
	};
}

void NdsDebugger::ProcessCallStackUpdates(AddressInfo& destAddr, uint32_t destPc)
{
	uint32_t returnPc = _prevProgramCounter + NdsDisUtils::GetOpSize(_prevOpCode, _prevFlags);
	if(destPc == returnPc && _step->BreakAddress != (int64_t)destPc) {
		return;
	}

	bool isIndirectJump = NdsDisUtils::IsIndirectJump(_prevOpCode, _prevFlags);
	bool isCall = NdsDisUtils::IsJumpToSub(_prevOpCode, _prevFlags);
	if(isIndirectJump && !isCall) {
		//"MOV LR, PC" then "BX R3" (or a jump to a "BX R3" with BL): LR is the address of the next instruction
		isCall = NdsConsole::ToDebuggerAddress(_core->GetRegister(NdsConsole::GetCpuId(_cpuType), 14) & ~0x01) == returnPc;
	}

	if(isCall && destPc != returnPc) {
		AddressInfo src = _console->GetAbsoluteAddress(_prevProgramCounter, _cpuType);
		AddressInfo ret = _console->GetAbsoluteAddress(returnPc, _cpuType);
		_callstackManager->Push(src, _prevProgramCounter, destAddr, destPc, ret, returnPc, 0, StackFrameFlags::None);
	} else if(isIndirectJump || NdsDisUtils::IsUnconditionalJump(_prevOpCode, _prevFlags) || NdsDisUtils::IsConditionalJump(_prevOpCode, _prevFlags)) {
		if(isIndirectJump && _callstackManager->IsReturnAddrMatch(destPc)) {
			//Only pop top of callstack if the address matches the expected address
			_callstackManager->Pop(destAddr, destPc, 0);
		}

		if(_step->BreakAddress == (int64_t)destPc) {
			//If we're on the expected return address, break immediately (for step over/step out)
			_step->Break(BreakSource::CpuStep);
		}
	}
}

void NdsDebugger::ProcessInterrupt(uint32_t originalPc, uint32_t currentPc, bool forNmi)
{
	AddressInfo ret = _console->GetAbsoluteAddress(originalPc, _cpuType);
	AddressInfo dest = _console->GetAbsoluteAddress(currentPc, _cpuType);

	//If a call/return occurred just before IRQ, it needs to be processed now
	if(originalPc != _nextProgramCounter && !IsInsidePreviousInstruction(originalPc)) {
		ProcessCallStackUpdates(ret, originalPc);
	}
	ResetPrevOpCode();

	_callstackManager->Push(ret, originalPc, dest, currentPc, ret, originalPc, 0, StackFrameFlags::Irq);
	_step->ProcessNmiIrq(forNmi);
}

//The memory viewer adds the start of an unused part of the processor's memory to say which memory it shows
//(see GetFreezeAddressOffset in UI/Interop/MemoryTypeExtensions.cs). Other addresses are those of the processor.
bool NdsDebugger::GetFrozenRange(uint32_t start, uint32_t end, MemoryType& type, uint32_t& offset, uint32_t& count)
{
	count = end - start + 1;
	offset = start & 0x00FFFFFF;
	switch(start >> 24) {
		case 0xC0: type = MemoryType::NdsMainRam; return true;
		case 0xC1: type = MemoryType::NdsSharedWram; return true;
		case 0xC2: type = MemoryType::NdsArm7Wram; return true;
		case 0xC3: type = MemoryType::NdsItcm; return true;
		case 0xC4: type = MemoryType::NdsDtcm; return true;
		default: return false;
	}
}

void NdsDebugger::UpdateFrozenAddresses(uint32_t start, uint32_t end, bool freeze)
{
	//The emulation thread uses the lists that are changed here
	DebugBreakHelper helper(_debugger);

	MemoryType type;
	uint32_t offset;
	uint32_t count;
	if(GetFrozenRange(start, end, type, offset, count)) {
		_core->SetFrozen(NdsConsole::GetMemoryId(type), offset, count, freeze);
		return;
	}

	for(uint64_t addr = start; addr <= end; addr++) {
		AddressInfo absAddr = _console->GetAbsoluteAddress((uint32_t)addr, _cpuType);
		if(absAddr.Address >= 0) {
			_core->SetFrozen(NdsConsole::GetMemoryId(absAddr.Type), absAddr.Address, 1, freeze);
		}
	}
}

void NdsDebugger::GetFrozenState(uint32_t start, uint32_t end, bool* outState)
{
	MemoryType type;
	uint32_t offset;
	uint32_t count;
	if(GetFrozenRange(start, end, type, offset, count)) {
		_core->GetFrozen(NdsConsole::GetMemoryId(type), offset, count, outState);
		return;
	}

	for(uint64_t addr = start; addr <= end; addr++) {
		AddressInfo absAddr = _console->GetAbsoluteAddress((uint32_t)addr, _cpuType);
		outState[addr - start] = false;
		if(absAddr.Address >= 0) {
			_core->GetFrozen(NdsConsole::GetMemoryId(absAddr.Type), absAddr.Address, 1, &outState[addr - start]);
		}
	}
}

DebuggerFeatures NdsDebugger::GetSupportedFeatures()
{
	DebuggerFeatures features = {};
	features.RunToIrq = true;
	features.StepOver = true;
	features.StepOut = true;
	features.StepBack = true;
	features.CallStack = true;
	features.ChangeProgramCounter = AllowChangeProgramCounter;

	//The start of the program is in the header of the game
	uint32_t size = 0;
	uint8_t* rom = _core->GetMemory(NdsMemoryId::PrgRom, size);
	bool isArm9 = _cpuType == CpuType::NdsArm9;
	uint32_t start = 0;
	if(rom && size >= 0x40) {
		memcpy(&start, rom + (isArm9 ? 0x24 : 0x34), sizeof(start));
	}
	features.CpuVectorCount = 3;
	features.CpuVectors[0] = { "Start", start, VectorType::Direct };
	features.CpuVectors[1] = { "IRQ", isArm9 ? 0x0FFF0018u : 0x18u, VectorType::Direct };
	features.CpuVectors[2] = { "SWI", isArm9 ? 0x0FFF0008u : 0x08u, VectorType::Direct };
	return features;
}

void NdsDebugger::SetProgramCounter(uint32_t addr, bool updateDebuggerOnly)
{
	if(!updateDebuggerOnly) {
		AddressInfo absAddress = _console->GetAbsoluteAddress(addr, _cpuType);
		DisassemblyInfo disInfo = _disassembler->GetDisassemblyInfo(absAddress, addr, GetCpuFlags(addr), _cpuType);
		_console->SetProgramCounter(_cpuType, addr, NdsDisUtils::IsThumbMode(disInfo.GetFlags()));
	}

	_console->UpdateInstructions();
	UpdatePreviousInstruction();
}

void NdsDebugger::UpdatePreviousInstruction()
{
	if(_core->WasInstructionProcessed(NdsConsole::GetCpuId(_cpuType))) {
		//ProcessInstruction() won't be called for the next instruction
		const NdsInstruction& instruction = _console->GetInstruction(_cpuType);
		SetPreviousInstruction(instruction.Address, instruction.OpCode, instruction.Thumb ? NdsDisUtils::ThumbFlag : 0);
	} else {
		ResetPrevOpCode();
	}
}

//Between the two halves of a BL or BLX instruction
bool NdsDebugger::IsInsidePreviousInstruction(uint32_t addr)
{
	return addr == _prevProgramCounter + 2 && NdsDisUtils::IsLongBranch(_prevOpCode, _prevFlags);
}

void NdsDebugger::SetPreviousInstruction(uint32_t addr, uint32_t opCode, uint8_t flags)
{
	_prevOpCode = opCode;
	_prevFlags = flags;
	_prevProgramCounter = addr;
	_nextProgramCounter = addr + NdsDisUtils::GetOpSize(opCode, flags);
}

uint32_t NdsDebugger::GetProgramCounter(bool getInstPc)
{
	if(getInstPc && _instructionRunning) {
		return _prevProgramCounter;
	}
	return NdsConsole::ToDebuggerAddress(_core->GetNextInstruction(NdsConsole::GetCpuId(_cpuType)).Address);
}

uint64_t NdsDebugger::GetCpuCycleCount(bool forProfiler)
{
	return _core->GetClock();
}

void NdsDebugger::ResetPrevOpCode()
{
	//The current instruction isn't the result of a jump
	_prevOpCode = 0;
	_prevFlags = 0;
	_nextProgramCounter = GetProgramCounter(false);
}

uint8_t NdsDebugger::GetCpuFlags(uint32_t addr)
{
	return (addr & 0x02) || (_core->GetCpsr(NdsConsole::GetCpuId(_cpuType)) & 0x20) ? NdsDisUtils::ThumbFlag : 0;
}

BaseEventManager* NdsDebugger::GetEventManager()
{
	return nullptr;
}

IAssembler* NdsDebugger::GetAssembler()
{
	return _assembler.get();
}

CallstackManager* NdsDebugger::GetCallstackManager()
{
	return _callstackManager.get();
}

BreakpointManager* NdsDebugger::GetBreakpointManager()
{
	return _breakpointManager.get();
}

ITraceLogger* NdsDebugger::GetTraceLogger()
{
	return _traceLogger.get();
}

void NdsDebugger::GetRomHeader(uint8_t* headerData, uint32_t& size)
{
	uint32_t romSize = 0;
	uint8_t* rom = _core->GetMemory(NdsMemoryId::PrgRom, romSize);
	size = std::min<uint32_t>(romSize, 0x170);
	memcpy(headerData, rom, size);
}

BaseState& NdsDebugger::GetState()
{
	_state = _console->GetCpuState(_cpuType);
	return _state;
}

void NdsDebugger::SetCpuState(NdsCpuState& state)
{
	_console->SetCpuState(_cpuType, state);
	UpdatePreviousInstruction();
}

void NdsDebugger::GetPpuState(BaseState& state)
{
	(NdsPpuState&)state = _console->GetState().Ppu;
}

void NdsDebugger::ProcessInputOverrides(DebugControllerState inputOverrides[8])
{
	BaseControlManager* controlManager = _console->GetControlManager();
	shared_ptr<NdsController> controller = std::dynamic_pointer_cast<NdsController>(controlManager->GetControlDeviceByIndex(0));
	if(controller && inputOverrides[0].HasPressedButton()) {
		controller->SetBitValue(NdsController::Buttons::A, inputOverrides[0].A);
		controller->SetBitValue(NdsController::Buttons::B, inputOverrides[0].B);
		controller->SetBitValue(NdsController::Buttons::X, inputOverrides[0].X);
		controller->SetBitValue(NdsController::Buttons::Y, inputOverrides[0].Y);
		controller->SetBitValue(NdsController::Buttons::L, inputOverrides[0].L);
		controller->SetBitValue(NdsController::Buttons::R, inputOverrides[0].R);
		controller->SetBitValue(NdsController::Buttons::Select, inputOverrides[0].Select);
		controller->SetBitValue(NdsController::Buttons::Start, inputOverrides[0].Start);
		controller->SetBitValue(NdsController::Buttons::Up, inputOverrides[0].Up);
		controller->SetBitValue(NdsController::Buttons::Down, inputOverrides[0].Down);
		controller->SetBitValue(NdsController::Buttons::Left, inputOverrides[0].Left);
		controller->SetBitValue(NdsController::Buttons::Right, inputOverrides[0].Right);
	}
	controlManager->RefreshHubState();
}

template void NdsDebugger::ProcessRead<1>(uint32_t addr, uint32_t value, MemoryOperationType type);
template void NdsDebugger::ProcessRead<2>(uint32_t addr, uint32_t value, MemoryOperationType type);
template void NdsDebugger::ProcessRead<4>(uint32_t addr, uint32_t value, MemoryOperationType type);

template void NdsDebugger::ProcessWrite<1>(uint32_t addr, uint32_t value, MemoryOperationType type);
template void NdsDebugger::ProcessWrite<2>(uint32_t addr, uint32_t value, MemoryOperationType type);
template void NdsDebugger::ProcessWrite<4>(uint32_t addr, uint32_t value, MemoryOperationType type);
