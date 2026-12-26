#include "pch.h"
#include "Atari/AtariTia.h"
#include "Atari/AtariConsole.h"
#include "Atari/AtariControlManager.h"
#include "Atari/AtariFormatDetector.h"
#include "Shared/Emulator.h"
#include "Shared/EventType.h"
#include "Shared/RenderedFrame.h"
#include "Shared/Audio/SoundMixer.h"
#include "Shared/Video/VideoDecoder.h"
#include "Utilities/Serializer.h"

namespace
{
	//Color clocks between a write and its effect
	namespace WriteDelay
	{
		enum WriteDelay : uint8_t
		{
			Hmove = 6,
			Playfield = 2,
			Graphics = 1,
			Motion = 2,
			Reflect = 1,
			Enable = 1,
			Vblank = 1
		};
	}
}

AtariTia::AtariTia(Emulator* emu, AtariConsole* console, AtariControlManager* controlManager)
{
	_emu = emu;
	_console = console;
	_controlManager = controlManager;

	for(int i = 0; i < 2; i++) {
		_outputBuffers[i] = new uint16_t[ScreenWidth * MaxScreenHeight];
		memset(_outputBuffers[i], 0, ScreenWidth * MaxScreenHeight * sizeof(uint16_t));
	}
	_currentBuffer = _outputBuffers[0];
	_currentRow = _currentBuffer;
	_soundBuffer = new int16_t[MaxSamples * 2];
	memset(_soundBuffer, 0, MaxSamples * 2 * sizeof(int16_t));

	//Both channels share one output pin: the louder they are, the less each of them adds
	for(int i = 0; i <= 30; i++) {
		_mixingTable[i] = (int16_t)std::floor(0x7FFF * (double)i / 30.0 * (30.0 + 30.0) / (30.0 + i));
	}
}

AtariTia::~AtariTia()
{
	delete[] _outputBuffers[0];
	delete[] _outputBuffers[1];
	delete[] _soundBuffer;
}

void AtariTia::SetFrameLayout(bool is60Hz)
{
	_is60Hz = is60Hz;
	_screenHeight = is60Hz ? ScreenHeightNtsc : ScreenHeightPal;
	_firstLine = is60Hz ? 23 : 32;
	_frameLines = is60Hz ? 262 : 312;
	_linesLastFrame = _frameLines;
	_timingLines = _frameLines;
}

void AtariTia::ResetClock()
{
	_clock = 0;
	_state.Cycle = 0;
	_audioCounter = 0;
	_audioSum[0] = 0;
	_audioSum[1] = 0;
	_audioSumCount = 0;
}

void AtariTia::ExecCpuCycle()
{
	ExecClock();
	ExecClock();
	ExecClock();
}

void AtariTia::ExecClock()
{
	if(_totalPendingWrites) {
		ProcessPendingWrites();
	}

	TickMovement();
	if(_hblank) {
		TickHblank();
	} else {
		TickVisible();
	}

	if(!_state.Vblank) {
		UpdateCollisions();
	}

	TickAudio();

	_clock++;
	if(++_state.Cycle >= ClocksPerLine) {
		NextLine();
	}
	_emu->ProcessPpuCycle<CpuType::Atari>();
}

void AtariTia::TickMovement()
{
	if(!_movementInProgress || (_state.Cycle & 0x03)) {
		return;
	}

	uint8_t clock = _movementClock > 15 ? 0 : _movementClock;
	uint8_t cycle = (uint8_t)_state.Cycle;
	_missiles[0].MovementTick(clock, cycle, _hblank);
	_missiles[1].MovementTick(clock, cycle, _hblank);
	_players[0].MovementTick(clock, _hblank);
	_players[1].MovementTick(clock, _hblank);
	_ball.MovementTick(clock, _hblank);
	_movementInProgress = _missiles[0].IsMoving || _missiles[1].IsMoving || _players[0].IsMoving || _players[1].IsMoving || _ball.IsMoving;
	_movementClock++;
}

void AtariTia::TickHblank()
{
	_missiles[0].UpdateVisibility();
	_missiles[1].UpdateVisibility();
	_players[0].UpdateOutput();
	_players[1].UpdateOutput();
	_ball.UpdateVisibility();

	int32_t x = _state.Cycle - HblankClocks - _cycleOffset;
	if(_state.Cycle == 0) {
		_extendedHblank = false;
	} else if(_state.Cycle == HblankClocks - 1) {
		_hblank = _extendedHblank;
	} else if(_state.Cycle == HblankClocks + 7 && _extendedHblank) {
		_hblank = false;
	}

	//The playfield keeps going when HMOVE makes the horizontal blank 8 pixels longer
	if(_extendedHblank && x >= 0) {
		_playfield.Tick((uint8_t)x);
	}
}

