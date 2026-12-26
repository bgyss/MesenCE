#include "pch.h"
#include "Saturn/Debugger/SaturnDebugger.h"
#include "Saturn/Debugger/SaturnTraceLogger.h"
#include "Saturn/Input/SaturnController.h"
#include "Saturn/SaturnConsole.h"
#include "MD/Debugger/MdDisUtils.h"
#include "MD/Debugger/Sh2DisUtils.h"
#include "Debugger/BreakpointManager.h"
#include "Debugger/CallstackManager.h"
#include "Debugger/DebugBreakHelper.h"
#include "Debugger/Debugger.h"
#include "Debugger/Disassembler.h"
#include "Debugger/DisassemblyInfo.h"
#include "Debugger/ExpressionEvaluator.h"
#include "Debugger/MemoryAccessCounter.h"
#include "Shared/BaseControlManager.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Shared/MemoryOperationType.h"

SaturnDebugger::SaturnDebugger(Debugger* debugger, CpuType cpuType) : IDebugger(debugger->GetEmulator())
{
	_debugger = debugger;
	_emu = debugger->GetEmulator();
	_console = (SaturnConsole*)debugger->GetConsole();
	_core = _console->GetCore();
	_cpuType = cpuType;
	_cpuMemoryType = DebugUtilities::GetCpuMemoryType(cpuType);
	_isSh2 = cpuType != CpuType::SaturnM68k;

	_disassembler = debugger->GetDisassembler();
	_memoryAccessCounter = debugger->GetMemoryAccessCounter();
	_settings = _emu->GetSettings();

	if(_isSh2) {
		_sh2TraceLogger.reset(new SaturnSh2TraceLogger(debugger, this, _console, cpuType));
		_traceLogger = _sh2TraceLogger.get();
	} else {
		_m68kTraceLogger.reset(new SaturnM68kTraceLogger(debugger, this, _console, cpuType));
		_traceLogger = _m68kTraceLogger.get();
	}
	_callstackManager.reset(new CallstackManager(debugger, this));
	_breakpointManager.reset(new BreakpointManager(debugger, this, cpuType, nullptr));
	_step.reset(new StepRequest());
}

SaturnDebugger::~SaturnDebugger()
{
	//Nothing stays frozen when the debugger's windows are closed
	if(_cpuType == CpuType::SaturnMaster) {
		for(int i = 1; i < (int)SaturnMemoryId::Count; i++) {
			_core->SetFrozen((SaturnMemoryId)i, 0, UINT32_MAX, false);
		}
	}
}

void SaturnDebugger::Reset()
{
	_callstackManager->Clear();
	ResetPrevOpCode();
}

uint32_t SaturnDebugger::GetStackPointer()
{
	return _isSh2 ? _core->GetSh2Registers(SaturnConsole::GetCpuId(_cpuType)).R[15] : _core->GetM68kRegisters().A[7];
}

//(The addresses of the VDP1's frame buffer change at each frame)
static bool HasAccessInfo(AddressInfo& addressInfo)
{
	return addressInfo.Address >= 0 && DebugUtilities::SupportsAccessInfo(addressInfo.Type);
}

void SaturnDebugger::ProcessInstruction()
{
	const SaturnInstruction& instruction = _console->GetInstruction(_cpuType);
	uint32_t pc = instruction.Address;
	uint16_t opCode = instruction.OpCode;

	AddressInfo addressInfo = _console->GetAbsoluteAddress(pc, _cpuType);
	MemoryOperationInfo operation(pc, opCode, MemoryOperationType::ExecOpCode, _cpuMemoryType);
	InstructionProgress.LastMemOperation = operation;
	InstructionProgress.StartCycle = _core->GetClock();

	if(HasAccessInfo(addressInfo)) {
		_memoryAccessCounter->ProcessMemoryExec<2>(addressInfo, InstructionProgress.StartCycle);
		_disassembler->BuildCache(addressInfo, 0, _cpuType);
	}

	uint32_t sp = GetStackPointer();
	ProcessCallStackUpdates(addressInfo, pc, sp);
	SetPreviousInstruction(pc, opCode);

	if(_step->BreakAddress == (int64_t)pc && _step->BreakStackPointer == (int64_t)sp && !_stepOverCall) {
		//Step over/step out: back from the function
		_step->Break(BreakSource::CpuStep);
	}

	_step->ProcessCpuExec();
	ProcessTimeSteps();
	_debugger->ProcessBreakConditions<2>(_cpuType, *_step.get(), _breakpointManager.get(), operation, addressInfo);

	if(!_core->IsFrameAborted() && _traceLogger->IsEnabled()) {
		//(A state was loaded while the debugger was stopped: this instruction won't be run)
		LogInstruction(operation, addressInfo);
	}
}

