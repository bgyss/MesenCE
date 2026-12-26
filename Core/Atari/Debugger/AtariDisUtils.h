#pragma once
#include "pch.h"
#include "Atari/AtariTypes.h"
#include "Debugger/DebugTypes.h"
#include "NES/Debugger/NesDisUtils.h"

class DisassemblyInfo;
class LabelManager;
class MemoryDumper;
class EmuSettings;

//Disassembler for the Atari consoles' 6502. The properties of the opcodes come from NesDisUtils (same CPU).
class AtariDisUtils
{
private:
	static uint16_t GetOperandAddress(DisassemblyInfo& info, uint32_t memoryAddr);
	static uint16_t GetLabelAddress(DisassemblyInfo& info, uint16_t addr, LabelManager* labelManager);

public:
	static void GetDisassembly(DisassemblyInfo& info, string& out, uint32_t memoryAddr, LabelManager* labelManager, EmuSettings* settings);
	static EffectiveAddressInfo GetEffectiveAddress(DisassemblyInfo& info, AtariCpuState& state, MemoryDumper* memoryDumper);

	static uint8_t GetOpSize(uint8_t opCode) { return NesDisUtils::GetOpSize(opCode); }
	static bool IsUnconditionalJump(uint8_t opCode) { return NesDisUtils::IsUnconditionalJump(opCode); }
	static bool IsConditionalJump(uint8_t opCode) { return NesDisUtils::IsConditionalJump(opCode); }
	static CdlFlags::CdlFlags GetOpFlags(uint8_t opCode, uint16_t pc, uint16_t prevPc) { return NesDisUtils::GetOpFlags(opCode, pc, prevPc); }
	static bool IsJumpToSub(uint8_t opCode) { return NesDisUtils::IsJumpToSub(opCode); }
	static bool IsReturnInstruction(uint8_t opCode) { return NesDisUtils::IsReturnInstruction(opCode); }

	static bool IsStoreInstruction(uint8_t opCode);
};
