//Uses the debugger like the application's windows do, while debug.bin (tests/Saturn/src/debug.s) runs in its own thread

#pragma once
#include "Debugger/Breakpoint.h"
#include "Debugger/BreakpointManager.h"
#include "Debugger/CallstackManager.h"
#include "Debugger/Disassembler.h"
#include "Debugger/DisassemblySearch.h"
#include "Debugger/ITraceLogger.h"
#include "Debugger/LabelManager.h"
#include "Debugger/ScriptManager.h"
#include "MD/Debugger/Sh2DisUtils.h"
#include "MD/Sh2/Sh2Core.h"

class DebuggerChecker
{
private:
	//The program writes the addresses of these labels in the work RAM
	enum Label
	{
		Loop,
		StoreCounter,
		LoadCounter,
		CallFunction,
		AfterCallFunction,
		CallStack,
		AfterCallStack,
		CallTrap,
		AfterCallTrap,
		CallRepeated,
		AfterCallRepeated,
		Function,
		CallSub,
		AfterCallSub,
		SubFunction,
		StackFunction,
		HandleTrap,
		HandleVblank,
		HandleTimer,
		SecondLoop,
		SecondStore,
		SecondCall,
		AfterSecondCall,
		SecondFunction
	};

	//Program of the 68000
	static constexpr uint32_t SoundLoop = 0x404;
	static constexpr uint32_t SoundCall = 0x408;
	static constexpr uint32_t AfterSoundCall = 0x40A;
	static constexpr uint32_t SoundFunction = 0x410;
	static constexpr uint32_t SoundInterrupt = 0x480;

	static constexpr uint32_t Counter = 0x30000;
	static constexpr uint32_t TimerPeriod = 0x30018;

	static constexpr CpuType Main = CpuType::SaturnMaster;
	static constexpr CpuType Second = CpuType::SaturnSlave;
	static constexpr CpuType Sound = CpuType::SaturnM68k;

	std::function<void(string, bool)> _check;
	TestConsole _test;
	Debugger* _debugger = nullptr;
	string _mode;
	bool _ok = true;

	template<typename T>
	static bool WaitFor(T condition)
	{
		for(int i = 0; i < 60000; i++) {
			if(condition()) {
				return true;
			}
			std::this_thread::sleep_for(std::chrono::microseconds(500));
		}
		return false;
	}

	uint32_t ReadRam(uint32_t offset) { return _test.Read32(MemoryType::SaturnWorkRamHigh, offset); }
	void WriteRam(uint32_t offset, uint32_t value)
	{
		for(int i = 0; i < 4; i++) {
			_debugger->GetMemoryDumper()->SetMemoryValue(MemoryType::SaturnWorkRamHigh, offset + i, (uint8_t)(value >> (24 - i * 8)));
		}
	}

	uint32_t Get(Label label) { return _test.GetResult(32 + label); }

	uint32_t GetPc(CpuType cpu) { return _debugger->GetProgramCounter(cpu, true); }
	SaturnSh2State GetState(CpuType cpu) { return _test.Console->GetSh2State(cpu); }

	void Expect(bool condition, string message)
	{
		if(!condition) {
			std::cout << "  " << message << "\n";
			_ok = false;
		}
	}

	void ExpectPc(CpuType cpu, uint32_t pc, string message)
	{
		uint32_t actual = GetPc(cpu);
		Expect(actual == pc, message + ": at " + HexUtilities::ToHex32(actual) + ", expected " + HexUtilities::ToHex32(pc));
	}

	void Done(string name)
	{
		_check("debugger" + _mode + ": " + name, _ok);
		_ok = true;
	}

	bool WaitForBreak()
	{
		bool stopped = WaitFor([&]() { return _debugger->IsPaused() && _debugger->IsExecutionStopped(); });
		Expect(stopped, "not stopped");
		return stopped;
	}

	void Step(CpuType cpu, int32_t count, StepType type, BreakSource source = BreakSource::Unspecified)
	{
		_debugger->Step(cpu, count, type, source);
		WaitForBreak();
	}

	static Breakpoint CreateBreakpoint(CpuType cpu, BreakpointTypeFlags type, MemoryType memType, uint32_t start, uint32_t end, string condition = "")
	{
		static uint32_t id = 0;
		Breakpoint bp;
		memset((void*)&bp, 0, sizeof(bp));
		bp._id = id++;
		bp._cpuType = cpu;
		bp._memoryType = memType;
		bp._type = type;
		bp._startAddr = start;
		bp._endAddr = end;
		bp._enabled = true;
		strcpy(bp._condition, condition.c_str());
		return bp;
	}

	void SetBreakpoints(vector<Breakpoint> breakpoints)
	{
		_debugger->SetBreakpoints(breakpoints.data(), (uint32_t)breakpoints.size());
	}

	//Runs until the breakpoint, then removes it
	void RunTo(Breakpoint breakpoint)
	{
		SetBreakpoints({ breakpoint });
		_debugger->Run();
		WaitForBreak();
		SetBreakpoints({});
	}

	void RunTo(CpuType cpu, uint32_t addr)
	{
		RunTo(CreateBreakpoint(cpu, BreakpointTypeFlags::Execute, DebugUtilities::GetCpuMemoryType(cpu), addr, addr));
		ExpectPc(cpu, addr, "breakpoint");
	}

	vector<StackFrameInfo> GetCallstack(CpuType cpu)
	{
		vector<StackFrameInfo> frames(512);
		uint32_t size = 0;
		_debugger->GetCallstackManager(cpu)->GetCallstack(frames.data(), size);
		frames.resize(size);
		return frames;
	}

	static bool IsFrame(const StackFrameInfo& frame, uint32_t source, uint32_t target, uint32_t returnAddress)
	{
		return frame.Source == source && frame.Target == target && frame.Return == returnAddress;
	}