void SaturnDebugger::LogInstruction(MemoryOperationInfo& operation, AddressInfo& addressInfo)
{
	DisassemblyInfo disInfo = _disassembler->GetDisassemblyInfo(addressInfo, operation.Address, 0, _cpuType);
	if(_isSh2) {
		SaturnSh2State state = _console->GetSh2State(_cpuType);
		_sh2TraceLogger->Log(state, disInfo, operation, addressInfo);
	} else {
		SaturnM68kState state = _console->GetM68kState();
		_m68kTraceLogger->Log(state, disInfo, operation, addressInfo);
	}
}

void SaturnDebugger::LogAccess(MemoryOperationInfo& operation, AddressInfo& addressInfo)
{
	if(_isSh2) {
		_sh2TraceLogger->LogNonExec(operation, addressInfo);
	} else {
		_m68kTraceLogger->LogNonExec(operation, addressInfo);
	}
}

template<uint8_t accessWidth>
void SaturnDebugger::ProcessRead(uint32_t addr, uint32_t value, MemoryOperationType type)
{
	AddressInfo addressInfo = _console->GetAbsoluteAddress(addr, _cpuType);
	MemoryOperationInfo operation(addr, value, type, _cpuMemoryType);
	InstructionProgress.LastMemOperation = operation;

	if(HasAccessInfo(addressInfo)) {
		_memoryAccessCounter->ProcessMemoryRead<accessWidth>(addressInfo, _core->GetClock());
	}

	if(_traceLogger->IsEnabled()) {
		LogAccess(operation, addressInfo);
	}

	_instructionRunning = true;
	_debugger->ProcessBreakConditions<accessWidth>(_cpuType, *_step.get(), _breakpointManager.get(), operation, addressInfo);
	_instructionRunning = false;
}

template<uint8_t accessWidth>
void SaturnDebugger::ProcessWrite(uint32_t addr, uint32_t value, MemoryOperationType type)
{
	AddressInfo addressInfo = _console->GetAbsoluteAddress(addr, _cpuType);
	MemoryOperationInfo operation(addr, value, type, _cpuMemoryType);
	InstructionProgress.LastMemOperation = operation;

	_instructionRunning = true;
	_debugger->ProcessBreakConditions<accessWidth>(_cpuType, *_step.get(), _breakpointManager.get(), operation, addressInfo);
	_instructionRunning = false;

	if(HasAccessInfo(addressInfo)) {
		_disassembler->InvalidateCache(addressInfo, _cpuType);
		_memoryAccessCounter->ProcessMemoryWrite<accessWidth>(addressInfo, _core->GetClock());
	}

	if(_traceLogger->IsEnabled()) {
		LogAccess(operation, addressInfo);
	}
}

void SaturnDebugger::PushCall(uint32_t source, uint32_t returnAddress, AddressInfo& destAddr, uint32_t destPc, uint32_t returnStackPointer)
{
	AddressInfo src = _console->GetAbsoluteAddress(source, _cpuType);
	AddressInfo ret = _console->GetAbsoluteAddress(returnAddress, _cpuType);
	_callstackManager->Push(src, source, destAddr, destPc, ret, returnAddress, returnStackPointer, StackFrameFlags::None);

	if(_stepOverCall) {
		_stepOverCall = false;
		_step->BreakStackPointer = returnStackPointer;
	}
}

