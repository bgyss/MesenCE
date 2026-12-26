#include "pch.h"
#include "Atari/Debugger/AtariDebugger.h"
#include "Atari/Debugger/AtariAssembler.h"
#include "Atari/Debugger/AtariDisUtils.h"
#include "Atari/Debugger/AtariEventManager.h"
#include "Atari/Debugger/AtariPpuTools.h"
#include "Atari/Debugger/AtariTraceLogger.h"
#include "Atari/Debugger/DummyAtariCpu.h"
#include "Atari/Input/Atari7800Joystick.h"
#include "Atari/Input/AtariJoystick.h"
#include "Atari/AtariConsole.h"
#include "Atari/AtariCpu.h"
#include "Atari/AtariMemoryManager.h"
#include "Atari/AtariVideo.h"
#include "Atari/Carts/Atari7800GameInfo.h"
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

AtariDebugger::AtariDebugger(Debugger* debugger) : IDebugger(debugger->GetEmulator())
{
	_debugger = debugger;
	_emu = debugger->GetEmulator();

	_disassembler = debugger->GetDisassembler();
	_memoryAccessCounter = debugger->GetMemoryAccessCounter();

	_console = ((AtariConsole*)debugger->GetConsole());

	_cpu = _console->GetCpu();
	_video = _console->GetVideo();
	_memoryManager = _console->GetMemoryManager();

	_settings = debugger->GetEmulator()->GetSettings();

	_codeDataLogger.reset(new CodeDataLogger(debugger, MemoryType::AtariPrgRom, _emu->GetMemory(MemoryType::AtariPrgRom).Size, CpuType::Atari, _emu->GetCrc32()));
	_cdlFile = _codeDataLogger->GetCdlFilePath(_emu->GetRomInfo().RomFile.GetFileName());
	_codeDataLogger->LoadCdlFile(_cdlFile, _settings->GetDebugConfig().AutoResetCdl);

	_traceLogger.reset(new AtariTraceLogger(debugger, this, _console));
	_ppuTools.reset(new AtariPpuTools(debugger, debugger->GetEmulator(), _console));

	_stepBackManager.reset(new StepBackManager(_emu, this));
	_eventManager.reset(new AtariEventManager(debugger, _console, _cpu, _video));
	_callstackManager.reset(new CallstackManager(debugger, this));
	_breakpointManager.reset(new BreakpointManager(debugger, this, CpuType::Atari, _eventManager.get()));
	_step.reset(new StepRequest());
	_assembler.reset(new AtariAssembler(debugger->GetLabelManager()));

	_dummyCpu.reset(new DummyAtariCpu());
	_dummyCpu->Init(_emu, _memoryManager);

	if(_console->GetModel() == AtariModel::Atari2600) {
		//The 128 bytes of RAM can be accessed through many addresses
		_frozenAddressManager.AddMirror(0x1280, 0x0080, 0x007F, 0x0080);
	} else if(_console->GetModel() == AtariModel::Atari7800) {
		//Zero page and stack: $0040-$00FF and $0140-$01FF
		_frozenAddressManager.AddMirror(0xFEC0, 0x0040, 0x01FF, 0x2000);
		_frozenAddressManager.AddMirror(0xFEC0, 0x0080, 0x01FF, 0x2000);
		_frozenAddressManager.AddMirror(0xFEC0, 0x00C0, 0x01FF, 0x2000);
		//RAM of the RIOT
		_frozenAddressManager.AddMirror(0xFE80, 0x0480, 0x007F, 0x0480);
	}
}

AtariDebugger::~AtariDebugger()
{
	_codeDataLogger->SaveCdlFile(_cdlFile);
}

void AtariDebugger::OnBeforeBreak(CpuType cpuType)
{
}

void AtariDebugger::Reset()
{
	_callstackManager->Clear();
	ResetPrevOpCode();
}