	void CheckSteps()
	{
		RunTo(Main, Get(CallFunction));
		Step(Main, 1, StepType::Step);
		ExpectPc(Main, Get(CallFunction) + 2, "delay slot of JSR");
		Step(Main, 1, StepType::Step);
		ExpectPc(Main, Get(Function), "step into JSR");
		Expect(GetState(Main).R[0] == 5 && GetState(Main).PR == Get(AfterCallFunction), "registers in the function");
		RunTo(Main, Get(SubFunction));

		vector<StackFrameInfo> frames = GetCallstack(Main);
		size_t count = frames.size();
		Expect(count >= 2 && IsFrame(frames[count - 1], Get(CallSub), Get(SubFunction), Get(AfterCallSub)), "call stack: last function");
		Expect(count >= 2 && IsFrame(frames[count - 2], Get(CallFunction), Get(Function), Get(AfterCallFunction)), "call stack: first function");

		Step(Main, 1, StepType::StepOut);
		ExpectPc(Main, Get(AfterCallSub), "step out");
		Step(Main, 1, StepType::StepOut);
		ExpectPc(Main, Get(AfterCallFunction), "step out twice");
		Expect(GetCallstack(Main).size() == count - 2, "call stack: size after the functions");
		Expect(GetState(Main).R[0] == 16, "result of the function");
		Done("steps in functions");

		RunTo(Main, Get(CallFunction));
		Step(Main, 1, StepType::StepOver);
		ExpectPc(Main, Get(AfterCallFunction), "step over JSR");
		RunTo(Main, Get(CallFunction) + 2);
		Step(Main, 1, StepType::StepOver);
		ExpectPc(Main, Get(AfterCallFunction), "step over from the delay slot");
		Step(Main, 1, StepType::Step);
		ExpectPc(Main, Get(CallStack), "step");
		Step(Main, 1, StepType::StepOver);
		ExpectPc(Main, Get(AfterCallStack), "step over a call that puts its argument on the stack");
		Expect(GetState(Main).R[2] == GetState(Main).R[4] + 2, "result of this function");
		RunTo(Main, Get(CallStack));
		Step(Main, 2, StepType::Step);
		ExpectPc(Main, Get(StackFunction), "step into BSR");
		Step(Main, 1, StepType::StepOut);
		ExpectPc(Main, Get(AfterCallStack), "step out of this function");
		Done("steps over calls");

		RunTo(Main, Get(CallTrap));
		Step(Main, 1, StepType::Step);
		ExpectPc(Main, Get(HandleTrap), "step into TRAPA");
		frames = GetCallstack(Main);
		Expect(frames.size() > 0 && IsFrame(frames.back(), Get(CallTrap), Get(HandleTrap), Get(AfterCallTrap)), "call stack in TRAPA");
		Step(Main, 1, StepType::StepOut);
		ExpectPc(Main, Get(AfterCallTrap), "step out of TRAPA");
		Expect(GetState(Main).R[10] == 1, "result of TRAPA");

		RunTo(Main, Get(HandleVblank));
		frames = GetCallstack(Main);
		Expect(frames.size() > 0 && frames.back().Flags == StackFrameFlags::Irq && frames.back().Target == Get(HandleVblank), "call stack: interrupt");
		uint32_t returnAddress = frames.empty() ? 0 : frames.back().Return;
		Step(Main, 1, StepType::StepOut);
		ExpectPc(Main, returnAddress, "step out of the interrupt");
		_debugger->Step(Main, 1, StepType::RunToIrq);
		WaitForBreak();
		ExpectPc(Main, Get(HandleVblank), "run to the interrupt");
		Done("exceptions and interrupts");

		RunTo(Second, Get(SecondCall));
		Step(Second, 2, StepType::Step);
		ExpectPc(Second, Get(SecondFunction), "step into BSR");
		frames = GetCallstack(Second);
		Expect(frames.size() > 0 && IsFrame(frames.back(), Get(SecondCall), Get(SecondFunction), Get(AfterSecondCall)), "call stack");
		Step(Second, 1, StepType::StepOut);
		ExpectPc(Second, Get(AfterSecondCall), "step out");
		Expect(GetState(Second).R[0] == GetState(Second).R[4] + 3, "result of the function");
		RunTo(Second, Get(SecondCall));
		Step(Second, 1, StepType::StepOver);
		ExpectPc(Second, Get(AfterSecondCall), "step over BSR");
		Done("second processor, steps");

		RunTo(Sound, SoundCall);
		Step(Sound, 1, StepType::Step);
		ExpectPc(Sound, SoundFunction, "step into BSR");
		frames = GetCallstack(Sound);
		Expect(frames.size() > 0 && IsFrame(frames.back(), SoundCall, SoundFunction, AfterSoundCall), "call stack");
		Step(Sound, 1, StepType::StepOut);
		ExpectPc(Sound, AfterSoundCall, "step out");
		RunTo(Sound, SoundCall);
		Step(Sound, 1, StepType::StepOver);
		ExpectPc(Sound, AfterSoundCall, "step over BSR");
		_debugger->Step(Sound, 1, StepType::RunToIrq);
		WaitForBreak();
		ExpectPc(Sound, SoundInterrupt, "run to the interrupt");
		frames = GetCallstack(Sound);
		returnAddress = frames.empty() ? 0 : frames.back().Return;
		Expect(frames.size() > 0 && frames.back().Flags == StackFrameFlags::Irq, "call stack: interrupt");
		Step(Sound, 1, StepType::StepOut);
		ExpectPc(Sound, returnAddress, "step out of the interrupt");
		Done("68000, steps");
	}

	void CheckInterruptedCalls()
	{
		//Find an interrupt between the delay slot of a call and the first instruction of the function
		RunTo(Main, Get(Loop));
		size_t count = GetCallstack(Main).size();
		uint32_t period = 23;
		WriteRam(TimerPeriod, period);
		bool found = false;
		SetBreakpoints({ CreateBreakpoint(Main, BreakpointTypeFlags::Execute, MemoryType::SaturnMasterMemory, Get(HandleTimer), Get(HandleTimer)) });
		vector<StackFrameInfo> frames;
		for(int i = 0; i < 3000 && !found; i++) {
			_debugger->Run();
			if(!WaitForBreak()) {
				break;
			}
			if(i % 50 == 49) {
				WriteRam(TimerPeriod, ++period);
			}
			frames = GetCallstack(Main);
			found = !frames.empty() && frames.back().Flags == StackFrameFlags::Irq && frames.back().Return == Get(SubFunction);
		}
		SetBreakpoints({});
		Expect(found, "no interrupt at the start of the function");
		Expect(frames.size() >= 2 && IsFrame(frames[frames.size() - 2], Get(CallSub), Get(SubFunction), Get(AfterCallSub)), "call stack: function before the interrupt");
		Step(Main, 1, StepType::StepOut);
		ExpectPc(Main, Get(SubFunction), "step out of the interrupt");
		Step(Main, 1, StepType::StepOut);
		ExpectPc(Main, Get(AfterCallSub), "step out of the function");
		WriteRam(TimerPeriod, 0);
		RunTo(Main, Get(Loop));
		RunTo(Main, Get(Loop));
		Expect(GetCallstack(Main).size() == count, "size of the call stack: " + std::to_string(GetCallstack(Main).size()) + ", expected " + std::to_string(count));
		Done("interrupt between a call and its function");
	}

