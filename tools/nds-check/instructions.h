//Runs random instructions, one by one, on the engine's processors, and compares what they do with what the debugger expects
//(NdsDisUtils): the addresses that they read and write, the stored values, and the jumps.

#pragma once
#include <functional>
#include <random>
#include "MelonDS/Interface/NdsCore.h"
#include "NDS/Debugger/NdsDisUtils.h"
#include "Debugger/DisassemblyInfo.h"
#include "Shared/EmuSettings.h"
#include "Shared/MemoryType.h"

class InstructionChecker final : public INdsCoreHost
{
private:
	struct Access
	{
		uint32_t Address;
		uint8_t Size;
		bool IsWrite;
		uint32_t Value; //Only for writes

		bool operator<(const Access& other) const { return std::tie(Address, IsWrite) < std::tie(other.Address, other.IsWrite); }
	};

	//A part of the main RAM that the program doesn't use
	static constexpr uint32_t DataStart = 0x02100000;
	static constexpr uint32_t DataEnd = 0x02180000;
	static constexpr uint32_t CodeAddress = 0x02180000;

	unique_ptr<NdsCore> _core;
	uint8_t* _ram = nullptr;
	std::mt19937 _random;

	NdsCpuId _cpu = NdsCpuId::Arm9;
	bool _thumb = false;
	bool _running = false;
	uint32_t _count = 0;
	uint32_t _target = 0;

	uint32_t _opCode = 0;
	uint32_t _address = 0;
	uint32_t _regs[16] = {};
	bool _checkValues = false;
	vector<Access> _expected;
	vector<Access> _accesses;

	uint32_t Random(uint32_t max) { return _random() % max; }

	CpuType GetCpuType() { return _cpu == NdsCpuId::Arm9 ? CpuType::NdsArm9 : CpuType::NdsArm7; }
	uint8_t GetFlags() { return _thumb ? NdsDisUtils::ThumbFlag : 0; }

	string GetDisassembly(uint32_t opCode)
	{
		return Disassemble(opCode, _thumb, _address, GetCpuType());
	}

	void AddFailure(string reason)
	{
		Failures++;
		if(Failures <= 20) {
			std::cout << "  " << (_cpu == NdsCpuId::Arm9 ? "ARM9 " : "ARM7 ") << HexUtilities::ToHex32(_opCode) << " " << GetDisassembly(_opCode) << ": " << reason << "\n";
		}
	}

	//Some instructions can't be tested like this: they stop the processor, change the memory, or are never used by programs
	bool CanTest(uint32_t opCode, const string& text)
	{
		for(const char* name : { "UNDEFINED", "BKPT", "MCR", "MRC", "MCRR", "MRRC", "CDP", "LDC", "STC", "BLX LR +", "BL LR +" }) {
			if(text.compare(0, strlen(name), name) == 0) {
				return false;
			}
		}
		if(_thumb) {
			return true;
		}

		uint8_t rn = (opCode >> 16) & 0x0F;
		uint8_t rd = (opCode >> 12) & 0x0F;
		uint8_t rs = (opCode >> 8) & 0x0F;
		uint8_t rm = opCode & 0x0F;
		bool isTransfer = (opCode & 0x0C000000) == 0x04000000 || (opCode & 0x0E000000) == 0x08000000;
		if(isTransfer) {
			bool writeBack = !(opCode & (1 << 24)) || (opCode & (1 << 21));
			bool isByte = !(opCode & 0x08000000) && (opCode & (1 << 22));
			//R15 or the loaded register as the base, bytes loaded in R15
			return (!writeBack || (rn != 15 && ((opCode & 0x08000000) || rn != rd))) && !(isByte && rd == 15);
		} else if((opCode & 0x0E000090) == 0x90) {
			bool writeBack = !(opCode & (1 << 24)) || (opCode & (1 << 21));
			bool isPair = !(opCode & (1 << 20)) && (opCode & 0xD0) == 0xD0;
			if(isPair && ((rd & 1) || rd == 14)) {
				return false;
			}
			return rd != 15 && rm != 15 && rs != 15 && rn != 15 && !(writeBack && (rn == rd || (isPair && rn == rd + 1)));
		} else if((opCode & 0x0D900000) == 0x01000000 && text.compare(0, 2, "BX") != 0 && text.compare(0, 3, "BLX") != 0) {
			//MRS, MSR, CLZ, QADD, SMUL...
			return !(opCode & (1 << 25)) && rd != 15 && rn != 15 && rs != 15 && rm != 15;
		}
		return true;
	}

