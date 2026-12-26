#include "pch.h"
#include "Lynx/Debugger/LynxDisUtils.h"
#include "Debugger/DisassemblyInfo.h"
#include "Debugger/LabelManager.h"
#include "Debugger/MemoryDumper.h"
#include "Shared/EmuSettings.h"
#include "Shared/MemoryType.h"
#include "Utilities/FastString.h"
#include "Utilities/HexUtilities.h"

// clang-format off
static constexpr const char* _opName[256] = {
	//0     1       2       3       4       5       6       7       8       9       A       B       C       D       E       F
	"BRK",  "ORA",  "NOP*", "NOP*", "TSB",  "ORA",  "ASL",  "RMB0", "PHP",  "ORA",  "ASL",  "NOP*", "TSB",  "ORA",  "ASL",  "BBR0", //0
	"BPL",  "ORA",  "ORA",  "NOP*", "TRB",  "ORA",  "ASL",  "RMB1", "CLC",  "ORA",  "INC",  "NOP*", "TRB",  "ORA",  "ASL",  "BBR1", //1
	"JSR",  "AND",  "NOP*", "NOP*", "BIT",  "AND",  "ROL",  "RMB2", "PLP",  "AND",  "ROL",  "NOP*", "BIT",  "AND",  "ROL",  "BBR2", //2
	"BMI",  "AND",  "AND",  "NOP*", "BIT",  "AND",  "ROL",  "RMB3", "SEC",  "AND",  "DEC",  "NOP*", "BIT",  "AND",  "ROL",  "BBR3", //3
	"RTI",  "EOR",  "NOP*", "NOP*", "NOP*", "EOR",  "LSR",  "RMB4", "PHA",  "EOR",  "LSR",  "NOP*", "JMP",  "EOR",  "LSR",  "BBR4", //4
	"BVC",  "EOR",  "EOR",  "NOP*", "NOP*", "EOR",  "LSR",  "RMB5", "CLI",  "EOR",  "PHY",  "NOP*", "NOP*", "EOR",  "LSR",  "BBR5", //5
	"RTS",  "ADC",  "NOP*", "NOP*", "STZ",  "ADC",  "ROR",  "RMB6", "PLA",  "ADC",  "ROR",  "NOP*", "JMP",  "ADC",  "ROR",  "BBR6", //6
	"BVS",  "ADC",  "ADC",  "NOP*", "STZ",  "ADC",  "ROR",  "RMB7", "SEI",  "ADC",  "PLY",  "NOP*", "JMP",  "ADC",  "ROR",  "BBR7", //7
	"BRA",  "STA",  "NOP*", "NOP*", "STY",  "STA",  "STX",  "SMB0", "DEY",  "BIT",  "TXA",  "NOP*", "STY",  "STA",  "STX",  "BBS0", //8
	"BCC",  "STA",  "STA",  "NOP*", "STY",  "STA",  "STX",  "SMB1", "TYA",  "STA",  "TXS",  "NOP*", "STZ",  "STA",  "STZ",  "BBS1", //9
	"LDY",  "LDA",  "LDX",  "NOP*", "LDY",  "LDA",  "LDX",  "SMB2", "TAY",  "LDA",  "TAX",  "NOP*", "LDY",  "LDA",  "LDX",  "BBS2", //A
	"BCS",  "LDA",  "LDA",  "NOP*", "LDY",  "LDA",  "LDX",  "SMB3", "CLV",  "LDA",  "TSX",  "NOP*", "LDY",  "LDA",  "LDX",  "BBS3", //B
	"CPY",  "CMP",  "NOP*", "NOP*", "CPY",  "CMP",  "DEC",  "SMB4", "INY",  "CMP",  "DEX",  "NOP*", "CPY",  "CMP",  "DEC",  "BBS4", //C
	"BNE",  "CMP",  "CMP",  "NOP*", "NOP*", "CMP",  "DEC",  "SMB5", "CLD",  "CMP",  "PHX",  "NOP*", "NOP*", "CMP",  "DEC",  "BBS5", //D
	"CPX",  "SBC",  "NOP*", "NOP*", "CPX",  "SBC",  "INC",  "SMB6", "INX",  "SBC",  "NOP",  "NOP*", "CPX",  "SBC",  "INC",  "BBS6", //E
	"BEQ",  "SBC",  "SBC",  "NOP*", "NOP*", "SBC",  "INC",  "SMB7", "SED",  "SBC",  "PLX",  "NOP*", "NOP*", "SBC",  "INC",  "BBS7" //F
};