	void CheckMemoryBreakpoints()
	{
		struct Case
		{
			const char* Name;
			CpuType Cpu;
			BreakpointTypeFlags Type;
			MemoryType MemType;
			uint32_t Address;
			uint32_t Pc; //0: anywhere
			MemoryOperationType Operation;
			uint32_t OperationAddress;
		};
		vector<Case> cases = {
			{ "write in the work RAM", Main, BreakpointTypeFlags::Write, MemoryType::SaturnMasterMemory, 0x06030000, Get(StoreCounter), MemoryOperationType::Write, 0x06030000 },
			{ "read in the work RAM, second half of a value", Main, BreakpointTypeFlags::Read, MemoryType::SaturnMasterMemory, 0x06030003, Get(LoadCounter), MemoryOperationType::Read, 0x06030000 },
			{ "write in the work RAM (memory type)", Main, BreakpointTypeFlags::Write, MemoryType::SaturnWorkRamHigh, 0x30000, Get(StoreCounter), MemoryOperationType::Write, 0x06030000 },
			{ "argument on the stack", Main, BreakpointTypeFlags::Write, MemoryType::SaturnMasterMemory, 0x060FEFFC, 0, MemoryOperationType::Write, 0x060FEFFC },
			{ "DMA of the SCU", Main, BreakpointTypeFlags::Write, MemoryType::SaturnVdp2Ram, 0x10008, 0, MemoryOperationType::DmaWrite, 0x05E10008 },
			{ "DMA of the processor", Main, BreakpointTypeFlags::Write, MemoryType::SaturnMasterMemory, 0x0603200C, 0, MemoryOperationType::DmaWrite, 0x0603200C },
			{ "read by the DMA of the processor", Main, BreakpointTypeFlags::Read, MemoryType::SaturnMasterMemory, 0x0603100C, 0, MemoryOperationType::DmaRead, 0x0603100C },
			{ "register of the SCU", Main, BreakpointTypeFlags::Write, MemoryType::SaturnMasterMemory, 0x05FE0010, 0, MemoryOperationType::Write, 0x05FE0010 },
			{ "write of the second processor", Second, BreakpointTypeFlags::Write, MemoryType::SaturnSlaveMemory, 0x06030100, Get(SecondStore), MemoryOperationType::Write, 0x06030100 },
			{ "write of the 68000", Sound, BreakpointTypeFlags::Write, MemoryType::SaturnM68kMemory, 0x1002, AfterSoundCall, MemoryOperationType::Write, 0x1002 },
			{ "read of the 68000 (memory type)", Sound, BreakpointTypeFlags::Read, MemoryType::SaturnSoundRam, 0x1001, SoundFunction, MemoryOperationType::Read, 0x1000 },
		};

		for(Case& test : cases) {
			if(test.Cpu == Main && test.Type == BreakpointTypeFlags::Read && test.Pc) {
				//The counter is read at two places
				RunTo(Main, Get(StoreCounter));
			} else if(test.Cpu == Sound && test.Type == BreakpointTypeFlags::Read) {
				RunTo(Sound, SoundCall);
			}
			RunTo(CreateBreakpoint(test.Cpu, test.Type, test.MemType, test.Address, test.Address));
			if(test.Pc) {
				ExpectPc(test.Cpu, test.Pc, test.Name);
			}
			MemoryOperationInfo operation = _debugger->GetInstructionProgress(test.Cpu).LastMemOperation;
			Expect(operation.Type == test.Operation, string(test.Name) + ": type of access " + std::to_string((int)operation.Type));
			Expect(operation.Address == test.OperationAddress, string(test.Name) + ": address " + HexUtilities::ToHex32(operation.Address));
		}
		Done("breakpoints on memory accesses");

		//The value is the number of loops
		uint32_t value = ReadRam(Counter) + 5;
		RunTo(CreateBreakpoint(Main, BreakpointTypeFlags::Write, MemoryType::SaturnMasterMemory, 0x06030000, 0x06030000, "value == " + std::to_string(value)));
		ExpectPc(Main, Get(StoreCounter), "value of a write");
		Expect(GetState(Main).R[4] == value, "value of R4");
		value += 5;
		RunTo(CreateBreakpoint(Main, BreakpointTypeFlags::Execute, MemoryType::SaturnMasterMemory, Get(CallFunction), Get(CallFunction), "r4 == " + std::to_string(value)));
		ExpectPc(Main, Get(CallFunction), "value of a register");
		Expect(GetState(Main).R[4] == value, "value of R4");
		value += 3;
		RunTo(CreateBreakpoint(Main, BreakpointTypeFlags::Execute, MemoryType::SaturnMasterMemory, Get(SubFunction), Get(SubFunction), "[$06030003] == " + std::to_string(value & 0xFF) + " && pr == $" + HexUtilities::ToHex32(Get(AfterCallSub))));
		Expect((GetState(Main).R[4] & 0xFF) == (value & 0xFF), "value in the memory");
		value = _test.Read32(MemoryType::SaturnSoundRam, 0x1000) >> 16;
		value = (value + 3) & 0xFFFF;
		RunTo(CreateBreakpoint(Sound, BreakpointTypeFlags::Execute, MemoryType::SaturnM68kMemory, AfterSoundCall, AfterSoundCall, "(d0 & $FFFF) == " + std::to_string((value + 6) & 0xFFFF)));
		Expect((_test.Read32(MemoryType::SaturnSoundRam, 0x1000) >> 16) == value, "value of D0");
		Done("breakpoints with a condition");
	}

	struct Position
	{
		uint32_t Pc[3];
		uint32_t R[2][16];
		uint32_t Special[2][6];
		uint32_t Sound[18];
		uint64_t Clock;
		uint64_t Cycles[3];

		bool operator==(const Position& other) const { return memcmp(this, &other, sizeof(Position)) == 0; }
	};

	Position GetPosition()
	{
		Position position = {};
		for(int i = 0; i < 2; i++) {
			SaturnSh2State state = GetState(i ? Second : Main);
			position.Pc[i] = state.PC;
			memcpy(position.R[i], state.R, sizeof(state.R));
			uint32_t special[6] = { state.PR, state.GBR, state.VBR, state.MACH, state.MACL, state.SR };
			memcpy(position.Special[i], special, sizeof(special));
			position.Cycles[i] = state.CycleCount;
		}
		SaturnM68kState state = _test.Console->GetM68kState();
		position.Pc[2] = state.PC;
		position.Cycles[2] = state.CycleCount;
		memcpy(position.Sound, state.D, sizeof(state.D));
		memcpy(position.Sound + 8, state.A, sizeof(state.A));
		position.Sound[16] = state.SR;
		position.Clock = _test.Console->GetCore()->GetClock();
		return position;
	}

	static string GetDifferences(const Position& actual, const Position& expected)
	{
		string text;
		auto add = [&](string name, uint64_t a, uint64_t b) {
			if(a != b) {
				text += (text.empty() ? "" : ", ") + name + " " + HexUtilities::ToHex(a) + " (expected " + HexUtilities::ToHex(b) + ")";
			}
		};
		const char* names[3] = { "main", "second", "68000" };
		for(int i = 0; i < 3; i++) {
			add(string(names[i]) + " PC", actual.Pc[i], expected.Pc[i]);
			add(string(names[i]) + " cycles", actual.Cycles[i], expected.Cycles[i]);
		}
		for(int i = 0; i < 2; i++) {
			for(int j = 0; j < 16; j++) {
				add(string(names[i]) + " R" + std::to_string(j), actual.R[i][j], expected.R[i][j]);
			}
			for(int j = 0; j < 6; j++) {
				const char* special[6] = { " PR", " GBR", " VBR", " MACH", " MACL", " SR" };
				add(string(names[i]) + special[j], actual.Special[i][j], expected.Special[i][j]);
			}
		}
		for(int i = 0; i < 17; i++) {
			add("68000 " + (i == 16 ? "SR" : (i < 8 ? "D" : "A") + std::to_string(i & 7)), actual.Sound[i], expected.Sound[i]);
		}
		add("clock", actual.Clock, expected.Clock);
		return text;
	}

	void ExpectPosition(const Position& actual, const Position& expected, string message)
	{
		Expect(actual == expected, message + ": " + GetDifferences(actual, expected));
	}

	void CheckTimeSteps()
	{
		RunTo(Main, Get(CallFunction));
		uint32_t frame = _test.Emu.GetFrameCount();
		Step(Main, 1, StepType::PpuFrame, BreakSource::PpuStep);
		Expect(_test.Emu.GetFrameCount() == frame + 1, "one frame");
		Step(Main, 3, StepType::PpuFrame, BreakSource::PpuStep);
		Expect(_test.Emu.GetFrameCount() == frame + 4, "three frames");

		RunTo(Main, Get(CallFunction));
		uint64_t clock = GetPosition().Clock;
		uint32_t line = _test.Console->GetState().Ppu.Scanline;
		Step(Main, 1, StepType::PpuScanline, BreakSource::PpuStep);
		uint64_t clocks = GetPosition().Clock - clock;
		Expect(clocks >= SaturnCore::ClocksPerLine && clocks < SaturnCore::ClocksPerLine + 10000, "one line: " + std::to_string(clocks) + " clocks");
		uint32_t newLine = _test.Console->GetState().Ppu.Scanline;
		Expect(newLine == (line + 1) % 263, "line " + std::to_string(newLine) + " after line " + std::to_string(line));
		for(int target : { 100, 100, 224, 0 }) {
			frame = _test.Emu.GetFrameCount();
			Step(Main, target, StepType::SpecificScanline, BreakSource::PpuStep);
			SaturnPpuState state = _test.Console->GetState().Ppu;
			//(The number of the line changes at the end of the picture's 320 pixels)
			Expect(state.Scanline == (uint32_t)target && state.Cycle >= 320 && state.Cycle < 400, "line " + std::to_string(target) + ": " + std::to_string(state.Scanline) + ", " + std::to_string(state.Cycle));
		}

		_debugger->PauseOnNextFrame();
		WaitForBreak();
		frame = _test.Emu.GetFrameCount();
		_debugger->PauseOnNextFrame();
		WaitForBreak();
		Expect(_test.Emu.GetFrameCount() == frame + 1, "run a single frame");
		Done("frame and line steps");
	}

