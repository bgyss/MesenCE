#pragma once
#include "pch.h"
#include "Lynx/Debugger/LynxDisUtils.h"
#include "PCE/Debugger/PceAssembler.h"

//The Lynx's 65C02 has the same addressing modes as the PC Engine's CPU
class LynxAssembler final : public PceAssembler
{
private:
	string GetOpName(uint8_t opcode) override { return LynxDisUtils::GetOpName(opcode); }
	PceAddrMode GetOpMode(uint8_t opcode) override { return LynxDisUtils::GetOpMode(opcode); }
	bool IsOfficialOp(uint8_t opcode) override { return !LynxDisUtils::IsOpUnofficial(opcode); }

	//The zero page is at $0000
	void AdjustLabelOperand(AssemblerOperand& operand) override {}

public:
	LynxAssembler(LabelManager* labelManager) : PceAssembler(labelManager, CpuType::Lynx) {}
	virtual ~LynxAssembler() = default;
};
