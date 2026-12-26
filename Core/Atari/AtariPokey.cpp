#include "pch.h"
#include "Atari/AtariPokey.h"
#include "Shared/Audio/SoundMixer.h"
#include "Shared/Emulator.h"
#include "Utilities/Serializer.h"

AtariPokey::AtariPokey(Emulator* emu, IAtariPokeyInput* input)
{
	_emu = emu;
	_input = input;

	//The chip has no reset pin: games that never write to SKCTL expect it to be out of its "init" mode
	_state.Skctl = 0x03;

	//The output isn't linear: it saturates when several channels are loud
	double fullScale = 0;
	for(int i = MaxLevel; i >= 0; i--) {
		double x = (double)i / MaxLevel;
		double y = x <= 0.14 ? x : (0.14 + (1 - exp(-2.85 * (x - 0.14))) / 2.85);
		if(i == MaxLevel) {
			fullScale = y;
		}
		_mixingTable[i] = (int16_t)(y / fullScale * INT16_MAX);
	}
}

AtariPokey::~AtariPokey()
{
}

void AtariPokey::ClockNoise()
{
	bool init = IsInit();
	if(init) {
		_poly4 = 0;
		_poly5 = 0;
	} else {
		_poly4 = ((_poly4 << 1) | (((_poly4 >> 2) ^ (_poly4 >> 3) ^ 0x01) & 0x01)) & 0x0F;
		_poly5 = ((_poly5 << 1) | (((_poly5 >> 2) ^ (_poly5 >> 4) ^ 0x01) & 0x01)) & 0x1F;
	}

	//17 bits, or 9 bits: the feedback enters in the middle, or also at the end
	bool poly9 = (_state.Audctl & 0x80) != 0;
	uint32_t feedback = ((_poly17 >> 13) ^ (_poly17 >> 8) ^ 0x01) & 0x01;
	uint32_t input = init ? 0 : ((_prevPoly9 ? feedback : 0) | (poly9 ? 0 : (_poly17 & 0x01)));
	_poly17Output = (_poly17 & 0x200) != 0;
	_poly17 = ((_poly17 >> 1) & ~0x80) | (feedback << 7) | (input << 16);
	_prevPoly9 = poly9;
}

void AtariPokey::ExecCycle(uint32_t clocks)
{
	NoiseBits oldNoise = GetNoise();
	ClockNoise();

	//The dividers (28 and 114 cycles) are shift registers too
	bool init = IsInit();
	bool clock64 = _divider64 == 0x02;
	bool clock15 = _divider15 == 0x49;
	_divider64 = ((_divider64 << 1) | (init || clock64 || (((_divider64 >> 2) ^ (_divider64 >> 4)) & 0x01) ? 1 : 0)) & 0x1F;
	_divider15 = ((_divider15 << 1) | (!init && (clock15 || !(((_divider15 >> 5) ^ (_divider15 >> 6)) & 0x01)) ? 1 : 0)) & 0x7F;

	ClockChannels(clock15, clock64, oldNoise);

	if(clock15) {
		ClockKeyboard();
		if(_isPotScanRunning && !(_state.Skctl & 0x04)) {
			ClockPots();
		}
	}

	if(_writeAddr != NoWrite) {
		SetControlRegister(_writeAddr, _writeValue);
		_writeAddr = NoWrite;
	}

	if(_isPotScanRunning && (_state.Skctl & 0x04)) {
		ClockPots();
	}

	uint32_t level = GetLevel();
	if(_levelObserver) {
		_levelObserver(level);
	}
	if(_filterClock) {
		ClockFilters();
	}

	int16_t output = _mixingTable[level];
	_levelSum += output * clocks;
	_levelCount += clocks;
	if(_levelCount >= ClocksPerSample) {
		_levelCount -= ClocksPerSample;
		AddSample((int16_t)((_levelSum - output * _levelCount) / ClocksPerSample));
		_levelSum = output * _levelCount;
	}
}

