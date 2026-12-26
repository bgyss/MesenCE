#include "pch.h"
#include "NDS/Debugger/NdsDisUtils.h"
#include "GBA/Debugger/GbaCodeDataLogger.h"
#include "Debugger/DisassemblyInfo.h"
#include "Debugger/LabelManager.h"
#include "Shared/CpuType.h"
#include "Shared/EmuSettings.h"
#include "Utilities/FastString.h"
#include "Utilities/HexUtilities.h"

static_assert(NdsDisUtils::ThumbFlag == GbaCdlFlags::Thumb);

static constexpr uint32_t RotateRight(uint32_t value, uint32_t shift)
{
	return shift ? ((value >> shift) | (value << (32 - shift))) : value;
}

//Value of the "immediate" operand of the data processing instructions
static constexpr uint32_t GetArmImmediate(uint32_t opCode)
{
	return RotateRight(opCode & 0xFF, ((opCode >> 8) & 0x0F) * 2);
}

static constexpr bool IsArmMultiplyOrExtraTransfer(uint32_t opCode)
{
	return (opCode & 0x0E000090) == 0x00000090;
}

static constexpr bool IsUndefinedExtraTransfer(uint32_t opCode)
{
	//Post-index with the W bit
	return (opCode & 0x01200000) == 0x00200000;
}

//MRS, MSR, BX, CLZ, QADD, SMULxy, etc. use the place of TST, TEQ, CMP and CMN without the S bit
static constexpr bool IsArmMiscellaneous(uint32_t opCode)
{
	return (opCode & 0x0D900000) == 0x01000000 && !IsArmMultiplyOrExtraTransfer(opCode);
}

static constexpr bool IsArmDataProcessing(uint32_t opCode)
{
	return (opCode & 0x0C000000) == 0 && !IsArmMultiplyOrExtraTransfer(opCode) && !IsArmMiscellaneous(opCode);
}

static constexpr bool IsArmBranchExchange(uint32_t opCode)
{
	//BX and BLX
	return (opCode & 0x0FFFFFD0) == 0x012FFF10;
}

static constexpr bool IsArmTest(uint32_t opCode)
{
	//TST, TEQ, CMP, CMN: no destination register
	return (opCode & 0x01800000) == 0x01000000;
}

static int32_t GetThumbLongBranchOffset(uint32_t opCode)
{
	int32_t high = (int32_t)(opCode << 21) >> 9;
	int32_t low = (int32_t)((opCode >> 16) & 0x7FF) << 1;
	return high + low + 4;
}

static void WriteReg(FastString& str, uint8_t reg)
{
	switch(reg) {
		case 13: str.Write("SP"); break;
		case 14: str.Write("LR"); break;
		case 15: str.Write("PC"); break;
		default: str.WriteAll('R', std::to_string(reg)); break;
	}
}

static void WriteRegs(FastString& str, std::initializer_list<uint32_t> regs)
{
	bool first = true;
	for(uint32_t reg : regs) {
		if(!first) {
			str.Write(", ");
		}
		WriteReg(str, reg & 0x0F);
		first = false;
	}
}

static void WriteRegList(FastString& str, uint16_t registers)
{
	str.Write('{');
	bool first = true;
	for(int i = 0; i < 16; i++) {
		if(!(registers & (1 << i))) {
			continue;
		}

		int last = i;
		while(last < 12 && (registers & (1 << (last + 1)))) {
			//SP, LR and PC are always written separately
			last++;
		}

		if(!first) {
			str.Write(',');
		}
		WriteReg(str, i);
		if(last > i) {
			str.Write(last == i + 1 ? ',' : '-');
			WriteReg(str, last);
		}
		first = false;
		i = last;
	}
	str.Write('}');
}

static void WriteImmediate(FastString& str, uint32_t value)
{
	str.WriteAll("#$", HexUtilities::ToHex(value));
}

static void WriteCond(FastString& str, uint32_t opCode)
{
	static constexpr const char* conditions[16] = { "EQ", "NE", "CS", "CC", "MI", "PL", "VS", "VC", "HI", "LS", "GE", "LT", "GT", "LE", "", "NV" };
	str.Write(conditions[opCode >> 28]);
}

static void WriteAddress(FastString& str, uint32_t addr, bool isArm9, LabelManager* labelManager)
{
	AddressInfo relAddr = { (int32_t)addr, isArm9 ? MemoryType::NdsArm9Memory : MemoryType::NdsArm7Memory };
	string label = labelManager ? labelManager->GetLabel(relAddr) : "";
	if(label.empty()) {
		str.WriteAll('$', HexUtilities::ToHex32(addr));
	} else {
		str.Write(label, true);
	}
}

