#pragma once
#include "pch.h"
#include "Atari/AtariTypes.h"
#include "Atari/AtariVideo.h"
#include "Utilities/ISerializable.h"

class Emulator;
class AtariConsole;
class Atari7800MemoryManager;

// Atari 7800 video chip (MARIA).
//
// It has no sprites or tiles: for each line, it reads a list of objects from memory (a "display list"),
// copies their graphics to a buffer of 160 cells, and shows this buffer during the next line. The
// CPU is stopped while it reads memory, so the more objects there are, the slower the game runs.
//
// The sequence of the memory accesses, the moments when the CPU is stopped and restarted, and the
// position of everything in the line are the ones of the chip's schematics, as implemented by
// the k7800 core for MiSTer (rtl/Maria). Copyright (c) 2021-2026 Jamie Blanks, MIT license.
class AtariMaria final : public AtariVideo, public ISerializable
{
public:
	static constexpr uint32_t ClocksPerLine = 454;
	static constexpr uint32_t ScreenWidth = 320;
	static constexpr uint32_t ScreenHeightNtsc = 242;
	static constexpr uint32_t ScreenHeightPal = 292;
	static constexpr uint32_t MaxScreenHeight = ScreenHeightPal;
	static constexpr uint32_t VblankLines = 21;
	static constexpr uint32_t FirstPixelClock = 94;

private:
	static constexpr uint32_t CellCount = ScreenWidth / 2;

	//Moments of a line when something happens
	static constexpr uint32_t ZoneLoadClock = 2; //On the first line of the picture
	static constexpr uint32_t LineResetClock = 413; //End of the picture: the CPU restarts after WSYNC
	static constexpr uint32_t DmaClock = 441;

	enum class LineEvent : uint8_t
	{
		LineStart,
		ZoneLoad,
		LineReset,
		Dma
	};

	//The CPU still runs 2 cycles after the request
	enum class DmaState : uint8_t
	{
		Idle,
		Requested,
		Stopping,
		Ready
	};

	Emulator* _emu = nullptr;
	AtariConsole* _console = nullptr;
	Atari7800MemoryManager* _memoryManager = nullptr;

	AtariMariaState _state = {};

	uint64_t _clock = 0;
	uint64_t _lineClock = 0; //Start of the current line
	uint64_t _nextEventClock = 0;
	uint64_t _syncWriteClock = 0;
	uint64_t _ctrlWriteClock = 0;
	bool _prevDmaEnabled = false; //Before the last write to CTRL
	LineEvent _nextEvent = LineEvent::LineStart;

	DmaState _dmaState = DmaState::Idle;
	bool _isZoneLoad = false;
	uint64_t _dmaClock = 0;
	uint32_t _nmiCycles = 0;

	//Only used while the objects of a line are read
	uint64_t _fetchClock = 0;
	uint64_t _lineResetClock = 0;
	uint8_t _palette = 0;
	uint8_t _cellPosition = 0;

	uint8_t _lineRam[2][256] = {}; //160 cells are visible, 5 bits each: palette (3), color (2)
	uint8_t _writeBuffer = 0;

	uint8_t _cellColors[2][32] = {}; //Colors of the left and right halves of a cell
	bool _colorsChanged = true;
	uint32_t _renderedPixels = 0;

	uint32_t _screenHeight = ScreenHeightNtsc;
	uint16_t* _outputBuffers[2] = {};
	uint16_t* _currentBuffer = nullptr;

	__forceinline uint8_t ReadDma(uint16_t addr);

	void SetNextEvent(LineEvent evt, uint32_t cycle);
	void ProcessEvent();
	void ProcessLineStart();
	void ProcessLineReset();
	void RequestDma(bool isZoneLoad);

	bool IsDmaEnabled() { return (_state.Ctrl & 0x60) == 0x40; }
	//The end of the line has no effect if it happens during the write to WSYNC: the CPU waits for the next one
	bool IsLateSync() { return _syncWriteClock + 5 >= _nextEventClock; }
	bool IsPictureLine() { return _state.Scanline >= VblankLines; }
	uint32_t GetLineCount() { return VblankLines + _screenHeight; }

	void LoadZone();
	void ProcessDisplayList();
	bool ProcessObject(uint16_t graphicsAddr, uint8_t width, bool isIndirect);
	__forceinline bool RunFetchClocks(uint32_t count);
	__forceinline bool IsHole(uint16_t addr);
	void WriteCells(uint8_t data);

	void UpdateColors();
	void Render(uint32_t endPixel);
	void RenderUntil(uint32_t delay);

public:
	AtariMaria(Emulator* emu, AtariConsole* console);
	~AtariMaria();

	void SetMemoryManager(Atari7800MemoryManager* memoryManager) { _memoryManager = memoryManager; }
	void SetRegion(bool isPal);
	void ResetClock();

	__forceinline void Run(uint32_t clocks)
	{
		_clock += clocks;
		while(_clock >= _nextEventClock) {
			ProcessEvent();
		}
	}
	void RunDebug(uint32_t clocks);

	//Called for each CPU cycle, when the CPU accesses the bus
	__forceinline void ProcessCpuCycle(uint32_t phase1Length)
	{
		if(_dmaState != DmaState::Idle) {
			if(_dmaState == DmaState::Requested) {
				_dmaState = DmaState::Stopping;
			} else if(_dmaState == DmaState::Stopping) {
				_dmaState = DmaState::Ready;
				_dmaClock = _clock - phase1Length + 4;
			}
		}
	}

	bool IsDmaReady() { return _dmaState == DmaState::Ready; }

	//Reads the objects of a line, and returns how many clocks after the CPU's last access the HALT line is released
	int32_t ExecDma();

	//Whether the interrupt (NMI) line is active for this CPU cycle
	bool IsNmiActive() { return _nmiCycles && _nmiCycles--; }

	//WSYNC: whether the CPU has to repeat its current read. It checks the RDY line at the end of its cycles.
	bool IsWaitingForSync(uint32_t clocksLeft)
	{
		return _state.WaitSync && !(_nextEvent == LineEvent::LineReset && _clock + clocksLeft >= _nextEventClock && !IsLateSync());
	}

	uint8_t Read(uint8_t addr, uint8_t openBus);
	void Write(uint8_t addr, uint8_t value);

	uint64_t GetClock() { return _clock; }
	AtariMariaState& GetState();
	void SetState(AtariMariaState& state);

	uint32_t GetFrameCount() override { return _state.FrameCount; }
	uint16_t GetScanline() override { return _state.Scanline; }
	uint16_t GetCycle() override { return (uint16_t)(_clock - _lineClock); }
	bool IsVblank() override { return _state.Vblank; }
	uint32_t GetCyclesPerLine() override { return ClocksPerLine; }
	uint32_t GetFirstVisibleCycle() override { return FirstPixelClock; }
	uint32_t GetScreenWidth() override { return ScreenWidth; }
	uint32_t GetScreenHeight() override { return _screenHeight; }
	uint32_t GetFirstVisibleLine() override { return VblankLines; }
	uint32_t GetLinesLastFrame() override { return GetLineCount(); }
	uint16_t* GetScreenBuffer(bool previousBuffer) override;
	void DebugSendFrame() override;

	void Serialize(Serializer& s) override;
};