void SaturnDebugger::ProcessCallStackUpdates(AddressInfo& destAddr, uint32_t destPc, uint32_t sp)
{
	if(_isSh2) {
		//Calls and returns take effect after their delay slot
		if(_callPending) {
			_callPending = false;
			if(destPc != _callReturn) {
				PushCall(_callSource, _callReturn, destAddr, destPc, sp);
			}
		} else if(_returnPending) {
			_returnPending = false;
			_callstackManager->Pop(destAddr, destPc, sp);
		}

		if(Sh2DisUtils::IsJumpToSub(_prevOpCode)) {
			_callPending = true;
			_callSource = _prevProgramCounter;
			_callReturn = _prevProgramCounter + 4;
		} else if(Sh2DisUtils::IsReturnInstruction(_prevOpCode)) {
			_returnPending = true;
		} else if((_prevOpCode & 0xFF00) == 0xC300 && _prevOpSize > 0) {
			//TRAPA: a call without a delay slot, that also puts 2 registers on the stack
			PushCall(_prevProgramCounter, _prevProgramCounter + 2, destAddr, destPc, sp + 8);
		}
	} else if(_prevOpSize > 0) {
		uint32_t returnPc = _prevProgramCounter + _prevOpSize;
		if(MdDisUtils::IsJumpToSub(_prevOpCode) && destPc != returnPc) {
			PushCall(_prevProgramCounter, returnPc, destAddr, destPc, _prevStackPointer);
		} else if(MdDisUtils::IsReturnInstruction(_prevOpCode)) {
			_callstackManager->Pop(destAddr, destPc, sp);
		}
	}
}

void SaturnDebugger::ProcessInterrupt(uint32_t originalPc, uint32_t currentPc, bool forNmi)
{
	AddressInfo ret = _console->GetAbsoluteAddress(originalPc, _cpuType);
	AddressInfo dest = _console->GetAbsoluteAddress(currentPc, _cpuType);

	//2 registers were put on the stack: the status and the program counter
	uint32_t originalSp = GetStackPointer() + (_isSh2 ? 8 : 6);

	//If a call/return occurred just before the interrupt, it needs to be processed now
	ProcessCallStackUpdates(ret, originalPc, originalSp);
	_prevOpSize = 0;
	_prevOpCode = 0;

	_callstackManager->Push(ret, originalPc, dest, currentPc, ret, originalPc, originalSp, StackFrameFlags::Irq);
	_step->ProcessNmiIrq(forNmi);
}