	void CheckChanges()
	{
		//Registers
		RunTo(Main, Get(Function));
		SaturnSh2State state = GetState(Main);
		state.R[0] = 1000;
		state.MACL = 0x12345678;
		state.SR ^= 1;
		uint32_t sr = state.SR;
		_debugger->SetCpuState(state, Main);
		Expect(GetState(Main).R[0] == 1000 && GetState(Main).MACL == 0x12345678 && GetState(Main).SR == sr && GetPc(Main) == Get(Function), "registers");
		RunTo(Main, Get(AfterCallSub));
		Expect(GetState(Main).R[0] == 1011, "result with another value");

		//Next instruction, also from a delay slot: the jump isn't made then
		RunTo(Main, Get(Loop));
		_debugger->SetProgramCounter(Main, Get(CallSub));
		ExpectPc(Main, Get(CallSub), "next instruction");
		Step(Main, 2, StepType::Step);
		ExpectPc(Main, Get(SubFunction), "after the next instruction");
		RunTo(Main, Get(AfterCallSub));
		_debugger->SetProgramCounter(Main, Get(Loop));
		RunTo(Main, Get(CallFunction) + 2);
		_debugger->SetProgramCounter(Main, Get(Loop) + 2);
		ExpectPc(Main, Get(Loop) + 2, "next instruction from a delay slot");
		Step(Main, 1, StepType::Step);
		ExpectPc(Main, Get(Loop) + 4, "after this instruction");
		Done("changing registers and the next instruction");
	}

	void CheckCodeChanges()
	{
		//"add #1,r0" in the function is replaced while the processor is stopped just before it, or before the instruction before
		uint32_t addr = Get(SubFunction) + 2;
		uint32_t offset = addr - 0x06000000;
		//(The processor has already read the instruction)
		for(uint32_t stop : { addr, addr - 2 }) {
			RunTo(Main, stop);
			_debugger->GetMemoryDumper()->SetMemoryValue(MemoryType::SaturnWorkRamHigh, offset + 1, 0x20);
			uint32_t value = GetState(Main).R[0];
			RunTo(Main, Get(AfterCallSub));
			Expect(GetState(Main).R[0] == value + 0x20, "new instruction: " + std::to_string(GetState(Main).R[0] - value));
			_debugger->GetMemoryDumper()->SetMemoryValue(MemoryType::SaturnWorkRamHigh, offset + 1, 0x01);
			RunTo(Main, addr);
			value = GetState(Main).R[0];
			RunTo(Main, Get(AfterCallSub));
			Expect(GetState(Main).R[0] == value + 1, "old instruction");
		}

		//Registers of the other processors
		RunTo(Second, Get(SecondStore));
		SaturnSh2State state = GetState(Second);
		state.R[4] = 0x01020304;
		_debugger->SetCpuState(state, Second);
		Step(Second, 1, StepType::Step);
		RunTo(Second, Get(AfterSecondCall));
		Expect(ReadRam(0x30100) == 0x01020304 && GetState(Second).R[0] == 0x01020307, "register of the second processor");

		RunTo(Sound, AfterSoundCall);
		SaturnM68kState sound = _test.Console->GetM68kState();
		sound.D[0] = 0x1234;
		_debugger->SetCpuState(sound, Sound);
		Step(Sound, 1, StepType::Step);
		Expect((_test.Read32(MemoryType::SaturnSoundRam, 0x1002) >> 16) == 0x1234, "register of the 68000");
		_debugger->SetProgramCounter(Sound, SoundFunction);
		ExpectPc(Sound, SoundFunction, "next instruction of the 68000");
		_debugger->SetProgramCounter(Sound, SoundLoop);
		Step(Sound, 1, StepType::Step);
		ExpectPc(Sound, SoundCall, "after the next instruction of the 68000");
		Done("changing the program and the other processors");
	}

	vector<Position> RecordSteps(bool useSecond)
	{
		vector<Position> positions;
		for(int i = 0; i < 60; i++) {
			Step(i % 3 == 2 && useSecond ? Second : Main, 1 + i % 5, StepType::Step);
			positions.push_back(GetPosition());
		}
		for(int i = 0; i < 3; i++) {
			Step(Main, 1, StepType::PpuFrame);
			positions.push_back(GetPosition());
		}
		return positions;
	}

	void ExpectSame(const vector<Position>& actual, const vector<Position>& expected)
	{
		for(size_t i = 0; i < expected.size(); i++) {
			if(!(actual[i] == expected[i])) {
				ExpectPosition(actual[i], expected[i], "step " + std::to_string(i));
				break;
			}
		}
	}

	void CheckStates()
	{
		//The processors run the same instructions after loading a state that was saved in the middle of a frame
		for(uint32_t address : { Get(CallSub), Get(CallSub) + 2, Get(SubFunction), Get(HandleVblank), Get(CallTrap) }) {
			RunTo(Main, address);
			stringstream saved;
			_test.Emu.GetSaveStateManager()->SaveState(saved);
			Position start = GetPosition();
			Expect(start.Pc[0] == address, "position after saving the state");

			vector<Position> positions = RecordSteps(true);
			uint32_t memory = GetRamChecksum(_test);
			for(int i = 0; i < 2; i++) {
				if(i == 1) {
					//Load it while the console is stopped at the end of a frame, then in the middle of a frame
					RunTo(Second, Get(SecondFunction));
				}
				{
					auto lock = _test.Emu.AcquireLock();
					saved.clear();
					saved.seekg(0);
					Expect(_test.Emu.GetSaveStateManager()->LoadState(saved), "state loaded");
				}
				WaitForBreak();
				ExpectPosition(GetPosition(), start, "position after loading the state");
				ExpectSame(RecordSteps(true), positions);
				Expect(GetRamChecksum(_test) == memory, "memory after 3 frames");
			}
		}
		Done("states saved in the middle of a frame");

		//Saved while another processor is stopped: the console goes to the next instruction of the main one
		for(CpuType cpu : { Second, Sound }) {
			RunTo(cpu, cpu == Second ? Get(SecondFunction) : SoundFunction);
			stringstream saved;
			{
				//(The application also stops the game before saving)
				auto lock = _test.Emu.AcquireLock();
				_test.Emu.GetSaveStateManager()->SaveState(saved);
			}
			WaitForBreak();
			Position start = GetPosition();
			vector<Position> positions = RecordSteps(false);
			{
				auto lock = _test.Emu.AcquireLock();
				saved.seekg(0);
				Expect(_test.Emu.GetSaveStateManager()->LoadState(saved), "state loaded");
			}
			WaitForBreak();
			ExpectPosition(GetPosition(), start, "position after loading the state");
			ExpectSame(RecordSteps(false), positions);
		}
		Done("states saved while another processor is stopped");
	}