void AtariPokey::ClockChannels(bool clock15, bool clock64, NoiseBits& oldNoise)
{
	uint8_t audctl = _state.Audctl;

	//The channels that run at the CPU's speed change at the same time as the noise generators, and before the
	//registers. The other ones change a bit later: they see the new state of both.
	bool isTwoToneReset = (_twoToneReset & 0x01) != 0;
	_twoToneReset >>= 1;
	for(int i = 0; i < 4; i += 2) {
		if(i == 0 && isTwoToneReset) {
			ReloadChannel(0);
			ReloadChannel(1);
		} else if(_channels[i].ReloadDelay) {
			_channels[i].ReloadDelay--;
		} else if(IsFast(i, audctl)) {
			ClockLowChannel(i, true, IsPaired(i, audctl), oldNoise);
		}
	}

	if(_writeAddr != NoWrite) {
		SetSoundRegister(_writeAddr, _writeValue);
	}

	if((audctl & 0x01) ? clock15 : clock64) {
		NoiseBits noise = GetNoise();
		for(int i = isTwoToneReset ? 2 : 0; i < 4; i += 2) {
			bool isPaired = IsPaired(i, audctl);
			if(!IsFast(i, audctl) && !_channels[i].ReloadDelay) {
				ClockLowChannel(i, false, isPaired, noise);
			}
			if(!isPaired && _channels[i + 1].Counter-- == 0) {
				ReloadChannel(i + 1);
				ProcessTimer(i + 1, false, noise);
			}
		}
	}
}

void AtariPokey::ClockLowChannel(int channel, bool isFast, bool isPaired, NoiseBits& noise)
{
	if(_channels[channel].Counter-- != 0) {
		return;
	}

	if(!isPaired) {
		ReloadChannel(channel);
	} else if(_channels[channel + 1].Counter-- == 0) {
		ReloadChannel(channel);
		ReloadChannel(channel + 1);
		ProcessTimer(channel + 1, isFast, noise);
	}
	ProcessTimer(channel, isFast, noise);
}

void AtariPokey::ReloadChannel(int channel)
{
	//Reloading takes a few cycles, which only matters when the channel runs at the CPU's speed
	_channels[channel].Counter = _state.Audf[channel];
	if((channel == 0 || channel == 2) && IsFast(channel, _state.Audctl)) {
		_channels[channel].ReloadDelay = IsPaired(channel, _state.Audctl) ? 6 : 3;
	} else {
		_channels[channel].ReloadDelay = 0;
	}
}

void AtariPokey::ProcessTimer(int channel, bool isFast, NoiseBits& noise)
{
	uint8_t control = _state.Audc[channel];
	if((control & 0x80) || noise.Poly5) {
		if(control & 0x20) {
			_channels[channel].Output = !_channels[channel].Output;
		} else {
			_channels[channel].Output = (control & 0x40) ? noise.Poly4 : noise.Poly17;
		}
	}

	switch(channel) {
		case 0: SetIrq(0x01); break;
		case 1: SetIrq(0x02); break;
		case 3: SetIrq(0x04); break;
	}

	if(channel >= 2) {
		//Clock of the high-pass filters of channels 1 and 2, which change half a cycle after the channels
		_filterClock |= 1 << (channel - 2);
	} else if((_state.Skctl & 0x08) && (channel == 1 || !(_state.Skctl & 0x80))) {
		//Two-tone mode: channels 1 and 2 restart each other, 2 cycles later
		_twoToneReset |= isFast ? 0x02 : 0x04;
	}
}

void AtariPokey::SetIrq(uint8_t flag)
{
	_state.Irqst |= flag & _state.Irqen;
}

