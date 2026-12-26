//Uses the debugger like the application's windows do, while debug.nds (tests/NDS/src/debug9.s and debug7.s) runs in its own thread

#pragma once
#include "Debugger/Breakpoint.h"
#include "Debugger/BreakpointManager.h"
#include "Debugger/CallstackManager.h"
#include "Debugger/Disassembler.h"
#include "Debugger/DisassemblySearch.h"
#include "Debugger/ITraceLogger.h"
#include "Debugger/LabelManager.h"
#include "Debugger/ScriptManager.h"

class DebuggerChecker
{
private:
	//The programs write the addresses of these labels in the main RAM
	enum Label9
	{
		Loop,
		CallArm,
		AfterCallArm,
		CallThumb,
		AfterCallThumb,
		CallRegister,
		AfterCallRegister,
		CallOld,
		AfterCallOld,
		CallSwi,
		AfterCallSwi,
		StoreDtcm,
		LoadDtcm,
		PushDtcm,
		StoreRam,
		LoadRam,
		ArmFunction,
		CallArmSub,
		AfterCallArmSub,
		ArmSubFunction,
		HandleInterrupt,
		ThumbFunction,
		CallThumbSub,
		AfterCallThumbSub,
		ThumbSubFunction,
		CallRepeated,
		AfterCallRepeated
	};
	enum Label7
	{
		Loop7,
		CallThumb7,
		AfterCallThumb7,
		CallArm7,
		AfterCallArm7,
		CallSwi7,
		AfterCallSwi7,
		StoreRam7,
		ThumbFunction7,
		ArmFunction7,
		HandleInterrupt7
	};

	static constexpr CpuType Arm9 = CpuType::NdsArm9;
	static constexpr CpuType Arm7 = CpuType::NdsArm7;

	std::function<void(string, bool)> _check;
	TestConsole _test;
	Debugger* _debugger = nullptr;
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

	uint32_t Get(Label9 label) { return _test.Read32(0x300100 + label * 4) & ~1; }
	uint32_t Get(Label7 label) { return _test.Read32(0x310100 + label * 4) & ~1; }

	uint32_t GetPc(CpuType cpu) { return _debugger->GetProgramCounter(cpu, true); }
	NdsCpuState GetState(CpuType cpu) { return _test.Console->GetCpuState(cpu); }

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
		_check("debugger: " + name, _ok);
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