	void CheckOneWindow()
	{
		//A state that was saved in the middle of a frame is loaded without the debugger's windows, then with only one of them
		RunTo(Main, Get(CallSub) + 2);
		stringstream saved;
		_test.Emu.GetSaveStateManager()->SaveState(saved);
		Position start = GetPosition();
		Step(Main, 2, StepType::PpuFrame);
		Position end = GetPosition();
		uint32_t memory = GetRamChecksum(_test);

		for(int i = 0; i < 2; i++) {
			_test.OpenDebuggerWindows(false);
			_test.Emu.GetSettings()->SetDebuggerFlag(DebuggerFlags::SaturnMasterDebuggerEnabled, i == 1);
			Step(Main, 1, StepType::PpuFrame);
			{
				auto lock = _test.Emu.AcquireLock();
				saved.clear();
				saved.seekg(0);
				Expect(_test.Emu.GetSaveStateManager()->LoadState(saved), "state loaded");
			}
			ExpectPosition(GetPosition(), start, "position after loading the state");
			Step(Main, 2, StepType::PpuFrame);
			Position position = GetPosition();
			if(i == 0) {
				//The address of an instruction in a delay slot is only known when the debugger has seen the jump
				memcpy(position.Pc, end.Pc, sizeof(end.Pc));
			}
			ExpectPosition(position, end, "position after 2 frames");
			Expect(GetRamChecksum(_test) == memory, "memory after 2 frames");
		}

		//The window of another processor is opened while the game is stopped: its next instruction is shown
		for(auto [cpu, memType, start, end] : { std::tuple<CpuType, MemoryType, uint32_t, uint32_t>(Second, MemoryType::SaturnWorkRamHigh, Get(SecondLoop), Get(SecondFunction) + 6), { Sound, MemoryType::SaturnSoundRam, 0x400, 0x500 } }) {
			for(uint32_t address = start; address < end; address += 2) {
				_debugger->GetDisassembler()->InvalidateCache({ (int32_t)(address & 0xFFFFF), memType }, cpu);
			}
			Step(Main, 1, StepType::Step);
			uint32_t pc = GetPc(cpu);
			vector<CodeLineData> lines(1);
			uint32_t lineCount = _debugger->GetDisassembler()->GetDisassemblyOutput(cpu, pc, lines.data(), 1);
			Expect(pc >= start && pc < end && lineCount == 1 && lines[0].Address == (int32_t)pc && lines[0].OpSize > 0, "next instruction of another processor: " + HexUtilities::ToHex32(pc) + ", line " + HexUtilities::ToHex32(lines[0].Address));
		}
		_test.OpenDebuggerWindows(true);
		Step(Main, 1, StepType::PpuFrame);
		RunTo(Second, Get(SecondCall));
		Done("windows opened and closed");
	}

	void CheckStepBack(bool useSecond)
	{
		_test.Emu.GetSettings()->GetPreferences().RewindBufferSize = 300;
		_debugger->Run();
		uint32_t frame = _test.Emu.GetFrameCount();
		WaitFor([&]() { return _test.Emu.GetFrameCount() > frame + 70; });

		Expect(_debugger->GetDebuggerFeatures(Second).StepBack == useSecond && !_debugger->GetDebuggerFeatures(Sound).StepBack, "processors with step back");
		for(CpuType cpu : { Main, Second }) {
			if(cpu == Second && !useSecond) {
				continue;
			}
			RunTo(cpu, cpu == Main ? Get(CallFunction) : Get(SecondStore));
			vector<uint32_t> addresses;
			for(int i = 0; i < 20; i++) {
				addresses.push_back(GetPc(cpu));
				Step(cpu, 1, StepType::Step);
			}
			for(int i = 19; i >= 0; i--) {
				Step(cpu, (int)StepBackType::Instruction, StepType::StepBack);
				uint32_t pc = GetPc(cpu);
				if(pc != addresses[i]) {
					Expect(false, "step back to instruction " + std::to_string(i) + ": at " + HexUtilities::ToHex32(pc) + ", expected " + HexUtilities::ToHex32(addresses[i]));
					break;
				}
			}
			Step(cpu, 1, StepType::Step);
			ExpectPc(cpu, addresses[1], "step after the steps back");
		}

		frame = _test.Emu.GetFrameCount();
		RunTo(Main, Get(Loop));
		Step(Main, (int)StepBackType::Frame, StepType::StepBack);
		uint32_t newFrame = _test.Emu.GetFrameCount();
		Expect(newFrame + 2 >= frame && newFrame <= frame, "one frame back");

		//Without the processors' windows (e.g. from the trace logger, while nothing is logged)
		_test.OpenDebuggerWindows(false);
		Step(Main, 2, StepType::PpuFrame);
		uint64_t clock = GetPosition().Clock;
		Step(Main, (int)StepBackType::Instruction, StepType::StepBack);
		uint64_t newClock = GetPosition().Clock;
		Expect(newClock < clock && newClock > clock - SaturnCore::ClocksPerLine, "step back from the end of a frame: " + std::to_string(newClock) + ", before " + std::to_string(clock));
		_test.OpenDebuggerWindows(true);
		Step(Main, 1, StepType::PpuFrame);
		_test.Emu.GetSettings()->GetPreferences().RewindBufferSize = 0;
		Done("step back");
	}