//Second operand of the data processing instructions, and offset of the loads and stores
static void WriteShiftedReg(FastString& str, uint32_t opCode)
{
	static constexpr const char* shifts[4] = { "LSL", "LSR", "ASR", "ROR" };

	WriteReg(str, opCode & 0x0F);
	uint8_t type = (opCode >> 5) & 0x03;
	uint8_t amount = (opCode >> 7) & 0x1F;
	if(opCode & 0x10) {
		str.WriteAll(", ", shifts[type], ' ');
		WriteReg(str, (opCode >> 8) & 0x0F);
	} else if(amount) {
		str.WriteAll(", ", shifts[type], " #", std::to_string(amount));
	} else if(type == 3) {
		str.Write(", RRX");
	} else if(type != 0) {
		str.WriteAll(", ", shifts[type], " #32");
	}
}

//Address of the loads and stores: [Rn, offset], [Rn, offset]! or [Rn], offset
static void WriteArmAddress(FastString& str, uint32_t opCode, bool isImmediate, uint32_t immediate)
{
	bool preIndex = (opCode & (1 << 24)) != 0;
	bool up = (opCode & (1 << 23)) != 0;
	bool writeBack = (opCode & (1 << 21)) != 0;
	uint8_t rn = (opCode >> 16) & 0x0F;

	str.Write('[');
	WriteReg(str, rn);
	if(isImmediate && immediate == 0 && up && preIndex && !writeBack) {
		str.Write(']');
		return;
	}

	str.Write(preIndex ? ", " : "], ");
	if(!up) {
		str.Write('-');
	}
	if(isImmediate) {
		WriteImmediate(str, immediate);
	} else {
		WriteShiftedReg(str, opCode);
	}
	if(preIndex) {
		str.Write(writeBack ? "]!" : "]");
	}
}

void NdsDisUtils::GetDisassembly(DisassemblyInfo& info, string& out, uint32_t memoryAddr, LabelManager* labelManager, EmuSettings* settings)
{
	FastString str(settings->GetDebugConfig().UseLowerCaseDisassembly);

	uint8_t* byteCode = info.GetByteCode();
	uint32_t opCode = byteCode[0] | (byteCode[1] << 8);
	if(info.GetOpSize() == 4) {
		opCode |= (byteCode[2] << 16) | (byteCode[3] << 24);
	}

	bool isArm9 = info.GetCpuType() == CpuType::NdsArm9;
	if(IsThumbMode(info.GetFlags())) {
		ThumbDisassemble(str, opCode, memoryAddr, isArm9, labelManager);
	} else {
		ArmDisassemble(str, opCode, memoryAddr, isArm9, labelManager);
	}
	out += str.ToString();
}