void SaturnDebugger::ProcessEndOfFrame(bool hasInstructionHooks)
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

		bool isWaiting = _isSh2 ? _console->GetSh2State(_cpuType).Sleeping : (_core->GetM68kRegisters().Stopped || _core->GetM68kRegisters().Halted);
		if(!hasInstructionHooks || isWaiting) {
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

void SaturnDebugger::Run()
{
	_step.reset(new StepRequest());
	_stepClock = 0;
	_stepFrameCount = 0;
	_stepOverCall = false;
}

void SaturnDebugger::Step(int32_t stepCount, StepType type)
{
	StepRequest step(type);
	_stepClock = 0;
	_stepFrameCount = 0;
	_stepOverCall = false;

	switch(type) {
		case StepType::Step: step.StepCount = stepCount; break;

		case StepType::StepOut:
			step.BreakAddress = _callstackManager->GetReturnAddress();
			step.BreakStackPointer = _callstackManager->GetReturnStackPointer();
			break;

		case StepType::StepOver:
			if(_isSh2) {
				if(_callPending || Sh2DisUtils::IsJumpToSub(_prevOpCode)) {
					//(The debugger is stopped at the call, or at its delay slot)
					_stepOverCall = true;
					step.BreakAddress = _callPending ? _callReturn : _prevProgramCounter + 4;
				} else {
					step.StepCount = 1;
				}
			} else if(MdDisUtils::IsJumpToSub(_prevOpCode)) {
				step.BreakAddress = _prevProgramCounter + _prevOpSize;
				step.BreakStackPointer = _prevStackPointer;
			} else {
				step.StepCount = 1;
			}
			break;

		//These stop before the first instruction that is run after the given time
		case StepType::PpuStep: _stepClock = _core->GetClock() + (uint64_t)stepCount * SaturnConsole::ClocksPerDot; break;
		case StepType::PpuScanline: _stepClock = _core->GetClock() + (uint64_t)stepCount * SaturnCore::ClocksPerLine; break;

		case StepType::SpecificScanline:
			step.BreakScanline = stepCount;
			if(_console->GetState().Ppu.Scanline == (uint32_t)stepCount) {
				//Already on this line: stop on the one of the next frame
				_stepClock = _core->GetClock() + SaturnCore::ClocksPerLine;
			}
			break;

		//Stops at the end of a frame, when the picture is complete
		case StepType::PpuFrame: _stepFrameCount = stepCount; break;
	}

	_step.reset(new StepRequest(step));
}

void SaturnDebugger::ProcessTimeSteps()
{
	if(_step->HasScanlineBreakRequest()) {
		if(InstructionProgress.StartCycle >= _stepClock && _console->GetState().Ppu.Scanline == (uint32_t)_step->BreakScanline) {
			_step->Break(BreakSource::PpuStep);
		}
	} else if(_stepClock > 0 && InstructionProgress.StartCycle >= _stepClock) {
		_stepClock = 0;
		_step->Break(BreakSource::PpuStep);
	}
}

StepBackConfig SaturnDebugger::GetStepBackConfig()
{
	//In master clocks
	constexpr uint32_t clocksPerCycle = 65;
	return {
		_core->GetCpuClock(SaturnConsole::GetCpuId(_cpuType)),
		SaturnCore::ClocksPerLine,
		SaturnCore::ClocksPerLine * (_core->IsPal() ? 313u : 263u),
		//The states are big (5.3 MB): only keep those of the last instructions
		clocksPerCycle * 48,
		8
	};
}

//The memory viewer adds the start of an unused part of the processor's memory to say which memory it shows
//(see GetFreezeAddressOffset in UI/Interop/MemoryTypeExtensions.cs). Other addresses are those of the processor.
bool SaturnDebugger::GetFrozenRange(uint32_t start, uint32_t end, MemoryType& type, uint32_t& offset, uint32_t& count)
{
	count = end - start + 1;
	offset = start & 0x00FFFFFF;
	switch(start >> 24) {
		case 0xD0: type = MemoryType::SaturnWorkRamHigh; return true;
		case 0xD1: type = MemoryType::SaturnWorkRamLow; return true;
		case 0xD2: type = MemoryType::SaturnVdp1Ram; return true;
		case 0xD3: type = MemoryType::SaturnVdp2Ram; return true;
		case 0xD4: type = MemoryType::SaturnColorRam; return true;
		case 0xD5: type = MemoryType::SaturnSoundRam; return true;
		case 0xD6: type = MemoryType::SaturnBackupRam; return true;
		case 0xD7: type = MemoryType::SaturnCartRam; return true;
		default: return false;
	}
}

void SaturnDebugger::UpdateFrozenAddresses(uint32_t start, uint32_t end, bool freeze)
{
	//The emulation thread uses the lists that are changed here
	DebugBreakHelper helper(_debugger);

	MemoryType type;
	uint32_t offset;
	uint32_t count;
	if(GetFrozenRange(start, end, type, offset, count)) {
		_core->SetFrozen(SaturnConsole::GetMemoryId(type), offset, count, freeze);
		return;
	}

	for(uint64_t addr = start; addr <= end; addr++) {
		AddressInfo absAddr = _console->GetAbsoluteAddress((uint32_t)addr, _cpuType);
		if(absAddr.Address >= 0) {
			_core->SetFrozen(SaturnConsole::GetMemoryId(absAddr.Type), absAddr.Address, 1, freeze);
		}
	}
}

void SaturnDebugger::GetFrozenState(uint32_t start, uint32_t end, bool* outState)
{
	MemoryType type;
	uint32_t offset;
	uint32_t count;
	if(GetFrozenRange(start, end, type, offset, count)) {
		_core->GetFrozen(SaturnConsole::GetMemoryId(type), offset, count, outState);
		return;
	}

	for(uint64_t addr = start; addr <= end; addr++) {
		AddressInfo absAddr = _console->GetAbsoluteAddress((uint32_t)addr, _cpuType);
		outState[addr - start] = false;
		if(absAddr.Address >= 0) {
			_core->GetFrozen(SaturnConsole::GetMemoryId(absAddr.Type), absAddr.Address, 1, &outState[addr - start]);
		}
	}
}

DebuggerFeatures SaturnDebugger::GetSupportedFeatures()
{
	DebuggerFeatures features = {};
	features.RunToIrq = true;
	features.StepOver = true;
	features.StepOut = true;
	features.CallStack = true;

	//Other threads (save states...) also use this to know if the console is stopped at a place where everything can be changed
	features.ChangeProgramCounter = AllowChangeProgramCounter;

	//The other processors run in the middle of an instruction of the main one: no state can be saved then
	features.StepBack = _cpuType == CpuType::SaturnMaster || (_cpuType == CpuType::SaturnSlave && !_core->HasInstructionCache());

	if(_isSh2) {
		features.CpuVectors[features.CpuVectorCount++] = { "BIOS", 0x00, VectorType::Indirect };
		if(_cpuType == CpuType::SaturnMaster) {
			//The BIOS copies the start of the disc to $06002000: it has the address of the game's program
			uint32_t start = 0;
			for(int i = 0; i < 4; i++) {
				start = (start << 8) | _core->ReadMemory(SaturnMemoryId::WorkRamHigh, 0x20F0 + i);
			}
			if(_core->ReadMemory(SaturnMemoryId::WorkRamHigh, 0x2000) == 'S' && (start & 0x07FFFFFF) != 0) {
				features.CpuVectors[features.CpuVectorCount++] = { "Game", start & 0x07FFFFFF, VectorType::Direct };
			}
		}
	} else {
		features.CpuVectors[features.CpuVectorCount++] = { "Reset", 0x04, VectorType::Indirect };
		for(uint32_t i = 0; i < 7; i++) {
			CpuVectorDefinition vector = { "Level 1", 0x64 + i * 4, VectorType::Indirect };
			vector.Name[6] = (char)('1' + i);
			features.CpuVectors[features.CpuVectorCount++] = vector;
		}
	}
	return features;
}

void SaturnDebugger::SetProgramCounter(uint32_t addr, bool updateDebuggerOnly)
{
	if(!updateDebuggerOnly) {
		_console->SetProgramCounter(_cpuType, addr);
	}
	_console->UpdateInstructions();
	UpdatePreviousInstruction();
}

void SaturnDebugger::UpdatePreviousInstruction()
{
	//The debugger isn't called again for the instruction where it is stopped
	const SaturnInstruction& instruction = _console->GetInstruction(_cpuType);
	_callPending = false;
	_returnPending = false;
	SetPreviousInstruction(instruction.Address, instruction.OpCode);
}

void SaturnDebugger::SetPreviousInstruction(uint32_t addr, uint16_t opCode)
{
	_prevProgramCounter = addr;
	_prevOpCode = opCode;
	_prevStackPointer = GetStackPointer();
	if(_isSh2) {
		_prevOpSize = Sh2DisUtils::GetOpSize();
	} else if(MdDisUtils::IsJumpToSub(opCode)) {
		//Only needed for the return address
		_prevOpSize = MdDisUtils::GetOpSize(addr, _cpuMemoryType, _debugger->GetMemoryDumper());
	} else {
		_prevOpSize = 2;
	}
}

void SaturnDebugger::ResetPrevOpCode()
{
	//The current instruction isn't the result of a jump
	_prevOpCode = 0;
	_prevOpSize = 0;
	_callPending = false;
	_returnPending = false;
}

uint32_t SaturnDebugger::GetProgramCounter(bool getInstPc)
{
	if(getInstPc && _instructionRunning) {
		return _prevProgramCounter;
	}
	return _isSh2 ? _core->GetSh2Registers(SaturnConsole::GetCpuId(_cpuType)).PC : _core->GetM68kRegisters().PC;
}

uint64_t SaturnDebugger::GetCpuCycleCount(bool forProfiler)
{
	return _core->GetCycleCount(SaturnConsole::GetCpuId(_cpuType));
}

BaseEventManager* SaturnDebugger::GetEventManager()
{
	return nullptr;
}

IAssembler* SaturnDebugger::GetAssembler()
{
	return nullptr;
}

CallstackManager* SaturnDebugger::GetCallstackManager()
{
	return _callstackManager.get();
}

BreakpointManager* SaturnDebugger::GetBreakpointManager()
{
	return _breakpointManager.get();
}

ITraceLogger* SaturnDebugger::GetTraceLogger()
{
	return _traceLogger;
}

void SaturnDebugger::GetRomHeader(uint8_t* headerData, uint32_t& size)
{
	//Copied from the disc by the BIOS
	size = 0x100;
	for(uint32_t i = 0; i < size; i++) {
		headerData[i] = _core->ReadMemory(SaturnMemoryId::WorkRamHigh, 0x2000 + i);
	}
}

BaseState& SaturnDebugger::GetState()
{
	if(_isSh2) {
		_sh2State = _console->GetSh2State(_cpuType);
		return _sh2State;
	}
	_m68kState = _console->GetM68kState();
	return _m68kState;
}

void SaturnDebugger::SetCpuState(BaseState& state)
{
	if(_isSh2) {
		_console->SetSh2State(_cpuType, (SaturnSh2State&)state);
	} else {
		_console->SetM68kState((SaturnM68kState&)state);
	}
	UpdatePreviousInstruction();
}

void SaturnDebugger::GetPpuState(BaseState& state)
{
	(SaturnPpuState&)state = _console->GetState().Ppu;
}

void SaturnDebugger::ProcessInputOverrides(DebugControllerState inputOverrides[8])
{
	BaseControlManager* controlManager = _console->GetControlManager();
	for(int i = 0; i < 2; i++) {
		shared_ptr<SaturnController> controller = std::dynamic_pointer_cast<SaturnController>(controlManager->GetControlDeviceByIndex(i));
		if(controller && inputOverrides[i].HasPressedButton()) {
			controller->SetBitValue(SaturnController::Buttons::A, inputOverrides[i].A);
			controller->SetBitValue(SaturnController::Buttons::B, inputOverrides[i].B);
			controller->SetBitValue(SaturnController::Buttons::C, inputOverrides[i].X);
			controller->SetBitValue(SaturnController::Buttons::X, inputOverrides[i].Y);
			controller->SetBitValue(SaturnController::Buttons::Y, inputOverrides[i].L);
			controller->SetBitValue(SaturnController::Buttons::Z, inputOverrides[i].R);
			controller->SetBitValue(SaturnController::Buttons::L, inputOverrides[i].U);
			controller->SetBitValue(SaturnController::Buttons::R, inputOverrides[i].D);
			controller->SetBitValue(SaturnController::Buttons::Start, inputOverrides[i].Start);
			controller->SetBitValue(SaturnController::Buttons::Up, inputOverrides[i].Up);
			controller->SetBitValue(SaturnController::Buttons::Down, inputOverrides[i].Down);
			controller->SetBitValue(SaturnController::Buttons::Left, inputOverrides[i].Left);
			controller->SetBitValue(SaturnController::Buttons::Right, inputOverrides[i].Right);
		}
	}
	controlManager->RefreshHubState();
}

template void SaturnDebugger::ProcessRead<1>(uint32_t addr, uint32_t value, MemoryOperationType type);
template void SaturnDebugger::ProcessRead<2>(uint32_t addr, uint32_t value, MemoryOperationType type);
template void SaturnDebugger::ProcessRead<4>(uint32_t addr, uint32_t value, MemoryOperationType type);

template void SaturnDebugger::ProcessWrite<1>(uint32_t addr, uint32_t value, MemoryOperationType type);
template void SaturnDebugger::ProcessWrite<2>(uint32_t addr, uint32_t value, MemoryOperationType type);
template void SaturnDebugger::ProcessWrite<4>(uint32_t addr, uint32_t value, MemoryOperationType type);
