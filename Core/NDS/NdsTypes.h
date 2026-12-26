#pragma once
#include "pch.h"
#include "GBA/GbaTypes.h"
#include "Shared/BaseState.h"

//The registers of the DS's processors are shown like the GBA's (the ARM7 is the same processor)
typedef GbaCpuState NdsCpuState;

struct NdsPpuState : public BaseState
{
	uint32_t FrameCount;
	uint32_t Scanline;
	uint32_t Cycle;
};

struct NdsState
{
	NdsCpuState Arm9;
	NdsCpuState Arm7;
	NdsPpuState Ppu;
};