	void CheckViews()
	{
		//Trace logger
		RunTo(Main, Get(StoreCounter));
		unique_ptr<TraceLoggerOptions> options(new TraceLoggerOptions());
		options->Enabled = true;
		strcpy(options->Format, "[PC,h] [Disassembly][EffectiveAddress] [MemoryValue,h] | R4 [R4,h]");
		_debugger->GetTraceLogger(Main)->SetOptions(*options);
		_debugger->ClearExecutionTrace();
		uint32_t value = GetState(Main).R[4];
		RunTo(Main, Get(CallFunction));
		vector<TraceRow> rows(20);
		uint32_t rowCount = _debugger->GetExecutionTrace(rows.data(), 0, 20);
		options->Enabled = false;
		_debugger->GetTraceLogger(Main)->SetOptions(*options);

		//The last rows are returned first. The values are those of the memory when the rows are read.
		string suffix = " | R4 " + HexUtilities::ToHex(value);
		string number = HexUtilities::ToHex32(value);
		auto getPc = [&](uint32_t offset) { return HexUtilities::ToHex32(Get(StoreCounter) + offset) + " "; };
		vector<string> expected = {
			getPc(0) + "MOV.L R4,@R8 [$06030000] = $" + number + suffix,
			getPc(2) + "MOV.L @R8,R6 [$06030000] = $" + number + suffix,
			getPc(4) + "MOV.L @($",
		};
		Expect(rowCount == expected.size(), "number of rows in the trace: " + std::to_string(rowCount));
		for(size_t i = 0; i < std::min<size_t>(rowCount, expected.size()); i++) {
			string text = rows[rowCount - 1 - i].LogOutput;
			Expect(text.compare(0, expected[i].size(), expected[i]) == 0, "trace: " + text + ", expected " + expected[i]);
		}
		Done("trace logger");

		//Disassembly
		vector<CodeLineData> lines(12);
		auto getLines = [&](CpuType cpu, uint32_t addr) {
			vector<string> text;
			uint32_t lineCount = _debugger->GetDisassembler()->GetDisassemblyOutput(cpu, addr, lines.data(), 12);
			for(uint32_t i = 0; i < lineCount; i++) {
				if(lines[i].Text[0]) {
					text.push_back(HexUtilities::ToHex32(lines[i].Address) + " " + (char*)lines[i].Text);
				}
			}
			return text;
		};
		auto expectLines = [&](const vector<string>& text, const vector<string>& expectedText) {
			for(size_t i = 0; i < expectedText.size(); i++) {
				string line = i < text.size() ? text[i] : "";
				Expect(line.compare(0, expectedText[i].size(), expectedText[i]) == 0, "disassembly: " + line + ", expected " + expectedText[i]);
			}
		};
		expectLines(getLines(Main, Get(CallSub)), {
																	HexUtilities::ToHex32(Get(CallSub)) + " BSR $" + HexUtilities::ToHex32(Get(SubFunction)),
																	HexUtilities::ToHex32(Get(CallSub) + 2) + " NOP",
																	HexUtilities::ToHex32(Get(CallSub) + 4) + " LDS.L @R15+,PR",
																	HexUtilities::ToHex32(Get(CallSub) + 6) + " RTS",
																});
		expectLines(getLines(Sound, SoundLoop), {
																 "00000404 ADDQ.W #1,($001000)",
																 "00000408 BSR",
																 "0000040A MOVE.W D0,($001002)",
															 });

		//The code ends after a return instruction (SH-2: after its delay slot), what comes next are the constants of the program
		auto expectEnd = [&](CpuType cpu, uint32_t lastInstruction, uint32_t end) {
			string name = "disassembly after the end of a function at " + HexUtilities::ToHex32(lastInstruction);
			uint32_t lineCount = _debugger->GetDisassembler()->GetDisassemblyOutput(cpu, lastInstruction, lines.data(), 12);
			Expect(lineCount == 12 && lines[0].Address == (int32_t)lastInstruction && lines[0].OpSize == 2, name + ": last instruction");
			Expect((lines[1].Flags & (LineFlags::BlockEnd | LineFlags::Empty)) == (LineFlags::BlockEnd | LineFlags::Empty), name + ": no empty line");
			for(uint32_t i = 1; i < lineCount && lines[i].Address < (int32_t)end; i++) {
				Expect(lines[i].OpSize == 0, name + ": " + HexUtilities::ToHex32(lines[i].Address) + " " + (char*)lines[i].Text);
			}
		};
		expectEnd(Main, Get(SubFunction) + 2, Get(StackFunction));
		expectEnd(Second, Get(SecondFunction) + 4, Get(SecondFunction) + 0x30);
		expectEnd(Sound, SoundFunction + 6, SoundInterrupt);
		expectEnd(Sound, SoundInterrupt + 16, 0x1000);
		_debugger->GetDisassembler()->GetDisassemblyOutput(Main, Get(SubFunction), lines.data(), 2);
		Expect(lines[0].OpSize == 2 && lines[1].OpSize == 2, "disassembly of a delay slot");

		//Values of the memory beside the instructions
		_test.Emu.GetSettings()->GetDebugConfig().ShowMemoryValues = true;
		RunTo(Main, Get(StoreCounter));
		lines = {};
		lines.resize(12);
		_debugger->GetDisassembler()->GetDisassemblyOutput(Main, Get(StoreCounter), lines.data(), 12);
		for(uint32_t offset : { 0, 2 }) {
			auto line = std::find_if(lines.begin(), lines.end(), [&](CodeLineData& data) { return data.Address == (int32_t)(Get(StoreCounter) + offset) && data.OpSize == 2; });
			Expect(line != lines.end(), "disassembly with values: line not found");
			if(line != lines.end()) {
				Expect(
					line->EffectiveAddress.Address == 0x06000000 + Counter && line->EffectiveAddress.ValueSize == 4 && line->Value == ReadRam(Counter),
					"disassembly with values: [" + HexUtilities::ToHex32((uint32_t)line->EffectiveAddress.Address) + "] = " + HexUtilities::ToHex32(line->Value));
			}
		}
		_test.Emu.GetSettings()->GetDebugConfig().ShowMemoryValues = false;

		//Code that is replaced without the processor (like by a save state) isn't shown any more
		uint32_t offset = Get(SubFunction) + 2 - 0x06000000;
		_test.WriteRaw(MemoryType::SaturnWorkRamHigh, offset + 1, 0x33);
		RunTo(Main, Get(SubFunction) + 2);
		expectLines(getLines(Main, Get(SubFunction) + 2), { HexUtilities::ToHex32(Get(SubFunction) + 2) + " ADD #51,R0" });
		_test.WriteRaw(MemoryType::SaturnWorkRamHigh, offset + 1, 0x01);
		RunTo(Main, Get(SubFunction) + 2);
		expectLines(getLines(Main, Get(SubFunction) + 2), { HexUtilities::ToHex32(Get(SubFunction) + 2) + " ADD #1,R0" });
		Done("disassembly");
	}

	void CheckMemoryMap()
	{
		//The debugger's window shows what comes next in the memory map until it is full: every memory can be in it, and the parts without any
		constexpr uint32_t lineCount = 60;
		vector<CodeLineData> lines(lineCount);
		Disassembler* disassembler = _debugger->GetDisassembler();
		DebugConfig& cfg = _test.Emu.GetSettings()->GetDebugConfig();
		cfg.ShowMemoryValues = true;

		for(CpuType cpu : { Main, Second, Sound }) {
			MemoryType map = DebugUtilities::GetCpuMemoryType(cpu);
			uint32_t mapSize = _debugger->GetMemoryDumper()->GetMemorySize(map);

			std::set<uint32_t> addresses = { 0, 2, mapSize / 2, mapSize - 0x20000, mapSize - 2, GetPc(cpu) };
			for(int i = 0; i < DebugUtilities::GetMemoryTypeCount(); i++) {
				uint32_t size = _debugger->GetMemoryDumper()->GetMemorySize((MemoryType)i);
				if(DebugUtilities::IsRelativeMemory((MemoryType)i) || size == 0) {
					continue;
				}

				for(uint32_t offset : { 0u, size / 2, size - 2 }) {
					AddressInfo info = _debugger->GetRelativeAddress({ (int32_t)offset, (MemoryType)i }, cpu);
					if(info.Address >= 0) {
						addresses.insert(info.Address);
						addresses.insert(info.Address >= 0x100 ? info.Address - 0x100 : 0);
					}
				}
			}
			Expect(addresses.size() > (cpu == Sound ? 8 : 40), "number of places in the memory map: " + std::to_string(addresses.size()));

			for(int option = 0; option < 4; option++) {
				cfg.ShowUnidentifiedData = option == 1;
				cfg.DisassembleUnidentifiedData = option >= 2;
				cfg.ShowJumpLabels = option == 3;
				for(uint32_t addr : addresses) {
					string name = DebugUtilities::AddressToHex(cpu, addr) + ", options " + std::to_string(option);
					uint32_t count = disassembler->GetDisassemblyOutput(cpu, addr, lines.data(), lineCount);
					Expect(count > 0 && (count == lineCount || lines[count - 1].Address >= (int32_t)(mapSize - 0x10000)), "lines at " + name + ": " + std::to_string(count));
					for(uint32_t i = 1; i < count; i++) {
						Expect(lines[i].Address >= lines[i - 1].Address, "order of the lines at " + name);
						if(option >= 2 && lines[i].OpSize > 0 && lines[i - 1].OpSize > 0) {
							//(the code is read by blocks of 64 KB: an instruction can be cut by the end of a block)
							Expect(
								lines[i].Address == lines[i - 1].Address + lines[i - 1].OpSize || (lines[i].Address & 0xFFFF) == 0,
								"line after an instruction at " + name + ": " + HexUtilities::ToHex32(lines[i - 1].Address) + " " + (char*)lines[i - 1].Text + ", then " + HexUtilities::ToHex32(lines[i].Address));
						}
					}

					int32_t next = disassembler->GetDisassemblyRowAddress(cpu, addr, 20);
					int32_t previous = disassembler->GetDisassemblyRowAddress(cpu, addr, -20);
					Expect(next >= (int32_t)addr && next < (int32_t)mapSize && (next > (int32_t)addr || addr >= mapSize - 0x10000), "20 lines after " + name + ": " + HexUtilities::ToHex32(next));
					Expect(previous <= (int32_t)addr && previous >= 0 && (previous < (int32_t)addr || addr == 0), "20 lines before " + name + ": " + HexUtilities::ToHex32(previous));
				}
			}
			cfg.ShowUnidentifiedData = false;
			cfg.DisassembleUnidentifiedData = false;
			cfg.ShowJumpLabels = false;
		}
		cfg.ShowMemoryValues = false;

		//The backup RAM is only connected to the odd bytes: one empty block, not one block for each byte
		uint32_t count = disassembler->GetDisassemblyOutput(Main, 0x00180000, lines.data(), lineCount);
		Expect(count == lineCount && lines[count - 1].Address >= 0x00200000, "last line after the backup RAM: " + HexUtilities::ToHex32(lines[count - 1].Address));
		Done("disassembly of the complete memory map");

		//Search in the code
		DisassemblySearch* search = _debugger->GetDisassemblySearch();
		DisassemblySearchOptions options = {};
		string trapText = "trapa";
		int32_t trap = search->SearchDisassembly(Main, trapText.c_str(), 0x00100000, options);
		Expect(trap == (int32_t)Get(CallTrap), "search: " + HexUtilities::ToHex32(trap) + ", expected " + HexUtilities::ToHex32(Get(CallTrap)));
		options.SearchBackwards = true;
		trap = search->SearchDisassembly(Main, trapText.c_str(), 0x07FFFFFE, options);
		Expect(trap == (int32_t)Get(CallTrap), "search backwards: " + HexUtilities::ToHex32(trap));
		options.SearchBackwards = false;

		//The work RAM is 32 times in the memory map: each line is only found once
		vector<CodeLineData> results(500);
		uint32_t resultCount = search->FindOccurrences(Main, trapText.c_str(), options, results.data(), (uint32_t)results.size());
		std::set<int32_t> found;
		for(uint32_t i = 0; i < resultCount; i++) {
			found.insert(results[i].Address);
			Expect(results[i].Address < 0x06100000, "occurrence in a copy of the RAM: " + HexUtilities::ToHex32(results[i].Address));
		}
		Expect(found.size() == resultCount && found.count((int32_t)Get(CallTrap)) == 1, "find occurrences: " + std::to_string(resultCount));

		for(CpuType cpu : { Main, Sound }) {
			auto start = std::chrono::steady_clock::now();
			int32_t result = search->SearchDisassembly(cpu, "this text is nowhere", cpu == Main ? 0x07F20000 : 0x1000, options);
			double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
			std::cout << "     search of the complete memory map: " << seconds << " s\n";
			Expect(result == -1, "search of a text that is nowhere: " + HexUtilities::ToHex32(result));
		}
		Done("search in the disassembly");
	}

