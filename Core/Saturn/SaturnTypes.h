#pragma once
#include "pch.h"
#include "MD/MdTypes.h"
#include "Shared/BaseState.h"

//The Saturn has the same processors as the 32X and the Mega Drive
typedef M32xSh2State SaturnSh2State;
typedef MdM68kState SaturnM68kState;

struct SaturnInstruction
{
	uint32_t Address;
	uint16_t OpCode; //First 2 bytes
};

struct SaturnPpuState : public BaseState
{
	uint32_t FrameCount;
	uint32_t Scanline;
	uint32_t Cycle;
};

struct SaturnState
{
	SaturnSh2State Master;
	SaturnSh2State Slave;
	SaturnM68kState SoundCpu;
	SaturnPpuState Ppu;
};
