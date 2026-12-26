#include "pch.h"
#include "Lynx/LynxMikey.h"
#include "Lynx/LynxApu.h"
#include "Lynx/LynxCart.h"
#include "Lynx/LynxConsole.h"
#include "Lynx/LynxCpu.h"
#include "Lynx/LynxMemoryManager.h"
#include "Lynx/LynxSuzy.h"
#include "Shared/Emulator.h"
#include "Shared/EventType.h"
#include "Shared/RenderedFrame.h"
#include "Shared/Video/VideoDecoder.h"
#include "Utilities/BitUtilities.h"
#include "Utilities/Serializer.h"

namespace
{
	//Prescalers: number of clocks between 2 ticks, and when they occur
	constexpr uint32_t SourcePeriods[7] = { 16, 32, 64, 128, 256, 512, 1024 };
	constexpr uint32_t SourcePhases[7] = { 1, 17, 56, 120, 120, 376, 897 };

	//Unit clocked by each one, when it is linked: timers 0-2-4 and 1-3-5-7, then the sound channels, then timer 1
	constexpr int8_t LinkedUnits[12] = { 2, 3, 4, 5, -1, 7, -1, 8, 9, 10, 11, 1 };

	constexpr uint32_t PictureLength = LynxMikey::ScreenWidth * LynxMikey::PixelLength;
	constexpr uint32_t DmaPerLine = 10;
	constexpr uint32_t DmaInterval = 192;
	constexpr uint32_t DmaLength = 28;
	constexpr uint32_t RefreshInterval = 256;
	constexpr uint32_t RefreshLength = 4;

	//The serial port can only keep a second byte after 800 microseconds
	constexpr uint32_t UartHoldTime = 16 * 800;

	//Lines used when the game asks for less than 102 of them
	constexpr uint8_t FullPictureLines = 104;

	uint8_t GetParity(uint8_t value)
	{
		value ^= value >> 4;
		value ^= value >> 2;
		value ^= value >> 1;
		return value & 0x01;
	}
}

namespace TimerControl
{
	enum TimerControl : uint8_t
	{
		Count = 0x08,
		Reload = 0x10,
		Integrate = 0x20, //Sound channels only
		ResetDone = 0x40,
		EnableIrq = 0x80 //Timers only
	};
}

namespace TimerStatus
{
	enum TimerStatus : uint8_t
	{
		BorrowOut = 0x01,
		BorrowIn = 0x02,
		LastClock = 0x04,
		Done = 0x08
	};
}

namespace UartControl
{
	enum UartControl : uint8_t
	{
		EvenParity = 0x01,
		Break = 0x02,
		ResetErrors = 0x08,
		EnableParity = 0x10,
		EnableRxIrq = 0x40,
		EnableTxIrq = 0x80
	};
}

namespace UartFlags
{
	enum UartFlags : uint8_t
	{
		ParityBit = 0x01,
		ParityError = 0x02,
		FramingError = 0x04,
		Break = 0x08
	};
}

LynxMikey::LynxMikey(Emulator* emu, LynxConsole* console, LynxApu* apu, LynxCart* cart)
{
	_emu = emu;
	_console = console;
	_apu = apu;
	_cart = cart;

	for(int i = 0; i < 2; i++) {
		_outputBuffers[i] = new uint16_t[PixelCount];
		memset(_outputBuffers[i], 0, PixelCount * sizeof(uint16_t));
	}
	_currentBuffer = _outputBuffers[0];

	_state.SysCtl1 = 0x02;
	for(int i = 0; i < 16; i++) {
		_state.Palette[i] = 0xFFF;
	}
	_state.Uart.TxReady = true;
	_state.Uart.TxEmpty = true;
	UpdateSources();
	UpdateLineTiming();
}

LynxMikey::~LynxMikey()
{
	delete[] _outputBuffers[0];
	delete[] _outputBuffers[1];
}

void LynxMikey::Init(LynxCpu* cpu, LynxSuzy* suzy, LynxMemoryManager* memoryManager, uint8_t* workRam)
{
	_cpu = cpu;
	_suzy = suzy;
	_memoryManager = memoryManager;
	_workRam = workRam;
}

void LynxMikey::Exec(uint32_t clocks)
{
	RunDisplay(clocks);

	if(_uart.RxAge < UartHoldTime) {
		_uart.RxAge += clocks;
	}
	if(_uart.TxEmptyPending) {
		_uart.TxEmptyPending = false;
		_state.Uart.TxEmpty = true;
	}

	RunTimers(clocks);
	UpdateIrq();

	if(_isFrameDone) {
		ProcessEndOfFrame();
	}

	if(_emu->IsDebugging()) {
		ProcessDebuggerCycles();
	} else {
		_isNewLine = false;
		_state.Cycle = (uint16_t)(_display.LineClock / PixelLength);
	}
}