	void StartInstruction()
	{
		while(true) {
			_opCode = _random();
			if(_thumb) {
				if((_opCode & 0xF800) != 0xF000) {
					_opCode &= 0xFFFF;
				}
			} else if(Random(4) != 0) {
				//Mostly without condition
				_opCode = (_opCode & 0x0FFFFFFF) | 0xE0000000;
			}
			_address = CodeAddress + (Random(0x100) << (_thumb ? 1 : 2));

			if(!CanTest(_opCode, GetDisassembly(_opCode))) {
				continue;
			}

			for(int i = 0; i < 15; i++) {
				//Addresses, or small numbers (offsets)
				_regs[i] = Random(3) != 0 ? DataStart + 0x1000 + Random(DataEnd - DataStart - 0x2000) : Random(0x100);
			}
			_regs[15] = _address;
			uint32_t cpsr = (_random() & 0xF0000000) | 0xDF | (_thumb ? 0x20 : 0);

			_expected.clear();
			NdsMemoryAccess access;
			if(NdsDisUtils::GetMemoryAccess(_opCode, GetFlags(), _address, _regs, cpsr, true, access)) {
				if(access.Address < DataStart || access.Address >= DataEnd || access.Address + access.Size * access.Count > DataEnd) {
					continue;
				}

				uint16_t registers = access.Registers;
				for(int i = 0; i < access.Count; i++) {
					int reg = 0;
					while(!(registers & (1 << reg))) {
						reg++;
					}
					registers &= ~(1 << reg);

					uint32_t value = reg == 15 ? _address + access.PcOffset : _regs[reg];
					value &= access.Size == 4 ? 0xFFFFFFFF : access.Size == 2 ? 0xFFFF :
																									0xFF;
					uint32_t addr = access.Address + i * access.Size;
					if(access.IsRead) {
						_expected.push_back({ addr, access.Size, false, 0 });
					}
					if(access.IsWrite) {
						_expected.push_back({ addr, access.Size, true, value });
					}
				}
				std::sort(_expected.begin(), _expected.end());

				//STM: the value that is stored for the base register depends on the processor
				bool isStm = _thumb ? (_opCode & 0xF800) == 0xC000 : (_opCode & 0x0E100000) == 0x08000000;
				uint8_t base = _thumb ? (_opCode >> 8) & 0x07 : (_opCode >> 16) & 0x0F;
				_checkValues = !isStm || !(access.Registers & (1 << base));
			}

			NdsRegisters regs = {};
			memcpy(regs.R, _regs, sizeof(regs.R));
			regs.Cpsr = cpsr;

			memcpy(_ram + (_address & 0x3FFFFF), &_opCode, _thumb && (_opCode & 0xF800) != 0xF000 ? 2 : 4);
			_core->SetRegisters(_cpu, regs);
			_core->SetProgramCounter(_cpu, _address, _thumb); //Reads the instruction from the memory
			break;
		}

		_accesses.clear();
		_running = true;
	}