typedef PceAddrMode M;
static constexpr PceAddrMode _opMode[256] = {
	//0         1           2           3           4           5           6           7           8           9           A           B           C           D           E           F
	M::Imm,     M::IndX,    M::Imm,     M::Imp,     M::Zero,    M::Zero,    M::Zero,    M::Zero,    M::Imp,     M::Imm,     M::Acc,     M::Imp,     M::Abs,     M::Abs,     M::Abs,     M::ZeroRel, //0
	M::Rel,     M::IndY,    M::ZInd,    M::Imp,     M::Zero,    M::ZeroX,   M::ZeroX,   M::Zero,    M::Imp,     M::AbsY,    M::Acc,     M::Imp,     M::Abs,     M::AbsX,    M::AbsX,    M::ZeroRel, //1
	M::Abs,     M::IndX,    M::Imm,     M::Imp,     M::Zero,    M::Zero,    M::Zero,    M::Zero,    M::Imp,     M::Imm,     M::Acc,     M::Imp,     M::Abs,     M::Abs,     M::Abs,     M::ZeroRel, //2
	M::Rel,     M::IndY,    M::ZInd,    M::Imp,     M::ZeroX,   M::ZeroX,   M::ZeroX,   M::Zero,    M::Imp,     M::AbsY,    M::Acc,     M::Imp,     M::AbsX,    M::AbsX,    M::AbsX,    M::ZeroRel, //3
	M::Imp,     M::IndX,    M::Imm,     M::Imp,     M::Zero,    M::Zero,    M::Zero,    M::Zero,    M::Imp,     M::Imm,     M::Acc,     M::Imp,     M::Abs,     M::Abs,     M::Abs,     M::ZeroRel, //4
	M::Rel,     M::IndY,    M::ZInd,    M::Imp,     M::ZeroX,   M::ZeroX,   M::ZeroX,   M::Zero,    M::Imp,     M::AbsY,    M::Imp,     M::Imp,     M::Abs,     M::AbsX,    M::AbsX,    M::ZeroRel, //5
	M::Imp,     M::IndX,    M::Imm,     M::Imp,     M::Zero,    M::Zero,    M::Zero,    M::Zero,    M::Imp,     M::Imm,     M::Acc,     M::Imp,     M::Ind,     M::Abs,     M::Abs,     M::ZeroRel, //6
	M::Rel,     M::IndY,    M::ZInd,    M::Imp,     M::ZeroX,   M::ZeroX,   M::ZeroX,   M::Zero,    M::Imp,     M::AbsY,    M::Imp,     M::Imp,     M::AbsXInd, M::AbsX,    M::AbsX,    M::ZeroRel, //7
	M::Rel,     M::IndX,    M::Imm,     M::Imp,     M::Zero,    M::Zero,    M::Zero,    M::Zero,    M::Imp,     M::Imm,     M::Imp,     M::Imp,     M::Abs,     M::Abs,     M::Abs,     M::ZeroRel, //8
	M::Rel,     M::IndY,    M::ZInd,    M::Imp,     M::ZeroX,   M::ZeroX,   M::ZeroY,   M::Zero,    M::Imp,     M::AbsY,    M::Imp,     M::Imp,     M::Abs,     M::AbsX,    M::AbsX,    M::ZeroRel, //9
	M::Imm,     M::IndX,    M::Imm,     M::Imp,     M::Zero,    M::Zero,    M::Zero,    M::Zero,    M::Imp,     M::Imm,     M::Imp,     M::Imp,     M::Abs,     M::Abs,     M::Abs,     M::ZeroRel, //A
	M::Rel,     M::IndY,    M::ZInd,    M::Imp,     M::ZeroX,   M::ZeroX,   M::ZeroY,   M::Zero,    M::Imp,     M::AbsY,    M::Imp,     M::Imp,     M::AbsX,    M::AbsX,    M::AbsY,    M::ZeroRel, //B
	M::Imm,     M::IndX,    M::Imm,     M::Imp,     M::Zero,    M::Zero,    M::Zero,    M::Zero,    M::Imp,     M::Imm,     M::Imp,     M::Imp,     M::Abs,     M::Abs,     M::Abs,     M::ZeroRel, //C
	M::Rel,     M::IndY,    M::ZInd,    M::Imp,     M::ZeroX,   M::ZeroX,   M::ZeroX,   M::Zero,    M::Imp,     M::AbsY,    M::Imp,     M::ZeroX,   M::Abs,     M::AbsX,    M::AbsX,    M::ZeroRel, //D
	M::Imm,     M::IndX,    M::Imm,     M::Imp,     M::Zero,    M::Zero,    M::Zero,    M::Zero,    M::Imp,     M::Imm,     M::Imp,     M::Imp,     M::Abs,     M::Abs,     M::Abs,     M::ZeroRel, //E
	M::Rel,     M::IndY,    M::ZInd,    M::Imp,     M::ZeroX,   M::ZeroX,   M::ZeroX,   M::Zero,    M::Imp,     M::AbsY,    M::Imp,     M::Imp,     M::Abs,     M::AbsX,    M::AbsX,    M::ZeroRel //F
};
// clang-format on