//The chip runs after each instruction of the CPU: tell the debugger about all the cycles in between
void LynxMikey::ProcessDebuggerCycles()
{
	uint16_t cycle = (uint16_t)(_display.LineClock / PixelLength);
	if(_isNewLine) {
		_isNewLine = false;
		_state.Cycle = 0;
		if(_state.Scanline == 0) {
			_emu->ProcessEvent(EventType::StartFrame, CpuType::Lynx);
		}
		_emu->ProcessPpuCycle<CpuType::Lynx>();
	}
	while(_state.Cycle < cycle) {
		_state.Cycle++;
		_emu->ProcessPpuCycle<CpuType::Lynx>();
	}
}

void LynxMikey::ForceEndOfFrame()
{
	_emu->ProcessEvent(EventType::StartFrame, CpuType::Lynx);
	ProcessEndOfFrame();
}

void LynxMikey::DebugSendFrame()
{
	RenderedFrame frame(_currentBuffer, ScreenWidth, ScreenHeight, 1.0, _state.FrameCount);
	_emu->GetVideoDecoder()->UpdateFrame(frame, false, false);
}

void LynxMikey::ProcessEndOfFrame()
{
	_isFrameDone = false;
	uint16_t* completedFrame = _currentBuffer;
	_currentBuffer = _currentBuffer == _outputBuffers[0] ? _outputBuffers[1] : _outputBuffers[0];

	//Lines that aren't drawn anymore keep their last content
	memcpy(_currentBuffer, completedFrame, PixelCount * sizeof(uint16_t));
	_console->ProcessEndOfFrame(completedFrame, _state.FrameCount);
}

void LynxMikey::UpdateIrq()
{
	bool irq = (_state.IrqPending & _state.IrqMask) != 0;
	_cpu->SetIrqLine(irq);
	if(irq) {
		_cpu->SetHalted(false);
	}
}

void LynxMikey::SetSuzyDone()
{
	_isSuzyDone = true;
	_cpu->SetHalted(false);
}

//-------------------------------------------- Timers --------------------------------------------

uint32_t LynxMikey::GetSourceDistance()
{
	uint32_t distance = 1024;
	for(uint32_t i = 0; i < 7; i++) {
		if(_activeSources & (1 << i)) {
			distance = std::min(distance, ((SourcePhases[i] - _phase - 1) & (SourcePeriods[i] - 1)) + 1);
		}
	}
	return distance;
}

uint32_t LynxMikey::GetServiceDistance()
{
	if(!_serviceMask) {
		return UINT32_MAX;
	}

	//Number of clocks until the turn of the next unit
	uint32_t slot = (_phase + 1) & 0x0F;
	uint16_t rotatedMask = (uint16_t)((_serviceMask >> slot) | (_serviceMask << (16 - slot)));
	return BitUtilities::GetLowestBitIndex(rotatedMask) + 1;
}

void LynxMikey::UpdateSources()
{
	_activeSources = _isUartTestMode ? 0x01 : 0;
	for(int i = 0; i < 7; i++) {
		_sourceUnits[i] = 0;
	}
	for(int unit = 0; unit < UnitCount; unit++) {
		uint8_t control = GetControl(unit);
		if((control & TimerControl::Count) && !IsLinked(control)) {
			_sourceUnits[control & 0x07] |= 1 << unit;
			_activeSources |= 1 << (control & 0x07);
		}
	}
	_nextSourceClock = GetSourceDistance();
}

void LynxMikey::UpdateServiceMask(int unit)
{
	uint8_t control = GetControl(unit);
	uint8_t status = GetStatus(unit);
	bool isResetDone = (control & TimerControl::ResetDone) && (status & TimerStatus::Done);
	bool isStopped = !(control & TimerControl::Reload) && (status & TimerStatus::Done);
	bool isActive = (control & TimerControl::Count) && IsLinked(control) && (isResetDone || (GetPendingClocks(unit) > 0 && !isStopped));
	_serviceMask = isActive ? (_serviceMask | (1 << unit)) : (_serviceMask & ~(1 << unit));
}

void LynxMikey::UpdateStatusMask(int unit)
{
	bool isActive = (GetStatus(unit) & (TimerStatus::BorrowIn | TimerStatus::BorrowOut)) != 0;
	_statusMask = isActive ? (_statusMask | (1 << unit)) : (_statusMask & ~(1 << unit));
}

//Each unit clears its borrow flags when its turn comes, during the next clocks
void LynxMikey::ClearStatus(uint32_t clocks)
{
	if(!_statusMask || !clocks) {
		return;
	}

	uint16_t units = _statusMask;
	if(clocks < 16) {
		uint32_t range = ((1 << clocks) - 1) << ((_phase + 1) & 0x0F);
		units &= range | (range >> 16);
	}
	_statusMask &= ~units;
	for(int unit = 0; units; unit++, units >>= 1) {
		if(units & 0x01) {
			GetStatus(unit) &= ~(TimerStatus::BorrowIn | TimerStatus::BorrowOut);
		}
	}
}