void AtariTia::TickVisible()
{
	uint32_t x = _state.Cycle - HblankClocks - _cycleOffset;
	_playfield.Tick((uint8_t)x);
	_players[0].Tick();
	_players[1].Tick();
	_missiles[0].Tick((uint8_t)_state.Cycle, true);
	_missiles[0].FollowPlayer(_players[0]);
	_missiles[1].Tick((uint8_t)_state.Cycle, true);
	_missiles[1].FollowPlayer(_players[1]);
	_ball.Tick(true);

	if(_frameState == FrameState::Picture && x < VisibleClocks) {
		DrawPixel(x);
	}
}

void AtariTia::UpdateCollisions()
{
	using namespace AtariTiaCollision;
	uint16_t mask = 0xFFFF;
	mask &= _players[0].On ? 0xFFFF : ~Player0;
	mask &= _players[1].On ? 0xFFFF : ~Player1;
	mask &= _missiles[0].On ? 0xFFFF : ~Missile0;
	mask &= _missiles[1].On ? 0xFFFF : ~Missile1;
	mask &= _ball.On ? 0xFFFF : ~Ball;
	mask &= _playfield.On ? 0xFFFF : ~Playfield;

	//Bit 12 (CXBLPF D6) isn't connected to anything
	_state.Collisions |= mask & ~(1 << 12);
}

void AtariTia::DrawPixel(uint32_t x)
{
	uint8_t color = 0;
	if(!_state.Vblank) {
		bool p0 = _players[0].On || _missiles[0].On;
		bool p1 = _players[1].On || _missiles[1].On;

		if(_state.Ctrlpf & 0x04) {
			//Playfield and ball in front of the players
			if(_playfield.On || _ball.On) {
				color = _state.ColorPf;
			} else {
				color = p0 ? _state.ColorP0 : (p1 ? _state.ColorP1 : _state.ColorBk);
			}
		} else if(p0) {
			color = _state.ColorP0;
		} else if((_state.Ctrlpf & 0x02) && _playfield.On) {
			//Score mode: each half of the playfield uses the color of a player
			color = x < VisibleClocks / 2 ? _state.ColorP0 : _state.ColorP1;
		} else if(p1) {
			color = _state.ColorP1;
		} else {
			color = _playfield.On || _ball.On ? _state.ColorPf : _state.ColorBk;
		}
	}

	_currentRow[x * 2] = color;
	_currentRow[x * 2 + 1] = color;
}

void AtariTia::NextLine()
{
	_state.Cycle = 0;
	_state.Scanline++;
	_hblank = true;
	_cycleOffset = 0;
	_cpuHalted = false;

	ProcessFrameLine();
	_currentRow = _currentBuffer + std::min(_y, _screenHeight - 1) * ScreenWidth;

	_missiles[0].UpdateVisibility();
	_missiles[1].UpdateVisibility();
	_players[0].UpdateOutput();
	_players[1].UpdateOutput();
	_ball.UpdateVisibility();
	_playfield.On = false;
}

void AtariTia::ProcessRsync()
{
	//Restarts the line: the rest of the current line isn't drawn
	if(_frameState == FrameState::Picture) {
		uint32_t x = _state.Cycle > HblankClocks ? _state.Cycle - HblankClocks : 0;
		std::fill(_currentRow + x * 2, _currentRow + ScreenWidth, 0);
	}
	_cycleOffset = (int16_t)(ClocksPerLine - 3 - _state.Cycle);
	_state.Cycle = ClocksPerLine - 3;
}

