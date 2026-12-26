#pragma once
#include "pch.h"

class DisassemblyInfo;
class LabelManager;
class EmuSettings;
class FastString;
struct EffectiveAddressInfo;
enum class CpuType : uint8_t;

//What an instruction reads or writes: Count values of Size bytes, one after the other
struct NdsMemoryAccess
{
	uint32_t Address;
	uint8_t Size;
	uint8_t Count;
	bool IsRead;
	bool IsWrite;
	uint16_t Registers; //The registers that are loaded or stored, one for each value (R0 first)
	uint8_t PcOffset; //When R15 is stored: difference with the address of the instruction
};

//ARMv5TE (ARM9) and ARMv4T (ARM7) instructions
class NdsDisUtils
{
private:
	static void ArmDisassemble(FastString& str, uint32_t opCode, uint32_t memoryAddr, bool isArm9, LabelManager* labelManager);
	static void ThumbDisassemble(FastString& str, uint32_t opCode, uint32_t memoryAddr, bool isArm9, LabelManager* labelManager);

	static bool IsArmBranch(uint32_t opCode);

public:
	static constexpr uint8_t ThumbFlag = 0x20; //Same value as GbaCdlFlags::Thumb

	static bool IsThumbMode(uint8_t flags) { return (flags & ThumbFlag) != 0; }

	//BL and BLX (immediate) are made of 2 instructions in Thumb mode, which are shown as one.
	//The upper 16 bits of opCode contain the second one.
	static bool IsLongBranch(uint32_t opCode, uint8_t flags) { return IsThumbMode(flags) && (opCode & 0xF800) == 0xF000; }

	static void GetDisassembly(DisassemblyInfo& info, string& out, uint32_t memoryAddr, LabelManager* labelManager, EmuSettings* settings);
	static uint8_t GetOpSize(uint32_t opCode, uint8_t flags);

	static bool IsJumpToSub(uint32_t opCode, uint8_t flags);
	static bool IsReturnInstruction(uint32_t opCode, uint8_t flags);
	static bool IsUnconditionalJump(uint32_t opCode, uint8_t flags);
	static bool IsConditionalJump(uint32_t opCode, uint8_t flags);

	//The target comes from a register or from memory: it can be the end of a function
	static bool IsIndirectJump(uint32_t opCode, uint8_t flags);

	//cond: upper 4 bits of an ARM instruction
	static bool CheckCondition(uint8_t cond, uint32_t cpsr);

	//regs: R0 to R14. Returns false when the instruction doesn't use the memory.
	static bool GetMemoryAccess(uint32_t opCode, uint8_t flags, uint32_t pc, const uint32_t* regs, uint32_t cpsr, bool checkCondition, NdsMemoryAccess& access);

	static EffectiveAddressInfo GetEffectiveAddress(uint32_t opCode, uint8_t flags, uint32_t pc, const uint32_t* regs, uint32_t cpsr, CpuType cpuType);
};