	void CheckSteps()
	{
		RunTo(Arm9, Get(CallArm));
		ExpectPc(Arm9, Get(CallArm), "break");
		Step(Arm9, 1, StepType::Step);
		ExpectPc(Arm9, Get(ArmFunction), "step into BL");
		Step(Arm9, 1, StepType::Step);
		ExpectPc(Arm9, Get(ArmFunction) + 4, "step");
		RunTo(Arm9, Get(ArmSubFunction));

		vector<StackFrameInfo> frames = GetCallstack(Arm9);
		size_t count = frames.size();
		Expect(count >= 2 && frames[count - 1].Source == Get(CallArmSub) && frames[count - 1].Target == Get(ArmSubFunction) && frames[count - 1].Return == Get(AfterCallArmSub), "call stack: last function");
		Expect(count >= 2 && frames[count - 2].Source == Get(CallArm) && frames[count - 2].Target == Get(ArmFunction) && frames[count - 2].Return == Get(AfterCallArm), "call stack: first function");

		Step(Arm9, 1, StepType::StepOut);
		ExpectPc(Arm9, Get(AfterCallArmSub), "step out");
		Step(Arm9, 1, StepType::StepOut);
		ExpectPc(Arm9, Get(AfterCallArm), "step out twice");
		Expect(GetCallstack(Arm9).size() == count - 2, "call stack: size after the functions");
		Expect(GetState(Arm9).R[0] == _test.Read32(0x300000) + 1 + 10 || GetState(Arm9).R[0] == GetState(Arm9).R[4] + 10, "result of the function");
		Done("ARM9, steps in ARM functions");

		Step(Arm9, 1, StepType::Step);
		ExpectPc(Arm9, Get(CallThumb), "step");
		Step(Arm9, 1, StepType::StepOver);
		ExpectPc(Arm9, Get(AfterCallThumb), "step over BLX");
		Expect(GetState(Arm9).R[0] == 25, "result of the Thumb function");
		RunTo(Arm9, Get(CallThumb));
		Step(Arm9, 1, StepType::Step);
		ExpectPc(Arm9, Get(ThumbFunction), "step into BLX");
		Expect(GetState(Arm9).CPSR.Thumb, "Thumb flag");
		RunTo(Arm9, Get(CallThumbSub));
		Step(Arm9, 1, StepType::StepOver);
		ExpectPc(Arm9, Get(AfterCallThumbSub), "step over BL in Thumb mode");
		RunTo(Arm9, Get(CallThumbSub));
		Step(Arm9, 1, StepType::Step);
		ExpectPc(Arm9, Get(ThumbSubFunction), "step into BL in Thumb mode");
		Step(Arm9, 1, StepType::StepOut);
		ExpectPc(Arm9, Get(AfterCallThumbSub), "step out in Thumb mode");
		Step(Arm9, 1, StepType::StepOut);
		ExpectPc(Arm9, Get(AfterCallThumb), "step out from Thumb to ARM");
		Done("ARM9, steps in Thumb functions");

		RunTo(Arm9, Get(CallRegister));
		Step(Arm9, 1, StepType::Step);
		ExpectPc(Arm9, Get(ArmFunction), "step into BLX R3");
		Step(Arm9, 1, StepType::StepOut);
		ExpectPc(Arm9, Get(AfterCallRegister), "step out");
		RunTo(Arm9, Get(CallOld));
		Step(Arm9, 1, StepType::Step);
		ExpectPc(Arm9, Get(ArmFunction), "step into BX R3");
		Step(Arm9, 1, StepType::StepOut);
		ExpectPc(Arm9, Get(AfterCallOld), "step out");
		RunTo(Arm9, Get(CallSwi));
		Step(Arm9, 1, StepType::StepOver);
		ExpectPc(Arm9, Get(AfterCallSwi), "step over SWI");
		Expect(GetState(Arm9).R[0] == 14 && GetState(Arm9).R[1] == 2, "result of the division");
		RunTo(Arm9, Get(CallSwi));
		Step(Arm9, 1, StepType::Step);
		ExpectPc(Arm9, 0x0FFF0008, "step into SWI");
		Step(Arm9, 1, StepType::StepOut);
		ExpectPc(Arm9, Get(AfterCallSwi), "step out of the BIOS");
		Done("ARM9, other types of calls");

		RunTo(Arm9, Get(HandleInterrupt));
		frames = GetCallstack(Arm9);
		bool found = false;
		for(StackFrameInfo& frame : frames) {
			found |= frame.Flags == StackFrameFlags::Irq && frame.Target == 0x0FFF0018;
		}
		Expect(found, "call stack: interrupt");
		_debugger->Step(Arm9, 1, StepType::StepOut);
		WaitForBreak();
		Expect((GetPc(Arm9) >> 16) == 0x0FFF, "return to the BIOS");
		_debugger->Step(Arm9, 1, StepType::RunToIrq);
		WaitForBreak();
		ExpectPc(Arm9, 0x0FFF0018, "run to the interrupt");
		Done("ARM9, interrupts");

		RunTo(Arm7, Get(CallThumb7));
		Step(Arm7, 1, StepType::Step);
		ExpectPc(Arm7, Get(ThumbFunction7), "step into BL");
		frames = GetCallstack(Arm7);
		Expect(frames.size() >= 1 && frames.back().Source == Get(CallThumb7) && frames.back().Return == Get(AfterCallThumb7), "call stack");
		Step(Arm7, 1, StepType::StepOut);
		ExpectPc(Arm7, Get(AfterCallThumb7), "step out");
		Step(Arm7, 1, StepType::StepOver);
		ExpectPc(Arm7, Get(AfterCallArm7), "step over a call through BX");
		RunTo(Arm7, Get(ArmFunction7));
		Expect(!GetState(Arm7).CPSR.Thumb, "ARM function");
		Step(Arm7, 1, StepType::StepOut);
		ExpectPc(Arm7, Get(AfterCallArm7), "step out from ARM to Thumb");
		RunTo(Arm7, Get(CallSwi7));
		Step(Arm7, 1, StepType::StepOver);
		ExpectPc(Arm7, Get(AfterCallSwi7), "step over SWI");
		Expect(GetState(Arm7).R[0] == 14 && GetState(Arm7).R[1] == 2, "result of the division");
		_debugger->Step(Arm7, 1, StepType::RunToIrq);
		WaitForBreak();
		ExpectPc(Arm7, 0x18, "run to the interrupt");
		Done("ARM7, steps");
	}