	void CheckScripts()
	{
		//The script's window doesn't open the debugger's ones: the processors' instructions are only given to the script
		_test.OpenDebuggerWindows(false);
		string script = R"lua(
			local loops, second, sound, writes, reads, dma = 0, 0, 0, 0, 0, 0
			local label = function(i) return emu.read32(0x06010000 + (32 + i) * 4, emu.memType.saturnMasterMemory) end
			local call, secondCall = label(3), label(21)
			emu.addMemoryCallback(function() loops = loops + 1 end, emu.callbackType.exec, call, call, emu.cpuType.saturnMaster, emu.memType.saturnMasterMemory)
			emu.addMemoryCallback(function() second = second + 1 end, emu.callbackType.exec, secondCall, secondCall, emu.cpuType.saturnSlave, emu.memType.saturnSlaveMemory)
			emu.addMemoryCallback(function() sound = sound + 1 end, emu.callbackType.exec, 0x410, 0x410, emu.cpuType.saturnM68k, emu.memType.saturnM68kMemory)
			emu.addMemoryCallback(function(address, value) writes = writes + 1 end, emu.callbackType.write, 0x30000, 0x30000, emu.cpuType.saturnMaster, emu.memType.saturnWorkRamHigh)
			emu.addMemoryCallback(function(address, value) reads = reads + 1 end, emu.callbackType.read, 0x06030000, 0x06030000, emu.cpuType.saturnMaster, emu.memType.saturnMasterMemory)
			emu.addMemoryCallback(function(address, value) dma = dma + 1 end, emu.callbackType.write, 0x05E10000, 0x05E10000, emu.cpuType.saturnMaster, emu.memType.saturnMasterMemory)

			local frames, start, startSecond, startSound = 0, 0, 0, 0
			local read = function(offset) return emu.read32(offset, emu.memType.saturnWorkRamHigh) end
			local readSound = function() return emu.read16(0x1000, emu.memType.saturnSoundRam) end
			emu.addEventCallback(function()
				frames = frames + 1
				if frames == 2 then
					loops, second, sound, writes, reads, dma = 0, 0, 0, 0, 0, 0
					start, startSecond, startSound = read(0x30000), read(0x30100), readSound()
				elseif frames == 8 then
					local state = emu.getState()
					local near = function(a, b) return math.abs(a - b) <= 1 end
					local count = read(0x30000) - start
					local ok = count > 100 and near(loops, count) and near(second, (read(0x30100) - startSecond) / 2) and near(sound, (readSound() - startSound) & 0xFFFF)
					ok = ok and near(writes, count) and math.abs(reads - count * 3) <= 3 and near(dma, count)
					emu.log(string.format("RESULT %s %08X %08X", tostring(ok), state["master.r8"], state["slave.r8"]) .. string.format(" (%d %d %d %d %d %d %d)", count, loops, second, sound, writes, reads, dma))
				end
			end, emu.eventType.endFrame)
		)lua";

		int id = _debugger->GetScriptManager()->LoadScript("test.lua", "", script, -1);
		string log;
		_debugger->Run();
		WaitFor([&]() {
			log = _debugger->GetScriptManager()->GetScriptLog(id);
			return log.find("RESULT") != string::npos || log.find("rror") != string::npos;
		});
		_debugger->GetScriptManager()->RemoveScript(id);
		Expect(log.find("RESULT true 06030000 06030100") != string::npos, "script: " + log);
		_test.OpenDebuggerWindows(true);
		Done("Lua script");
	}

public:
	DebuggerChecker(std::function<void(string, bool)> check) : _check(check) {}

	void Run(fs::path folder, bool accurateCache)
	{
		_mode = accurateCache ? " (accurate cache)" : "";
		_test.GetConfig().CacheMode = accurateCache ? SaturnConfigCacheMode::Accurate : SaturnConfigCacheMode::Auto;
		_test.Emu._isRunAheadFrame = false;
		if(!_test.LoadProgram(folder / "debug.bin", folder / "disc.cue", true)) {
			_check("debug.bin", false);
			return;
		}
		_debugger = _test.InitDebugger();
		_test.OpenDebuggerWindows(true);
		WaitFor([&]() { return ReadRam(Counter) > 1000 && ReadRam(0x30100) > 1000; });

		CheckSteps();
		CheckInterruptedCalls();
		CheckMemoryBreakpoints();
		CheckTimeSteps();
		CheckChanges();
		CheckCodeChanges();
		CheckStates();
		CheckOneWindow();
		CheckStepBack(!accurateCache);
		CheckViews();
		if(!accurateCache) {
			CheckMemoryMap();
		}
		CheckScripts();

		_debugger->Run();
		_test.Emu.StopDebugger();
		uint32_t frame = _test.Emu.GetFrameCount();
		Expect(WaitFor([&]() { return _test.Emu.GetFrameCount() > frame + 5; }), "the game doesn't go on");
		_test.Emu.Stop(false);
		Done("closed");
	}
};

//The addresses that the debugger shows for each instruction of the SH-2 must be the ones that the instruction uses
class EffectiveAddressChecker final : public ISaturnCoreHost
{
private:
	struct Processor
	{
		EffectiveAddressInfo Expected; //of the last instruction
		uint32_t Pc = 0;
		uint16_t OpCode = 0;
		uint32_t Accesses = 0;
		bool IsStarted = false;
		int64_t JumpTarget = -1;
		uint16_t JumpOpCode = 0;
		int JumpDelay = 0;
		bool IsDelaySlot = false;
	};

