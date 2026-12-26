#pragma once
#include "pch.h"
#include "Debugger/DebugTypes.h"
#include "Debugger/IDebugger.h"
#include "Saturn/SaturnTypes.h"

class Disassembler;
class Debugger;
class CallstackManager;
class MemoryAccessCounter;
class BreakpointManager;
class EmuSettings;
class Emulator;
class SaturnConsole;
class SaturnCore;
class SaturnSh2TraceLogger;
class SaturnM68kTraceLogger;

//Used by the three processors (2 SH-2 and the 68000)
class SaturnDebugger final : public IDebugger
{
private:
	Debugger* _debugger = nullptr;
	Emulator* _emu = nullptr;
	SaturnConsole* _console = nullptr;
	SaturnCore* _core = nullptr;
	Disassembler* _disassembler = nullptr;
	MemoryAccessCounter* _memoryAccessCounter = nullptr;
	EmuSettings* _settings = nullptr;

	CpuType _cpuType;
	MemoryType _cpuMemoryType;

	bool _isSh2 = false;

	unique_ptr<CallstackManager> _callstackManager;
	unique_ptr<BreakpointManager> _breakpointManager;
	//Concrete types: ITraceLogger has no virtual destructor
	unique_ptr<SaturnSh2TraceLogger> _sh2TraceLogger;
	unique_ptr<SaturnM68kTraceLogger> _m68kTraceLogger;
	ITraceLogger* _traceLogger = nullptr; //The one that is used

	SaturnSh2State _sh2State = {};
	SaturnM68kState _m68kState = {};

	uint16_t _prevOpCode = 0;
	uint8_t _prevOpSize = 0;
	uint32_t _prevProgramCounter = 0;
	uint32_t _prevStackPointer = 0;

	//SH-2: calls and returns are complete after the instruction that follows them (delay slot)
	bool _callPending = false;
	bool _returnPending = false;
	uint32_t _callSource = 0;
	uint32_t _callReturn = 0;

	//Stopped by a memory access: the current instruction isn't complete
	bool _instructionRunning = false;

	//Step over a call: the stack pointer is only known at the start of the function
	bool _stepOverCall = false;

	//Steps that aren't a number of instructions
	uint64_t _stepClock = 0;
	int32_t _stepFrameCount = 0;

	uint32_t GetStackPointer();
	void PushCall(uint32_t source, uint32_t returnAddress, AddressInfo& destAddr, uint32_t destPc, uint32_t returnStackPointer);
	void ProcessCallStackUpdates(AddressInfo& destAddr, uint32_t destPc, uint32_t sp);
	void ProcessTimeSteps();
	void SetPreviousInstruction(uint32_t addr, uint16_t opCode);
	void LogInstruction(MemoryOperationInfo& operation, AddressInfo& addressInfo);
	void LogAccess(MemoryOperationInfo& operation, AddressInfo& addressInfo);

	//Splits an address used by the "freeze" functions of the memory viewer
	bool GetFrozenRange(uint32_t start, uint32_t end, MemoryType& type, uint32_t& offset, uint32_t& count);

public:
	SaturnDebugger(Debugger* debugger, CpuType cpuType);
	~SaturnDebugger();

	void Reset() override;

	void ProcessInstruction();
	void UpdatePreviousInstruction();
	template<uint8_t accessWidth> void ProcessRead(uint32_t addr, uint32_t value, MemoryOperationType type);
	template<uint8_t accessWidth> void ProcessWrite(uint32_t addr, uint32_t value, MemoryOperationType type);
	void ProcessInterrupt(uint32_t originalPc, uint32_t currentPc, bool forNmi) override;
	void ProcessEndOfFrame(bool hasInstructionHooks);

	void Run() override;
	void Step(int32_t stepCount, StepType type) override;
	StepBackConfig GetStepBackConfig() override;

	void UpdateFrozenAddresses(uint32_t start, uint32_t end, bool freeze) override;
	void GetFrozenState(uint32_t start, uint32_t end, bool* outState) override;

	void ProcessInputOverrides(DebugControllerState inputOverrides[8]) override;

	void SetProgramCounter(uint32_t addr, bool updateDebuggerOnly = false) override;
	uint32_t GetProgramCounter(bool getInstPc) override;
	uint64_t GetCpuCycleCount(bool forProfiler = false) override;
	void ResetPrevOpCode() override;

	DebuggerFeatures GetSupportedFeatures() override;

	BaseEventManager* GetEventManager() override;
	IAssembler* GetAssembler() override;
	CallstackManager* GetCallstackManager() override;
	BreakpointManager* GetBreakpointManager() override;
	ITraceLogger* GetTraceLogger() override;

	void GetRomHeader(uint8_t* headerData, uint32_t& size) override;

	BaseState& GetState() override;
	void SetCpuState(BaseState& state);
	void GetPpuState(BaseState& state) override;
};
