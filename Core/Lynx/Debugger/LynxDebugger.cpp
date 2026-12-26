#include "pch.h"
#include "Lynx/Debugger/LynxDebugger.h"
#include "Lynx/Debugger/LynxAssembler.h"
#include "Lynx/Debugger/LynxDisUtils.h"
#include "Lynx/Debugger/LynxEventManager.h"
#include "Lynx/Debugger/LynxPpuTools.h"
#include "Lynx/Debugger/LynxTraceLogger.h"
#include "Lynx/Debugger/DummyLynxCpu.h"
#include "Lynx/Input/LynxController.h"
#include "Lynx/LynxConsole.h"
#include "Lynx/LynxCpu.h"
#include "Lynx/LynxMemoryManager.h"
#include "Lynx/LynxMikey.h"
#include "Debugger/DisassemblyInfo.h"
#include "Debugger/Disassembler.h"
#include "Debugger/CallstackManager.h"
#include "Debugger/BreakpointManager.h"
#include "Debugger/Debugger.h"
#include "Debugger/MemoryAccessCounter.h"
#include "Debugger/ExpressionEvaluator.h"
#include "Debugger/MemoryDumper.h"
#include "Debugger/CodeDataLogger.h"
#include "Debugger/BaseEventManager.h"
#include "Debugger/StepBackManager.h"
#include "Utilities/Patches/IpsPatcher.h"
#include "Utilities/HexUtilities.h"
#include "Shared/EmuSettings.h"
#include "Shared/Emulator.h"
#include "Shared/BaseControlManager.h"
#include "Shared/MemoryOperationType.h"

LynxDebugger::LynxDebugger(Debugger* debugger) : IDebugger(debugger->GetEmulator())
{
	_debugger = debugger;
	_emu = debugger->GetEmulator();

	_disassembler = debugger->GetDisassembler();
	_memoryAccessCounter = debugger->GetMemoryAccessCounter();

	_console = ((LynxConsole*)debugger->GetConsole());

	_cpu = _console->GetCpu();
	_mikey = _console->GetMikey();
	_memoryManager = _console->GetMemoryManager();

	_settings = debugger->GetEmulator()->GetSettings();

	_codeDataLogger.reset(new CodeDataLogger(debugger, MemoryType::LynxPrgRom, _emu->GetMemory(MemoryType::LynxPrgRom).Size, CpuType::Lynx, _emu->GetCrc32()));
	_cdlFile = _codeDataLogger->GetCdlFilePath(_emu->GetRomInfo().RomFile.GetFileName());
	_codeDataLogger->LoadCdlFile(_cdlFile, _settings->GetDebugConfig().AutoResetCdl);

	_traceLogger.reset(new LynxTraceLogger(debugger, this, _console));
	_ppuTools.reset(new LynxPpuTools(debugger, debugger->GetEmulator(), _console));

	_stepBackManager.reset(new StepBackManager(_emu, this));
	_eventManager.reset(new LynxEventManager(debugger, _console));
	_callstackManager.reset(new CallstackManager(debugger, this));
	_breakpointManager.reset(new BreakpointManager(debugger, this, CpuType::Lynx, _eventManager.get()));
	_step.reset(new StepRequest());
	_assembler.reset(new LynxAssembler(debugger->GetLabelManager()));

	_dummyCpu.reset(new DummyLynxCpu());
	_dummyCpu->Init(_emu, _memoryManager);
}

LynxDebugger::~LynxDebugger()
{
	_codeDataLogger->SaveCdlFile(_cdlFile);
}

void LynxDebugger::OnBeforeBreak(CpuType cpuType)
{
}

void LynxDebugger::Reset()
{
	_callstackManager->Clear();
	ResetPrevOpCode();
}

