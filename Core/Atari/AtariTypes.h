#pragma once
#include "pch.h"
#include "Shared/BaseState.h"
#include "Shared/Processors/M6502/M6502Engine.h"

enum class AtariModel : uint8_t
{
	Atari2600,
	Atari5200,
	Atari7800
};

//Television standard of the console: selects the timing and the palette
enum class AtariTvSystem : uint8_t
{
	Ntsc,
	Pal,
	Secam
};

typedef M6502State AtariCpuState;

//What the video chips of all the consoles have in common
struct AtariVideoState : BaseState
{
	uint32_t FrameCount;
	uint16_t Scanline;
	uint16_t Cycle;
	bool Vblank;
};

struct AtariTiaState : BaseState
{
	uint32_t FrameCount;
	uint16_t Scanline;
	uint16_t Cycle; //Color clock, 0-227 (the picture starts at 68)

	bool Vsync;
	bool Vblank;

	uint8_t ColorP0;
	uint8_t ColorP1;
	uint8_t ColorPf;
	uint8_t ColorBk;

	uint8_t Ctrlpf;
	uint8_t Pf0;
	uint8_t Pf1;
	uint8_t Pf2;

	uint8_t Nusiz0;
	uint8_t Nusiz1;
	uint8_t Grp0;
	uint8_t Grp0Old;
	uint8_t Grp1;
	uint8_t Grp1Old;
	bool Refp0;
	bool Refp1;
	bool Vdelp0;
	bool Vdelp1;

	bool Enam0;
	bool Enam1;
	bool Resmp0;
	bool Resmp1;

	bool Enabl;
	bool EnablOld;
	bool Vdelbl;

	uint8_t Hmp0;
	uint8_t Hmp1;
	uint8_t Hmm0;
	uint8_t Hmm1;
	uint8_t Hmbl;

	//Horizontal position of the objects on the screen (0-159)
	uint8_t PosP0;
	uint8_t PosP1;
	uint8_t PosM0;
	uint8_t PosM1;
	uint8_t PosBl;

	//2 bits per collision register (CXM0P to CXPPMM): bit 0 = D6, bit 1 = D7
	uint16_t Collisions;

	uint8_t Audc0;
	uint8_t Audc1;
	uint8_t Audf0;
	uint8_t Audf1;
	uint8_t Audv0;
	uint8_t Audv1;
};

struct AtariMariaState : BaseState
{
	uint32_t FrameCount;
	uint16_t Scanline; //0 = first line of the vertical blank
	uint16_t Cycle; //7.16 MHz clock, 0-453 (the picture starts at 94)

	bool Vblank;
	bool WaitSync; //The CPU waits for the end of the line (WSYNC)

	uint8_t Background;
	uint8_t Colors[8][3]; //Colors 1 to 3 of the 8 palettes
	uint8_t Ctrl;
	uint8_t CharBase;
	uint16_t ZoneListAddr; //DPPH/DPPL: address of the display list list

	//Current zone
	uint16_t NextZoneAddr; //Next entry of the display list list
	uint16_t DisplayListAddr;
	uint8_t Offset; //Lines left in the zone, added to the high byte of the graphics' addresses
	bool Holey8;
	bool Holey16;
	bool DliEnabled; //The next DMA ends with an interrupt

	bool WriteMode; //2 cells per byte instead of 4, set by the last 5-byte header
};

struct AtariRiotState
{
	uint8_t OutA;
	uint8_t DdrA;
	uint8_t OutB;
	uint8_t DdrB;

	uint8_t Timer;
	uint8_t TimerShift; //The timer decrements every 1 << TimerShift cycles
	uint16_t SubTimer;
	uint8_t InterruptFlags; //Bit 7: timer, bit 6: PA7 edge
	bool EdgeDetectPositive;
};

struct AtariPokeyState
{
	uint8_t Audf[4];
	uint8_t Audc[4];
	uint8_t Audctl;
	uint8_t Skctl;
	uint8_t Irqen;
	uint8_t Irqst; //Pending interrupts (the register's bits are inverted)
	uint8_t Skstat;
	uint8_t Kbcode;
	uint8_t PotCounter;
	bool IsShiftPressed;
	bool IsKeyDown;
};

struct AtariCartState
{
	char Type[16]; //Name of the bank switching type, e.g. "F8"

	//What is mapped at $1000-$1FFF (2600), in 1 KB blocks: offset in the ROM (or in the cartridge RAM)
	int32_t Offset[4];
	bool IsRam[4];
};

struct AtariState
{
	AtariCpuState Cpu;
	AtariVideoState Video;
	AtariTiaState Tia;
	AtariMariaState Maria;
	AtariRiotState Riot;
	AtariPokeyState Pokey;
	AtariCartState Cart;
	AtariModel Model;
	AtariTvSystem TvSystem;
	bool HasPokey;
};