void AtariPokey::ClockKeyboard()
{
	if(!_input) {
		return;
	} else if(!(_state.Skctl & 0x02)) {
		//The scanner is stopped on the first key
		_isControlPressed = _input->IsModifierPressed(0);
		return;
	}

	bool key = _input->IsKeyPressed(_keyScan);
	bool modifier = _input->IsModifierPressed(_keyScan);
	bool isOtherKey = (_state.Skctl & 0x01) && _keyScan != _keyLatch;

	switch(_keyScan) {
		case 0x00: _isControlPressed = modifier; break;
		case 0x10: _state.IsShiftPressed = modifier; break;
		case 0x30:
			if(modifier && !_isBreakPressed) {
				SetIrq(0x80);
			}
			_isBreakPressed = modifier;
			break;
	}

	switch(_keyState) {
		case 3:
			//Waiting for a key
			if(key) {
				_keyLatch = _keyScan;
				_keyState = 2;
			}
			break;

		case 2:
			//The key is accepted if it is still pressed at the next scan
			if(!isOtherKey) {
				if(key) {
					_state.Kbcode = (_isControlPressed ? 0x80 : 0) | (_state.IsShiftPressed ? 0x40 : 0) | _keyLatch;
					if(_state.Irqst & _state.Irqen & 0x40) {
						_state.Skstat |= 0x40;
					}
					SetIrq(0x40);
					_keyState = 0;
				} else {
					_keyState = 3;
				}
			} else if(key) {
				//Another key is also pressed
				_keyState = 3;
			}
			break;

		case 0:
			//Until it is released...
			if(!isOtherKey && !key) {
				_keyState = 1;
			}
			break;

		case 1:
			//...for 2 scans
			if(!isOtherKey) {
				_keyState = key ? 0 : 3;
			}
			break;
	}
	_state.IsKeyDown = _keyState < 2;
	_keyScan = (_keyScan - 1) & 0x3F;
}

void AtariPokey::ClockPots()
{
	if(++_state.PotCounter == 228) {
		_isPotScanRunning = false;
	}
}

uint8_t AtariPokey::Peek(uint8_t addr)
{
	addr &= 0x0F;
	switch(addr) {
		default: return 0xFF;

		case 0x08: {
			//ALLPOT: the potentiometers that are still being read
			uint8_t value = 0;
			for(uint8_t i = 0; _isPotScanRunning && i < 8; i++) {
				if(!_input || _state.PotCounter < _input->GetPotPosition(i)) {
					value |= 1 << i;
				}
			}
			return value;
		}

		case 0x00:
		case 0x01:
		case 0x02:
		case 0x03:
		case 0x04:
		case 0x05:
		case 0x06:
		case 0x07:
			return _input ? std::min(_state.PotCounter, _input->GetPotPosition(addr)) : _state.PotCounter;

		case 0x09: return _state.Kbcode;
		case 0x0A: return (uint8_t)~(_poly17 >> 8);
		case 0x0D: return 0xFF;
		case 0x0E: return ~((_state.Irqst | 0x08) & _state.Irqen);
		case 0x0F: return ~(_state.Skstat | (_state.IsShiftPressed ? 0x08 : 0) | (_state.IsKeyDown ? 0x04 : 0));
	}
}

void AtariPokey::SetSoundRegister(uint8_t addr, uint8_t value)
{
	switch(addr) {
		case 0x00:
		case 0x02:
		case 0x04:
		case 0x06:
			_state.Audf[addr >> 1] = value;
			break;

		case 0x01:
		case 0x03:
		case 0x05:
		case 0x07:
			_state.Audc[addr >> 1] = value;
			break;

		case 0x08:
			_state.Audctl = value;
			for(int i = 0; i < 2; i++) {
				if(!(value & (i == 0 ? 0x04 : 0x02))) {
					_channels[i].FilterOutput = false;
				}
			}
			break;

		case 0x0E:
			//Disabling an interrupt is the only way to acknowledge it
			_state.Irqen = value;
			_state.Irqst &= value;
			break;
	}
}