void LynxMikey::RunTimers(uint32_t clocks)
{
	while(clocks > 0) {
		uint32_t distance = std::min(_nextSourceClock, GetServiceDistance());
		if(distance > clocks) {
			//Nothing to do before the end
			ClearStatus(clocks);
			_nextSourceClock -= clocks;
			_clock += clocks;
			_phase = (_phase + clocks) & 0x3FF;
			return;
		}

		ClearStatus(distance - 1);
		_nextSourceClock -= distance;
		_clock += distance;
		_phase = (_phase + distance) & 0x3FF;
		clocks -= distance;

		uint32_t slot = _phase & 0x0F;
		if(_nextSourceClock == 0) {
			_lineRemainder = clocks;
			if(slot == 1) {
				if(_isUartTestMode) {
					ClockUart();
				}
				ClockSource(0);
				if((_phase & 0x1F) == SourcePhases[1]) {
					ClockSource(1);
				}
				if(_phase == SourcePhases[6]) {
					ClockSource(6);
				}
			} else {
				for(int i = 2; i < 6; i++) {
					if((_phase & (SourcePeriods[i] - 1)) == SourcePhases[i]) {
						ClockSource(i);
					}
				}
			}
			_lineRemainder = 0;
			_nextSourceClock = GetSourceDistance();
		}

		if(slot < UnitCount) {
			if(_statusMask & (1 << slot)) {
				_statusMask &= ~(1 << slot);
				GetStatus(slot) &= ~(TimerStatus::BorrowIn | TimerStatus::BorrowOut);
			}
			if(_serviceMask & (1 << slot)) {
				ServiceUnit(slot);
			}
		}
	}
}

void LynxMikey::ClockSource(int prescaler)
{
	uint16_t units = _sourceUnits[prescaler];
	for(int unit = 0; units; unit++, units >>= 1) {
		if(!(units & 0x01)) {
			continue;
		}

		uint8_t control = GetControl(unit);
		uint8_t& status = GetStatus(unit);
		status &= ~(TimerStatus::BorrowIn | TimerStatus::BorrowOut);
		if(control & TimerControl::ResetDone) {
			status &= ~TimerStatus::Done;
		}
		if((control & TimerControl::Reload) || !(status & TimerStatus::Done)) {
			status |= TimerStatus::BorrowIn;
			Count(unit);
		}
		UpdateStatusMask(unit);
	}
}

//A linked unit handles the clocks it received when its turn comes
void LynxMikey::ServiceUnit(int unit)
{
	uint8_t control = GetControl(unit);
	uint8_t& status = GetStatus(unit);
	status &= ~(TimerStatus::BorrowIn | TimerStatus::BorrowOut);
	if(control & TimerControl::ResetDone) {
		status &= ~TimerStatus::Done;
	}
	if((control & TimerControl::Reload) || !(status & TimerStatus::Done)) {
		uint32_t& pendingClocks = GetPendingClocks(unit);
		uint32_t clocks = pendingClocks;
		pendingClocks = 0;
		if(clocks > 0) {
			status |= TimerStatus::BorrowIn;
		}
		while(clocks > 0 && Count(unit)) {
			clocks--;
		}
	}
	UpdateStatusMask(unit);
	UpdateServiceMask(unit);
}

//Returns false once the timer is stopped
bool LynxMikey::Count(int unit)
{
	uint8_t control = GetControl(unit);
	uint8_t& status = GetStatus(unit);
	uint8_t& counter = GetCounter(unit);
	if(counter > 0) {
		counter--;
		if(!IsLinked(control)) {
			status &= ~TimerStatus::LastClock;
		}
		return true;
	}

	status |= TimerStatus::BorrowOut | TimerStatus::Done;
	if(!IsLinked(control)) {
		status |= TimerStatus::LastClock;
	}

	int linkedUnit = LinkedUnits[unit];
	if(linkedUnit >= 0) {
		GetPendingClocks(linkedUnit)++;
		GetStatus(linkedUnit) |= TimerStatus::BorrowIn;
		_statusMask |= 1 << linkedUnit;
		UpdateServiceMask(linkedUnit);
	}

	bool reload = (control & TimerControl::Reload) != 0;
	if(reload) {
		counter = GetBackup(unit);
	}

	if(unit >= 8) {
		ClockChannel(unit - 8);
	} else {
		//Timer 4 is the clock of the serial port, which has its own interrupts
		if((control & TimerControl::EnableIrq) && unit != 4) {
			_state.IrqPending |= 1 << unit;
		}

		if(unit == 0) {
			ProcessLineStart();
		} else if(unit == 4 && !_isUartTestMode) {
			ClockUart();
		}
	}
	return reload;
}

void LynxMikey::SetControl(int unit, uint8_t value)
{
	uint8_t previousValue = GetControl(unit);
	if(unit < 8) {
		_state.Timers[unit].ControlA = value;
	} else {
		_state.Channels[unit - 8].Control = value;
	}

	bool isStarted = !(previousValue & TimerControl::Count) && (value & TimerControl::Count);
	if(((previousValue ^ value) & 0x07) || isStarted) {
		GetPendingClocks(unit) = 0;
	}
	if(value & TimerControl::ResetDone) {
		GetStatus(unit) &= ~TimerStatus::Done;
	}

	UpdateServiceMask(unit);
	UpdateSources();
}

//-------------------------------------------- Sound ---------------------------------------------

void LynxMikey::UpdateTapMask(int channel)
{
	//The shift register's bits 0-5, 7, 10 and 11 can be used
	LynxAudioChannelState& ch = _state.Channels[channel];
	ch.TapMask = (ch.Feedback & 0x3F) | ((ch.Feedback & 0xC0) << 4) | (ch.Control & 0x80);
}