void LynxDebugger::ProcessInstruction()
{
	LynxCpuState& state = _cpu->GetState();
	uint16_t pc = state.PC;
	AddressInfo addressInfo = _console->GetAbsoluteAddress(pc);
	uint8_t opCode = _memoryManager->DebugRead(pc);
	MemoryOperationInfo operation(pc, opCode, MemoryOperationType::ExecOpCode, MemoryType::LynxMemory);
	InstructionProgress.LastMemOperation = operation;
	InstructionProgress.StartCycle = state.CycleCount;

	if(addressInfo.Address >= 0) {
		_disassembler->BuildCache(addressInfo, 0, CpuType::Lynx);
	}

	ProcessCallStackUpdates(addressInfo, pc, state.SP);

	_prevOpCode = opCode;
	_prevProgramCounter = pc;
	_prevStackPointer = state.SP;

	_step->ProcessCpuExec();

	if(_settings->CheckDebuggerFlag(DebuggerFlags::LynxDebuggerEnabled)) {
		if(opCode == 0x00 && _settings->GetDebugConfig().LynxBreakOnBrk) {
			_step->Break(BreakSource::BreakOnBrk);
		} else if(_settings->GetDebugConfig().LynxBreakOnUnofficialOpCode && LynxDisUtils::IsOpUnofficial(opCode)) {
			_step->Break(BreakSource::BreakOnUnofficialOpCode);
		}
	}

	if(_step->StepCount != 0 && _breakpointManager->HasBreakpoints() && _settings->GetDebugConfig().UsePredictiveBreakpoints) {
		_dummyCpu->SetDummyState(state);
		_dummyCpu->Exec();
		for(uint32_t i = 1; i < _dummyCpu->GetOperationCount(); i++) {
			MemoryOperationInfo memOp = _dummyCpu->GetOperationInfo(i);
			if(_breakpointManager->HasBreakpointForType(memOp.Type)) {
				AddressInfo absAddr = _console->GetAbsoluteAddress(memOp.Address);
				_debugger->ProcessPredictiveBreakpoint(CpuType::Lynx, _breakpointManager.get(), memOp, absAddr);
			}
		}
	}

	_debugger->ProcessBreakConditions(CpuType::Lynx, *_step.get(), _breakpointManager.get(), operation, addressInfo);
}

void LynxDebugger::ProcessRead(uint32_t addr, uint8_t value, MemoryOperationType type)
{
	AddressInfo addressInfo = _console->GetAbsoluteAddress(addr);
	MemoryOperationInfo operation(addr, value, type, MemoryType::LynxMemory);
	InstructionProgress.LastMemOperation = operation;

	if(_memoryManager->IsRegister((uint16_t)addr)) {
		_eventManager->AddEvent(DebugEventType::Register, operation);
	}

	if(type == MemoryOperationType::ExecOpCode) {
		if(_traceLogger->IsEnabled()) {
			DisassemblyInfo disInfo = _disassembler->GetDisassemblyInfo(addressInfo, addr, 0, CpuType::Lynx);
			_traceLogger->Log(_cpu->GetState(), disInfo, operation, addressInfo);
		}
		_memoryAccessCounter->ProcessMemoryExec(addressInfo, _console->GetMasterClock());
		if(_step->ProcessCpuCycle()) {
			_debugger->SleepUntilResume(CpuType::Lynx, BreakSource::CpuStep, &operation);
		}
	} else if(type == MemoryOperationType::ExecOperand) {
		if(_traceLogger->IsEnabled()) {
			_traceLogger->LogNonExec(operation, addressInfo);
		}

		_memoryAccessCounter->ProcessMemoryExec(addressInfo, _console->GetMasterClock());
		_step->ProcessCpuCycle();
		_debugger->ProcessBreakConditions(CpuType::Lynx, *_step.get(), _breakpointManager.get(), operation, addressInfo);
	} else {
		if(_traceLogger->IsEnabled()) {
			_traceLogger->LogNonExec(operation, addressInfo);
		}

		//The boot ROM clears the memory: there are no uninitialized reads to report
		_memoryAccessCounter->ProcessMemoryRead(addressInfo, _console->GetMasterClock());
		_step->ProcessCpuCycle();
		_debugger->ProcessBreakConditions(CpuType::Lynx, *_step.get(), _breakpointManager.get(), operation, addressInfo);
	}
}

void LynxDebugger::ProcessWrite(uint32_t addr, uint8_t value, MemoryOperationType type)
{
	AddressInfo addressInfo = _console->GetAbsoluteAddress(addr);
	MemoryOperationInfo operation(addr, value, type, MemoryType::LynxMemory);
	InstructionProgress.LastMemOperation = operation;

	if(_memoryManager->IsRegister((uint16_t)addr)) {
		_eventManager->AddEvent(DebugEventType::Register, operation);
	}

	if(addressInfo.Type == MemoryType::LynxWorkRam) {
		_disassembler->InvalidateCache(addressInfo, CpuType::Lynx);
	}

	if(_traceLogger->IsEnabled()) {
		_traceLogger->LogNonExec(operation, addressInfo);
	}

	_memoryAccessCounter->ProcessMemoryWrite(addressInfo, _console->GetMasterClock());
	_step->ProcessCpuCycle();
	_debugger->ProcessBreakConditions(CpuType::Lynx, *_step.get(), _breakpointManager.get(), operation, addressInfo);
}

void LynxDebugger::ProcessMemoryAccess(uint32_t addr, MemoryType memType)
{
	if(memType == MemoryType::LynxPrgRom) {
		_codeDataLogger->SetData(addr);
	}
}

void LynxDebugger::Run()
{
	_step.reset(new StepRequest());
}