void NdsDisUtils::ArmDisassemble(FastString& str, uint32_t opCode, uint32_t memoryAddr, bool isArm9, LabelManager* labelManager)
{
	uint8_t rn = (opCode >> 16) & 0x0F;
	uint8_t rd = (opCode >> 12) & 0x0F;
	uint8_t rs = (opCode >> 8) & 0x0F;
	uint8_t rm = opCode & 0x0F;
	uint32_t pc = memoryAddr + 8;

	auto write = [&](const char* name, const char* suffix = "") {
		str.Write(name);
		WriteCond(str, opCode);
		str.Write(suffix);
		str.Write(' ');
	};

	auto writeUndefined = [&]() {
		str.Write("UNDEFINED ");
		WriteImmediate(str, opCode);
	};

	if((opCode >> 28) == 0x0F) {
		//ARMv5: other instructions, without condition. Never run by an ARMv4.
		if(isArm9 && (opCode & 0x0E000000) == 0x0A000000) {
			int32_t offset = ((int32_t)(opCode << 8) >> 6) + ((opCode >> 23) & 0x02);
			str.Write("BLX ");
			WriteAddress(str, pc + offset, isArm9, labelManager);
		} else if(isArm9 && (opCode & 0x0D70F000) == 0x0550F000) {
			str.Write("PLD ");
			WriteArmAddress(str, opCode, (opCode & (1 << 25)) == 0, opCode & 0xFFF);
		} else {
			writeUndefined();
		}
		return;
	}

	if(IsArmMultiplyOrExtraTransfer(opCode)) {
		uint8_t type = (opCode >> 5) & 0x03;
		bool setFlags = (opCode & (1 << 20)) != 0;

		if(type == 0) {
			if((opCode & 0x0FC00000) == 0) {
				bool accumulate = (opCode & (1 << 21)) != 0;
				write(accumulate ? "MLA" : "MUL", setFlags ? "S" : "");
				WriteRegs(str, { rn, rm, rs });
				if(accumulate) {
					str.Write(", ");
					WriteReg(str, rd);
				}
			} else if((opCode & 0x0F800000) == 0x00800000) {
				static constexpr const char* names[4] = { "UMULL", "UMLAL", "SMULL", "SMLAL" };
				write(names[(opCode >> 21) & 0x03], setFlags ? "S" : "");
				WriteRegs(str, { rd, rn, rm, rs });
			} else if((opCode & 0x0FB00F00) == 0x01000000) {
				write("SWP", (opCode & (1 << 22)) ? "B" : "");
				WriteRegs(str, { rd, rm });
				str.Write(", [");
				WriteReg(str, rn);
				str.Write(']');
			} else {
				writeUndefined();
			}
		} else {
			bool load = (opCode & (1 << 20)) != 0;
			bool isPair = !load && type != 1;
			if(IsUndefinedExtraTransfer(opCode) || (isPair && !isArm9)) {
				writeUndefined();
				return;
			}

			if(isPair) {
				write(type == 2 ? "LDR" : "STR", "D");
			} else {
				static constexpr const char* sizes[4] = { "", "H", "SB", "SH" };
				write(load ? "LDR" : "STR", sizes[type]);
			}

			WriteReg(str, rd);
			str.Write(", ");
			//The offset is never shifted
			bool isImmediate = (opCode & (1 << 22)) != 0;
			WriteArmAddress(str, isImmediate ? opCode : (opCode & ~0xFF0), isImmediate, ((opCode >> 4) & 0xF0) | rm);
		}
	} else if(IsArmMiscellaneous(opCode)) {
		bool isSpsr = (opCode & (1 << 22)) != 0;
		uint8_t op = (opCode >> 21) & 0x03;

		if((opCode & 0x0FBF0FFF) == 0x010F0000) {
			write("MRS");
			WriteReg(str, rd);
			str.Write(isSpsr ? ", SPSR" : ", CPSR");
		} else if((opCode & 0x0DB0F000) == 0x0120F000 && ((opCode & (1 << 25)) || (opCode & 0xFF0) == 0)) {
			write("MSR");
			str.Write(isSpsr ? "SPSR_" : "CPSR_");
			static constexpr const char* fields[4] = { "C", "X", "S", "F" };
			for(int i = 3; i >= 0; i--) {
				if(rn & (1 << i)) {
					str.Write(fields[i]);
				}
			}
			str.Write(", ");
			if(opCode & (1 << 25)) {
				WriteImmediate(str, GetArmImmediate(opCode));
			} else {
				WriteReg(str, rm);
			}
		} else if(IsArmBranchExchange(opCode) && (isArm9 || !(opCode & 0x20))) {
			write((opCode & 0x20) ? "BLX" : "BX");
			WriteReg(str, rm);
		} else if(!isArm9 || (opCode & (1 << 25))) {
			writeUndefined();
		} else if((opCode & 0x0FFF0FF0) == 0x016F0F10) {
			write("CLZ");
			WriteRegs(str, { rd, rm });
		} else if((opCode & 0x0F900FF0) == 0x01000050) {
			static constexpr const char* names[4] = { "QADD", "QSUB", "QDADD", "QDSUB" };
			write(names[op]);
			WriteRegs(str, { rd, rm, rn });
		} else if((opCode & 0x0FF000F0) == 0x01200070) {
			str.Write("BKPT ");
			WriteImmediate(str, ((opCode >> 4) & 0xFFF0) | rm);
		} else if((opCode & 0x0F900090) == 0x01000080) {
			//Multiplications of the lower (B) or upper (T) 16 bits of the registers
			const char* x = (opCode & 0x20) ? "T" : "B";
			const char* y = (opCode & 0x40) ? "T" : "B";
			switch(op) {
				case 0: str.WriteAll("SMLA", x, y); break;
				case 1: str.WriteAll((opCode & 0x20) ? "SMULW" : "SMLAW", y); break;
				case 2: str.WriteAll("SMLAL", x, y); break;
				case 3: str.WriteAll("SMUL", x, y); break;
			}
			write("");

			if(op == 2) {
				WriteRegs(str, { rd, rn, rm, rs });
			} else if(op == 0 || (op == 1 && !(opCode & 0x20))) {
				WriteRegs(str, { rn, rm, rs, rd });
			} else {
				WriteRegs(str, { rn, rm, rs });
			}
		} else {
			writeUndefined();
		}
	} else {
		switch((opCode >> 25) & 0x07) {
			case 0:
			case 1: {
				static constexpr const char* names[16] = { "AND", "EOR", "SUB", "RSB", "ADD", "ADC", "SBC", "RSC", "TST", "TEQ", "CMP", "CMN", "ORR", "MOV", "BIC", "MVN" };
				uint8_t op = (opCode >> 21) & 0x0F;
				bool isTest = IsArmTest(opCode);
				write(names[op], (opCode & (1 << 20)) && !isTest ? "S" : "");
				if(isTest) {
					WriteReg(str, rn);
				} else if(op == 13 || op == 15) {
					WriteReg(str, rd);
				} else {
					WriteRegs(str, { rd, rn });
				}
				str.Write(", ");
				if(opCode & (1 << 25)) {
					WriteImmediate(str, GetArmImmediate(opCode));
				} else {
					WriteShiftedReg(str, opCode);
				}
				break;
			}

			case 3:
				if(opCode & 0x10) {
					writeUndefined();
					break;
				}
				[[fallthrough]];

			case 2: {
				bool load = (opCode & (1 << 20)) != 0;
				bool byte = (opCode & (1 << 22)) != 0;
				//Post-index with the W bit: uses the rights of the user mode
				bool user = (opCode & 0x01200000) == 0x00200000;
				write(load ? "LDR" : "STR", byte ? (user ? "BT" : "B") : (user ? "T" : ""));
				WriteReg(str, rd);
				str.Write(", ");
				WriteArmAddress(str, opCode, (opCode & (1 << 25)) == 0, opCode & 0xFFF);
				break;
			}

			case 4: {
				static constexpr const char* modes[4] = { "DA", "IA", "DB", "IB" };
				write((opCode & (1 << 20)) ? "LDM" : "STM", modes[(opCode >> 23) & 0x03]);
				WriteReg(str, rn);
				str.Write((opCode & (1 << 21)) ? "!, " : ", ");
				WriteRegList(str, (uint16_t)opCode);
				if(opCode & (1 << 22)) {
					str.Write('^');
				}
				break;
			}

			case 5: {
				write((opCode & (1 << 24)) ? "BL" : "B");
				WriteAddress(str, pc + ((int32_t)(opCode << 8) >> 6), isArm9, labelManager);
				break;
			}

			case 6: {
				bool load = (opCode & (1 << 20)) != 0;
				if(!isArm9) {
					writeUndefined();
				} else if((opCode & 0x0FE00000) == 0x0C400000) {
					write(load ? "MRRC" : "MCRR");
					str.WriteAll('P', std::to_string(rs), ", ");
					WriteImmediate(str, (opCode >> 4) & 0x0F);
					str.Write(", ");
					WriteRegs(str, { rd, rn });
					str.WriteAll(", C", std::to_string(rm));
				} else {
					write(load ? "LDC" : "STC", (opCode & (1 << 22)) ? "L" : "");
					str.WriteAll('P', std::to_string(rs), ", C", std::to_string(rd), ", ");
					WriteArmAddress(str, opCode, true, (opCode & 0xFF) << 2);
				}
				break;
			}

			case 7: {
				uint8_t op2 = (opCode >> 5) & 0x07;
				if(opCode & (1 << 24)) {
					write("SWI");
					WriteImmediate(str, opCode & 0xFFFFFF);
				} else if(opCode & 0x10) {
					write((opCode & (1 << 20)) ? "MRC" : "MCR");
					str.WriteAll('P', std::to_string(rs), ", ");
					WriteImmediate(str, (opCode >> 21) & 0x07);
					str.Write(", ");
					WriteReg(str, rd);
					str.WriteAll(", C", std::to_string(rn), ", C", std::to_string(rm), ", ");
					WriteImmediate(str, op2);
				} else {
					write("CDP");
					str.WriteAll('P', std::to_string(rs), ", ");
					WriteImmediate(str, (opCode >> 20) & 0x0F);
					str.WriteAll(", C", std::to_string(rd), ", C", std::to_string(rn), ", C", std::to_string(rm), ", ");
					WriteImmediate(str, op2);
				}
				break;
			}
		}
	}
}

