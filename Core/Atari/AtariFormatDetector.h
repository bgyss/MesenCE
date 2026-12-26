#pragma once
#include "pch.h"

// Finds out if a game was made for 60 Hz or 50 Hz TVs, from the number of lines of its frames.
//
// Ported from Stella (src/emucore/tia/frame-manager/FrameLayoutDetector). Copyright (c) 1995-2026 by
// Bradford W. Mott, Stephen Anthony and the Stella Team, GPL version 2 or any later version; this
// file, as part of MesenCE, is distributed under version 3.
class AtariFormatDetector
{
private:
	static constexpr uint32_t NtscLines = 262;
	static constexpr uint32_t PalLines = 312;
	static constexpr uint32_t GarbageFrames = 10; //Not used: most games are not ready yet
	static constexpr uint32_t MaxWaitLines = 100;

	bool _vsync = false;
	bool _waitForVsyncEnd = false;
	uint32_t _waitLines = 0;
	uint32_t _lines = 0;
	uint32_t _frameCount = 0;
	double _palScore = 0;
	double _ntscScore = 0;

	void SetState(bool waitForVsyncEnd)
	{
		if(_waitForVsyncEnd == waitForVsyncEnd) {
			return;
		}

		_waitForVsyncEnd = waitForVsyncEnd;
		_waitLines = 0;
		if(!waitForVsyncEnd) {
			ProcessFrame();
		}
	}

	void ProcessFrame()
	{
		_frameCount++;
		if(_frameCount > GarbageFrames && _lines <= PalLines + MaxWaitLines) {
			//An odd number of lines is less likely on PAL consoles (their colors only work with an even number)
			double weight = (_lines & 0x01) ? 0.5 : 1.0;
			double palScore = std::clamp(weight * ((double)_lines - NtscLines) / (PalLines - NtscLines), 0.0, 1.0);
			_palScore += palScore;
			_ntscScore += 1.0 - palScore;
		}
		_lines = 0;
	}

public:
	void SetVsync(bool active)
	{
		if(_vsync != active) {
			_vsync = active;
			SetState(active);
		}
	}

	void ProcessLine()
	{
		_lines++;
		if(_waitForVsyncEnd) {
			if(++_waitLines > MaxWaitLines) {
				SetState(false);
			}
		} else {
			if(_lines > NtscLines - 3 || _frameCount == 0) {
				_waitLines++;
			}
			if(_waitLines > MaxWaitLines) {
				SetState(true);
			}
		}
	}

	uint32_t GetFrameCount() { return _frameCount; }
	bool Is50Hz() { return _palScore > _ntscScore; }
};
