#include "pch.h"
#include "Atari/Debugger/AtariDisUtils.h"
#include "Atari/AtariConsole.h"
#include "Debugger/Debugger.h"
#include "Debugger/DisassemblyInfo.h"
#include "Debugger/LabelManager.h"
#include "Debugger/MemoryDumper.h"
#include "NES/NesTypes.h"
#include "Shared/EmuSettings.h"
#include "Shared/MemoryType.h"
#include "Utilities/FastString.h"
#include "Utilities/HexUtilities.h"

bool AtariDisUtils::IsStoreInstruction(uint8_t opCode)
{
	//STA, STX, STY, SAX, SHA, SHX, SHY, TAS: columns $8x and $9x, except a few that don't access memory
	uint8_t column = opCode & 0x0F;
	return (opCode & 0xE0) == 0x80 && (column >= 0x0C || (column >= 0x01 && column <= 0x07 && column != 0x02) || opCode == 0x99 || opCode == 0x9B);
}

uint16_t AtariDisUtils::GetOperandAddress(DisassemblyInfo& info, uint32_t memoryAddr)
{
	uint8_t* byteCode = info.GetByteCode();
	if(NesDisUtils::GetOpMode(byteCode[0]) == NesAddrMode::Rel) {
		return (uint16_t)((int8_t)byteCode[1] + memoryAddr + 2);
	}
	return info.GetOpSize() == 3 ? (byteCode[1] | (byteCode[2] << 8)) : byteCode[1];
}

uint16_t AtariDisUtils::GetLabelAddress(DisassemblyInfo& info, uint16_t addr, LabelManager* labelManager)
{
	if(((AtariConsole*)labelManager->GetDebugger()->GetConsole())->GetModel() != AtariModel::Atari2600 || (addr & 0x1000)) {
		return addr;
	}

	if(!(addr & 0x80)) {
		//The TIA has different registers for reads (named at $30-$3D) and for writes ($00-$2C)
		return IsStoreInstruction(info.GetOpCode()) ? (addr & 0x3F) : (0x30 | (addr & 0x0F));
	}
	return (addr & 0x200) ? (0x280 | (addr & 0x1F)) : (addr & 0xFF);
}

void AtariDisUtils::GetDisassembly(DisassemblyInfo& info, string& out, uint32_t memoryAddr, LabelManager* labelManager, EmuSettings* settings)
{
	FastString str(settings->GetDebugConfig().UseLowerCaseDisassembly);

	uint8_t opCode = info.GetOpCode();
	NesAddrMode addrMode = NesDisUtils::GetOpMode(opCode);
	str.Write(NesDisUtils::GetOpName(opCode));
	str.Write(' ');

	uint32_t opSize = info.GetOpSize();
	FastString operand(settings->GetDebugConfig().UseLowerCaseDisassembly);
	if(opSize > 1) {
		uint16_t opAddr = GetOperandAddress(info, memoryAddr);
		if(addrMode != NesAddrMode::Imm && labelManager) {
			AddressInfo address { GetLabelAddress(info, opAddr, labelManager), MemoryType::AtariMemory };
			string label = labelManager->GetLabel(address, !info.IsJump());
			if(label.size()) {
				operand.Write(label, true);
			}
		}

		if(operand.GetSize() == 0) {
			if(opSize == 3 || addrMode == NesAddrMode::Rel) {
				operand.WriteAll('$', HexUtilities::ToHex(opAddr));
			} else {
				operand.WriteAll('$', HexUtilities::ToHex((uint8_t)opAddr));
			}
		}
	}

	switch(addrMode) {
		case NesAddrMode::Acc: str.Write('A'); break;
		case NesAddrMode::Imm: str.WriteAll("#", operand); break;
		case NesAddrMode::Ind: str.WriteAll("(", operand, ")"); break;
		case NesAddrMode::IndX: str.WriteAll("(", operand, ",X)"); break;

		case NesAddrMode::IndY:
		case NesAddrMode::IndYW:
			str.WriteAll("(", operand, "),Y");
			break;

		case NesAddrMode::Abs:
		case NesAddrMode::Rel:
		case NesAddrMode::Zero:
			str.Write(operand);
			break;

		case NesAddrMode::AbsX:
		case NesAddrMode::AbsXW:
		case NesAddrMode::ZeroX:
			str.WriteAll(operand, ",X");
			break;

		case NesAddrMode::AbsY:
		case NesAddrMode::AbsYW:
		case NesAddrMode::ZeroY:
			str.WriteAll(operand, ",Y");
			break;

		default: break;
	}

	out += str.ToString();
}

EffectiveAddressInfo AtariDisUtils::GetEffectiveAddress(DisassemblyInfo& info, AtariCpuState& state, MemoryDumper* memoryDumper)
{
	uint8_t opCode = info.GetOpCode();
	NesAddrMode addrMode = NesDisUtils::GetOpMode(opCode);
	if((IsUnconditionalJump(opCode) || IsConditionalJump(opCode)) && addrMode != NesAddrMode::Ind) {
		//For jumps, show no address/value (except indirect jump)
		return {};
	}

	auto readWord = [=](uint16_t lowAddr, uint16_t highAddr) -> uint16_t {
		return memoryDumper->GetMemoryValue(MemoryType::AtariMemory, lowAddr) | (memoryDumper->GetMemoryValue(MemoryType::AtariMemory, highAddr) << 8);
	};

	uint8_t* byteCode = info.GetByteCode();
	uint16_t operand = info.GetOpSize() == 3 ? (byteCode[1] | (byteCode[2] << 8)) : byteCode[1];
	switch(addrMode) {
		default: return {};

		case NesAddrMode::Abs:
		case NesAddrMode::Zero:
			return { operand, 1, false };

		case NesAddrMode::ZeroX: return { (uint8_t)(operand + state.X), 1, true };
		case NesAddrMode::ZeroY: return { (uint8_t)(operand + state.Y), 1, true };
		case NesAddrMode::IndX: return { readWord((uint8_t)(operand + state.X), (uint8_t)(operand + state.X + 1)), 1, true };

		case NesAddrMode::IndY:
		case NesAddrMode::IndYW:
			return { (uint16_t)(readWord(operand, (uint8_t)(operand + 1)) + state.Y), 1, true };

		case NesAddrMode::Ind:
			//CPU bug when indirect address starts at the end of a page
			return { readWord(operand, (operand & 0xFF00) | ((operand + 1) & 0xFF)), 1, true };

		case NesAddrMode::AbsX:
		case NesAddrMode::AbsXW:
			return { (uint16_t)(operand + state.X), 1, true };

		case NesAddrMode::AbsY:
		case NesAddrMode::AbsYW:
			return { (uint16_t)(operand + state.Y), 1, true };
	}
}