void LynxMikey::UpdateLfsr(int channel)
{
	LynxAudioChannelState& ch = _state.Channels[channel];
	ch.Lfsr = ch.LfsrLow | ((ch.Other & 0xF0) << 4);
}

void LynxMikey::ClockChannel(int channel)
{
	LynxAudioChannelState& ch = _state.Channels[channel];
	uint16_t taps = ch.Lfsr & ch.TapMask;
	bool isPositive = GetParity((uint8_t)(taps ^ (taps >> 8))) == 0;
	ch.Lfsr = ((ch.Lfsr << 1) & 0xFFE) | (isPositive ? 1 : 0);
	ch.LfsrLow = (uint8_t)ch.Lfsr;
	ch.Other = (ch.Other & 0x0F) | ((ch.Lfsr >> 4) & 0xF0);

	int output = isPositive ? (int8_t)ch.Volume : -(int8_t)ch.Volume;
	if(ch.Control & TimerControl::Integrate) {
		output += (int8_t)ch.Output;
	}
	ch.Output = (uint8_t)std::clamp(output, -128, 127);
	_apu->UpdateOutput(_clock, _state);
}

//------------------------------------------- Display --------------------------------------------

void LynxMikey::UpdateLineTiming()
{
	uint8_t control = _state.Timers[0].ControlA;
	_state.LineLength = IsLinked(control) ? 0 : ((_state.Timers[0].Backup + 1) * SourcePeriods[control & 0x07]);

	//The picture is sent at the end of the line
	_display.FirstPixelClock = _state.LineLength > PictureLength ? (_state.LineLength - PictureLength) : 0;
}

void LynxMikey::RunDisplay(uint32_t clocks)
{
	_display.LineClock += clocks;

	if(!_state.InVblank) {
		while(_display.PixelCount < ScreenWidth && _display.NextPixelClock <= _display.LineClock) {
			DrawPixel();
			_display.NextPixelClock += PixelLength;
		}

		while(_display.DmaCount < DmaPerLine && _display.NextDmaClock <= _display.LineClock) {
			ReadDisplayMemory();
			_display.DmaCount++;
			_display.NextDmaClock += DmaInterval;
		}
	}

	//The memory has to be refreshed, unless the display already reads it
	_refreshClock += clocks;
	while(_refreshClock >= RefreshInterval) {
		_refreshClock -= RefreshInterval;
		if(!(_state.DispCtl & 0x01) || _state.InVblank) {
			_memoryManager->AddRefresh(RefreshLength);
		}
	}
}

void LynxMikey::DrawPixel()
{
	uint8_t color = _display.Buffer[_display.ReadPosition];
	_display.ReadPosition = (_display.ReadPosition + 1) & 0x1F;
	_currentBuffer[_display.Line * ScreenWidth + _display.PixelCount] = _state.Palette[color];
	_display.PixelCount++;
}

void LynxMikey::ReadDisplayMemory()
{
	uint8_t* out = _display.Buffer + _display.WritePosition;
	bool isFlipped = (_state.DispCtl & 0x02) != 0;
	int direction = isFlipped ? -1 : 1;
	if(_state.DispCtl & 0x01) {
		for(int i = 0; i < 8; i++) {
			uint8_t value = _workRam[(uint16_t)(_display.DmaAddress + i * direction)];
			out[i * 2] = isFlipped ? (value & 0x0F) : (value >> 4);
			out[i * 2 + 1] = isFlipped ? (value >> 4) : (value & 0x0F);
		}
		_memoryManager->AddDisplayDma(DmaLength);
	} else {
		memset(out, 0, 16);
	}
	_display.DmaAddress += 8 * direction;
	_display.WritePosition ^= 0x10;
}

//Timer 0 counts the clocks of a line, and timer 2 the lines: 0 is the first line of the vertical blank
void LynxMikey::ProcessLineStart()
{
	_refreshClock = 0;
	if(!_state.InVblank) {
		while(_display.PixelCount < ScreenWidth) {
			DrawPixel();
		}
	}

	uint8_t counter = _state.Timers[2].Counter;
	uint8_t lastLine = _state.Timers[2].Backup;
	int firstVisible = lastLine >= FullPictureLines ? (int)ScreenHeight : (lastLine - 2);
	if(counter == 0) {
		_state.InVblank = true;
		_rest = true;
		_isFrameDone = true;
		if(lastLine < FullPictureLines) {
			uint32_t start = std::max(0, firstVisible) * ScreenWidth;
			memset(_currentBuffer + start, 0, (PixelCount - start) * sizeof(uint16_t));
		}
	} else if(counter == lastLine) {
		_rest = false;
	} else if(counter == lastLine - 1) {
		_state.DisplayAddress = _state.DispAdr & 0xFFFC;
	} else if(counter <= firstVisible) {
		_display.Line = firstVisible - counter;
		if(_display.Line == 0) {
			//The picture is displayed upside down from the end of the buffer
			_display.DmaAddress = _state.DisplayAddress | ((_state.DispCtl & 0x02) ? 0x03 : 0x00);
			_display.WritePosition = 0;
			ReadDisplayMemory();
			_state.InVblank = false;
		} else if(_display.Line == 1) {
			_rest = true;
		}

		_display.NextPixelClock = _display.FirstPixelClock;
		_display.PixelCount = 0;
		_display.ReadPosition = 0;
		_display.NextDmaClock = _display.FirstPixelClock + PixelLength;
		_display.DmaCount = 0;
		_display.WritePosition = 0x10;
	}

	int lineCount = lastLine + 1;
	_state.LineCount = (uint16_t)lineCount;
	_state.Scanline = (uint16_t)(((firstVisible - counter) % lineCount + lineCount) % lineCount);
	_display.LineClock = _lineRemainder;
	_isNewLine = true;
}