void AtariTia::ProcessFrameLine()
{
	if(_formatDetector) {
		_formatDetector->ProcessLine();
		return;
	}

	FrameState previousState = _frameState;
	_lineInState++;
	if(_frameState == FrameState::Picture) {
		_drawnLines++;
	}

	//The TV only reacts to a vertical sync signal that lasts long enough
	if(_vsyncPending && ++_vsyncPendingLines >= 2) {
		_vsyncPending = false;
		SetFrameState(FrameState::WaitForVsyncEnd);
	}

	bool lateFrame = _state.Scanline > 312 * 2;
	switch(_frameState) {
		case FrameState::WaitForVsyncStart:
			if((_state.Scanline > _frameLines - 3 || _state.FrameCount == 0) && (_state.Vblank || lateFrame)) {
				_vsyncLineCount++;
			}
			if(_vsyncLineCount > MaxVsyncLines) {
				SetFrameState(FrameState::WaitForPicture);
			}
			break;

		case FrameState::WaitForVsyncEnd:
			if(_state.Vblank || lateFrame) {
				_vsyncLineCount++;
			}
			if(_vsyncLineCount > MaxVsyncLines) {
				SetFrameState(FrameState::WaitForPicture);
			}
			break;

		case FrameState::WaitForPicture:
			if(_lineInState >= _firstLine) {
				SetFrameState(FrameState::Picture);
			}
			break;

		case FrameState::Picture:
			if(_lineInState >= _screenHeight) {
				SetFrameState(FrameState::WaitForVsyncStart);
			}
			break;
	}

	if(_frameState == FrameState::Picture && previousState == FrameState::Picture) {
		_y++;
	}
}

void AtariTia::SetFrameState(FrameState state)
{
	if(_frameState == state) {
		return;
	}

	_frameState = state;
	_lineInState = 0;

	if(state == FrameState::WaitForPicture) {
		_vsyncLineCount = 0;
		ProcessEndOfFrame();
	} else if(state == FrameState::Picture) {
		_vsyncLineCount = 0;
		_y = 0;
	}
}

void AtariTia::SetVsync(bool active)
{
	if(_state.Vsync == active) {
		return;
	}

	_state.Vsync = active;
	if(_formatDetector) {
		_formatDetector->SetVsync(active);
		return;
	}

	if(active) {
		if(_frameState != FrameState::WaitForVsyncEnd && !_vsyncPending) {
			_vsyncPending = true;
			_vsyncPendingLines = 0;
		}
	} else {
		_vsyncPending = false;
		if(_frameState == FrameState::WaitForVsyncEnd) {
			SetFrameState(FrameState::WaitForPicture);
		}
	}
}

void AtariTia::UpdateTimingLines()
{
	//Follow the game's number of lines per frame, but not single frames that are a bit off
	uint32_t lines = std::clamp<uint32_t>(_state.Scanline, 200, 350);
	if(lines == _linesLastFrame && std::abs((int32_t)(lines - _timingLines)) > 1) {
		_timingLines = lines;
	}
	_linesLastFrame = lines;
}

void AtariTia::ProcessEndOfFrame()
{
	//Clear what wasn't drawn if the frame ended before the bottom of the screen
	if(_drawnLines < _screenHeight) {
		std::fill(_currentBuffer + _drawnLines * ScreenWidth, _currentBuffer + _screenHeight * ScreenWidth, 0);
	}
	_drawnLines = 0;

	UpdateTimingLines();

	_console->ProcessEndOfFrame(_currentBuffer, _state.FrameCount);

	_state.Scanline = 0;
	_currentBuffer = _currentBuffer == _outputBuffers[0] ? _outputBuffers[1] : _outputBuffers[0];
	_emu->ProcessEvent(EventType::StartFrame, CpuType::Atari);
}

void AtariTia::TickAudio()
{
	//The sound channels are clocked twice per scanline
	_audioSum[0] += _channels[0].GetOutput();
	_audioSum[1] += _channels[1].GetOutput();
	_audioSumCount++;
	_audioCounter++;
	ProcessAudioEvent();
}

void AtariTia::RunAudio(uint64_t endClock)
{
	static constexpr uint8_t eventClocks[5] = { 10, 38, 82, 150, ClocksPerLine };
	while(_clock < endClock) {
		uint32_t count = 0;
		for(uint8_t eventClock : eventClocks) {
			if(eventClock > _audioCounter) {
				count = (uint32_t)std::min<uint64_t>(eventClock - _audioCounter, endClock - _clock);
				break;
			}
		}

		_audioSum[0] += _channels[0].GetOutput() * count;
		_audioSum[1] += _channels[1].GetOutput() * count;
		_audioSumCount += count;
		_audioCounter += count;
		_clock += count;
		ProcessAudioEvent();
	}
}