void LynxDebugger::Step(int32_t stepCount, StepType type)
{
	StepRequest step(type);

	switch(type) {
		case StepType::Step: step.StepCount = stepCount; break;
		case StepType::StepOut:
			step.BreakAddress = _callstackManager->GetReturnAddress();
			step.BreakStackPointer = _callstackManager->GetReturnStackPointer();
			break;

		case StepType::StepOver:
			if(LynxDisUtils::IsJumpToSub(_prevOpCode)) {
				step.BreakAddress = (_prevProgramCounter + LynxDisUtils::GetOpSize(_prevOpCode)) & 0xFFFF;
				step.BreakStackPointer = _prevStackPointer;
			} else {
				//For any other instruction, step over is the same as step into
				step.StepCount = 1;
			}
			break;

		case StepType::CpuCycleStep: step.CpuCycleStepCount = stepCount; break;
		case StepType::PpuStep: step.PpuStepCount = stepCount; break;
		case StepType::PpuScanline: step.PpuStepCount = _mikey->GetCyclesPerLine() * stepCount; break;
		case StepType::PpuFrame: step.PpuStepCount = _mikey->GetCyclesPerLine() * _mikey->GetLineCount() * stepCount; break;
		case StepType::SpecificScanline: step.BreakScanline = stepCount; break;
	}

	_step.reset(new StepRequest(step));
}

StepBackConfig LynxDebugger::GetStepBackConfig()
{
	uint32_t lineLength = _mikey->GetCyclesPerLine() * LynxMikey::PixelLength;
	return { _cpu->GetCycleCount(), lineLength, lineLength * _mikey->GetLineCount() };
}

void LynxDebugger::DrawPartialFrame()
{
	_mikey->DebugSendFrame();
}

void LynxDebugger::ProcessCallStackUpdates(AddressInfo& destAddr, uint16_t destPc, uint8_t sp)
{
	if(LynxDisUtils::IsJumpToSub(_prevOpCode)) {
		//JSR
		uint16_t returnPc = _prevProgramCounter + LynxDisUtils::GetOpSize(_prevOpCode);
		AddressInfo src = _console->GetAbsoluteAddress(_prevProgramCounter);
		AddressInfo ret = _console->GetAbsoluteAddress(returnPc);
		_callstackManager->Push(src, _prevProgramCounter, destAddr, destPc, ret, returnPc, _prevStackPointer, StackFrameFlags::None);
	} else if(LynxDisUtils::IsReturnInstruction(_prevOpCode)) {
		//RTS, RTI
		_callstackManager->Pop(destAddr, destPc, sp);
		if(_step->BreakAddress == (int32_t)destPc && _step->BreakStackPointer == sp) {
			//RTS/RTI - if we're on the expected return address, break immediately (for step over/step out)
			_step->Break(BreakSource::CpuStep);
		}
	}
}

void LynxDebugger::ProcessInterrupt(uint32_t originalPc, uint32_t currentPc, bool forNmi)
{
	AddressInfo ret = _console->GetAbsoluteAddress(originalPc);
	AddressInfo dest = _console->GetAbsoluteAddress(currentPc);

	uint8_t originalSp = _cpu->GetState().SP + 3;
	_prevStackPointer = originalSp;

	//If a call/return occurred just before IRQ, it needs to be processed now
	ProcessCallStackUpdates(ret, originalPc, originalSp);
	ResetPrevOpCode();

	_debugger->InternalProcessInterrupt(CpuType::Lynx, *this, *_step.get(), ret, originalPc, dest, currentPc, ret, originalPc, originalSp, forNmi);
}

void LynxDebugger::ProcessPpuCycle()
{
	if(_ppuTools->HasOpenedViewer()) {
		_ppuTools->UpdateViewers(_mikey->GetScanline(), _mikey->GetCycle());
	}

	if(_step->HasRequest) {
		if(_step->HasScanlineBreakRequest() && _mikey->GetCycle() == 0 && _mikey->GetScanline() == _step->BreakScanline) {
			_debugger->SleepUntilResume(CpuType::Lynx, _step->GetBreakSource());
		} else if(_step->PpuStepCount > 0) {
			_step->PpuStepCount--;
			if(_step->PpuStepCount == 0) {
				_debugger->SleepUntilResume(CpuType::Lynx, _step->GetBreakSource());
			}
		}
	}
}

DebuggerFeatures LynxDebugger::GetSupportedFeatures()
{
	DebuggerFeatures features = {};
	features.RunToIrq = true;
	features.RunToNmi = false;
	features.StepOver = true;
	features.StepOut = true;
	features.StepBack = true;
	features.CallStack = true;
	features.CpuCycleStep = true;
	features.ChangeProgramCounter = AllowChangeProgramCounter;

	features.CpuVectors[0] = { "IRQ", 0xFFFE };
	features.CpuVectors[1] = { "Reset", 0xFFFC };
	features.CpuVectorCount = 2;

	return features;
}