void AtariDebugger::ProcessInstruction()
{
	AtariCpuState& state = _cpu->GetState();
	uint16_t pc = state.PC;
	AddressInfo addressInfo = _console->GetAbsoluteAddress(pc);
	uint8_t opCode = _memoryManager->DebugRead(pc);
	MemoryOperationInfo operation(pc, opCode, MemoryOperationType::ExecOpCode, MemoryType::AtariMemory);
	InstructionProgress.LastMemOperation = operation;
	InstructionProgress.StartCycle = state.CycleCount;

	if(addressInfo.Address >= 0) {
		if(addressInfo.Type == MemoryType::AtariPrgRom) {
			_codeDataLogger->SetCode(addressInfo.Address, AtariDisUtils::GetOpFlags(_prevOpCode, pc, _prevProgramCounter));
		}
		_disassembler->BuildCache(addressInfo, 0, CpuType::Atari);
	}

	ProcessCallStackUpdates(addressInfo, pc, state.SP);

	_prevOpCode = opCode;
	_prevProgramCounter = pc;
	_prevStackPointer = state.SP;

	_step->ProcessCpuExec();

	if(_settings->CheckDebuggerFlag(DebuggerFlags::AtariDebuggerEnabled)) {
		if(opCode == 0x00 && _settings->GetDebugConfig().AtariBreakOnBrk) {
			_step->Break(BreakSource::BreakOnBrk);
		} else if(_settings->GetDebugConfig().AtariBreakOnUnofficialOpCode && NesDisUtils::IsOpUnofficial(opCode)) {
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
				_debugger->ProcessPredictiveBreakpoint(CpuType::Atari, _breakpointManager.get(), memOp, absAddr);
			}
		}
	}

	_debugger->ProcessBreakConditions(CpuType::Atari, *_step.get(), _breakpointManager.get(), operation, addressInfo);
}

void AtariDebugger::ProcessRead(uint32_t addr, uint8_t value, MemoryOperationType type)
{
	AddressInfo addressInfo = _console->GetAbsoluteAddress(addr);
	MemoryOperationInfo operation(addr, value, type, MemoryType::AtariMemory);
	InstructionProgress.LastMemOperation = operation;

	if(_memoryManager->IsRegister((uint16_t)addr)) {
		_eventManager->AddEvent(DebugEventType::Register, operation);
	}

	if(type == MemoryOperationType::ExecOpCode) {
		if(_traceLogger->IsEnabled()) {
			DisassemblyInfo disInfo = _disassembler->GetDisassemblyInfo(addressInfo, addr, 0, CpuType::Atari);
			_traceLogger->Log(_cpu->GetState(), disInfo, operation, addressInfo);
		}
		_memoryAccessCounter->ProcessMemoryExec(addressInfo, _console->GetMasterClock());
		if(_step->ProcessCpuCycle()) {
			_debugger->SleepUntilResume(CpuType::Atari, BreakSource::CpuStep, &operation);
		}
	} else if(type == MemoryOperationType::ExecOperand) {
		if(addressInfo.Address >= 0 && addressInfo.Type == MemoryType::AtariPrgRom) {
			_codeDataLogger->SetCode(addressInfo.Address);
		}

		if(_traceLogger->IsEnabled()) {
			_traceLogger->LogNonExec(operation, addressInfo);
		}

		_memoryAccessCounter->ProcessMemoryExec(addressInfo, _console->GetMasterClock());
		_step->ProcessCpuCycle();
		_debugger->ProcessBreakConditions(CpuType::Atari, *_step.get(), _breakpointManager.get(), operation, addressInfo);
	} else {
		if(type != MemoryOperationType::DummyRead && addressInfo.Address >= 0 && addressInfo.Type == MemoryType::AtariPrgRom) {
			_codeDataLogger->SetData(addressInfo.Address);
		}

		if(_traceLogger->IsEnabled()) {
			_traceLogger->LogNonExec(operation, addressInfo);
		}

		ReadResult result = _memoryAccessCounter->ProcessMemoryRead(addressInfo, _console->GetMasterClock());
		if(result != ReadResult::Normal && type != MemoryOperationType::DummyRead) {
			//Memory access was a read on an uninitialized memory address
			if(result == ReadResult::FirstUninitRead) {
				//Only warn the first time
				_debugger->Log("[CPU] Uninitialized memory read: $" + HexUtilities::ToHex((uint16_t)addr));
			}
			if(_settings->CheckDebuggerFlag(DebuggerFlags::AtariDebuggerEnabled) && _settings->GetDebugConfig().BreakOnUninitRead) {
				_step->Break(BreakSource::BreakOnUninitMemoryRead);
			}
		}

		_step->ProcessCpuCycle();
		_debugger->ProcessBreakConditions(CpuType::Atari, *_step.get(), _breakpointManager.get(), operation, addressInfo);
	}
}