void NdsDisUtils::ThumbDisassemble(FastString& str, uint32_t opCode, uint32_t memoryAddr, bool isArm9, LabelManager* labelManager)
{
	uint8_t rd = opCode & 0x07;
	uint8_t rs = (opCode >> 3) & 0x07;
	uint8_t rn = (opCode >> 6) & 0x07;
	uint8_t rdHigh = (opCode >> 8) & 0x07;
	uint8_t offset5 = (opCode >> 6) & 0x1F;
	uint8_t value8 = opCode & 0xFF;
	uint32_t pc = memoryAddr + 4;

	auto writeUndefined = [&]() {
		str.Write("UNDEFINED ");
		WriteImmediate(str, opCode & 0xFFFF);
	};

	auto writeTransfer = [&](const char* name, uint32_t reg, uint32_t base, uint32_t offset) {
		str.WriteAll(name, ' ');
		WriteReg(str, reg);
		str.Write(", [");
		WriteReg(str, base);
		if(offset) {
			str.Write(", ");
			WriteImmediate(str, offset);
		}
		str.Write(']');
	};

	switch((opCode >> 12) & 0x0F) {
		case 0x0:
		case 0x1:
			if((opCode & 0x1800) == 0x1800) {
				str.Write((opCode & 0x0200) ? "SUB " : "ADD ");
				WriteRegs(str, { rd, rs });
				str.Write(", ");
				if(opCode & 0x0400) {
					WriteImmediate(str, rn);
				} else {
					WriteReg(str, rn);
				}
			} else if((opCode & 0x1FC0) == 0) {
				str.Write("MOV ");
				WriteRegs(str, { rd, rs });
			} else {
				static constexpr const char* names[3] = { "LSL ", "LSR ", "ASR " };
				str.Write(names[(opCode >> 11) & 0x03]);
				WriteRegs(str, { rd, rs });
				str.WriteAll(", #", std::to_string(offset5 ? offset5 : 32));
			}
			break;

		case 0x2:
		case 0x3: {
			static constexpr const char* names[4] = { "MOV ", "CMP ", "ADD ", "SUB " };
			str.Write(names[(opCode >> 11) & 0x03]);
			WriteReg(str, rdHigh);
			str.Write(", ");
			WriteImmediate(str, value8);
			break;
		}

		case 0x4:
			if((opCode & 0x0C00) == 0) {
				static constexpr const char* names[16] = { "AND ", "EOR ", "LSL ", "LSR ", "ASR ", "ADC ", "SBC ", "ROR ", "TST ", "NEG ", "CMP ", "CMN ", "ORR ", "MUL ", "BIC ", "MVN " };
				str.Write(names[(opCode >> 6) & 0x0F]);
				WriteRegs(str, { rd, rs });
			} else if((opCode & 0x0C00) == 0x0400) {
				//These instructions can use R8 to R15
				uint8_t source = (opCode >> 3) & 0x0F;
				uint8_t dest = rd | ((opCode >> 4) & 0x08);
				switch((opCode >> 8) & 0x03) {
					case 0:
						str.Write("ADD ");
						WriteRegs(str, { dest, source });
						break;

					case 1:
						str.Write("CMP ");
						WriteRegs(str, { dest, source });
						break;

					case 2:
						str.Write("MOV ");
						WriteRegs(str, { dest, source });
						break;

					case 3:
						if((opCode & 0x80) && !isArm9) {
							writeUndefined();
						} else {
							str.Write((opCode & 0x80) ? "BLX " : "BX ");
							WriteReg(str, source);
						}
						break;
				}
			} else {
				str.Write("LDR ");
				WriteReg(str, rdHigh);
				str.Write(", [PC, ");
				WriteImmediate(str, value8 << 2);
				str.Write(']');
			}
			break;

		case 0x5: {
			static constexpr const char* names[8] = { "STR ", "STRH ", "STRB ", "LDRSB ", "LDR ", "LDRH ", "LDRB ", "LDRSH " };
			str.Write(names[(opCode >> 9) & 0x07]);
			WriteReg(str, rd);
			str.Write(", [");
			WriteRegs(str, { rs, rn });
			str.Write(']');
			break;
		}

		case 0x6: writeTransfer((opCode & 0x0800) ? "LDR" : "STR", rd, rs, offset5 << 2); break;
		case 0x7: writeTransfer((opCode & 0x0800) ? "LDRB" : "STRB", rd, rs, offset5); break;
		case 0x8: writeTransfer((opCode & 0x0800) ? "LDRH" : "STRH", rd, rs, offset5 << 1); break;
		case 0x9: writeTransfer((opCode & 0x0800) ? "LDR" : "STR", rdHigh, 13, value8 << 2); break;

		case 0xA:
			str.Write("ADD ");
			WriteRegs(str, { rdHigh, (opCode & 0x0800) ? 13u : 15u });
			str.Write(", ");
			WriteImmediate(str, value8 << 2);
			break;

		case 0xB:
			if((opCode & 0x0F00) == 0) {
				str.Write((opCode & 0x80) ? "SUB SP, " : "ADD SP, ");
				WriteImmediate(str, (opCode & 0x7F) << 2);
			} else if((opCode & 0x0600) == 0x0400) {
				bool load = (opCode & 0x0800) != 0;
				str.Write(load ? "POP " : "PUSH ");
				WriteRegList(str, value8 | ((opCode & 0x0100) ? (load ? 0x8000 : 0x4000) : 0));
			} else if((opCode & 0x0F00) == 0x0E00 && isArm9) {
				str.Write("BKPT ");
				WriteImmediate(str, value8);
			} else {
				writeUndefined();
			}
			break;

		case 0xC:
			str.Write((opCode & 0x0800) ? "LDMIA " : "STMIA ");
			WriteReg(str, rdHigh);
			str.Write("!, ");
			WriteRegList(str, value8);
			break;

		case 0xD: {
			uint8_t cond = (opCode >> 8) & 0x0F;
			if(cond == 0x0F) {
				str.Write("SWI ");
				WriteImmediate(str, value8);
			} else if(cond == 0x0E) {
				writeUndefined();
			} else {
				str.Write('B');
				WriteCond(str, (uint32_t)cond << 28);
				str.Write(' ');
				WriteAddress(str, pc + (int8_t)value8 * 2, isArm9, labelManager);
			}
			break;
		}

		case 0xE:
			if(opCode & 0x0800) {
				//Second half of a BLX, without the first one
				str.Write("BLX LR + ");
				WriteImmediate(str, (opCode & 0x7FF) << 1);
			} else {
				str.Write("B ");
				WriteAddress(str, pc + ((int32_t)(opCode << 21) >> 20), isArm9, labelManager);
			}
			break;

		case 0xF:
			if(opCode & 0x0800) {
				//Second half of a BL, without the first one
				str.Write("BL LR + ");
				WriteImmediate(str, (opCode & 0x7FF) << 1);
			} else {
				uint32_t target = memoryAddr + GetThumbLongBranchOffset(opCode);
				uint16_t secondHalf = opCode >> 16;
				if((secondHalf & 0xF800) == 0xF800) {
					str.Write("BL ");
					WriteAddress(str, target, isArm9, labelManager);
				} else if((secondHalf & 0xF801) == 0xE800 && isArm9) {
					str.Write("BLX ");
					WriteAddress(str, target & ~0x03, isArm9, labelManager);
				} else {
					writeUndefined();
				}
			}
			break;
	}
}

