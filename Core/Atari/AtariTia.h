#pragma once
#include "pch.h"
#include "Atari/AtariTypes.h"
#include "Atari/AtariTiaObjects.h"
#include "Atari/AtariVideo.h"
#include "Utilities/ISerializable.h"

class Emulator;
class AtariConsole;
class AtariControlManager;
class AtariFormatDetector;

namespace AtariTiaReg
{
	enum AtariTiaReg : uint8_t
	{
		VSYNC = 0x00,
		VBLANK = 0x01,
		WSYNC = 0x02,
		RSYNC = 0x03,
		NUSIZ0 = 0x04,
		NUSIZ1 = 0x05,
		COLUP0 = 0x06,
		COLUP1 = 0x07,
		COLUPF = 0x08,
		COLUBK = 0x09,
		CTRLPF = 0x0A,
		REFP0 = 0x0B,
		REFP1 = 0x0C,
		PF0 = 0x0D,
		PF1 = 0x0E,
		PF2 = 0x0F,
		RESP0 = 0x10,
		RESP1 = 0x11,
		RESM0 = 0x12,
		RESM1 = 0x13,
		RESBL = 0x14,
		AUDC0 = 0x15,
		AUDC1 = 0x16,
		AUDF0 = 0x17,
		AUDF1 = 0x18,
		AUDV0 = 0x19,
		AUDV1 = 0x1A,
		GRP0 = 0x1B,
		GRP1 = 0x1C,
		ENAM0 = 0x1D,
		ENAM1 = 0x1E,
		ENABL = 0x1F,
		HMP0 = 0x20,
		HMP1 = 0x21,
		HMM0 = 0x22,
		HMM1 = 0x23,
		HMBL = 0x24,
		VDELP0 = 0x25,
		VDELP1 = 0x26,
		VDELBL = 0x27,
		RESMP0 = 0x28,
		RESMP1 = 0x29,
		HMOVE = 0x2A,
		HMCLR = 0x2B,
		CXCLR = 0x2C,

		//Not registers: writing to GRPx also updates the delayed copy of other objects
		LatchP0 = 0x40,
		LatchP1 = 0x41,
		LatchBall = 0x42
	};
}

// Atari 2600/7800 TIA: video and sound chip. The 7800 only uses its sound and its inputs.
//
// Emulated one color clock at a time (228 per scanline: 68 of horizontal blank, then 160 pixels).
// Register writes reach each part of the chip after its own delay, as on the real chip.
//
// Ported from Stella (src/emucore/tia: TIA, DelayQueue, Audio, frame-manager/FrameManager).
// Copyright (c) 1995-2026 by Bradford W. Mott, Stephen Anthony and the Stella Team
// (TIA emulation by Christian Speckner). Stella is distributed under the terms of the GNU General
// Public License version 2 or any later version; this file, as part of MesenCE, under version 3.
class AtariTia final : public AtariVideo, public ISerializable
{
public:
	static constexpr uint32_t ClocksPerLine = 228;
	static constexpr uint32_t HblankClocks = 68;
	static constexpr uint32_t VisibleClocks = 160;

	//Each TIA pixel is 2 pixels wide in the output
	static constexpr uint32_t ScreenWidth = 320;
	static constexpr uint32_t ScreenHeightNtsc = 228;
	static constexpr uint32_t ScreenHeightPal = 274;
	static constexpr uint32_t MaxScreenHeight = ScreenHeightPal;

private:
	//A frame starts when the vertical sync signal ends
	enum class FrameState : uint8_t
	{
		WaitForVsyncStart,
		WaitForVsyncEnd,
		WaitForPicture,
		Picture
	};

	static constexpr uint32_t DelaySlots = 8;
	static constexpr uint32_t WritesPerSlot = 8;
	static constexpr uint32_t MaxVsyncLines = 50;
	static constexpr uint32_t MaxSamples = 4000;

	Emulator* _emu = nullptr;
	AtariConsole* _console = nullptr;
	AtariControlManager* _controlManager = nullptr;

	AtariTiaState _state = {};

	AtariTiaPlayer _players[2];
	AtariTiaMissile _missiles[2];
	AtariTiaBall _ball;
	AtariTiaPlayfield _playfield;
	AtariTiaAudioChannel _channels[2];
	AtariTiaPotInput _pots[4];
	AtariPotLine _potLines[4] = {};

	uint8_t _pendingRegs[DelaySlots * WritesPerSlot] = {};
	uint8_t _pendingValues[DelaySlots * WritesPerSlot] = {};
	uint8_t _pendingWriteCount[DelaySlots] = {};
	uint8_t _delaySlot = 0;
	uint8_t _totalPendingWrites = 0;

	uint64_t _clock = 0;
	bool _hblank = true;
	bool _extendedHblank = false;
	bool _movementInProgress = false;
	uint32_t _movementClock = 0;
	int16_t _cycleOffset = 0; //Set by RSYNC until the end of the line
	bool _cpuHalted = false;