void AtariTia::ProcessAudioEvent()
{
	switch(_audioCounter) {
		case 10:
		case 82:
			_channels[0].Phase0();
			_channels[1].Phase0();
			break;

		case 38:
		case 150:
			_channels[0].Phase1();
			_channels[1].Phase1();
			AddSample();
			break;

		case ClocksPerLine: _audioCounter = 0; break;
	}
}

void AtariTia::AddSample()
{
	uint8_t channel0 = (uint8_t)(_audioSum[0] / _audioSumCount);
	uint8_t channel1 = (uint8_t)(_audioSum[1] / _audioSumCount);
	_audioSum[0] = 0;
	_audioSum[1] = 0;
	_audioSumCount = 0;

	int16_t output = _mixingTable[channel0 + channel1];
	if(_audioObserver) {
		_audioObserver(output);
	}

	if(_sampleCount < MaxSamples) {
		if(_channelVolumes[0] != 100 || _channelVolumes[1] != 100) {
			//Share the output between the channels, then apply each channel's volume
			int32_t total = std::max(1, channel0 + channel1);
			output = (int16_t)(output * (channel0 * (int32_t)_channelVolumes[0] + channel1 * (int32_t)_channelVolumes[1]) / (total * 100));
		}

		//The chip's output only goes up from 0: remove the constant part (10 Hz high-pass filter)
		_filteredSample = 0.998 * (_filteredSample + output - _prevSample);
		_prevSample = output;
		_soundBuffer[_sampleCount * 2] = (int16_t)_filteredSample;
		_soundBuffer[_sampleCount * 2 + 1] = (int16_t)_filteredSample;
		_sampleCount++;
	}
}

void AtariTia::PlayQueuedAudio()
{
	//2 samples per scanline
	uint32_t sampleRate = _console->GetColorClockRate() / (ClocksPerLine / 2);
	_emu->GetSoundMixer()->PlayAudioBuffer(_soundBuffer, _sampleCount, sampleRate);
	_sampleCount = 0;
}

double AtariTia::GetPotClockRate()
{
	return _console->GetTvSystem() == AtariTvSystem::Ntsc ? 60 * 228 * 262 : 50 * 228 * 312;
}

void AtariTia::UpdatePots()
{
	for(uint8_t i = 0; i < 4; i++) {
		AtariPotLine line = _controlManager->GetPotLine(i);
		if(line.Connection != _potLines[i].Connection || line.Resistance != _potLines[i].Resistance) {
			_potLines[i] = line;
			_pots[i].Update(_clock, GetPotClockRate(), line, _potsDumped);
		}
	}
}

uint8_t AtariTia::GetInput(uint8_t index, bool updateLatch)
{
	uint8_t value = _controlManager->GetFireButton(index) ? 0 : 0x80;
	if(_latchedInputs) {
		uint8_t latch = _inputLatch[index] & value;
		if(updateLatch) {
			_inputLatch[index] = latch;
		}
		return latch;
	}
	return value;
}

uint8_t AtariTia::Read(uint8_t addr, uint8_t openBus)
{
	addr &= 0x0F;
	if(addr >= 0x08 && addr <= 0x0B) {
		_controlManager->SetInputReadFlag();
	} else if(addr == 0x0C || addr == 0x0D) {
		_controlManager->SetInputReadFlag();
		GetInput(addr - 0x0C, true);
	}
	return Peek(addr, openBus);
}

uint8_t AtariTia::Peek(uint8_t addr, uint8_t openBus)
{
	addr &= 0x0F;

	//Only D7 and D6 are connected, the other bits keep the last value of the data bus
	uint8_t value = 0;
	if(addr < 0x08) {
		value = ((_state.Collisions >> (addr * 2)) & 0x03) << 6;
	} else if(addr < 0x0C) {
		value = _pots[addr - 0x08].IsHigh(_clock, GetPotClockRate()) ? 0x80 : 0;
	} else if(addr < 0x0E) {
		value = GetInput(addr - 0x0C, false);
	}
	return value | (openBus & 0x3F);
}