double LynxMikey::GetFps()
{
	static constexpr double defaultFps = 16000000.0 / (159 * 16 * 105);
	uint32_t frameLength = _state.LineLength * (_state.Timers[2].Backup + 1);
	double fps = frameLength ? (16000000.0 / frameLength) : 0;
	return fps < 20 || fps > 120 ? defaultFps : fps;
}

//------------------------------------------ Serial port -----------------------------------------

void LynxMikey::UpdateUartIrq()
{
	LynxUartState& uart = _state.Uart;
	if(((uart.Control & UartControl::EnableTxIrq) && uart.TxReady) || ((uart.Control & UartControl::EnableRxIrq) && uart.RxReady)) {
		_state.IrqPending |= 0x10;
	}
	UpdateIrq();
}

void LynxMikey::UpdateReceivedByte()
{
	_state.Uart.RxReady = _uart.QueueCount > 0;
	if(_uart.QueueCount > 0) {
		uint8_t flags = _uart.QueueFlags[_uart.QueueHead];
		_state.Uart.RxData = _uart.QueueData[_uart.QueueHead];
		_state.Uart.ParityBit = (flags & UartFlags::ParityBit) != 0;
		_state.Uart.ParityError = (flags & UartFlags::ParityError) != 0;
		_state.Uart.FramingError = (flags & UartFlags::FramingError) != 0;
		_state.Uart.RxBreak = (flags & UartFlags::Break) != 0;
	}
}

void LynxMikey::PushReceivedByte(uint8_t data, uint8_t flags)
{
	bool hasRoom = _uart.QueueCount == 0 || (_uart.QueueCount == 1 && _uart.RxAge >= UartHoldTime);
	if(!hasRoom) {
		_state.Uart.OverrunError = true;
	}

	//The last byte is replaced when there is no room for this one
	uint8_t position = (_uart.QueueHead + _uart.QueueCount - (hasRoom ? 0 : 1)) & 0x01;
	_uart.QueueData[position] = data;
	_uart.QueueFlags[position] = flags;
	_uart.QueueCount += hasRoom ? 1 : 0;
	_uart.RxAge = 0;
	UpdateReceivedByte();
}

void LynxMikey::StartByte(uint8_t data)
{
	//Start bit (0), data, parity, stop bit (1)
	LynxUartState& uart = _state.Uart;
	bool parity = (uart.Control & UartControl::EvenParity) != 0;
	if(uart.Control & UartControl::EnableParity) {
		parity = GetParity(data) == (parity ? 1 : 0);
	}
	_uart.TxBits = (data << 1) | (parity ? 0x200 : 0) | 0x400;
	_uart.TxBitIndex = 0;
	_uart.TxActive = true;
	_uart.TxEmptyDelay = 0;
	_uart.TxEmptyPending = false;
	_uart.TxIsChained = false;
	uart.TxEmpty = false;
	uart.TxReady = false;
}

bool LynxMikey::GetTxLevel()
{
	if(_state.Uart.Control & UartControl::Break) {
		return false;
	}
	return !_uart.TxActive || _uart.TxStartDelay > 0 || _uart.TxBitIndex >= 11 || (_uart.TxBits & (1 << _uart.TxBitIndex));
}

void LynxMikey::ReceiveBit(bool level)
{
	switch(_uart.RxPhase) {
		case 0:
			if(!level) {
				_uart.RxPhase = 1;
				_uart.RxBitIndex = 0;
				_uart.RxShift = 0;
				_uart.RxParity = false;
			}
			break;

		case 1:
			_uart.RxShift |= level ? (1 << _uart.RxBitIndex) : 0;
			_uart.RxBitIndex++;
			if(_uart.RxBitIndex >= 8) {
				_uart.RxPhase = 2;
			}
			break;

		case 2:
			_uart.RxParity = level;
			_uart.RxPhase = 3;
			break;

		case 3: {
			bool parity = (_state.Uart.Control & UartControl::EvenParity) != 0;
			if(_state.Uart.Control & UartControl::EnableParity) {
				parity = GetParity(_uart.RxShift) == (parity ? 1 : 0);
			}

			uint8_t flags = _uart.RxParity ? UartFlags::ParityBit : 0;
			flags |= _uart.RxParity != parity ? UartFlags::ParityError : 0;
			flags |= !level ? UartFlags::FramingError : 0;
			flags |= !level && _uart.RxShift == 0 ? UartFlags::Break : 0;
			PushReceivedByte(_uart.RxShift, flags);
			UpdateUartIrq();
			_uart.RxPhase = 0;
			break;
		}
	}
}