	bool _latchedInputs = false;
	uint8_t _inputLatch[2] = { 0x80, 0x80 };
	bool _potsDumped = false;

	FrameState _frameState = FrameState::WaitForVsyncStart;
	uint32_t _lineInState = 0;
	uint32_t _vsyncLineCount = 0;
	bool _vsyncPending = false;
	uint32_t _vsyncPendingLines = 0;
	uint32_t _y = 0;
	uint32_t _drawnLines = 0;
	uint32_t _linesLastFrame = 262;
	uint32_t _timingLines = 262;

	//Replaces the frame logic when the TV format of the game is being detected
	AtariFormatDetector* _formatDetector = nullptr;

	bool _is60Hz = true;
	uint32_t _screenHeight = ScreenHeightNtsc;
	uint32_t _firstLine = 23;
	uint32_t _frameLines = 262;

	uint16_t* _outputBuffers[2] = {};
	uint16_t* _currentBuffer = nullptr;
	uint16_t* _currentRow = nullptr;

	uint8_t _audioCounter = 0;
	uint32_t _audioSum[2] = {};
	uint32_t _audioSumCount = 0;
	int16_t* _soundBuffer = nullptr;
	uint32_t _sampleCount = 0;
	int16_t _mixingTable[31] = {};
	double _filteredSample = 0;
	int16_t _prevSample = 0;
	uint32_t* _channelVolumes = nullptr;
	std::function<void(int16_t sample)> _audioObserver;

	__forceinline void ExecClock();
	__forceinline void TickMovement();
	__forceinline void TickHblank();
	__forceinline void TickVisible();
	__forceinline void UpdateCollisions();
	__forceinline void DrawPixel(uint32_t x);
	__forceinline void TickAudio();

	void ProcessAudioEvent();
	void AddSample();
	void PushWrite(uint8_t reg, uint8_t value, uint8_t delay);
	void ProcessPendingWrites();
	void ProcessDelayedWrite(uint8_t reg, uint8_t value);
	void NextLine();
	void ProcessRsync();
	uint8_t GetResetCounter();

	void SetVsync(bool active);
	void SetFrameState(FrameState state);
	void ProcessFrameLine();
	void ProcessEndOfFrame();
	void UpdateTimingLines();

	double GetPotClockRate();
	uint8_t GetInput(uint8_t index, bool updateLatch);
	uint8_t GetScreenX();

public:
	AtariTia(Emulator* emu, AtariConsole* console, AtariControlManager* controlManager);
	~AtariTia();

	//The TV picture has fewer lines on 60 Hz TVs (NTSC, PAL60) than on 50 Hz ones
	void SetFrameLayout(bool is60Hz);
	bool Is60Hz() { return _is60Hz; }
	void SetFormatDetector(AtariFormatDetector* detector) { _formatDetector = detector; }

	//Start of a scanline, for the picture and the sound
	void ResetClock();

	//Must be called when something changes on the lines used by the paddles and the keypads
	void UpdatePots();

	//Runs the chip for one CPU cycle (3 color clocks)
	void ExecCpuCycle();

	//Runs the sound channels only, until the specified color clock
	void RunAudio(uint64_t endClock);

	//WSYNC: the CPU is paused until the start of the next scanline
	bool IsCpuHalted() { return _cpuHalted; }

	uint8_t Read(uint8_t addr, uint8_t openBus);
	uint8_t Peek(uint8_t addr, uint8_t openBus);
	void Write(uint8_t addr, uint8_t value);

	AtariTiaState& GetState();
	void SetState(AtariTiaState& state);
	uint32_t GetFrameCount() override { return _state.FrameCount; }
	uint16_t GetScanline() override { return _state.Scanline; }
	uint16_t GetCycle() override { return _state.Cycle; }
	bool IsVblank() override { return _state.Vblank; }
	uint32_t GetCyclesPerLine() override { return ClocksPerLine; }
	uint32_t GetFirstVisibleCycle() override { return HblankClocks; }
	uint32_t GetScreenWidth() override { return ScreenWidth; }
	uint32_t GetScreenHeight() override { return _screenHeight; }
	uint32_t GetFirstVisibleLine() override { return _firstLine; }
	uint32_t GetLinesLastFrame() override { return _linesLastFrame; }

	//Lines per frame used to time the emulation: games are free to use any number
	uint32_t GetTimingLines() { return _timingLines; }

	uint16_t* GetScreenBuffer(bool previousBuffer) override;
	void DebugSendFrame() override;

	void SetChannelVolumes(uint32_t* volumes) { _channelVolumes = volumes; }
	void PlayQueuedAudio();

	//Receives the chip's output before the filter and the volume settings (for tests)
	void SetAudioObserver(std::function<void(int16_t sample)> observer) { _audioObserver = observer; }

	void Serialize(Serializer& s) override;
};
