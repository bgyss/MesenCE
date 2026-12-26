#pragma once
#include "pch.h"

enum class CpuType : uint8_t
{
	Snes,
	Spc,
	NecDsp,
	Sa1,
	Gsu,
	Cx4,
	St018,
	Gameboy,
	Nes,
	Pce,
	Sms,
	Gba,
	Ws,
	MdM68k,
	MdZ80,
	McdM68k, //Sega CD sub CPU
	M32xMaster, //32X master SH-2
	M32xSlave, //32X slave SH-2
	Atari, //2600: 6507, 7800: 6502C
	Lynx, //65C02
	NdsArm9, //ARM946E-S
	NdsArm7, //ARM7TDMI
	SaturnMaster, //Main SH-2
	SaturnSlave, //Second SH-2
	SaturnM68k //Sound CPU
};

class CpuTypeUtilities
{
public:
	static constexpr int GetCpuTypeCount()
	{
		return (int)CpuType::SaturnM68k + 1;
	}
};