#pragma once
#include "pch.h"
#include "Debugger/DebugTypes.h"
#include "Lynx/LynxTypes.h"
#include "PCE/PceTypes.h"

class DisassemblyInfo;
class LabelManager;
class MemoryDumper;
class EmuSettings;

//Disassembler for the 65C02 (with the bit instructions added by Rockwell)
class LynxDisUtils
{
public:
	static void GetDisassembly(DisassemblyInfo& info, string& out, uint32_t memoryAddr, LabelManager* labelManager, EmuSettings* settings);
	static EffectiveAddressInfo GetEffectiveAddress(DisassemblyInfo& info, LynxCpuState& state, MemoryDumper* memoryDumper);

	static uint8_t GetOpSize(uint8_t opCode);
	static char const* const GetOpName(uint8_t opCode);
	static PceAddrMode GetOpMode(uint8_t opCode);

	static bool IsUnconditionalJump(uint8_t opCode);
	static bool IsConditionalJump(uint8_t opCode);
	static bool IsJumpToSub(uint8_t opCode);
	static bool IsReturnInstruction(uint8_t opCode);
	static bool IsOpUnofficial(uint8_t opCode);
};
