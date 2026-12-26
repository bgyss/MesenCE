#pragma once
#include "pch.h"
#include "Debugger/DebugTypes.h"
#include "Debugger/IDebugger.h"
#include "NDS/NdsTypes.h"

class Disassembler;
class Debugger;
class CallstackManager;
class MemoryAccessCounter;
class BreakpointManager;
class EmuSettings;
class Emulator;
class GbaAssembler;
class NdsConsole;
class NdsCore;
class NdsTraceLogger;

//Used by both processors (ARM9 and ARM7)
class NdsDebugger final : public IDebugger
{
private:
	Debugger* _debugger = nullptr;
	Emulator* _emu = nullptr;
	NdsConsole* _console = nullptr;
	NdsCore* _core = nullptr;
	Disassembler* _disassembler = nullptr;
	MemoryAccessCounter* _memoryAccessCounter = nullptr;
	EmuSettings* _settings = nullptr;

	CpuType _cpuType;
	MemoryType _cpuMemoryType;

	unique_ptr<CallstackManager> _callstackManager;
	unique_ptr<BreakpointManager> _breakpointManager;
	unique_ptr<GbaAssembler> _assembler;
	unique_ptr<NdsTraceLogger> _traceLogger;

	NdsCpuState _state = {};

	uint32_t _prevOpCode = 0;
	uint32_t _prevProgramCounter = 0;
	uint32_t _nextProgramCounter = 0; //Address after the previous instruction
	uint8_t _prevFlags = 0;

	//Stopped by a memory access: the current instruction isn't complete
	bool _instructionRunning = false;

	//Steps that aren't a number of instructions
	uint64_t _stepClock = 0;
	int32_t _stepFrameCount = 0;

	void ProcessCallStackUpdates(AddressInfo& destAddr, uint32_t destPc);
	void ProcessTimeSteps();
	void SetPreviousInstruction(uint32_t addr, uint32_t opCode, uint8_t flags);
	bool IsInsidePreviousInstruction(uint32_t addr);
	void ProcessTcmAccesses(uint32_t pc, uint32_t opCode, uint8_t flags);
	template<uint8_t accessWidth> void ProcessTcmAccess(uint32_t addr, uint32_t value, bool isRead, bool isWrite);
	template<uint8_t accessWidth> void ProcessInstruction(uint32_t pc, uint32_t opCode, uint8_t flags);

	//Splits an address used by the "freeze" functions of the memory viewer
	bool GetFrozenRange(uint32_t start, uint32_t end, MemoryType& type, uint32_t& offset, uint32_t& count);

public:
	NdsDebugger(Debugger* debugger, CpuType cpuType);
	~NdsDebugger();

	void Reset() override;

	void ProcessInstruction();
	void ProcessSecondHalf();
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

	uint8_t GetCpuFlags(uint32_t addr) override;

	DebuggerFeatures GetSupportedFeatures() override;

	BaseEventManager* GetEventManager() override;
	IAssembler* GetAssembler() override;
	CallstackManager* GetCallstackManager() override;
	BreakpointManager* GetBreakpointManager() override;
	ITraceLogger* GetTraceLogger() override;

	void GetRomHeader(uint8_t* headerData, uint32_t& size) override;

	BaseState& GetState() override;
	void SetCpuState(NdsCpuState& state);
	void GetPpuState(BaseState& state) override;
};