uint8_t NdsDisUtils::GetOpSize(uint32_t opCode, uint8_t flags)
{
	return !IsThumbMode(flags) || IsLongBranch(opCode, flags) ? 4 : 2;
}

bool NdsDisUtils::IsJumpToSub(uint32_t opCode, uint8_t flags)
{
	if(IsThumbMode(flags)) {
		//BL, BLX, SWI
		return IsLongBranch(opCode, flags) || (opCode & 0xFF80) == 0x4780 || (opCode & 0xFF00) == 0xDF00;
	}

	if((opCode >> 28) == 0x0F) {
		return (opCode & 0x0E000000) == 0x0A000000;
	}
	return (opCode & 0x0F000000) == 0x0B000000 || (opCode & 0x0F000000) == 0x0F000000 || (opCode & 0x0FFFFFF0) == 0x012FFF30;
}

bool NdsDisUtils::IsArmBranch(uint32_t opCode)
{
	//Changes R15, except the calls (see IsJumpToSub)
	if((opCode >> 28) == 0x0F) {
		return false;
	} else if((opCode & 0x0F000000) == 0x0A000000 || (opCode & 0x0FFFFFF0) == 0x012FFF10) {
		//B, BX
		return true;
	} else if((opCode & 0x0C100000) == 0x04100000) {
		//LDR PC
		return (opCode & 0xF000) == 0xF000 && (opCode & 0x02000010) != 0x02000010;
	} else if((opCode & 0x0E100000) == 0x08100000) {
		//LDM {..PC}
		return (opCode & 0x8000) != 0;
	}
	return IsArmDataProcessing(opCode) && !IsArmTest(opCode) && (opCode & 0xF000) == 0xF000;
}