	void CheckInstruction(const NdsInstruction& next)
	{
		_count++;

		std::sort(_accesses.begin(), _accesses.end());
		bool ok = _accesses.size() == _expected.size();
		for(size_t i = 0; ok && i < _expected.size(); i++) {
			const Access& actual = _accesses[i];
			const Access& expected = _expected[i];
			ok = actual.Address == expected.Address && actual.Size == expected.Size && actual.IsWrite == expected.IsWrite;
			ok &= !expected.IsWrite || !_checkValues || actual.Value == expected.Value;
		}
		if(!ok) {
			auto toString = [](const vector<Access>& list) {
				string out;
				for(const Access& access : list) {
					out += string(access.IsWrite ? " W" : " R") + std::to_string(access.Size) + ":" + HexUtilities::ToHex32(access.Address) + (access.IsWrite ? "=" + HexUtilities::ToHex32(access.Value) : "");
				}
				return out.empty() ? " none" : out;
			};
			AddFailure("memory" + toString(_accesses) + ", expected" + toString(_expected));
		}

		uint8_t flags = GetFlags();
		uint32_t nextAddress = _address + NdsDisUtils::GetOpSize(_opCode, flags);
		bool isCall = NdsDisUtils::IsJumpToSub(_opCode, flags);
		bool isUnconditional = NdsDisUtils::IsUnconditionalJump(_opCode, flags);
		bool isConditional = NdsDisUtils::IsConditionalJump(_opCode, flags);
		if(next.Address != nextAddress && !isCall && !isUnconditional && !isConditional) {
			AddFailure("jump to " + HexUtilities::ToHex32(next.Address));
		} else if((int)isCall + (int)isUnconditional + (int)isConditional > 1) {
			AddFailure("several types of jump");
		}

		string text = GetDisassembly(_opCode);
		bool isIndirect = NdsDisUtils::IsIndirectJump(_opCode, flags) || text.compare(0, 3, "SWI") == 0 || text.compare(0, 5, "BLX R") == 0 || text.compare(0, 6, "BLX LR") == 0 || text.compare(0, 6, "BLX SP") == 0 || text.compare(0, 6, "BLX PC") == 0;
		if((next.Address != nextAddress || isUnconditional) && !isIndirect) {
			//The target is part of the instruction
			if(text.find("$" + HexUtilities::ToHex32(next.Address)) == string::npos) {
				AddFailure("jump to " + HexUtilities::ToHex32(next.Address));
			}
		}
	}

public:
	uint32_t Failures = 0;

	static string Disassemble(uint32_t opCode, bool thumb, uint32_t address, CpuType cpuType)
	{
		static EmuSettings settings(nullptr);

		DisassemblyInfo info;
		uint8_t flags = thumb ? NdsDisUtils::ThumbFlag : 0;
		info._cpuType = cpuType;
		info._flags = flags;
		info._opSize = NdsDisUtils::GetOpSize(opCode, flags);
		info._initialized = true;
		memcpy(info._byteCode, &opCode, sizeof(opCode));

		string out;
		NdsDisUtils::GetDisassembly(info, out, address, nullptr, &settings);
		return out;
	}

	bool Init(const vector<char>& rom)
	{
		_core = NdsCore::Create(this, (const uint8_t*)rom.data(), (uint32_t)rom.size(), {}, {});
		if(!_core) {
			return false;
		}
		uint32_t size;
		_ram = _core->GetMemory(NdsMemoryId::MainRam, size);
		_core->SetHooks(true, true, true);

		//The memory contains addresses, for the instructions that load R15
		for(uint32_t addr = DataStart; addr < DataEnd; addr += 4) {
			uint32_t value = CodeAddress + 0x1000 + (addr & 0xFFC);
			memcpy(_ram + (addr & 0x3FFFFF), &value, sizeof(value));
		}
		return true;
	}

	//Returns the number of failures
	uint32_t Run(NdsCpuId cpu, bool thumb, uint32_t count)
	{
		Failures = 0;
		_cpu = cpu;
		_thumb = thumb;
		_count = 0;
		_target = count;
		_running = false;
		for(int frame = 0; frame < 1000 && _count < _target;) {
			frame += _core->RunFrame() ? 1 : 0;
		}
		return _count < _target ? Failures + 1 : Failures;
	}

	void ProcessInstruction(NdsCpuId cpu, const NdsInstruction& instruction) override
	{
		if(cpu != _cpu) {
			return;
		}
		if(_running) {
			if(_thumb && NdsDisUtils::IsLongBranch(_opCode, NdsDisUtils::ThumbFlag) && instruction.Address == _address + 2) {
				//The debugger ignores the second half of BL and BLX
				return;
			}
			CheckInstruction(instruction);
		}
		if(_count < _target) {
			StartInstruction();
		} else {
			_running = false;
		}
	}

	void ProcessInterrupt(NdsCpuId cpu, uint32_t returnAddress, uint32_t address) override {}

	void ProcessRead(NdsCpuId cpu, uint32_t addr, uint32_t& value, uint8_t size, bool isDma) override
	{
		if(cpu == _cpu && !isDma && _running) {
			_accesses.push_back({ addr, size, false, 0 });
		}
	}

	void ProcessWrite(NdsCpuId cpu, uint32_t addr, uint32_t& value, uint8_t size, bool isDma) override
	{
		if(cpu == _cpu && !isDma && _running) {
			_accesses.push_back({ addr, size, true, value });
		}
	}

	void ProcessLogMessage(const char* message) override {}
};