	void CheckInterruptedCalls()
	{
		//The program makes many calls while a timer interrupts it. Find an interrupt between the 2 halves of a BL instruction.
		RunTo(Arm9, Get(Loop));
		size_t count = GetCallstack(Arm9).size();
		int period = 700;
		_test.Write32(0x300008, 0x00C00000 + 0x10000 - period);
		RunTo(Arm9, Get(CallRepeated));
		bool found = false;
		int interruptCount = 0;
		SetBreakpoints({ CreateBreakpoint(Arm9, BreakpointTypeFlags::Execute, MemoryType::NdsArm9Memory, Get(HandleInterrupt), Get(HandleInterrupt)) });
		while(!found && interruptCount < 1000) {
			_debugger->Run();
			if(!WaitForBreak()) {
				break;
			}
			interruptCount++;
			if(interruptCount % 20 == 0) {
				period += 13;
				_test.Write32(0x300008, 0x00C00000 + 0x10000 - period);
			}
			for(StackFrameInfo& frame : GetCallstack(Arm9)) {
				found |= frame.Flags == StackFrameFlags::Irq && frame.Return == Get(CallThumbSub) + 2;
			}
		}
		SetBreakpoints({});
		Expect(found, "no interrupt between the 2 halves of BL");

		Step(Arm9, 1, StepType::StepOut);
		Step(Arm9, 1, StepType::StepOut);
		ExpectPc(Arm9, Get(ThumbSubFunction), "step out of the interrupt");
		vector<StackFrameInfo> frames = GetCallstack(Arm9);
		Expect(frames.size() == count + 2 && frames[count + 1].Source == Get(CallThumbSub) && frames[count + 1].Target == Get(ThumbSubFunction) && frames[count + 1].Return == Get(AfterCallThumbSub), "call stack after the interrupt");
		Expect(frames.size() == count + 2 && frames[count].Source == Get(CallRepeated) && frames[count].Target == Get(ThumbFunction), "call stack before the interrupt");
		_test.Write32(0x300008, 0);
		RunTo(Arm9, Get(Loop));
		Expect(GetCallstack(Arm9).size() == count, "size of the call stack: " + std::to_string(GetCallstack(Arm9).size()) + ", expected " + std::to_string(count));
		Done("ARM9, interrupt between the 2 halves of a call");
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
			uint32_t Pc;
			MemoryOperationType Operation;
		};
		uint32_t stack = 0x0B003800 - 12;
		vector<Case> cases = {
			{ "write in the main RAM", Arm9, BreakpointTypeFlags::Write, MemoryType::NdsArm9Memory, 0x02300000, Get(StoreRam), MemoryOperationType::Write },
			{ "read in the main RAM, second half of a value", Arm9, BreakpointTypeFlags::Read, MemoryType::NdsArm9Memory, 0x02300003, Get(LoadRam), MemoryOperationType::Read },
			{ "write in the main RAM (memory type)", Arm9, BreakpointTypeFlags::Write, MemoryType::NdsMainRam, 0x300000, Get(StoreRam), MemoryOperationType::Write },
			{ "write in the DTCM", Arm9, BreakpointTypeFlags::Write, MemoryType::NdsArm9Memory, 0x0B000204, Get(StoreDtcm), MemoryOperationType::Write },
			{ "read in the DTCM (memory type)", Arm9, BreakpointTypeFlags::Read, MemoryType::NdsDtcm, 0x204, Get(LoadDtcm), MemoryOperationType::Read },
			{ "stack in the DTCM", Arm9, BreakpointTypeFlags::Write, MemoryType::NdsArm9Memory, stack, Get(PushDtcm), MemoryOperationType::Write },
			{ "write of the ARM7", Arm7, BreakpointTypeFlags::Write, MemoryType::NdsArm7Memory, 0x02310000, Get(StoreRam7), MemoryOperationType::Write },
			{ "register of the ARM7", Arm7, BreakpointTypeFlags::Write, MemoryType::NdsArm7Memory, 0x04000214, Get(HandleInterrupt7) + 8, MemoryOperationType::Write },
		};

		for(Case& test : cases) {
			RunTo(CreateBreakpoint(test.Cpu, test.Type, test.MemType, test.Address, test.Address));
			ExpectPc(test.Cpu, test.Pc, test.Name);
			MemoryOperationInfo operation = _debugger->GetInstructionProgress(test.Cpu).LastMemOperation;
			Expect(operation.Type == test.Operation, string(test.Name) + ": type of access");
			if(test.MemType == MemoryType::NdsArm9Memory || test.MemType == MemoryType::NdsArm7Memory) {
				Expect((operation.Address & ~3) == (test.Address & ~3), string(test.Name) + ": address " + HexUtilities::ToHex32(operation.Address));
			}
		}
		Done("breakpoints on memory accesses");