bool NdsDisUtils::IsUnconditionalJump(uint32_t opCode, uint8_t flags)
{
	if(IsThumbMode(flags)) {
		return (
			(opCode & 0xF800) == 0xE000 || //B
			(opCode & 0xFF80) == 0x4700 || //BX
			(opCode & 0xFF00) == 0xBD00 || //POP {..PC}
			(opCode & 0xFD87) == 0x4487 //ADD PC, MOV PC
		);
	}
	return (opCode >> 28) == 0x0E && IsArmBranch(opCode);
}

bool NdsDisUtils::IsConditionalJump(uint32_t opCode, uint8_t flags)
{
	if(IsThumbMode(flags)) {
		return (opCode & 0xF000) == 0xD000 && (opCode & 0x0F00) < 0x0E00;
	}
	return (opCode >> 28) < 0x0E && IsArmBranch(opCode);
}

bool NdsDisUtils::IsIndirectJump(uint32_t opCode, uint8_t flags)
{
	if(IsThumbMode(flags)) {
		return (opCode & 0xF800) != 0xE000 && IsUnconditionalJump(opCode, flags);
	}
	return (opCode & 0x0F000000) != 0x0A000000 && IsArmBranch(opCode);
}

bool NdsDisUtils::IsReturnInstruction(uint32_t opCode, uint8_t flags)
{
	if(IsThumbMode(flags)) {
		//BX LR, POP {..PC}, MOV PC, LR
		return (opCode & 0xFFFF) == 0x4770 || (opCode & 0xFF00) == 0xBD00 || (opCode & 0xFFFF) == 0x46F7;
	}

	if((opCode >> 28) != 0x0E) {
		return false;
	}

	return (
		(opCode & 0x0FFFFFFF) == 0x012FFF1E || //BX LR
		(opCode & 0x0FEFFFFF) == 0x01A0F00E || //MOV(S) PC, LR
		(opCode & 0x0FFFF000) == 0x025EF000 || //SUBS PC, LR, #x
		(opCode & 0x0FFFF000) == 0x049DF000 || //LDR PC, [SP], #x
		(opCode & 0x0E1F8000) == 0x081D8000 //LDM SP, {..PC}
	);
}

