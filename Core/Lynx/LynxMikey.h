#pragma once
#include "pch.h"
#include "Lynx/LynxTypes.h"
#include "Utilities/ISerializable.h"

class Emulator;
class LynxApu;
class LynxCart;
class LynxConsole;
class LynxCpu;
class LynxMemoryManager;
class LynxSuzy;

// Mikey: timers, display, interrupts, serial port, and the 4 sound channels.
//
// Ported from Gearlynx (src/mikey*, src/lcd_screen*, Copyright (c) 2025 Ignacio Sanchez, GPL v3 or later). The timing
// comes from its measurements of a real console with a logic analyzer. The ComLynx cable is not emulated: the serial port
// only receives what it sends, as on a console without cable.
class LynxMikey final : public ISerializable
{
public:
	static constexpr uint32_t ScreenWidth = 160;
	static constexpr uint32_t ScreenHeight = 102;
	static constexpr uint32_t PixelCount = ScreenWidth * ScreenHeight;
	static constexpr uint32_t PixelLength = 12;

private:
	//The timers are updated one after the other: units 0-7 are the timers, and 8-11 the sound channels
	static constexpr int UnitCount = 12;

	struct DisplayState
	{
		uint32_t LineClock;
		uint32_t FirstPixelClock;
		uint32_t NextPixelClock;
		uint32_t PixelCount;
		uint32_t Line;

		uint32_t NextDmaClock;
		uint32_t DmaCount;
		uint16_t DmaAddress;

		//The memory is read in advance: one half of the buffer is filled while the other one is displayed
		uint8_t Buffer[32];
		uint8_t WritePosition;
		uint8_t ReadPosition;
	};

	struct UartState
	{
		uint8_t Prescaler;

		bool TxActive;
		uint16_t TxBits;
		uint8_t TxBitIndex;
		bool TxHoldValid;
		uint8_t TxHoldData;
		bool TxIsChained;

		//Number of bits until these events
		uint8_t TxStartDelay;
		uint8_t TxReadyDelay;
		uint8_t TxEmptyDelay;
		bool TxEmptyPending;

		uint8_t RxPhase; //0: idle, 1: data, 2: parity, 3: stop bit
		uint8_t RxBitIndex;
		uint8_t RxShift;
		bool RxParity;
		uint32_t RxAge; //Clocks since the last byte

		//Received bytes that were not read yet
		uint8_t QueueData[2];
		uint8_t QueueFlags[2];
		uint8_t QueueHead;
		uint8_t QueueCount;
	};

	Emulator* _emu = nullptr;
	LynxConsole* _console = nullptr;
	LynxCpu* _cpu = nullptr;
	LynxApu* _apu = nullptr;
	LynxCart* _cart = nullptr;
	LynxSuzy* _suzy = nullptr;
	LynxMemoryManager* _memoryManager = nullptr;
	uint8_t* _workRam = nullptr;

	LynxMikeyState _state = {};
	DisplayState _display = {};
	UartState _uart = {};

	uint64_t _clock = 0;
	bool _isSuzyDone = true;
	bool _rest = false;
	bool _isUartTestMode = false;
	bool _isFrameDone = false;
	uint32_t _refreshClock = 0;
	uint32_t _lineRemainder = 0; //Clocks left to process when a line starts
	bool _isNewLine = false; //For the debugger

	//The prescalers of all the timers come from the same counter
	uint32_t _phase = 0;
	uint32_t _nextSourceClock = 1;
	uint8_t _activeSources = 0;
	uint16_t _sourceUnits[7] = {}; //Units that use each prescaler
	uint16_t _serviceMask = 0; //Units that have to handle the clocks they received from another one
	uint16_t _statusMask = 0; //Units whose status bits have to be cleared when their turn comes

	uint16_t* _outputBuffers[2] = {};
	uint16_t* _currentBuffer = nullptr;

	static bool IsLinked(uint8_t control) { return (control & 0x07) == 0x07; }