void AtariDebugger::ProcessWrite(uint32_t addr, uint8_t value, MemoryOperationType type)
{
	AddressInfo addressInfo = _console->GetAbsoluteAddress(addr);
	MemoryOperationInfo operation(addr, value, type, MemoryType::AtariMemory);
	InstructionProgress.LastMemOperation = operation;

	if(_memoryManager->IsRegister((uint16_t)addr)) {
		_eventManager->AddEvent(DebugEventType::Register, operation);
	}

	if(addressInfo.Type == MemoryType::AtariWorkRam || addressInfo.Type == MemoryType::AtariCartRam || addressInfo.Type == MemoryType::AtariRiotRam) {
		_disassembler->InvalidateCache(addressInfo, CpuType::Atari);
	}

	if(_traceLogger->IsEnabled()) {
		_traceLogger->LogNonExec(operation, addressInfo);
	}

	_memoryAccessCounter->ProcessMemoryWrite(addressInfo, _console->GetMasterClock());
	_step->ProcessCpuCycle();
	_debugger->ProcessBreakConditions(CpuType::Atari, *_step.get(), _breakpointManager.get(), operation, addressInfo);
}

void AtariDebugger::Run()
{
	_step.reset(new StepRequest());
}

void AtariDebugger::Step(int32_t stepCount, StepType type)
{
	StepRequest step(type);

	switch(type) {
		case StepType::Step: step.StepCount = stepCount; break;
		case StepType::StepOut:
			step.BreakAddress = _callstackManager->GetReturnAddress();
			step.BreakStackPointer = _callstackManager->GetReturnStackPointer();
			break;

		case StepType::StepOver:
			if(AtariDisUtils::IsJumpToSub(_prevOpCode)) {
				step.BreakAddress = (_prevProgramCounter + AtariDisUtils::GetOpSize(_prevOpCode)) & 0xFFFF;
				step.BreakStackPointer = _prevStackPointer;
			} else {
				//For any other instruction, step over is the same as step into
				step.StepCount = 1;
			}
			break;

		case StepType::CpuCycleStep: step.CpuCycleStepCount = stepCount; break;
		case StepType::PpuStep: step.PpuStepCount = stepCount; break;
		case StepType::PpuScanline: step.PpuStepCount = _video->GetCyclesPerLine() * stepCount; break;
		case StepType::PpuFrame: step.PpuStepCount = _video->GetCyclesPerLine() * _video->GetLinesLastFrame() * stepCount; break;
		case StepType::SpecificScanline: step.BreakScanline = stepCount; break;
	}

	_step.reset(new StepRequest(step));
}

StepBackConfig AtariDebugger::GetStepBackConfig()
{
	//The CPU cycle lasts 3 clocks of the 2600's video chip, and 4 of the 7800's
	uint32_t cyclesPerLine = _video->GetCyclesPerLine() / (_console->GetModel() == AtariModel::Atari7800 ? 4 : 3);
	return { _cpu->GetCycleCount(), cyclesPerLine, cyclesPerLine * _video->GetLinesLastFrame() };
}

void AtariDebugger::DrawPartialFrame()
{
	_video->DebugSendFrame();
}

void AtariDebugger::ProcessCallStackUpdates(AddressInfo& destAddr, uint16_t destPc, uint8_t sp)
{
	if(AtariDisUtils::IsJumpToSub(_prevOpCode)) {
		//JSR
		uint16_t returnPc = _prevProgramCounter + AtariDisUtils::GetOpSize(_prevOpCode);
		AddressInfo src = _console->GetAbsoluteAddress(_prevProgramCounter);
		AddressInfo ret = _console->GetAbsoluteAddress(returnPc);
		_callstackManager->Push(src, _prevProgramCounter, destAddr, destPc, ret, returnPc, _prevStackPointer, StackFrameFlags::None);
	} else if(AtariDisUtils::IsReturnInstruction(_prevOpCode)) {
		//RTS, RTI
		_callstackManager->Pop(destAddr, destPc, sp);
		if(_step->BreakAddress == (int32_t)destPc && _step->BreakStackPointer == sp) {
			//RTS/RTI - if we're on the expected return address, break immediately (for step over/step out)
			_step->Break(BreakSource::CpuStep);
		}
	}
}