void LynxMikey::ClockUart()
{
	LynxUartState& uart = _state.Uart;
	if(uart.Control & UartControl::Break) {
		uart.TxEmpty = false;
		return;
	}

	//8 clocks per bit
	if(!_isUartTestMode) {
		_uart.Prescaler = (_uart.Prescaler + 1) & 0x07;
		if(_uart.Prescaler != 0) {
			return;
		}
	}

	//The port always receives what it sends
	ReceiveBit(GetTxLevel());

	if(!_uart.TxActive) {
		if(_uart.TxHoldValid) {
			//A byte was written during a break
			if(_uart.TxReadyDelay > 0) {
				_uart.TxReadyDelay--;
				if(_uart.TxReadyDelay > 0) {
					return;
				}
			}
			_uart.TxHoldValid = false;
			StartByte(_uart.TxHoldData);
			uart.TxReady = true;
			UpdateUartIrq();
		} else if(_uart.TxEmptyDelay > 0) {
			_uart.TxEmptyDelay--;
			if(_uart.TxEmptyDelay == 0) {
				uart.TxEmpty = true;
				UpdateUartIrq();
			}
		}
		return;
	}

	if(!uart.TxReady && _uart.TxReadyDelay > 0) {
		_uart.TxReadyDelay--;
		if(_uart.TxReadyDelay == 0) {
			uart.TxReady = true;
			UpdateUartIrq();
		}
	}

	if(_uart.TxStartDelay > 0) {
		_uart.TxStartDelay--;
		return;
	}

	_uart.TxBitIndex++;
	if(_uart.TxBitIndex >= 11) {
		//Send the next byte, if there is one
		_uart.TxActive = false;
		if(_uart.TxHoldValid) {
			_uart.TxHoldValid = false;
			StartByte(_uart.TxHoldData);
			_uart.TxReadyDelay = 0;
			_uart.TxIsChained = true;
		} else {
			_uart.TxEmptyDelay = _uart.TxIsChained ? 0 : 1;
			_uart.TxEmptyPending = _uart.TxIsChained;
			_uart.TxIsChained = false;
			uart.TxEmpty = false;
		}
		uart.TxReady = true;
		UpdateUartIrq();
	}
}

uint8_t LynxMikey::ReadUartData()
{
	uint8_t value = _state.Uart.RxData;
	if(_uart.QueueCount > 0) {
		_uart.QueueHead ^= 1;
		_uart.QueueCount--;
	}
	UpdateReceivedByte();
	UpdateUartIrq();
	return value;
}

void LynxMikey::WriteUartControl(uint8_t value)
{
	LynxUartState& uart = _state.Uart;
	bool wasBreak = (uart.Control & UartControl::Break) != 0;
	uart.Control = value;

	if(value & UartControl::ResetErrors) {
		uart.ParityError = false;
		uart.FramingError = false;
		uart.OverrunError = false;
		uart.RxBreak = false;
	}

	if(value & UartControl::Break) {
		uart.TxEmpty = false;
		uart.TxReady = false;
	} else if(!_uart.TxActive) {
		if(!_uart.TxHoldValid) {
			uart.TxEmpty = true;
			uart.TxReady = true;
		} else if(wasBreak) {
			_uart.TxReadyDelay = 3;
		}
	}

	bool isIrqEnabled = (value & (UartControl::EnableTxIrq | UartControl::EnableRxIrq)) != 0;
	_state.IrqMask = isIrqEnabled ? (_state.IrqMask | 0x10) : (_state.IrqMask & ~0x10);
	UpdateUartIrq();
}

void LynxMikey::WriteUartData(uint8_t value)
{
	if(!_uart.TxActive && !(_state.Uart.Control & UartControl::Break)) {
		StartByte(value);
		_uart.TxStartDelay = 1;
		_uart.TxReadyDelay = 2;
	} else {
		_uart.TxHoldData = value;
		_uart.TxHoldValid = true;
		_state.Uart.TxReady = false;
		_state.Uart.TxEmpty = false;
	}
	UpdateUartIrq();
}

//------------------------------------------- Registers ------------------------------------------

uint8_t LynxMikey::PeekIoData()
{
	//Inputs: power supply (0), no ComLynx cable (2), data from the cartridge (4)
	uint8_t input = 0x05 | (_cart->GetAudioInput() ? 0x10 : 0);
	uint8_t output = _state.IoData & (_rest ? 0x1F : 0x17);
	return (output & _state.IoDir) | (input & ~_state.IoDir);
}

void LynxMikey::UpdateCartInput()
{
	_cart->SetAudioOutput((_state.IoDir & _state.IoData & 0x10) != 0);
}

uint8_t LynxMikey::Read(uint8_t addr)
{
	return addr == 0x8D ? ReadUartData() : Peek(addr);
}