	unique_ptr<SaturnCore> _core;
	Processor _cpus[2];
	std::map<uint16_t, uint32_t> _checked; //by type of instruction
	int _errors = 0;

	void Error(SaturnCpuId cpuId, string message)
	{
		Processor& cpu = _cpus[(int)cpuId];
		if(++_errors <= 10) {
			std::cout << "  " << HexUtilities::ToHex32(cpu.Pc) << " " << Sh2Core::Disassemble(cpu.Pc, cpu.OpCode) << ": " << message << ", shown: " << HexUtilities::ToHex32((uint32_t)cpu.Expected.Address) << ", " << (int)cpu.Expected.ValueSize << " bytes\n";
		}
	}

	//These instructions read or write memory, but no address is shown: 2 operands (MAC), or only the stack and the vectors (TRAPA, RTE)
	static bool IsAddressHidden(uint16_t opCode)
	{
		return (opCode & 0xF00F) == 0x000F || (opCode & 0xF00F) == 0x400F || (opCode & 0xFF00) == 0xC300 || opCode == 0x002B;
	}

	static uint16_t GetInstructionType(uint16_t opCode)
	{
		switch(opCode >> 12) {
			case 0x0: return opCode & ((opCode & 0x0C) ? 0xF00F : 0xF0FF);
			case 0x4: return opCode & 0xF0FF;
			case 0x2:
			case 0x6: return opCode & 0xF00F;
			case 0x8:
			case 0xC: return opCode & 0xFF00;
			default: return opCode & 0xF000;
		}
	}

	void ProcessAccess(SaturnCpuId cpuId, uint32_t addr, uint8_t size, bool isDma)
	{
		if(cpuId == SaturnCpuId::Sound || isDma) {
			return;
		}

		Processor& cpu = _cpus[(int)cpuId];
		if(!cpu.IsStarted || cpu.Accesses++ > 0 || IsAddressHidden(cpu.OpCode)) {
			return;
		}
		if(cpu.Expected.ValueSize == 0) {
			//An interrupt puts SR and PC on the stack before the next instruction
			uint32_t sp = _core->GetSh2Registers(cpuId).R[15] & 0x07FFFFFF;
			if(size != 4 || addr < sp - 8 || addr > sp + 8) {
				Error(cpuId, "uses address " + HexUtilities::ToHex32(addr));
			}
		} else if((cpu.Expected.Address & 0x07FFFFFF) != addr || cpu.Expected.ValueSize != size) {
			Error(cpuId, "uses address " + HexUtilities::ToHex32(addr) + ", " + std::to_string(size) + " bytes");
		} else {
			_checked[GetInstructionType(cpu.OpCode)]++;
		}
	}

public:
	void ProcessMemoryMoved() override {}
	void ProcessLogMessage(bool isError, const char* message) override {}
	void ProcessRead(SaturnCpuId cpu, uint32_t addr, uint32_t& value, uint8_t size, bool isDma) override { ProcessAccess(cpu, addr, size, isDma); }
	void ProcessWrite(SaturnCpuId cpu, uint32_t addr, uint32_t& value, uint8_t size, bool isDma) override { ProcessAccess(cpu, addr, size, isDma); }

	void ProcessInterrupt(SaturnCpuId cpu, uint32_t returnAddress, uint32_t address) override
	{
		if(cpu != SaturnCpuId::Sound) {
			_cpus[(int)cpu].JumpDelay = 0;
		}
	}

	void ProcessInstruction(SaturnCpuId cpuId, uint32_t pc, uint16_t opCode) override
	{
		if(cpuId == SaturnCpuId::Sound) {
			return;
		}

		Processor& cpu = _cpus[(int)cpuId];
		cpu.IsStarted = true;
		if(cpu.Expected.ValueSize > 0 && cpu.Accesses == 0) {
			Error(cpuId, "no memory access");
		}
		if(cpu.JumpDelay > 0 && --cpu.JumpDelay == 0) {
			if(((uint32_t)cpu.JumpTarget & 0x07FFFFFF) != pc) {
				Error(cpuId, "jumps to " + HexUtilities::ToHex32((uint32_t)cpu.JumpTarget) + ", now at " + HexUtilities::ToHex32(pc));
			} else {
				_checked[GetInstructionType(cpu.JumpOpCode)]++;
			}
		}

		cpu.IsDelaySlot = Sh2DisUtils::IsDelayedBranch(cpu.OpCode);
		cpu.Pc = pc;
		cpu.OpCode = opCode;
		cpu.Accesses = 0;

		SaturnSh2Registers registers = _core->GetSh2Registers(cpuId);
		SaturnSh2State state = {};
		memcpy(state.R, registers.R, sizeof(state.R));
		state.GBR = registers.GBR;
		state.PC = pc;
		cpu.Expected = Sh2DisUtils::GetEffectiveAddress(opCode, state);
		if(cpu.IsDelaySlot && ((opCode & 0xF000) == 0x9000 || (opCode & 0xF000) == 0xD000)) {
			//(These use the address of the jump's target)
			cpu.Expected = {};
			cpu.Accesses = 1;
		}
		if((cpu.Expected.Address >> 29) > 1) {
			//Registers of the processor, cache: the debugger isn't told about these accesses
			cpu.Expected = {};
		} else if(cpu.Expected.Address >= 0 && cpu.Expected.ValueSize == 0) {
			//JMP, JSR, BRAF, BSRF: after the delay slot
			cpu.JumpTarget = cpu.Expected.Address;
			cpu.JumpOpCode = opCode;
			cpu.JumpDelay = 2;
			cpu.Expected = {};
		}
	}

	bool HasError() { return _errors > 0; }

	//All the instructions that use an address
	string GetMissingInstructions()
	{
		static constexpr uint16_t types[] = {
			0x0004, 0x0005, 0x0006, 0x000C, 0x000D, 0x000E, 0x0003, 0x0023, 0x1000, 0x2000, 0x2001, 0x2002, 0x2004, 0x2005, 0x2006, 0x4002, 0x4012, 0x4022, 0x4003, 0x4013, 0x4023, 0x4006, 0x4016, 0x4026, 0x4007, 0x4017, 0x4027, 0x400B, 0x402B, 0x401B, 0x5000, 0x6000, 0x6001, 0x6002, 0x6004, 0x6005, 0x6006, 0x8000, 0x8100, 0x8400, 0x8500, 0x9000, 0xD000, 0xC000, 0xC100, 0xC200, 0xC400, 0xC500, 0xC600, 0xCC00, 0xCD00, 0xCE00, 0xCF00
		};
		string missing;
		for(uint16_t type : types) {
			if(_checked.find(type) == _checked.end()) {
				missing += "  " + Sh2Core::Disassemble(0, type) + "\n";
			}
		}
		return missing;
	}

	bool Run(fs::path program, fs::path disc, fs::path firmwareFolder, uint32_t frameCount)
	{
		fs::copy_file(program, firmwareFolder / "mpr-17933.bin", fs::copy_options::overwrite_existing);
		SaturnSettings settings;
		settings.DiscPath = disc.string();
		settings.FirmwareFolder = firmwareFolder.string();
		_core = SaturnCore::Create(this, settings);
		if(!_core) {
			return false;
		}
		_cpus[0] = {};
		_cpus[1] = {};
		_core->SetHooks(true, true, false, true);
		SaturnInput input;
		SaturnFrame frame;
		for(uint32_t i = 0; i < frameCount; i++) {
			_core->RunFrame(input, frame);
		}
		_core.reset();
		return true;
	}
};
