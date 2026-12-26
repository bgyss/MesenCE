#pragma once
#include "pch.h"
#include "Atari/AtariTypes.h"

//The chip that draws the picture: TIA (2600), MARIA (7800) or GTIA (5200). This is what the console, the
//debugger and its viewers need to know about it.
class AtariVideo
{
public:
	virtual ~AtariVideo() {}

	virtual uint32_t GetFrameCount() = 0;
	virtual uint16_t GetScanline() = 0;
	virtual uint16_t GetCycle() = 0;
	virtual bool IsVblank() = 0;

	//Beam positions per scanline, and the first one that is visible
	virtual uint32_t GetCyclesPerLine() = 0;
	virtual uint32_t GetFirstVisibleCycle() = 0;

	virtual uint32_t GetScreenWidth() = 0;
	virtual uint32_t GetScreenHeight() = 0;
	virtual uint32_t GetFirstVisibleLine() = 0;
	virtual uint32_t GetLinesLastFrame() = 0;

	virtual uint16_t* GetScreenBuffer(bool previousBuffer) = 0;
	virtual void DebugSendFrame() = 0;

	AtariVideoState GetVideoState()
	{
		AtariVideoState state = {};
		state.FrameCount = GetFrameCount();
		state.Scanline = GetScanline();
		state.Cycle = GetCycle();
		state.Vblank = IsVblank();
		return state;
	}
};