void AtariTia::Write(uint8_t addr, uint8_t value)
{
	using namespace AtariTiaReg;
	addr &= 0x3F;

	switch(addr) {
		case VSYNC: SetVsync((value & 0x02) != 0); break;

		case VBLANK: {
			_latchedInputs = (value & 0x40) != 0;
			if(!_latchedInputs) {
				_inputLatch[0] = 0x80;
				_inputLatch[1] = 0x80;
			}

			bool dump = (value & 0x80) != 0;
			if(dump != _potsDumped) {
				_potsDumped = dump;
				for(int i = 0; i < 4; i++) {
					_pots[i].Update(_clock, GetPotClockRate(), _potLines[i], dump);
				}
			}
			PushWrite(VBLANK, value, WriteDelay::Vblank);
			break;
		}

		//The CPU doesn't wait if the next line has just started
		case WSYNC: _cpuHalted = _state.Cycle != 0; break;
		case RSYNC: ProcessRsync(); break;

		case NUSIZ0:
		case NUSIZ1: {
			int i = addr - NUSIZ0;
			(i ? _state.Nusiz1 : _state.Nusiz0) = value & 0x37;
			_missiles[i].SetNusiz(value);
			_players[i].SetNusiz(value, _hblank);
			break;
		}

		case COLUP0: _state.ColorP0 = value & 0xFE; break;
		case COLUP1: _state.ColorP1 = value & 0xFE; break;
		case COLUPF: _state.ColorPf = value & 0xFE; break;
		case COLUBK: _state.ColorBk = value & 0xFE; break;

		case CTRLPF:
			_state.Ctrlpf = value & 0x37;
			_playfield.SetReflect((value & 0x01) != 0);
			_ball.SetWidth(value);
			break;

		case REFP0:
		case REFP1: PushWrite(addr, value, WriteDelay::Reflect); break;

		case PF0:
		case PF1:
		case PF2: PushWrite(addr, value, WriteDelay::Playfield); break;

		case RESP0:
		case RESP1: _players[addr - RESP0].ResetPosition(GetResetCounter()); break;
		case RESM0:
		case RESM1: _missiles[addr - RESM0].ResetPosition(GetResetCounter(), _hblank); break;
		case RESBL: _ball.ResetPosition(GetResetCounter()); break;

		case AUDC0:
		case AUDC1: _channels[addr - AUDC0].Audc = value & 0x0F; break;
		case AUDF0:
		case AUDF1: _channels[addr - AUDF0].Audf = value & 0x1F; break;
		case AUDV0:
		case AUDV1: _channels[addr - AUDV0].Audv = value & 0x0F; break;

		case GRP0:
			PushWrite(GRP0, value, WriteDelay::Graphics);
			PushWrite(LatchP1, 0, WriteDelay::Graphics);
			break;

		case GRP1:
			PushWrite(GRP1, value, WriteDelay::Graphics);
			PushWrite(LatchP0, 0, WriteDelay::Graphics);
			PushWrite(LatchBall, 0, WriteDelay::Graphics);
			break;

		case ENAM0:
		case ENAM1:
		case ENABL: PushWrite(addr, value, WriteDelay::Enable); break;

		case HMP0:
		case HMP1:
		case HMM0:
		case HMM1:
		case HMBL:
		case HMCLR: PushWrite(addr, value, WriteDelay::Motion); break;

		case VDELP0:
			_state.Vdelp0 = (value & 0x01) != 0;
			_players[0].SetDelay(_state.Vdelp0);
			break;
		case VDELP1:
			_state.Vdelp1 = (value & 0x01) != 0;
			_players[1].SetDelay(_state.Vdelp1);
			break;
		case VDELBL:
			_state.Vdelbl = (value & 0x01) != 0;
			_ball.SetDelay(_state.Vdelbl);
			break;

		case RESMP0:
		case RESMP1: _missiles[addr - RESMP0].SetLock((value & 0x02) != 0); break;

		case HMOVE: PushWrite(HMOVE, value, WriteDelay::Hmove); break;
		case CXCLR: _state.Collisions = 0; break;
	}
}

uint8_t AtariTia::GetResetCounter()
{
	//Objects start 4-5 pixels after the reset; the counters don't run during the horizontal blank
	return _hblank ? (_state.Cycle >= 73 ? 158 : 159) : 157;
}

void AtariTia::PushWrite(uint8_t reg, uint8_t value, uint8_t delay)
{
	uint8_t slot = (_delaySlot + delay) % DelaySlots;
	uint8_t& count = _pendingWriteCount[slot];
	if(count < WritesPerSlot) {
		_pendingRegs[slot * WritesPerSlot + count] = reg;
		_pendingValues[slot * WritesPerSlot + count] = value;
		count++;
		_totalPendingWrites++;
	}
}