uint8_t LynxMikey::Peek(uint8_t addr)
{
	if(addr < 0x20) {
		LynxTimerState& timer = _state.Timers[addr >> 2];
		switch(addr & 0x03) {
			case 0: return timer.Backup;
			case 1: return timer.ControlA;
			case 2: return timer.Counter;
			case 3: return timer.ControlB;
		}
	} else if(addr < 0x40) {
		LynxAudioChannelState& channel = _state.Channels[(addr >> 3) & 0x03];
		switch(addr & 0x07) {
			case 0: return channel.Volume;
			case 1: return channel.Feedback;
			case 2: return channel.Output;
			case 3: return channel.LfsrLow;
			case 4: return channel.Backup;
			case 5: return channel.Control;
			case 6: return channel.Counter;
			case 7: return channel.Other;
		}
	} else if(addr >= 0xA0 && addr < 0xB0) {
		return (uint8_t)(_state.Palette[addr & 0x0F] >> 8);
	} else if(addr >= 0xB0 && addr < 0xC0) {
		return (uint8_t)_state.Palette[addr & 0x0F];
	}

	switch(addr) {
		default: return 0xFF;

		case 0x40:
		case 0x41:
		case 0x42:
		case 0x43: return _state.Attenuation[addr & 0x03];
		case 0x44: return _state.Panning;
		case 0x50: return _state.Stereo;

		case 0x80:
		case 0x81: return _state.IrqPending;
		case 0x84: return 0x00; //MAGRDY0
		case 0x85: return 0x00; //MAGRDY1
		case 0x86: return 0x80; //AUDIN
		case 0x87: return 0x80; //SYSCTL1
		case 0x88: return 0x02; //MIKEYHREV: Lynx II
		case 0x8B: return PeekIoData();

		case 0x8C:
			return (
				(_state.Uart.ParityBit ? 0x01 : 0) |
				(_state.Uart.RxBreak ? 0x02 : 0) |
				(_state.Uart.FramingError ? 0x04 : 0) |
				(_state.Uart.OverrunError ? 0x08 : 0) |
				(_state.Uart.ParityError ? 0x10 : 0) |
				(_state.Uart.TxEmpty ? 0x20 : 0) |
				(_state.Uart.RxReady ? 0x40 : 0) |
				(_state.Uart.TxReady ? 0x80 : 0));

		case 0x8D: return _state.Uart.RxData;
		case 0x98: return 0xFD;
	}
}

void LynxMikey::Write(uint8_t addr, uint8_t value)
{
	if(addr < 0x20) {
		int unit = addr >> 2;
		LynxTimerState& timer = _state.Timers[unit];
		switch(addr & 0x03) {
			case 0: timer.Backup = value; break;

			case 1:
				SetControl(unit, value);
				if(unit != 4) {
					uint8_t irqMask = 1 << unit;
					_state.IrqMask = (value & TimerControl::EnableIrq) ? (_state.IrqMask | irqMask) : (_state.IrqMask & ~irqMask);
				}
				break;

			case 2: timer.Counter = value; break;

			case 3:
				if(!(timer.ControlB & TimerStatus::BorrowIn) && (value & TimerStatus::BorrowIn)) {
					Count(unit);
				}
				timer.ControlB = value & TimerStatus::Done;
				UpdateStatusMask(unit);
				UpdateServiceMask(unit);
				break;
		}
		if(unit == 0) {
			UpdateLineTiming();
		}
		return;
	} else if(addr < 0x40) {
		int index = (addr >> 3) & 0x03;
		LynxAudioChannelState& channel = _state.Channels[index];
		switch(addr & 0x07) {
			case 0: channel.Volume = value; break;

			case 1:
				channel.Feedback = value;
				UpdateTapMask(index);
				break;

			case 2:
				channel.Output = value;
				_apu->UpdateOutput(_clock, _state);
				break;

			case 3:
				channel.LfsrLow = value;
				UpdateLfsr(index);
				break;

			case 4: channel.Backup = value; break;

			case 5:
				SetControl(index + 8, value);
				UpdateTapMask(index);
				break;

			case 6: channel.Counter = value; break;

			case 7:
				if(!(channel.Other & TimerStatus::BorrowIn) && (value & TimerStatus::BorrowIn)) {
					Count(index + 8);
				}
				channel.Other = value & 0xF8;
				UpdateLfsr(index);
				UpdateStatusMask(index + 8);
				UpdateServiceMask(index + 8);
				break;
		}
		return;
	} else if(addr >= 0xA0 && addr < 0xB0) {
		uint16_t& color = _state.Palette[addr & 0x0F];
		color = (color & 0xFF) | ((value & 0x0F) << 8);
		return;
	} else if(addr >= 0xB0 && addr < 0xC0) {
		uint16_t& color = _state.Palette[addr & 0x0F];
		color = (color & 0xF00) | value;
		return;
	}

	switch(addr) {
		case 0x40:
		case 0x41:
		case 0x42:
		case 0x43:
			_state.Attenuation[addr & 0x03] = value;
			_apu->UpdateOutput(_clock, _state);
			break;

		case 0x44:
			_state.Panning = value;
			_apu->UpdateOutput(_clock, _state);
			break;

		case 0x50:
			_state.Stereo = value;
			_apu->UpdateOutput(_clock, _state);
			break;

		case 0x80:
			//INTRST: the serial port's interrupt can't be cleared as long as its cause remains
			_state.IrqPending &= ~value;
			UpdateUartIrq();
			break;

		case 0x81:
			//INTSET
			_state.IrqPending |= value;
			UpdateIrq();
			break;

		case 0x87:
			_state.SysCtl1 = value;
			_cart->SetAddressStrobe((value & 0x01) != 0);
			break;

		case 0x8A:
			_state.IoDir = value;
			UpdateCartInput();
			break;

		case 0x8B:
			_state.IoData = value;
			_cart->SetAddressData((value & 0x02) != 0);
			UpdateCartInput();
			break;

		case 0x8C: WriteUartControl(value); break;
		case 0x8D: WriteUartData(value); break;
		case 0x90: _isSuzyDone = false; break; //SDONEACK

		case 0x91:
			//CPUSLEEP: gives the bus to Suzy, which draws the sprites
			if(value == 0 && _suzy->IsBusy() && _suzy->IsBusEnabled() && !_isSuzyDone && !(_state.IrqPending & _state.IrqMask)) {
				_cpu->SetHalted(true);
			}
			break;

		case 0x92: _state.DispCtl = value; break;
		case 0x93: _state.PBackup = value; break;
		case 0x94: _state.DispAdr = (_state.DispAdr & 0xFF00) | value; break;
		case 0x95: _state.DispAdr = (_state.DispAdr & 0x00FF) | (value << 8); break;

		case 0x9C:
			//MTEST0
			_isUartTestMode = (value & 0x10) != 0;
			UpdateSources();
			break;
	}
}