void LynxDebugger::SetProgramCounter(uint32_t addr, bool updateDebuggerOnly)
{
	if(!updateDebuggerOnly) {
		_cpu->GetState().PC = (uint16_t)addr;
	}
	_prevOpCode = _memoryManager->DebugRead((uint16_t)addr);
	_prevProgramCounter = (uint16_t)addr;
	_prevStackPointer = _cpu->GetState().SP;
}

uint32_t LynxDebugger::GetProgramCounter(bool getInstPc)
{
	return getInstPc ? _prevProgramCounter : _cpu->GetState().PC;
}

uint64_t LynxDebugger::GetCpuCycleCount(bool forProfiler)
{
	return _cpu->GetCycleCount();
}

void LynxDebugger::ResetPrevOpCode()
{
	_prevOpCode = 0xEA;
}

BaseEventManager* LynxDebugger::GetEventManager()
{
	return _eventManager.get();
}

IAssembler* LynxDebugger::GetAssembler()
{
	return _assembler.get();
}

CallstackManager* LynxDebugger::GetCallstackManager()
{
	return _callstackManager.get();
}

BreakpointManager* LynxDebugger::GetBreakpointManager()
{
	return _breakpointManager.get();
}

BaseState& LynxDebugger::GetState()
{
	return _cpu->GetState();
}

void LynxDebugger::GetPpuState(BaseState& state)
{
	(LynxMikeyState&)state = _mikey->GetState();
}

void LynxDebugger::SetPpuState(BaseState& srcState)
{
	//The position of the beam can't be changed
}

ITraceLogger* LynxDebugger::GetTraceLogger()
{
	return _traceLogger.get();
}

PpuTools* LynxDebugger::GetPpuTools()
{
	return _ppuTools.get();
}

ISerializable* LynxDebugger::GetSerializableCpu()
{
	return _cpu;
}

bool LynxDebugger::SaveRomToDisk(string filename, bool saveAsIps, CdlStripOption stripOption)
{
	uint8_t* prgRom = _debugger->GetMemoryDumper()->GetMemoryBuffer(MemoryType::LynxPrgRom);
	uint32_t prgRomSize = _debugger->GetMemoryDumper()->GetMemorySize(MemoryType::LynxPrgRom);
	vector<uint8_t> rom = vector<uint8_t>(prgRom, prgRom + prgRomSize);

	vector<uint8_t> originalRom;
	_emu->GetRomInfo().RomFile.ReadFile(originalRom);

	if(stripOption != CdlStripOption::StripNone && !saveAsIps) {
		_codeDataLogger->StripData(rom.data(), stripOption);
	}

	//The size of the cartridge is rounded up when it is loaded
	uint32_t headerSize = LynxGameInfo::GetHeaderSize(originalRom);
	rom.resize(std::min(rom.size(), originalRom.size() - headerSize));
	rom.insert(rom.begin(), originalRom.begin(), originalRom.begin() + headerSize);

	vector<uint8_t> output = saveAsIps ? IpsPatcher::CreatePatch(originalRom, rom) : rom;

	ofstream file(filename, ios::out | ios::binary);
	if(file) {
		file.write((char*)output.data(), output.size());
		file.close();
		return true;
	}
	return false;
}

void LynxDebugger::ProcessInputOverrides(DebugControllerState inputOverrides[8])
{
	BaseControlManager* controlManager = _console->GetControlManager();
	for(int i = 0; i < 8; i++) {
		shared_ptr<LynxController> controller = std::dynamic_pointer_cast<LynxController>(controlManager->GetControlDeviceByIndex(i));
		if(controller && inputOverrides[i].HasPressedButton()) {
			controller->SetBitValue(LynxController::Buttons::A, inputOverrides[i].A);
			controller->SetBitValue(LynxController::Buttons::B, inputOverrides[i].B);
			controller->SetBitValue(LynxController::Buttons::Option1, inputOverrides[i].L);
			controller->SetBitValue(LynxController::Buttons::Option2, inputOverrides[i].R);
			controller->SetBitValue(LynxController::Buttons::Pause, inputOverrides[i].Start);
			controller->SetBitValue(LynxController::Buttons::Up, inputOverrides[i].Up);
			controller->SetBitValue(LynxController::Buttons::Down, inputOverrides[i].Down);
			controller->SetBitValue(LynxController::Buttons::Left, inputOverrides[i].Left);
			controller->SetBitValue(LynxController::Buttons::Right, inputOverrides[i].Right);
		}
	}
	controlManager->RefreshHubState();
}