void AtariPokey::SetControlRegister(uint8_t addr, uint8_t value)
{
	switch(addr) {
		case 0x09:
			//STIMER: restarts all the channels
			for(int i = 0; i < 4; i++) {
				ReloadChannel(i);
				_channels[i].Output = i < 2;
			}
			break;

		case 0x0A: _state.Skstat = 0; break;

		case 0x0B:
			_state.PotCounter = 0;
			_isPotScanRunning = true;
			break;

		case 0x0F: {
			bool wasInit = IsInit();
			_state.Skctl = value;
			if(IsInit()) {
				_poly4 = 0;
				_poly5 = 0;
				if(!wasInit) {
					_poly17 = 0xAAAA;
					_poly17Output = false;
					_prevPoly9 = false;
				}
			}
			if(!(value & 0x02)) {
				_keyScan = 0;
				_keyState = 3;
				_state.IsKeyDown = false;
			}
			break;
		}
	}
}

uint32_t AtariPokey::GetLevel()
{
	static constexpr uint8_t volumes[16] = { 0, 12, 26, 38, 56, 68, 82, 94, 112, 124, 138, 150, 168, 180, 194, 206 };

	uint32_t level = 0;
	for(int i = 0; i < 4; i++) {
		uint8_t control = _state.Audc[i];
		if((control & 0x10) || _channels[i].Output != _channels[i].FilterOutput) {
			level += volumes[control & 0x0F];
		}
	}
	return level;
}

void AtariPokey::ClockFilters()
{
	if((_filterClock & 0x01) && (_state.Audctl & 0x04)) {
		_channels[0].FilterOutput = _channels[0].Output;
	}
	if((_filterClock & 0x02) && (_state.Audctl & 0x02)) {
		_channels[1].FilterOutput = _channels[1].Output;
	}
	_filterClock = 0;
}

void AtariPokey::AddSample(int16_t output)
{
	if(_samples.size() < MaxSamples * 2) {
		//Remove the constant part, like the capacitors of the consoles' audio output
		_filteredSample = 0.999 * (_filteredSample + output - _prevSample);
		_prevSample = output;
		int16_t sample = (int16_t)std::clamp<double>(_filteredSample * *_volume / 100, INT16_MIN, INT16_MAX);
		_samples.push_back(sample);
		_samples.push_back(sample);
	}
}

void AtariPokey::MixAudio(int16_t* out, uint32_t sampleCount, uint32_t sampleRate)
{
	_resampler.SetSampleRates((double)_clockRate / ClocksPerSample, sampleRate);
	_resampler.Resample<true>(_samples.data(), (uint32_t)_samples.size() / 2, out, sampleCount, true);
	_samples.clear();
}

void AtariPokey::PlayQueuedAudio()
{
	_emu->GetSoundMixer()->PlayAudioBuffer(_samples.data(), (uint32_t)_samples.size() / 2, _clockRate / ClocksPerSample);
	_samples.clear();
}

void AtariPokey::Serialize(Serializer& s)
{
	SVArray(_state.Audf, 4);
	SVArray(_state.Audc, 4);
	SV(_state.Audctl);
	SV(_state.Skctl);
	SV(_state.Irqen);
	SV(_state.Irqst);
	SV(_state.Skstat);
	SV(_state.Kbcode);
	SV(_state.PotCounter);
	SV(_state.IsShiftPressed);
	SV(_state.IsKeyDown);

	for(int i = 0; i < 4; i++) {
		SVI(_channels[i].Counter);
		SVI(_channels[i].ReloadDelay);
		SVI(_channels[i].Output);
		SVI(_channels[i].FilterOutput);
	}

	SV(_filterClock);
	SV(_twoToneReset);
	SV(_poly4);
	SV(_poly5);
	SV(_poly17);
	SV(_poly17Output);
	SV(_prevPoly9);
	SV(_divider64);
	SV(_divider15);

	SV(_keyScan);
	SV(_keyLatch);
	SV(_keyState);
	SV(_isBreakPressed);
	SV(_isControlPressed);
	SV(_isPotScanRunning);

	SV(_writeAddr);
	SV(_writeValue);

	SV(_levelSum);
	SV(_levelCount);
	SV(_filteredSample);
	SV(_prevSample);

	if(!s.IsSaving()) {
		_samples.clear();
	}
}