bool NdsDisUtils::CheckCondition(uint8_t cond, uint32_t cpsr)
{
	bool n = (cpsr & 0x80000000) != 0;
	bool z = (cpsr & 0x40000000) != 0;
	bool c = (cpsr & 0x20000000) != 0;
	bool v = (cpsr & 0x10000000) != 0;
	switch(cond) {
		case 0x0: return z;
		case 0x1: return !z;
		case 0x2: return c;
		case 0x3: return !c;
		case 0x4: return n;
		case 0x5: return !n;
		case 0x6: return v;
		case 0x7: return !v;
		case 0x8: return c && !z;
		case 0x9: return !c || z;
		case 0xA: return n == v;
		case 0xB: return n != v;
		case 0xC: return !z && n == v;
		case 0xD: return z || n != v;
		case 0xE: return true;
		default: return false;
	}
}

bool NdsDisUtils::GetMemoryAccess(uint32_t opCode, uint8_t flags, uint32_t pc, const uint32_t* regs, uint32_t cpsr, bool checkCondition, NdsMemoryAccess& access)
{
	auto setAccess = [&access](uint32_t addr, uint8_t size, uint8_t count, bool isRead, uint16_t registers) {
		access = { addr & ~(uint32_t)(size - 1), size, count, isRead, !isRead, registers, 8 };
		return true;
	};

	auto setMultipleAccess = [&](uint32_t base, uint16_t registers, bool preIndex, bool up, bool isRead) {
		uint8_t count = 0;
		for(int i = 0; i < 16; i++) {
			count += (registers >> i) & 0x01;
		}
		if(count == 0) {
			return false;
		}
		uint32_t start = up ? base : base - count * 4;
		if(preIndex == up) {
			start += 4;
		}
		return setAccess(start, 4, count, isRead, registers);
	};

	if(IsThumbMode(flags)) {
		uint8_t rd = opCode & 0x07;
		uint32_t rs = regs[(opCode >> 3) & 0x07];
		uint8_t rdHigh = (opCode >> 8) & 0x07;
		uint32_t offset5 = (opCode >> 6) & 0x1F;
		uint32_t offset8 = (opCode & 0xFF) << 2;
		bool load = (opCode & 0x0800) != 0;

		switch((opCode >> 12) & 0x0F) {
			case 0x4: return load && setAccess(((pc + 4) & ~0x03) + offset8, 4, 1, true, 1 << rdHigh);

			case 0x5: {
				static constexpr uint8_t sizes[8] = { 4, 2, 1, 1, 4, 2, 1, 2 };
				uint8_t op = (opCode >> 9) & 0x07;
				return setAccess(rs + regs[(opCode >> 6) & 0x07], sizes[op], 1, op >= 3, 1 << rd);
			}

			case 0x6: return setAccess(rs + (offset5 << 2), 4, 1, load, 1 << rd);
			case 0x7: return setAccess(rs + offset5, 1, 1, load, 1 << rd);
			case 0x8: return setAccess(rs + (offset5 << 1), 2, 1, load, 1 << rd);
			case 0x9: return setAccess(regs[13] + offset8, 4, 1, load, 1 << rdHigh);

			case 0xB:
				if((opCode & 0x0600) == 0x0400) {
					uint16_t registers = (opCode & 0xFF) | ((opCode & 0x0100) ? (load ? 0x8000 : 0x4000) : 0);
					return setMultipleAccess(regs[13], registers, !load, load, load);
				}
				return false;

			case 0xC: return setMultipleAccess(regs[rdHigh], opCode & 0xFF, false, true, load);
			default: return false;
		}
	}

	if((opCode >> 28) == 0x0F || (checkCondition && !CheckCondition(opCode >> 28, cpsr))) {
		return false;
	}

	auto getReg = [=](uint8_t reg) { return reg == 15 ? pc + 8 : regs[reg]; };

	uint32_t base = getReg((opCode >> 16) & 0x0F);
	uint8_t rd = (opCode >> 12) & 0x0F;
	uint8_t rm = opCode & 0x0F;
	bool preIndex = (opCode & (1 << 24)) != 0;
	bool up = (opCode & (1 << 23)) != 0;
	bool load = (opCode & (1 << 20)) != 0;

	if(IsArmMultiplyOrExtraTransfer(opCode)) {
		uint8_t type = (opCode >> 5) & 0x03;
		if(type == 0) {
			if((opCode & 0x0FB00F00) == 0x01000000) {
				//SWP reads, then writes
				setAccess(base, (opCode & (1 << 22)) ? 1 : 4, 1, true, 1 << rm);
				access.IsWrite = true;
				return true;
			}
			return false;
		} else if(IsUndefinedExtraTransfer(opCode)) {
			return false;
		}

		uint32_t offset = (opCode & (1 << 22)) ? (((opCode >> 4) & 0xF0) | rm) : getReg(rm);
		uint32_t addr = !preIndex ? base : up ? base + offset :
															 base - offset;
		if(!load && type != 1) {
			//LDRD, STRD
			return setAccess(addr & ~0x03, 4, 2, type == 2, 3 << rd);
		}
		return setAccess(addr, type == 2 ? 1 : 2, 1, load, 1 << rd);
	}

	switch((opCode >> 25) & 0x07) {
		case 2:
		case 3: {
			uint32_t offset;
			if(!(opCode & (1 << 25))) {
				offset = opCode & 0xFFF;
			} else if(opCode & 0x10) {
				return false;
			} else {
				offset = getReg(rm);
				uint8_t amount = (opCode >> 7) & 0x1F;
				switch((opCode >> 5) & 0x03) {
					case 0: offset <<= amount; break;
					case 1: offset = amount ? (offset >> amount) : 0; break;
					case 2: offset = (int32_t)offset >> (amount ? amount : 31); break;
					case 3: offset = amount ? RotateRight(offset, amount) : ((offset >> 1) | ((cpsr & 0x20000000) << 2)); break;
				}
			}
			uint32_t addr = !preIndex ? base : up ? base + offset :
																 base - offset;
			bool isByte = (opCode & (1 << 22)) != 0;
			setAccess(addr, isByte ? 1 : 4, 1, load, 1 << rd);
			access.PcOffset = isByte ? 8 : 12;
			return true;
		}

		case 4: return setMultipleAccess(base, (uint16_t)opCode, preIndex, up, load);
		default: return false;
	}
}