void AtariDebugger::ProcessInterrupt(uint32_t originalPc, uint32_t currentPc, bool forNmi)
{
	AddressInfo ret = _console->GetAbsoluteAddress(originalPc);
	AddressInfo dest = _console->GetAbsoluteAddress(currentPc);

	if(dest.Type == MemoryType::AtariPrgRom && dest.Address >= 0) {
		_codeDataLogger->SetCode(dest.Address, CdlFlags::SubEntryPoint);
	}

	uint8_t originalSp = _cpu->GetState().SP + 3;
	_prevStackPointer = originalSp;

	//If a call/return occurred just before IRQ, it needs to be processed now
	ProcessCallStackUpdates(ret, originalPc, originalSp);
	ResetPrevOpCode();

	_debugger->InternalProcessInterrupt(CpuType::Atari, *this, *_step.get(), ret, originalPc, dest, currentPc, ret, originalPc, originalSp, forNmi);
}

void AtariDebugger::ProcessPpuCycle()
{
	if(_ppuTools->HasOpenedViewer()) {
		_ppuTools->UpdateViewers(_video->GetScanline(), _video->GetCycle());
	}

	if(_step->HasRequest) {
		if(_step->HasScanlineBreakRequest() && _video->GetCycle() == 0 && _video->GetScanline() == _step->BreakScanline) {
			_debugger->SleepUntilResume(CpuType::Atari, _step->GetBreakSource());
		} else if(_step->PpuStepCount > 0) {
			_step->PpuStepCount--;
			if(_step->PpuStepCount == 0) {
				_debugger->SleepUntilResume(CpuType::Atari, _step->GetBreakSource());
			}
		}
	}
}

DebuggerFeatures AtariDebugger::GetSupportedFeatures()
{
	DebuggerFeatures features = {};
	features.RunToIrq = true;
	features.RunToNmi = true;
	features.StepOver = true;
	features.StepOut = true;
	features.StepBack = true;
	features.CallStack = true;
	features.CpuCycleStep = true;
	features.ChangeProgramCounter = AllowChangeProgramCounter;

	if(_console->GetModel() == AtariModel::Atari2600) {
		//The 6507 doesn't have the interrupt pins: the IRQ vector is only used by BRK
		features.RunToIrq = false;
		features.RunToNmi = false;
		features.CpuVectors[0] = { "BRK", 0xFFFE };
		features.CpuVectors[1] = { "Reset", 0xFFFC };
		features.CpuVectorCount = 2;
	} else {
		features.CpuVectors[0] = { "NMI", 0xFFFA };
		features.CpuVectors[1] = { "IRQ", 0xFFFE };
		features.CpuVectors[2] = { "Reset", 0xFFFC };
		features.CpuVectorCount = 3;
	}

	return features;
}

void AtariDebugger::SetProgramCounter(uint32_t addr, bool updateDebuggerOnly)
{
	if(!updateDebuggerOnly) {
		_cpu->GetState().PC = (uint16_t)addr;
	}
	_prevOpCode = _memoryManager->DebugRead((uint16_t)addr);
	_prevProgramCounter = (uint16_t)addr;
	_prevStackPointer = _cpu->GetState().SP;
}

uint32_t AtariDebugger::GetProgramCounter(bool getInstPc)
{
	return getInstPc ? _prevProgramCounter : _cpu->GetState().PC;
}

uint64_t AtariDebugger::GetCpuCycleCount(bool forProfiler)
{
	return _cpu->GetCycleCount();
}

void AtariDebugger::ResetPrevOpCode()
{
	_prevOpCode = 0xEA;
}

BaseEventManager* AtariDebugger::GetEventManager()
{
	return _eventManager.get();
}

IAssembler* AtariDebugger::GetAssembler()
{
	return _assembler.get();
}

CallstackManager* AtariDebugger::GetCallstackManager()
{
	return _callstackManager.get();
}

BreakpointManager* AtariDebugger::GetBreakpointManager()
{
	return _breakpointManager.get();
}

BaseState& AtariDebugger::GetState()
{
	return _cpu->GetState();
}

