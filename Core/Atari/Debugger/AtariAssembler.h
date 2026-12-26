#pragma once
#include "pch.h"
#include "NES/Debugger/NesAssembler.h"

//The Atari consoles use the same CPU as the NES (6502)
class AtariAssembler final : public NesAssembler
{
public:
	AtariAssembler(LabelManager* labelManager) : NesAssembler(labelManager, CpuType::Atari) {}
	virtual ~AtariAssembler() = default;
};