EffectiveAddressInfo NdsDisUtils::GetEffectiveAddress(uint32_t opCode, uint8_t flags, uint32_t pc, const uint32_t* regs, uint32_t cpsr, CpuType cpuType)
{
	MemoryType memType = cpuType == CpuType::NdsArm9 ? MemoryType::NdsArm9Memory : MemoryType::NdsArm7Memory;

	NdsMemoryAccess access;
	if(GetMemoryAccess(opCode, flags, pc, regs, cpsr, false, access)) {
		//Only show the address when several values are used
		return EffectiveAddressInfo(access.Address, access.Count == 1 ? access.Size : 0, true, memType);
	}

	auto getReg = [=](uint8_t reg) { return reg == 15 ? pc + (IsThumbMode(flags) ? 4 : 8) : regs[reg]; };

	if(IsThumbMode(flags)) {
		if((opCode & 0xFF00) == 0x4700 || (opCode & 0xFF87) == 0x4687) {
			//BX, BLX, MOV PC
			return EffectiveAddressInfo(getReg((opCode >> 3) & 0x0F) & ~0x01, 0, true, memType);
		} else if((opCode & 0xF800) == 0xA000) {
			//ADD Rd, PC
			return EffectiveAddressInfo(((pc + 4) & ~0x03) + ((opCode & 0xFF) << 2), 0, true, memType);
		}
	} else if((opCode >> 28) != 0x0F) {
		if(IsArmBranchExchange(opCode) || (opCode & 0x0FEFFFF0) == 0x01A0F000) {
			//BX, BLX, MOV PC
			return EffectiveAddressInfo(getReg(opCode & 0x0F) & ~0x01, 0, true, memType);
		} else if((opCode & 0x0FFF0000) == 0x028F0000) {
			//ADD Rd, PC
			return EffectiveAddressInfo(pc + 8 + GetArmImmediate(opCode), 0, true, memType);
		} else if((opCode & 0x0FFF0000) == 0x024F0000) {
			//SUB Rd, PC
			return EffectiveAddressInfo(pc + 8 - GetArmImmediate(opCode), 0, true, memType);
		}
	}
	return EffectiveAddressInfo();
}