void AtariDebugger::GetPpuState(BaseState& state)
{
	(AtariVideoState&)state = _video->GetVideoState();
}

void AtariDebugger::SetPpuState(BaseState& srcState)
{
	//The position of the beam can't be changed
}

ITraceLogger* AtariDebugger::GetTraceLogger()
{
	return _traceLogger.get();
}

PpuTools* AtariDebugger::GetPpuTools()
{
	return _ppuTools.get();
}

ISerializable* AtariDebugger::GetSerializableCpu()
{
	return _cpu;
}

bool AtariDebugger::SaveRomToDisk(string filename, bool saveAsIps, CdlStripOption stripOption)
{
	vector<uint8_t> output;

	uint8_t* prgRom = _debugger->GetMemoryDumper()->GetMemoryBuffer(MemoryType::AtariPrgRom);
	uint32_t prgRomSize = _debugger->GetMemoryDumper()->GetMemorySize(MemoryType::AtariPrgRom);
	vector<uint8_t> rom = vector<uint8_t>(prgRom, prgRom + prgRomSize);

	vector<uint8_t> originalRom;
	_emu->GetRomInfo().RomFile.ReadFile(originalRom);

	if(stripOption != CdlStripOption::StripNone && !saveAsIps) {
		_codeDataLogger->StripData(rom.data(), stripOption);
		//Keep the vectors
		memcpy(rom.data() + prgRomSize - 4, prgRom + prgRomSize - 4, 4);
	}

	uint32_t headerSize = _console->GetModel() == AtariModel::Atari7800 ? Atari7800GameInfo::GetHeaderSize(originalRom) : 0;
	size_t fileSize = originalRom.size() - headerSize;
	if(fileSize < rom.size()) {
		//The size of some games is rounded up when they are loaded
		if(_console->GetModel() == AtariModel::Atari7800 && rom.size() < 0x10000) {
			rom.erase(rom.begin(), rom.end() - fileSize);
		} else {
			rom.resize(fileSize);
		}
	}
	rom.insert(rom.begin(), originalRom.begin(), originalRom.begin() + headerSize);

	output = saveAsIps ? IpsPatcher::CreatePatch(originalRom, rom) : rom;

	ofstream file(filename, ios::out | ios::binary);
	if(file) {
		file.write((char*)output.data(), output.size());
		file.close();
		return true;
	}
	return false;
}

void AtariDebugger::ProcessInputOverrides(DebugControllerState inputOverrides[8])
{
	BaseControlManager* controlManager = _console->GetControlManager();
	for(int i = 0; i < 8; i++) {
		shared_ptr<Atari7800Joystick> joystick7800 = std::dynamic_pointer_cast<Atari7800Joystick>(controlManager->GetControlDeviceByIndex(i));
		if(joystick7800 && inputOverrides[i].HasPressedButton()) {
			joystick7800->SetBitValue(Atari7800Joystick::Buttons::Button1, inputOverrides[i].A);
			joystick7800->SetBitValue(Atari7800Joystick::Buttons::Button2, inputOverrides[i].B);
			joystick7800->SetBitValue(Atari7800Joystick::Buttons::Up, inputOverrides[i].Up);
			joystick7800->SetBitValue(Atari7800Joystick::Buttons::Down, inputOverrides[i].Down);
			joystick7800->SetBitValue(Atari7800Joystick::Buttons::Left, inputOverrides[i].Left);
			joystick7800->SetBitValue(Atari7800Joystick::Buttons::Right, inputOverrides[i].Right);
		}

		shared_ptr<AtariJoystick> controller = std::dynamic_pointer_cast<AtariJoystick>(controlManager->GetControlDeviceByIndex(i));
		if(controller && inputOverrides[i].HasPressedButton()) {
			controller->SetBitValue(AtariJoystick::Buttons::Fire, inputOverrides[i].A);
			controller->SetBitValue(AtariJoystick::Buttons::Up, inputOverrides[i].Up);
			controller->SetBitValue(AtariJoystick::Buttons::Down, inputOverrides[i].Down);
			controller->SetBitValue(AtariJoystick::Buttons::Left, inputOverrides[i].Left);
			controller->SetBitValue(AtariJoystick::Buttons::Right, inputOverrides[i].Right);
		}
	}
	controlManager->RefreshHubState();
}