uint8_t LynxDisUtils::GetOpSize(uint8_t opCode)
{
	switch(_opMode[opCode]) {
		case PceAddrMode::Acc:
		case PceAddrMode::Imp:
			return 1;

		case PceAddrMode::Abs:
		case PceAddrMode::AbsX:
		case PceAddrMode::AbsY:
		case PceAddrMode::Ind:
		case PceAddrMode::AbsXInd:
		case PceAddrMode::ZeroRel:
			return 3;

		default: return 2;
	}
}

char const* const LynxDisUtils::GetOpName(uint8_t opCode)
{
	return _opName[opCode];
}

PceAddrMode LynxDisUtils::GetOpMode(uint8_t opCode)
{
	return _opMode[opCode];
}

bool LynxDisUtils::IsUnconditionalJump(uint8_t opCode)
{
	switch(opCode) {
		case 0x20: //JSR
		case 0x40: //RTI
		case 0x4C: //JMP (Absolute)
		case 0x60: //RTS
		case 0x6C: //JMP (Indirect)
		case 0x7C: //JMP (Absolute,X)
		case 0x80: //BRA
			return true;

		default:
			return false;
	}
}

bool LynxDisUtils::IsConditionalJump(uint8_t opCode)
{
	//BPL, BMI, BVC, BVS, BCC, BCS, BNE, BEQ, then BBR0-7 and BBS0-7
	return (opCode & 0x1F) == 0x10 || (opCode & 0x0F) == 0x0F;
}

bool LynxDisUtils::IsJumpToSub(uint8_t opCode)
{
	return opCode == 0x20 || opCode == 0x00; //JSR, BRK
}

bool LynxDisUtils::IsReturnInstruction(uint8_t opCode)
{
	return opCode == 0x60 || opCode == 0x40; //RTS, RTI
}

bool LynxDisUtils::IsOpUnofficial(uint8_t opCode)
{
	return _opName[opCode][3] == '*';
}