void LynxMikey::Serialize(Serializer& s)
{
	for(int i = 0; i < 8; i++) {
		SVI(_state.Timers[i].Backup);
		SVI(_state.Timers[i].ControlA);
		SVI(_state.Timers[i].Counter);
		SVI(_state.Timers[i].ControlB);
		SVI(_state.Timers[i].PendingClocks);
	}

	for(int i = 0; i < 4; i++) {
		SVI(_state.Channels[i].Volume);
		SVI(_state.Channels[i].Feedback);
		SVI(_state.Channels[i].Output);
		SVI(_state.Channels[i].LfsrLow);
		SVI(_state.Channels[i].Backup);
		SVI(_state.Channels[i].Control);
		SVI(_state.Channels[i].Counter);
		SVI(_state.Channels[i].Other);
		SVI(_state.Channels[i].PendingClocks);
		SVI(_state.Channels[i].Lfsr);
		SVI(_state.Channels[i].TapMask);
	}

	SV(_state.Uart.Control);
	SV(_state.Uart.TxReady);
	SV(_state.Uart.TxEmpty);
	SV(_state.Uart.RxReady);
	SV(_state.Uart.ParityError);
	SV(_state.Uart.OverrunError);
	SV(_state.Uart.FramingError);
	SV(_state.Uart.RxBreak);
	SV(_state.Uart.ParityBit);
	SV(_state.Uart.RxData);

	SVArray(_state.Palette, 16);
	SVArray(_state.Attenuation, 4);
	SV(_state.Panning);
	SV(_state.Stereo);
	SV(_state.IrqPending);
	SV(_state.IrqMask);
	SV(_state.SysCtl1);
	SV(_state.IoDir);
	SV(_state.IoData);
	SV(_state.DispCtl);
	SV(_state.PBackup);
	SV(_state.DispAdr);
	SV(_state.DisplayAddress);
	SV(_state.FrameCount);
	SV(_state.Scanline);
	SV(_state.Cycle);
	SV(_state.LineCount);
	SV(_state.InVblank);

	SV(_display.LineClock);
	SV(_display.NextPixelClock);
	SV(_display.PixelCount);
	SV(_display.Line);
	SV(_display.NextDmaClock);
	SV(_display.DmaCount);
	SV(_display.DmaAddress);
	SVArray(_display.Buffer, 32);
	SV(_display.WritePosition);
	SV(_display.ReadPosition);

	SV(_uart.Prescaler);
	SV(_uart.TxActive);
	SV(_uart.TxBits);
	SV(_uart.TxBitIndex);
	SV(_uart.TxHoldValid);
	SV(_uart.TxHoldData);
	SV(_uart.TxIsChained);
	SV(_uart.TxStartDelay);
	SV(_uart.TxReadyDelay);
	SV(_uart.TxEmptyDelay);
	SV(_uart.TxEmptyPending);
	SV(_uart.RxPhase);
	SV(_uart.RxBitIndex);
	SV(_uart.RxShift);
	SV(_uart.RxParity);
	SV(_uart.RxAge);
	SVArray(_uart.QueueData, 2);
	SVArray(_uart.QueueFlags, 2);
	SV(_uart.QueueHead);
	SV(_uart.QueueCount);

	SV(_clock);
	SV(_isSuzyDone);
	SV(_rest);
	SV(_isUartTestMode);
	SV(_refreshClock);
	SV(_phase);
	SV(_serviceMask);
	SV(_statusMask);

	if(!s.IsSaving()) {
		UpdateSources();
		UpdateLineTiming();
	}
}