	uint8_t GetControl(int unit) { return unit < 8 ? _state.Timers[unit].ControlA : _state.Channels[unit - 8].Control; }
	uint8_t& GetStatus(int unit) { return unit < 8 ? _state.Timers[unit].ControlB : _state.Channels[unit - 8].Other; }
	uint8_t& GetCounter(int unit) { return unit < 8 ? _state.Timers[unit].Counter : _state.Channels[unit - 8].Counter; }
	uint8_t GetBackup(int unit) { return unit < 8 ? _state.Timers[unit].Backup : _state.Channels[unit - 8].Backup; }
	uint32_t& GetPendingClocks(int unit) { return unit < 8 ? _state.Timers[unit].PendingClocks : _state.Channels[unit - 8].PendingClocks; }

	void SetControl(int unit, uint8_t value);
	void UpdateSources();
	uint32_t GetSourceDistance();
	uint32_t GetServiceDistance();
	void UpdateServiceMask(int unit);
	void UpdateStatusMask(int unit);
	void ClearStatus(uint32_t clocks);

	void RunTimers(uint32_t clocks);
	void ClockSource(int prescaler);
	void ServiceUnit(int unit);
	bool Count(int unit);

	void ClockChannel(int channel);
	void UpdateTapMask(int channel);
	void UpdateLfsr(int channel);

	uint8_t PeekIoData();
	void UpdateCartInput();
	void UpdateIrq();

	void UpdateLineTiming();
	void RunDisplay(uint32_t clocks);
	void ProcessLineStart();
	void ReadDisplayMemory();
	void DrawPixel();
	void ProcessEndOfFrame();
	void ProcessDebuggerCycles();

	uint8_t ReadUartData();
	void WriteUartControl(uint8_t value);
	void WriteUartData(uint8_t value);
	void UpdateUartIrq();
	void UpdateReceivedByte();
	void PushReceivedByte(uint8_t data, uint8_t flags);
	void StartByte(uint8_t data);
	bool GetTxLevel();
	void ReceiveBit(bool level);
	void ClockUart();

public:
	LynxMikey(Emulator* emu, LynxConsole* console, LynxApu* apu, LynxCart* cart);
	~LynxMikey();

	void Init(LynxCpu* cpu, LynxSuzy* suzy, LynxMemoryManager* memoryManager, uint8_t* workRam);

	void Exec(uint32_t clocks);

	//Called by the sprite engine when it's done, which wakes the CPU up
	void SetSuzyDone();

	//Timers and sound channels can only be accessed when their turn comes. Returns the number of clocks to wait, elapsed
	//clocks after the last call to Exec.
	__forceinline uint32_t GetAccessDelay(uint8_t addr, uint32_t elapsed)
	{
		uint32_t unit = addr < 0x20 ? (addr >> 2) : (addr >> 3) + 4;
		return (unit - _phase - elapsed) & 0x0F;
	}

	uint8_t Read(uint8_t addr);
	uint8_t Peek(uint8_t addr);
	void Write(uint8_t addr, uint8_t value);

	LynxMikeyState& GetState() { return _state; }
	uint32_t GetFrameCount() { return _state.FrameCount; }
	uint16_t GetScanline() { return _state.Scanline; }
	uint16_t GetCycle() { return _state.Cycle; }
	uint16_t GetLineCount() { return _state.LineCount; }
	uint16_t GetCyclesPerLine() { return (uint16_t)std::max<uint32_t>(1, _state.LineLength / PixelLength); }
	uint64_t GetClock() { return _clock; }
	bool IsPoweredOn() { return (_state.SysCtl1 & 0x02) != 0; }
	double GetFps();

	//The lines that were not drawn yet still contain the previous frame
	uint16_t* GetScreenBuffer() { return _currentBuffer; }

	//Ends the current frame. Used when the game doesn't generate one (e.g. it stopped the timers).
	void ForceEndOfFrame();
	void DebugSendFrame();

	void Serialize(Serializer& s) override;
};