void AtariTia::ProcessPendingWrites()
{
	uint8_t count = _pendingWriteCount[_delaySlot];
	for(uint8_t i = 0; i < count; i++) {
		uint32_t index = _delaySlot * WritesPerSlot + i;
		ProcessDelayedWrite(_pendingRegs[index], _pendingValues[index]);
	}
	_pendingWriteCount[_delaySlot] = 0;
	_totalPendingWrites -= count;
	_delaySlot = (_delaySlot + 1) % DelaySlots;
}

void AtariTia::ProcessDelayedWrite(uint8_t reg, uint8_t value)
{
	using namespace AtariTiaReg;
	switch(reg) {
		case VBLANK: _state.Vblank = (value & 0x02) != 0; break;

		case HMOVE:
			_movementClock = 0;
			_movementInProgress = true;
			if(!_extendedHblank) {
				if(_frameState == FrameState::Picture && _hblank) {
					//The 8 leftmost pixels of the line stay black
					std::fill(_currentRow, _currentRow + 16, 0);
				}
				_extendedHblank = true;
			}
			_missiles[0].StartMovement();
			_missiles[1].StartMovement();
			_players[0].StartMovement();
			_players[1].StartMovement();
			_ball.StartMovement();
			break;

		case PF0:
		case PF1:
		case PF2:
			(reg == PF0 ? _state.Pf0 : (reg == PF1 ? _state.Pf1 : _state.Pf2)) = value;
			_playfield.SetPattern(_state.Pf0, _state.Pf1, _state.Pf2);
			break;

		case HMP0: _players[0].SetMotion(value); break;
		case HMP1: _players[1].SetMotion(value); break;
		case HMM0: _missiles[0].SetMotion(value); break;
		case HMM1: _missiles[1].SetMotion(value); break;
		case HMBL: _ball.SetMotion(value); break;
		case HMCLR:
			_players[0].SetMotion(0);
			_players[1].SetMotion(0);
			_missiles[0].SetMotion(0);
			_missiles[1].SetMotion(0);
			_ball.SetMotion(0);
			break;

		case GRP0: _players[0].SetGraphics(value); break;
		case GRP1: _players[1].SetGraphics(value); break;
		case LatchP0: _players[0].LatchDelayedGraphics(); break;
		case LatchP1: _players[1].LatchDelayedGraphics(); break;
		case LatchBall: _ball.LatchDelayedEnable(); break;

		case REFP0:
			_state.Refp0 = (value & 0x08) != 0;
			_players[0].SetReflect(_state.Refp0);
			break;
		case REFP1:
			_state.Refp1 = (value & 0x08) != 0;
			_players[1].SetReflect(_state.Refp1);
			break;

		case ENAM0: _missiles[0].SetEnabled((value & 0x02) != 0); break;
		case ENAM1: _missiles[1].SetEnabled((value & 0x02) != 0); break;
		case ENABL: _ball.SetEnabled((value & 0x02) != 0); break;
	}
}

uint8_t AtariTia::GetScreenX()
{
	int32_t cycle = _state.Cycle - _cycleOffset;
	return cycle < (int32_t)HblankClocks ? 0 : (uint8_t)(cycle - HblankClocks);
}

AtariTiaState& AtariTia::GetState()
{
	uint8_t x = GetScreenX();
	_state.Grp0 = _players[0].GetGraphics();
	_state.Grp0Old = _players[0].GetDelayedGraphics();
	_state.Grp1 = _players[1].GetGraphics();
	_state.Grp1Old = _players[1].GetDelayedGraphics();
	_state.Enam0 = _missiles[0].IsEnabled();
	_state.Enam1 = _missiles[1].IsEnabled();
	_state.Resmp0 = _missiles[0].IsLocked();
	_state.Resmp1 = _missiles[1].IsLocked();
	_state.Enabl = _ball.IsEnabled();
	_state.EnablOld = _ball.IsDelayedEnabled();
	_state.Hmp0 = _players[0].GetMotion();
	_state.Hmp1 = _players[1].GetMotion();
	_state.Hmm0 = _missiles[0].GetMotion();
	_state.Hmm1 = _missiles[1].GetMotion();
	_state.Hmbl = _ball.GetMotion();
	_state.PosP0 = _players[0].GetPosition(x);
	_state.PosP1 = _players[1].GetPosition(x);
	_state.PosM0 = _missiles[0].GetPosition(x);
	_state.PosM1 = _missiles[1].GetPosition(x);
	_state.PosBl = _ball.GetPosition(x);
	_state.Audc0 = _channels[0].Audc;
	_state.Audc1 = _channels[1].Audc;
	_state.Audf0 = _channels[0].Audf;
	_state.Audf1 = _channels[1].Audf;
	_state.Audv0 = _channels[0].Audv;
	_state.Audv1 = _channels[1].Audv;
	return _state;
}

