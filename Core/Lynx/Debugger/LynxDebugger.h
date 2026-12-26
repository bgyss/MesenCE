#pragma once
#include "pch.h"
#include "Debugger/DebugTypes.h"
#include "Debugger/IDebugger.h"

class Disassembler;
class Debugger;
class LynxTraceLogger;
class LynxConsole;
class LynxMemoryManager;
class CallstackManager;
class MemoryAccessCounter;
class BreakpointManager;
class EmuSettings;
class LynxAssembler;
class Emulator;
class CodeDataLogger;
class LynxCpu;
class LynxMikey;
class LynxPpuTools;
class LynxEventManager;
class DummyLynxCpu;

enum class MemoryOperationType;

class LynxDebugger final : public IDebugger
{
	Debugger* _debugger;
	Emulator* _emu;
	LynxCpu* _cpu;
	LynxMikey* _mikey;
	LynxMemoryManager* _memoryManager;
	Disassembler* _disassembler;
	MemoryAccessCounter* _memoryAccessCounter;
	LynxConsole* _console;
	EmuSettings* _settings;

	unique_ptr<LynxEventManager> _eventManager;
	unique_ptr<LynxPpuTools> _ppuTools;
	unique_ptr<CallstackManager> _callstackManager;
	unique_ptr<CodeDataLogger> _codeDataLogger;
	unique_ptr<BreakpointManager> _breakpointManager;
	unique_ptr<LynxAssembler> _assembler;
	unique_ptr<LynxTraceLogger> _traceLogger;
	unique_ptr<DummyLynxCpu> _dummyCpu;

	uint8_t _prevOpCode = 0xEA;
	uint8_t _prevStackPointer = 0;
	uint32_t _prevProgramCounter = 0;

	string _cdlFile;

	__forceinline void ProcessCallStackUpdates(AddressInfo& destAddr, uint16_t destPc, uint8_t sp);

public:
	LynxDebugger(Debugger* debugger);
	~LynxDebugger();

	void OnBeforeBreak(CpuType cpuType) override;
	void Reset() override;

	void ProcessInstruction();
	void ProcessRead(uint32_t addr, uint8_t value, MemoryOperationType type);
	void ProcessWrite(uint32_t addr, uint8_t value, MemoryOperationType type);

	//The cartridge is not in the CPU's address space
	void ProcessMemoryAccess(uint32_t addr, MemoryType memType);

	void ProcessInterrupt(uint32_t originalPc, uint32_t currentPc, bool forNmi) override;
	void ProcessPpuCycle();

	void Run() override;
	void Step(int32_t stepCount, StepType type) override;
	StepBackConfig GetStepBackConfig() override;

	void DrawPartialFrame() override;

	bool SaveRomToDisk(string filename, bool saveAsIps, CdlStripOption stripOption);

	void ProcessInputOverrides(DebugControllerState inputOverrides[8]) override;

	void SetProgramCounter(uint32_t addr, bool updateDebuggerOnly = false) override;
	uint32_t GetProgramCounter(bool getInstPc) override;
	uint64_t GetCpuCycleCount(bool forProfiler) override;
	void ResetPrevOpCode() override;

	DebuggerFeatures GetSupportedFeatures() override;

	BaseEventManager* GetEventManager() override;
	IAssembler* GetAssembler() override;
	CallstackManager* GetCallstackManager() override;
	BreakpointManager* GetBreakpointManager() override;
	ITraceLogger* GetTraceLogger() override;
	PpuTools* GetPpuTools() override;
	ISerializable* GetSerializableCpu() override;

	BaseState& GetState() override;
	void GetPpuState(BaseState& state) override;
	void SetPpuState(BaseState& state) override;
};