void LynxDisUtils::GetDisassembly(DisassemblyInfo& info, string& out, uint32_t memoryAddr, LabelManager* labelManager, EmuSettings* settings)
{
	FastString str(settings->GetDebugConfig().UseLowerCaseDisassembly);

	uint8_t opCode = info.GetOpCode();
	uint8_t* byteCode = info.GetByteCode();
	str.Write(_opName[opCode]);
	str.Write(' ');

	auto writeAddress = [&](uint16_t addr, bool isZeroPage) {
		AddressInfo address { addr, MemoryType::LynxMemory };
		string label = labelManager ? labelManager->GetLabel(address, !info.IsJump()) : "";
		if(!label.empty()) {
			str.Write(label, true);
		} else if(isZeroPage) {
			str.WriteAll('$', HexUtilities::ToHex((uint8_t)addr));
		} else {
			str.WriteAll('$', HexUtilities::ToHex(addr));
		}
	};

	uint16_t word = byteCode[1] | (byteCode[2] << 8);
	switch(_opMode[opCode]) {
		case PceAddrMode::Acc: str.Write('A'); break;
		case PceAddrMode::Imm: str.WriteAll("#$", HexUtilities::ToHex(byteCode[1])); break;
		case PceAddrMode::Rel: writeAddress((uint16_t)((int8_t)byteCode[1] + memoryAddr + 2), false); break;

		case PceAddrMode::Zero: writeAddress(byteCode[1], true); break;
		case PceAddrMode::Abs: writeAddress(word, false); break;

		case PceAddrMode::ZeroX:
			writeAddress(byteCode[1], true);
			str.Write(",X");
			break;

		case PceAddrMode::ZeroY:
			writeAddress(byteCode[1], true);
			str.Write(",Y");
			break;

		case PceAddrMode::AbsX:
			writeAddress(word, false);
			str.Write(",X");
			break;

		case PceAddrMode::AbsY:
			writeAddress(word, false);
			str.Write(",Y");
			break;

		case PceAddrMode::Ind:
			str.Write('(');
			writeAddress(word, false);
			str.Write(')');
			break;

		case PceAddrMode::ZInd:
			str.Write('(');
			writeAddress(byteCode[1], true);
			str.Write(')');
			break;

		case PceAddrMode::IndX:
			str.Write('(');
			writeAddress(byteCode[1], true);
			str.Write(",X)");
			break;

		case PceAddrMode::IndY:
			str.Write('(');
			writeAddress(byteCode[1], true);
			str.Write("),Y");
			break;

		case PceAddrMode::AbsXInd:
			str.Write('(');
			writeAddress(word, false);
			str.Write(",X)");
			break;

		case PceAddrMode::ZeroRel:
			writeAddress(byteCode[1], true);
			str.Write(',');
			writeAddress((uint16_t)((int8_t)byteCode[2] + memoryAddr + 3), false);
			break;

		default: break;
	}

	out += str.ToString();
}

EffectiveAddressInfo LynxDisUtils::GetEffectiveAddress(DisassemblyInfo& info, LynxCpuState& state, MemoryDumper* memoryDumper)
{
	uint8_t* byteCode = info.GetByteCode();
	uint8_t zero = byteCode[1];
	uint16_t word = byteCode[1] | (byteCode[2] << 8);

	auto readWord = [=](uint16_t lowAddr, uint16_t highAddr) -> uint16_t {
		return memoryDumper->GetMemoryValue(MemoryType::LynxMemory, lowAddr) | (memoryDumper->GetMemoryValue(MemoryType::LynxMemory, highAddr) << 8);
	};

	switch(_opMode[info.GetOpCode()]) {
		//Immediate values, jumps
		default: return {};

		case PceAddrMode::Abs:
			if(IsUnconditionalJump(info.GetOpCode())) {
				return {};
			}
			return { word, 1, false };

		case PceAddrMode::Zero:
		case PceAddrMode::ZeroRel:
			return { zero, 1, false };

		case PceAddrMode::ZeroX: return { (uint8_t)(zero + state.X), 1, true };
		case PceAddrMode::ZeroY: return { (uint8_t)(zero + state.Y), 1, true };
		case PceAddrMode::AbsX: return { (uint16_t)(word + state.X), 1, true };
		case PceAddrMode::AbsY: return { (uint16_t)(word + state.Y), 1, true };
		case PceAddrMode::ZInd: return { readWord(zero, (uint8_t)(zero + 1)), 1, true };
		case PceAddrMode::IndX: return { readWord((uint8_t)(zero + state.X), (uint8_t)(zero + state.X + 1)), 1, true };
		case PceAddrMode::IndY: return { (uint16_t)(readWord(zero, (uint8_t)(zero + 1)) + state.Y), 1, true };
		case PceAddrMode::Ind: return { readWord(word, word + 1), 1, true };
		case PceAddrMode::AbsXInd: return { readWord(word + state.X, word + state.X + 1), 1, true };
	}
}