void AtariTia::SetState(AtariTiaState& state)
{
	//Only the registers that can be changed without side effects
	_state.ColorP0 = state.ColorP0 & 0xFE;
	_state.ColorP1 = state.ColorP1 & 0xFE;
	_state.ColorPf = state.ColorPf & 0xFE;
	_state.ColorBk = state.ColorBk & 0xFE;
}

uint16_t* AtariTia::GetScreenBuffer(bool previousBuffer)
{
	return (previousBuffer == (_currentBuffer == _outputBuffers[0])) ? _outputBuffers[1] : _outputBuffers[0];
}

void AtariTia::DebugSendFrame()
{
	//Blank everything after the beam's current position
	uint32_t offset = 0;
	if(_frameState == FrameState::Picture) {
		offset = _y * ScreenWidth + std::min<uint32_t>(GetScreenX() * 2, ScreenWidth);
	} else if(_frameState == FrameState::WaitForVsyncStart || _frameState == FrameState::WaitForVsyncEnd) {
		offset = _screenHeight * ScreenWidth;
	}
	std::fill(_currentBuffer + offset, _currentBuffer + _screenHeight * ScreenWidth, 0);

	RenderedFrame frame(_currentBuffer, ScreenWidth, _screenHeight, 1.0, _state.FrameCount);
	_emu->GetVideoDecoder()->UpdateFrame(frame, false, false);
}

void AtariTia::Serialize(Serializer& s)
{
	SV(_state.FrameCount);
	SV(_state.Scanline);
	SV(_state.Cycle);
	SV(_state.Vsync);
	SV(_state.Vblank);
	SV(_state.ColorP0);
	SV(_state.ColorP1);
	SV(_state.ColorPf);
	SV(_state.ColorBk);
	SV(_state.Ctrlpf);
	SV(_state.Pf0);
	SV(_state.Pf1);
	SV(_state.Pf2);
	SV(_state.Nusiz0);
	SV(_state.Nusiz1);
	SV(_state.Refp0);
	SV(_state.Refp1);
	SV(_state.Vdelp0);
	SV(_state.Vdelp1);
	SV(_state.Vdelbl);
	SV(_state.Collisions);

	for(int i = 0; i < 2; i++) {
		SVI(_players[i]);
		SVI(_missiles[i]);
		SVI(_channels[i]);
	}
	SV(_ball);
	SV(_playfield);

	if(s.GetFormat() != SerializeFormat::Map) {
		//Hide these entries from the Lua API
		for(int i = 0; i < 4; i++) {
			SVI(_pots[i]);
			SVI(_potLines[i].Connection);
			SVI(_potLines[i].Resistance);
		}

		SVArray(_pendingRegs, DelaySlots * WritesPerSlot);
		SVArray(_pendingValues, DelaySlots * WritesPerSlot);
		SVArray(_pendingWriteCount, DelaySlots);
		SV(_delaySlot);
		SV(_totalPendingWrites);

		SV(_clock);
		SV(_hblank);
		SV(_extendedHblank);
		SV(_movementInProgress);
		SV(_movementClock);
		SV(_cycleOffset);
		SV(_cpuHalted);
		SV(_latchedInputs);
		SVArray(_inputLatch, 2);
		SV(_potsDumped);

		SV(_frameState);
		SV(_lineInState);
		SV(_vsyncLineCount);
		SV(_vsyncPending);
		SV(_vsyncPendingLines);
		SV(_y);
		SV(_drawnLines);
		SV(_linesLastFrame);
		SV(_timingLines);

		SV(_audioCounter);
		SVArray(_audioSum, 2);
		SV(_audioSumCount);
		SV(_filteredSample);
		SV(_prevSample);
	}

	if(!s.IsSaving()) {
		_currentRow = _currentBuffer + std::min(_y, _screenHeight - 1) * ScreenWidth;
		_sampleCount = 0;
	}
}