		//The value is the number of loops
		uint32_t value = _test.Read32(0x300000) + 5;
		RunTo(CreateBreakpoint(Arm9, BreakpointTypeFlags::Write, MemoryType::NdsArm9Memory, 0x0B000204, 0x0B000204, "value == " + std::to_string(value)));
		ExpectPc(Arm9, Get(StoreDtcm), "value of a write");
		Expect(GetState(Arm9).R[4] == value, "value of R4");
		value += 5;
		RunTo(CreateBreakpoint(Arm9, BreakpointTypeFlags::Execute, MemoryType::NdsArm9Memory, Get(Loop), Get(Loop), "r4 == " + std::to_string(value)));
		ExpectPc(Arm9, Get(Loop), "value of a register");
		Expect(GetState(Arm9).R[4] == value, "value of R4");
		value += 3;
		RunTo(CreateBreakpoint(Arm9, BreakpointTypeFlags::Execute, MemoryType::NdsArm9Memory, Get(StoreRam), Get(StoreRam), "{$0B000204} == " + std::to_string(value)));
		Expect(GetState(Arm9).R[4] == value, "value in the DTCM");
		Done("breakpoints with a condition");
	}

	struct Position
	{
		uint32_t Pc[2];
		uint32_t R[2][16];
		uint32_t Cpsr[2];
		uint64_t Clock;

		bool operator==(const Position& other) const { return memcmp(this, &other, sizeof(Position)) == 0; }
	};

	Position GetPosition()
	{
		Position position = {};
		for(int i = 0; i < 2; i++) {
			CpuType cpu = i ? Arm7 : Arm9;
			NdsCpuState state = GetState(cpu);
			position.Pc[i] = GetPc(cpu);
			memcpy(position.R[i], state.R, sizeof(state.R));
			position.Cpsr[i] = state.CPSR.ToInt32();
		}
		position.Clock = _test.Console->GetCore()->GetClock();
		return position;
	}

	//Checksums of the RAMs
	vector<uint32_t> GetMemory()
	{
		vector<uint32_t> checksums;
		for(MemoryType type : { MemoryType::NdsMainRam, MemoryType::NdsSharedWram, MemoryType::NdsArm7Wram, MemoryType::NdsItcm, MemoryType::NdsDtcm }) {
			ConsoleMemoryInfo memory = _test.Emu.GetMemory(type);
			checksums.push_back(CRC32::GetCRC((uint8_t*)memory.Memory, memory.Size));
		}
		return checksums;
	}

	string ToString(const Position& position)
	{
		return "ARM9 " + HexUtilities::ToHex32(position.Pc[0]) + ", ARM7 " + HexUtilities::ToHex32(position.Pc[1]) + ", clock " + std::to_string(position.Clock);
	}

	void CheckTimeSteps()
	{
		RunTo(Arm9, Get(CallArm));
		uint32_t frame = _test.Emu.GetFrameCount();
		Step(Arm9, 1, StepType::PpuFrame, BreakSource::PpuStep);
		Expect(_test.Emu.GetFrameCount() == frame + 1, "one frame");
		Step(Arm9, 3, StepType::PpuFrame, BreakSource::PpuStep);
		Expect(_test.Emu.GetFrameCount() == frame + 4, "three frames");

		RunTo(Arm9, Get(CallArm));
		uint64_t clock = GetPosition().Clock;
		Step(Arm9, 1, StepType::PpuScanline, BreakSource::PpuStep);
		//The ARM9 sleeps most of the time: it stops when it's needed again
		Expect(GetPosition().Clock >= clock + 2130, "one line");
		Step(Arm9, 192, StepType::SpecificScanline, BreakSource::PpuStep);
		Expect(_test.Console->GetState().Ppu.Scanline == 192, "line 192");
		Expect(_test.Console->GetState().Ppu.Cycle < 30, "start of line 192: " + std::to_string(_test.Console->GetState().Ppu.Cycle));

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
		RunTo(Arm9, Get(CallArm));
		NdsCpuState state = GetState(Arm9);
		state.R[0] = 1000;
		state.CPSR.Carry = !state.CPSR.Carry;
		bool carry = state.CPSR.Carry;
		_debugger->SetCpuState(state, Arm9);
		Expect(GetState(Arm9).R[0] == 1000 && GetState(Arm9).CPSR.Carry == carry && GetPc(Arm9) == Get(CallArm), "registers");
		Step(Arm9, 1, StepType::StepOver);
		Expect(GetState(Arm9).R[0] == 1010, "result with another value");

		//Next instruction: same mode, then ARM to Thumb, and back
		_debugger->SetProgramCounter(Arm9, Get(CallArm));
		ExpectPc(Arm9, Get(CallArm), "next instruction");
		Step(Arm9, 1, StepType::Step);
		ExpectPc(Arm9, Get(ArmFunction), "after the next instruction");
		RunTo(Arm9, Get(AfterCallArm));

		state = GetState(Arm9);
		state.R[0] = 7;
		state.R[14] = Get(AfterCallThumb);
		_debugger->SetCpuState(state, Arm9);
		_debugger->SetProgramCounter(Arm9, Get(ThumbFunction));
		ExpectPc(Arm9, Get(ThumbFunction), "Thumb function");
		Expect(GetState(Arm9).CPSR.Thumb, "Thumb mode");
		Step(Arm9, 1, StepType::Step);
		ExpectPc(Arm9, Get(ThumbFunction) + 2, "step in the Thumb function");
		RunTo(Arm9, Get(AfterCallThumb));
		Expect(GetState(Arm9).R[0] == 27, "result of the Thumb function");

		//Same for the ARM7, while the ARM9 runs
		RunTo(Arm7, Get(StoreRam7));
		state = GetState(Arm7);
		state.R[4] = 0x12345678;
		_debugger->SetCpuState(state, Arm7);
		Step(Arm7, 1, StepType::Step);
		Expect(_test.Read32(0x310000) == 0x12345678, "register of the ARM7");
		Done("changing registers and the next instruction");
	}

	void CheckStates()
	{
		//Both processors run the same instructions after loading a state that was saved in the middle of a frame
		uint32_t stopAddresses[] = { Get(CallArmSub), Get(CallThumbSub), 0x0FFF0018 };
		for(uint32_t address : stopAddresses) {
			RunTo(Arm9, address);
			Position start = GetPosition();
			stringstream saved;
			_test.Emu.GetSaveStateManager()->SaveState(saved);

			auto record = [&]() {
				vector<Position> positions;
				for(int i = 0; i < 60; i++) {
					Step(i % 3 == 2 ? Arm7 : Arm9, 1 + i % 5, StepType::Step);
					positions.push_back(GetPosition());
				}
				for(int i = 0; i < 3; i++) {
					Step(Arm9, 1, StepType::PpuFrame);
					positions.push_back(GetPosition());
				}
				return positions;
			};
			vector<Position> positions = record();
			vector<uint32_t> memory = GetMemory();
			for(int i = 0; i < 2; i++) {
				if(i == 1) {
					//Load it while the console is stopped at the end of a frame, then in the middle of a frame
					RunTo(Arm7, Get(ArmFunction7));
				}
				{
					auto lock = _test.Emu.AcquireLock();
					saved.clear();
					saved.seekg(0);
					Expect(_test.Emu.GetSaveStateManager()->LoadState(saved), "state loaded");
				}
				WaitForBreak();
				Expect(GetPosition() == start, "position after loading the state: " + ToString(GetPosition()) + ", expected " + ToString(start));

				vector<Position> newPositions = record();
				for(size_t j = 0; j < positions.size(); j++) {
					if(!(newPositions[j] == positions[j])) {
						Expect(false, "step " + std::to_string(j) + ": " + ToString(newPositions[j]) + ", expected " + ToString(positions[j]));
						break;
					}
				}
				Expect(GetMemory() == memory, "memory after 3 frames");
			}
		}
		Done("states saved in the middle of a frame");
	}

	void CheckOneWindow()
	{
		//A state that was saved before an instruction of the ARM7 is loaded while only the ARM9's window is open
		RunTo(Arm7, Get(ArmFunction7));
		Position start = GetPosition();
		stringstream saved;
		_test.Emu.Serialize(saved, true);
		Step(Arm9, 2, StepType::PpuFrame);
		Position end = GetPosition();
		vector<uint32_t> memory = GetMemory();

		_test.Emu.GetSettings()->SetDebuggerFlag(DebuggerFlags::NdsArm7DebuggerEnabled, false);
		RunTo(Arm9, Get(CallThumb));
		{
			auto lock = _test.Emu.AcquireLock();
			saved.seekg(0);
			_test.Emu.Deserialize(saved, SaveStateManager::FileFormatVersion, true);
		}
		Expect(GetPosition() == start, "position after loading the state: " + ToString(GetPosition()) + ", expected " + ToString(start));
		Step(Arm9, 2, StepType::PpuFrame);
		Expect(GetPosition() == end, "position after 2 frames: " + ToString(GetPosition()) + ", expected " + ToString(end));
		Expect(GetMemory() == memory, "memory after 2 frames");

		Step(Arm9, 1, StepType::Step);
		Step(Arm9, 1, StepType::PpuFrame);
		_test.Emu.GetSettings()->SetDebuggerFlag(DebuggerFlags::NdsArm7DebuggerEnabled, true);
		Step(Arm9, 1, StepType::PpuFrame);
		RunTo(Arm7, Get(CallThumb7));
		Done("only the ARM9's window");
	}

	void CheckStepBack()
	{
		_test.Emu.GetSettings()->GetPreferences().RewindBufferSize = 300;
		_debugger->Run();
		uint32_t frame = _test.Emu.GetFrameCount();
		WaitFor([&]() { return _test.Emu.GetFrameCount() > frame + 70; });

		for(CpuType cpu : { Arm9, Arm7 }) {
			RunTo(cpu, cpu == Arm9 ? Get(CallThumb) : Get(CallThumb7));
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
		RunTo(Arm9, Get(Loop));
		Step(Arm9, (int)StepBackType::Frame, StepType::StepBack);
		uint32_t newFrame = _test.Emu.GetFrameCount();
		Expect(newFrame + 2 >= frame && newFrame <= frame, "one frame back");
		//Without the processors' windows (e.g. from the trace logger, while nothing is logged)
		_test.Emu.GetSettings()->SetDebuggerFlag(DebuggerFlags::NdsArm9DebuggerEnabled, false);
		_test.Emu.GetSettings()->SetDebuggerFlag(DebuggerFlags::NdsArm7DebuggerEnabled, false);
		Step(Arm9, 2, StepType::PpuFrame);
		uint64_t clock = GetPosition().Clock;
		Step(Arm9, (int)StepBackType::Instruction, StepType::StepBack);
		Expect(GetPosition().Clock < clock && GetPosition().Clock > clock - NdsCore::ClocksPerFrame, "step back from the end of a frame: " + std::to_string(GetPosition().Clock) + ", before " + std::to_string(clock));
		_test.Emu.GetSettings()->SetDebuggerFlag(DebuggerFlags::NdsArm9DebuggerEnabled, true);
		_test.Emu.GetSettings()->SetDebuggerFlag(DebuggerFlags::NdsArm7DebuggerEnabled, true);
		Step(Arm9, 1, StepType::PpuFrame);
		_test.Emu.GetSettings()->GetPreferences().RewindBufferSize = 0;
		Done("step back");
	}

	void CheckViews()
	{
		//Trace logger
		RunTo(Arm9, Get(StoreDtcm));
		unique_ptr<TraceLoggerOptions> options(new TraceLoggerOptions());
		options->Enabled = true;
		strcpy(options->Format, "[Disassembly][EffectiveAddress] [MemoryValue,h] | R4 [R4,h] [Mode]");
		_debugger->GetTraceLogger(Arm9)->SetOptions(*options);
		_debugger->ClearExecutionTrace();
		uint32_t value = GetState(Arm9).R[4];
		RunTo(Arm9, Get(LoadRam));
		vector<TraceRow> rows(20);
		uint32_t rowCount = _debugger->GetExecutionTrace(rows.data(), 0, 20);
		options->Enabled = false;
		_debugger->GetTraceLogger(Arm9)->SetOptions(*options);

		//The last rows are returned first. The values are those of the memory when the rows are read.
		string suffix = " | R4 " + HexUtilities::ToHex(value) + " SYS";
		string number = HexUtilities::ToHex32(value);
		vector<string> expected = {
			"STR R4, [R5, #$04] [$0B000204] = $" + number + suffix,
			"LDR R1, [R5, #$04] [$0B000204] = $" + number + suffix,
			"STMDB SP!, {R0,R4,LR} [$0B0037F4] " + suffix,
			"LDMIA SP!, {R0,R4,LR} [$0B0037F4] " + suffix,
			"STR R4, [R6] [$02300000] = $" + number + suffix,
		};
		Expect(rowCount == expected.size(), "number of rows in the trace: " + std::to_string(rowCount));
		for(size_t i = 0; i < std::min<size_t>(rowCount, expected.size()); i++) {
			string text = rows[rowCount - 1 - i].LogOutput;
			Expect(text == expected[i], "trace: " + text + ", expected " + expected[i]);
		}
		Done("trace logger");

		//Registers
		auto readRegister = [&](MemoryType type, uint32_t addr) {
			return _debugger->GetMemoryDumper()->GetMemoryValue32(type, addr);
		};
		RunTo(Arm9, Get(HandleInterrupt));
		Step(Arm9, 1, StepType::Step);
		string values;
		for(auto [type, addr] : { std::pair<MemoryType, uint32_t>(MemoryType::NdsArm9Memory, 0x04000208), { MemoryType::NdsArm9Memory, 0x04000210 }, { MemoryType::NdsArm9Memory, 0x04000214 }, { MemoryType::NdsArm9Memory, 0x04000130 }, { MemoryType::NdsArm7Memory, 0x04000210 } }) {
			values += HexUtilities::ToHex32(readRegister(type, addr)) + " ";
		}
		Expect(values == "00000001 00000001 00000001 000003FF 00000001 ", "registers (IME, IE, IF, keys, IE of the ARM7): " + values);
		uint32_t status = readRegister(MemoryType::NdsArm9Memory, 0x04000004);
		Expect((status & 0x09) == 0x09 && (status >> 16) == _test.Console->GetCore()->GetScanline(), "DISPSTAT, VCOUNT: " + HexUtilities::ToHex32(status));
		Done("registers");

		//Disassembly, with a label
		_debugger->GetLabelManager()->SetLabel(Get(ArmFunction) & 0x3FFFFF, MemoryType::NdsMainRam, "MyFunction", "");
		vector<CodeLineData> lines(12);
		uint32_t lineCount = _debugger->GetDisassembler()->GetDisassemblyOutput(Arm9, Get(CallArm), lines.data(), 12);
		vector<string> text;
		for(uint32_t i = 0; i < lineCount; i++) {
			if(lines[i].Text[0]) {
				text.push_back(HexUtilities::ToHex32(lines[i].Address) + " " + (char*)lines[i].Text);
			}
		}
		vector<string> expectedText = {
			HexUtilities::ToHex32(Get(CallArm)) + " BL MyFunction",
			HexUtilities::ToHex32(Get(AfterCallArm)) + " MOV R0, #$05",
			HexUtilities::ToHex32(Get(CallThumb)) + " BLX $" + HexUtilities::ToHex32(Get(ThumbFunction)),
			HexUtilities::ToHex32(Get(AfterCallThumb)) + " LDR R3, [PC, #$",
		};
		for(size_t i = 0; i < expectedText.size(); i++) {
			string line = i < text.size() ? text[i] : "";
			Expect(line.compare(0, expectedText[i].size(), expectedText[i]) == 0, "disassembly: " + line + ", expected " + expectedText[i]);
		}

		lineCount = _debugger->GetDisassembler()->GetDisassemblyOutput(Arm9, Get(CallThumbSub), lines.data(), 1);
		Expect(lineCount == 1 && string((char*)lines[0].Text) == "BL $" + HexUtilities::ToHex32(Get(ThumbSubFunction)) && lines[0].OpSize == 4, "disassembly of BL in Thumb mode");
		Expect(_debugger->GetDisassembler()->GetDisassemblyOutput(Arm9, 0x0FFF0018, lines.data(), 1) == 1 && lines[0].Text[0] == 'B', "disassembly of the BIOS");
		//Code that is replaced without the processor (like by a save state) isn't shown any more
		uint32_t offset = Get(AfterCallArm) & 0x3FFFFF;
		uint32_t previous = _test.Read32(offset);
		_test.Write32(offset, 0xE3A000FF);
		RunTo(Arm9, Get(AfterCallArm));
		_debugger->GetDisassembler()->GetDisassemblyOutput(Arm9, Get(AfterCallArm), lines.data(), 1);
		Expect(string((char*)lines[0].Text) == "MOV R0, #$FF", string("disassembly after a change: ") + (char*)lines[0].Text);
		_test.Write32(offset, previous);
		lineCount = _debugger->GetDisassembler()->GetDisassemblyOutput(Arm9, Get(CallArm), lines.data(), 12);
		for(uint32_t i = 0; i < lineCount; i++) {
			Expect(string((char*)lines[i].Text).find("$FF") == string::npos, string("old code in the disassembly: ") + (char*)lines[i].Text);
		}
		_debugger->GetLabelManager()->ClearLabels();
		Done("disassembly");

		//Search in the code: the RAM is many times in the memory map, but each line is only found once
		DisassemblySearch* search = _debugger->GetDisassemblySearch();
		DisassemblySearchOptions searchOptions = {};
		searchOptions.MatchWholeWord = true;
		vector<CodeLineData> results(500);
		for(auto [cpu, label] : { std::pair<CpuType, uint32_t>(Arm9, Get(CallSwi)), { Arm7, Get(CallSwi7) } }) {
			string name = cpu == Arm9 ? "ARM9: " : "ARM7: ";
			int32_t address = search->SearchDisassembly(cpu, "swi", (int32_t)label - 0x40, searchOptions);
			Expect(address == (int32_t)label, "search, " + name + HexUtilities::ToHex32(address) + ", expected " + HexUtilities::ToHex32(label));

			uint32_t count = search->FindOccurrences(cpu, "swi", searchOptions, results.data(), (uint32_t)results.size());
			std::set<std::pair<MemoryType, int32_t>> found;
			for(uint32_t i = 0; i < count; i++) {
				found.insert({ results[i].AbsoluteAddress.Type, results[i].AbsoluteAddress.Address });
			}
			bool hasLabel = std::any_of(results.begin(), results.begin() + count, [&](CodeLineData& data) { return data.Address == (int32_t)label; });
			Expect(count > 0 && found.size() == count && hasLabel, "find occurrences, " + name + std::to_string(count) + ", " + std::to_string(found.size()));

			address = search->SearchDisassembly(cpu, "nowhere", (int32_t)label, searchOptions);
			Expect(address == -1, "search of a text that is nowhere, " + name + HexUtilities::ToHex32(address));
		}
		Done("search in the disassembly");
	}

	void CheckScripts()
	{
		//The script's window doesn't open the debugger's ones: the processors' instructions are only given to the script
		_test.Emu.GetSettings()->SetDebuggerFlag(DebuggerFlags::NdsArm9DebuggerEnabled, false);
		_test.Emu.GetSettings()->SetDebuggerFlag(DebuggerFlags::NdsArm7DebuggerEnabled, false);

		string script = R"(
			local loops9, loops7, writes, reads = 0, 0, 0, 0
			local loop9 = emu.read32(0x02300100, emu.memType.ndsArm9Memory)
			local loop7 = emu.read32(0x02310100 + 4 * 1, emu.memType.ndsArm7Memory)
			emu.addMemoryCallback(function() loops9 = loops9 + 1 end, emu.callbackType.exec, loop9, loop9, emu.cpuType.ndsArm9, emu.memType.ndsArm9Memory)
			emu.addMemoryCallback(function() loops7 = loops7 + 1 end, emu.callbackType.exec, loop7, loop7, emu.cpuType.ndsArm7, emu.memType.ndsArm7Memory)
			emu.addMemoryCallback(function(address, value) writes = writes + 1 end, emu.callbackType.write, 0x300000, 0x300000, emu.cpuType.ndsArm9, emu.memType.ndsMainRam)
			emu.addMemoryCallback(function(address, value) reads = reads + 1 end, emu.callbackType.read, 0x0B000204, 0x0B000204, emu.cpuType.ndsArm9, emu.memType.ndsArm9Memory)

			local frames = 0
			emu.addEventCallback(function()
				frames = frames + 1
				if frames == 2 then
					loops9, loops7, writes, reads = 0, 0, 0, 0
				elseif frames == 12 then
					local state = emu.getState()
					emu.log(string.format("RESULT %d %d %d %d %08X %08X", loops9, loops7, writes, reads, state["arm9.r5"], state["arm7.r5"]) .. " " .. tostring(state["arm9.cpsr.thumb"]))
				end
			end, emu.eventType.endFrame)
		)";

		int id = _debugger->GetScriptManager()->LoadScript("test.lua", "", script, -1);
		string log;
		_debugger->Run();
		WaitFor([&]() {
			log = _debugger->GetScriptManager()->GetScriptLog(id);
			return log.find("RESULT") != string::npos || log.find("rror") != string::npos;
		});
		_debugger->GetScriptManager()->RemoveScript(id);
		Expect(log.find("RESULT 10 10 10 10 0B000200 02310000 false") != string::npos, "script: " + log);
		_test.Emu.GetSettings()->SetDebuggerFlag(DebuggerFlags::NdsArm9DebuggerEnabled, true);
		_test.Emu.GetSettings()->SetDebuggerFlag(DebuggerFlags::NdsArm7DebuggerEnabled, true);
		Done("Lua script");
	}

public:
	DebuggerChecker(std::function<void(string, bool)> check) : _check(check), _test(true, true) {}

	void Run(fs::path program)
	{
		if(!_test.Load(program, true)) {
			_check("debug.nds", false);
			return;
		}
		_debugger = _test.InitDebugger();
		WaitFor([&]() { return _test.Emu.GetFrameCount() > 10; });

		CheckSteps();
		CheckInterruptedCalls();
		CheckMemoryBreakpoints();
		CheckTimeSteps();
		CheckChanges();
		CheckStates();
		CheckOneWindow();
		CheckStepBack();
		CheckViews();
		CheckScripts();

		_debugger->Run();
		_test.Emu.StopDebugger();
		uint32_t frame = _test.Emu.GetFrameCount();
		Expect(WaitFor([&]() { return _test.Emu.GetFrameCount() > frame + 5; }), "the game runs after closing the debugger");
		Done("closed");
		_test.Emu.Stop(false);
	}
};
