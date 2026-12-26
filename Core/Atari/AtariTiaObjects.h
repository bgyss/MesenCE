#pragma once
#include "pch.h"
#include "Utilities/ISerializable.h"
#include "Utilities/Serializer.h"

// The parts of the TIA: players, missiles, ball, playfield, sound channels, paddle inputs.
//
// Ported from Stella (src/emucore/tia: Player, Missile, Ball, Playfield, DrawCounterDecodes,
// AudioChannel, LatchedInput, AnalogReadout), without its line cache, debug colors and developer
// options.
// Copyright (c) 1995-2026 by Bradford W. Mott, Stephen Anthony and the Stella Team
// (TIA emulation by Christian Speckner). Stella is distributed under the terms of the GNU General
// Public License version 2 or any later version; this file, as part of MesenCE, under version 3.

//Bits of the collision latches: 2 per register, bit 0 = D6, bit 1 = D7 (CXM0P first)
namespace AtariTiaCollision
{
	enum AtariTiaCollision : uint16_t
	{
		M0P0 = 1 << 0,
		M0P1 = 1 << 1,
		M1P1 = 1 << 2,
		M1P0 = 1 << 3,
		P0Bl = 1 << 4,
		P0Pf = 1 << 5,
		P1Bl = 1 << 6,
		P1Pf = 1 << 7,
		M0Bl = 1 << 8,
		M0Pf = 1 << 9,
		M1Bl = 1 << 10,
		M1Pf = 1 << 11,
		BlPf = 1 << 13,
		M0M1 = 1 << 14,
		P0P1 = 1 << 15,

		Player0 = M0P0 | M1P0 | P0Bl | P0Pf | P0P1,
		Player1 = M0P1 | M1P1 | P1Bl | P1Pf | P0P1,
		Missile0 = M0P0 | M0P1 | M0Bl | M0Pf | M0M1,
		Missile1 = M1P1 | M1P0 | M1Bl | M1Pf | M0M1,
		Ball = P0Bl | P1Bl | M0Bl | M1Bl | BlPf,
		Playfield = P0Pf | P1Pf | M0Pf | M1Pf | BlPf
	};
}

//Object positions at which a copy of a player/missile starts, for each value of NUSIZ (0 = none, 1-3 = copy number)
struct AtariTiaDecodes
{
	uint8_t Copies[8][160] = {};

	constexpr AtariTiaDecodes()
	{
		for(int i = 0; i < 8; i++) {
			Copies[i][156] = 1;
		}
		Copies[1][12] = 2;
		Copies[2][28] = 2;
		Copies[3][12] = 2;
		Copies[3][28] = 3;
		Copies[4][60] = 2;
		Copies[6][28] = 2;
		Copies[6][60] = 3;
	}
};

static constexpr AtariTiaDecodes AtariTiaCopyDecodes = {};

class AtariTiaPlayer : public ISerializable
{
private:
	static constexpr int8_t RenderCounterOffset = -5;

	uint8_t _motionClocks = 0;
	uint8_t _counter = 0;

	bool _isRendering = false;
	int8_t _renderCounter = 0;
	int8_t _renderCounterTripPoint = 0;
	uint8_t _copy = 1;

	uint8_t _divider = 1;
	uint8_t _dividerPending = 1;
	int8_t _dividerChangeCounter = -1;
	uint8_t _sampleCounter = 0;

	uint8_t _nusiz = 0;
	uint8_t _patternOld = 0;
	uint8_t _patternNew = 0;
	uint8_t _pattern = 0;
	bool _isReflected = false;
	bool _isDelaying = false;

	void SetDivider(uint8_t divider)
	{
		_divider = divider;
		_renderCounterTripPoint = divider == 1 ? 0 : 1;
	}

	void UpdatePattern()
	{
		_pattern = _isDelaying ? _patternOld : _patternNew;
		if(!_isReflected) {
			uint8_t reversed = 0;
			for(int i = 0; i < 8; i++) {
				reversed |= ((_pattern >> i) & 0x01) << (7 - i);
			}
			_pattern = reversed;
		}

		if(_isRendering && _renderCounter >= _renderCounterTripPoint) {
			UpdateOutput();
		}
	}

public:
	bool On = false;
	bool IsMoving = false;

	void SetGraphics(uint8_t value)
	{
		_patternNew = value;
		UpdatePattern();
	}

	//Writing to a player's GRPx copies the other player's graphics to its delayed register
	void LatchDelayedGraphics()
	{
		_patternOld = _patternNew;
		UpdatePattern();
	}

	void SetReflect(bool reflect)
	{
		_isReflected = reflect;
		UpdatePattern();
	}

	void SetDelay(bool delay)
	{
		_isDelaying = delay;
		UpdatePattern();
	}

	void SetMotion(uint8_t value) { _motionClocks = (value >> 4) ^ 0x08; }
	uint8_t GetMotion() { return (_motionClocks ^ 0x08) << 4; }
	void StartMovement() { IsMoving = true; }

	void SetNusiz(uint8_t value, bool hblank)
	{
		uint8_t oldNusiz = _nusiz;
		_nusiz = value & 0x07;
		_dividerPending = _nusiz == 5 ? 2 : (_nusiz == 7 ? 4 : 1);

		//Changes take effect up to 1 clock late: a copy that started on the previous clock counts too
		const uint8_t* decodes = AtariTiaCopyDecodes.Copies[_nusiz];
		uint8_t prevCounter = (_counter + 159) % 160;
		if(!_isRendering && decodes[prevCounter]) {
			_isRendering = true;
			_sampleCounter = 0;
			_renderCounter = RenderCounterOffset;
			_copy = decodes[prevCounter];
		}

		//...and a copy that just started is cancelled if it no longer exists
		if(_nusiz != oldNusiz && _isRendering && (_renderCounter - RenderCounterOffset) < 2 && !decodes[(_counter - _renderCounter + RenderCounterOffset + 159) % 160]) {
			_isRendering = false;
		}

		if(_dividerPending == _divider) {
			return;
		}

		if(!_isRendering) {
			SetDivider(_dividerPending);
			return;
		}

		//The size changes while the player is being drawn
		int8_t delta = _renderCounter - RenderCounterOffset;
		if(_divider == 1) {
			if(delta < (hblank ? 4 : 3)) {
				SetDivider(_dividerPending);
			} else if(hblank) {
				_dividerChangeCounter = delta < 5 ? 1 : 0;
			} else {
				_dividerChangeCounter = 1;
			}
		} else if(_dividerPending == 1) {
			if(delta < (hblank ? 4 : 3)) {
				SetDivider(_dividerPending);
			} else if(delta < (hblank ? 6 : 5)) {
				SetDivider(_dividerPending);
				_renderCounter--;
			} else {
				_dividerChangeCounter = hblank ? 0 : 1;
			}
		} else {
			if(_renderCounter < 1 || (hblank && (_renderCounter % _divider == 1))) {
				SetDivider(_dividerPending);
			} else {
				_dividerChangeCounter = _divider - (_renderCounter - 1) % _divider;
			}
		}
	}

	void ResetPosition(uint8_t counter)
	{
		_counter = counter;

		//A copy that is about to be drawn moves with the new position
		if(_isRendering && (_renderCounter - RenderCounterOffset) < 4) {
			_renderCounter = RenderCounterOffset + (counter - 157);
		}
	}

	__forceinline void UpdateOutput()
	{
		On = _isRendering && _renderCounter >= _renderCounterTripPoint && (_pattern & (1 << _sampleCounter)) != 0;
	}

	__forceinline void Tick()
	{
		UpdateOutput();

		uint8_t copy = AtariTiaCopyDecodes.Copies[_nusiz][_counter];
		if(copy) {
			_isRendering = true;
			_sampleCounter = 0;
			_renderCounter = RenderCounterOffset;
			_copy = copy;
		} else if(_isRendering) {
			_renderCounter++;

			if(_divider == 1) {
				if(_renderCounter > 0) {
					_sampleCounter++;
				}
				if(_renderCounter >= 0 && _dividerChangeCounter >= 0 && _dividerChangeCounter-- == 0) {
					SetDivider(_dividerPending);
				}
			} else {
				if(_renderCounter > 1 && ((_renderCounter - 1) & (_divider - 1)) == 0) {
					_sampleCounter++;
				}
				if(_renderCounter > 0 && _dividerChangeCounter >= 0 && _dividerChangeCounter-- == 0) {
					SetDivider(_dividerPending);
				}
			}

			if(_sampleCounter > 7) {
				_isRendering = false;
			}
		}

		if(++_counter >= 160) {
			_counter = 0;
		}
	}

	__forceinline void MovementTick(uint8_t clock, bool hblank)
	{
		if(IsMoving) {
			if(clock == _motionClocks) {
				IsMoving = false;
			} else if(hblank) {
				Tick();
			}
		}
	}

	//For missiles that are locked to this player (RESMPx)
	bool IsDrawingCenter() { return _isRendering && _sampleCounter == 4 && _copy == 1; }
	uint8_t GetCenterCounter() { return (_counter + 160 - (_divider == 1 ? 5 : (_divider == 2 ? 8 : 12))) % 160; }

	uint8_t GetPosition(uint8_t screenX) { return (317 - _counter - RenderCounterOffset + (_divider == 1 ? 0 : 1) + screenX) % 160; }
	uint8_t GetGraphics() { return _patternNew; }
	uint8_t GetDelayedGraphics() { return _patternOld; }

	void Serialize(Serializer& s) override
	{
		SV(On);
		SV(IsMoving);
		SV(_motionClocks);
		SV(_counter);
		SV(_isRendering);
		SV(_renderCounter);
		SV(_renderCounterTripPoint);
		SV(_copy);
		SV(_divider);
		SV(_dividerPending);
		SV(_dividerChangeCounter);
		SV(_sampleCounter);
		SV(_nusiz);
		SV(_patternOld);
		SV(_patternNew);
		SV(_pattern);
		SV(_isReflected);
		SV(_isDelaying);
	}
};

class AtariTiaMissile : public ISerializable
{
private:
	static constexpr int8_t RenderCounterOffset = -4;

	bool _enabled = false;
	bool _lockedToPlayer = false;
	uint8_t _motionClocks = 0;
	uint8_t _counter = 0;

	uint8_t _width = 1;
	uint8_t _effectiveWidth = 1;
	bool _isRendering = false;
	bool _isVisible = false;
	int8_t _renderCounter = 0;
	uint8_t _nusiz = 0;

public:
	bool On = false;
	bool IsMoving = false;

	void SetEnabled(bool enabled)
	{
		_enabled = enabled;
		UpdateOutput();
	}

	void SetLock(bool locked)
	{
		_lockedToPlayer = locked;
		UpdateOutput();
	}

	void SetMotion(uint8_t value) { _motionClocks = (value >> 4) ^ 0x08; }
	uint8_t GetMotion() { return (_motionClocks ^ 0x08) << 4; }
	void StartMovement() { IsMoving = true; }

	void SetNusiz(uint8_t value)
	{
		_nusiz = value & 0x07;
		_width = 1 << ((value >> 4) & 0x03);
		if(_isRendering && _renderCounter >= _width) {
			_isRendering = false;
		}
	}

	void ResetPosition(uint8_t counter, bool hblank)
	{
		_counter = counter;
		if(!_isRendering) {
			return;
		}

		if(_renderCounter < 0) {
			_renderCounter = RenderCounterOffset + (counter - 157);
		} else {
			switch(_width) {
				case 8: _renderCounter = (counter - 157) + (_renderCounter >= 4 ? 4 : 0); break;
				case 4: _renderCounter = counter - 157; break;

				case 2:
					if(hblank) {
						_isRendering = _renderCounter > 1;
					} else if(_renderCounter == 0) {
						_renderCounter++;
					}
					break;

				default:
					if(hblank) {
						_isRendering = _renderCounter > 0;
					}
					break;
			}
		}
	}

	__forceinline void UpdateOutput() { On = _isVisible && _enabled && !_lockedToPlayer; }

	__forceinline void UpdateVisibility()
	{
		_isVisible = _isRendering && _renderCounter >= 0;
		UpdateOutput();
	}

	__forceinline void Tick(uint8_t cycle, bool isRegularClock)
	{
		//An HMOVE that goes on into the visible part of the line ("starfield" effect) changes the width
		bool extraClocks = IsMoving && isRegularClock;
		uint8_t phase = (cycle + 1) & 0x03;
		_isVisible = _isRendering && (_renderCounter >= 0 || (extraClocks && _renderCounter == -1 && _width < 4 && phase == 3));
		UpdateOutput();

		if(AtariTiaCopyDecodes.Copies[_nusiz][_counter] && !_lockedToPlayer) {
			_isRendering = true;
			_renderCounter = RenderCounterOffset;
		} else if(_isRendering) {
			if(_renderCounter == -1) {
				_effectiveWidth = _width;
				if(extraClocks) {
					if(phase == 3) {
						_effectiveWidth = _width == 1 ? 2 : _width;
						if(_width < 4) {
							_renderCounter++;
						}
					} else if(phase == 2) {
						_effectiveWidth = 0;
					}
				}
			}

			if(++_renderCounter >= (IsMoving ? _effectiveWidth : _width)) {
				_isRendering = false;
			}
		}

		if(++_counter >= 160) {
			_counter = 0;
		}
	}

	__forceinline void MovementTick(uint8_t clock, uint8_t cycle, bool hblank)
	{
		if(IsMoving) {
			if(clock == _motionClocks) {
				IsMoving = false;
			} else if(hblank) {
				Tick(cycle, false);
			}
		}
	}

	__forceinline void FollowPlayer(AtariTiaPlayer& player)
	{
		if(_lockedToPlayer && player.IsDrawingCenter()) {
			_counter = player.GetCenterCounter();
		}
	}

	uint8_t GetPosition(uint8_t screenX) { return (317 - _counter - RenderCounterOffset + screenX) % 160; }
	bool IsEnabled() { return _enabled; }
	bool IsLocked() { return _lockedToPlayer; }

	void Serialize(Serializer& s) override
	{
		SV(On);
		SV(IsMoving);
		SV(_enabled);
		SV(_lockedToPlayer);
		SV(_motionClocks);
		SV(_counter);
		SV(_width);
		SV(_effectiveWidth);
		SV(_isRendering);
		SV(_isVisible);
		SV(_renderCounter);
		SV(_nusiz);
	}
};

class AtariTiaBall : public ISerializable
{
private:
	static constexpr int8_t RenderCounterOffset = -4;

	bool _enabledOld = false;
	bool _enabledNew = false;
	bool _isDelaying = false;
	uint8_t _motionClocks = 0;
	uint8_t _counter = 0;

	uint8_t _width = 1;
	uint8_t _effectiveWidth = 1;
	uint8_t _lastMovementTick = 0;
	bool _isRendering = false;
	bool _isVisible = false;
	int8_t _renderCounter = 0;

public:
	bool On = false;
	bool IsMoving = false;

	void SetEnabled(bool enabled)
	{
		_enabledNew = enabled;
		UpdateOutput();
	}

	//Writing to GRP1 copies ENABL to its delayed register
	void LatchDelayedEnable()
	{
		_enabledOld = _enabledNew;
		UpdateOutput();
	}

	void SetDelay(bool delay)
	{
		_isDelaying = delay;
		UpdateOutput();
	}

	void SetMotion(uint8_t value) { _motionClocks = (value >> 4) ^ 0x08; }
	uint8_t GetMotion() { return (_motionClocks ^ 0x08) << 4; }
	void StartMovement() { IsMoving = true; }
	void SetWidth(uint8_t ctrlpf) { _width = 1 << ((ctrlpf >> 4) & 0x03); }

	void ResetPosition(uint8_t counter)
	{
		//Unlike the other objects, the ball is drawn right away
		_counter = counter;
		_isRendering = true;
		_renderCounter = RenderCounterOffset + (counter - 157);
	}

	__forceinline void UpdateOutput() { On = _isVisible && (_isDelaying ? _enabledOld : _enabledNew); }

	__forceinline void UpdateVisibility()
	{
		_isVisible = _isRendering && _renderCounter >= 0;
		UpdateOutput();
	}

	__forceinline void Tick(bool isRegularClock)
	{
		UpdateVisibility();

		bool extraClocks = IsMoving && isRegularClock;
		if(_counter == 156) {
			_isRendering = true;
			_renderCounter = RenderCounterOffset;

			uint8_t phase = (_counter + 160 - _lastMovementTick) & 0x03;
			if(extraClocks && phase == 3 && _width < 4) {
				_renderCounter++;
			}
			_effectiveWidth = phase == 3 ? (_width == 1 ? 2 : _width) : (phase == 2 ? 0 : _width);
		} else if(_isRendering && ++_renderCounter >= (extraClocks ? _effectiveWidth : _width)) {
			_isRendering = false;
		}

		if(++_counter >= 160) {
			_counter = 0;
		}
	}

	__forceinline void MovementTick(uint8_t clock, bool hblank)
	{
		_lastMovementTick = _counter;
		if(IsMoving) {
			if(clock == _motionClocks) {
				IsMoving = false;
			} else if(hblank) {
				Tick(false);
			}
		}
	}

	uint8_t GetPosition(uint8_t screenX) { return (317 - _counter - RenderCounterOffset + screenX) % 160; }
	bool IsEnabled() { return _enabledNew; }
	bool IsDelayedEnabled() { return _enabledOld; }

	void Serialize(Serializer& s) override
	{
		SV(On);
		SV(IsMoving);
		SV(_enabledOld);
		SV(_enabledNew);
		SV(_isDelaying);
		SV(_motionClocks);
		SV(_counter);
		SV(_width);
		SV(_effectiveWidth);
		SV(_lastMovementTick);
		SV(_isRendering);
		SV(_isVisible);
		SV(_renderCounter);
	}
};

class AtariTiaPlayfield : public ISerializable
{
private:
	uint32_t _pattern = 0;
	bool _isReflected = false;
	bool _useReflection = false;

public:
	bool On = false;

	void SetPattern(uint8_t pf0, uint8_t pf1, uint8_t pf2)
	{
		//Bit 0 is the leftmost block: PF0 (D4 first), PF1 (D7 first), PF2 (D0 first)
		uint32_t pf1Reversed = 0;
		for(int i = 0; i < 8; i++) {
			pf1Reversed |= ((pf1 >> i) & 0x01) << (7 - i);
		}
		_pattern = (pf0 >> 4) | (pf1Reversed << 4) | (pf2 << 12);
	}

	void SetReflect(bool reflect) { _isReflected = reflect; }

	__forceinline void Tick(uint8_t x)
	{
		if(x == 79 || x == 0) {
			_useReflection = _isReflected;
		}
		if(x & 0x03) {
			return;
		}

		uint8_t column = x >> 2;
		if(column < 20) {
			On = (_pattern & (1 << column)) != 0;
		} else if(_useReflection) {
			On = column < 40 && (_pattern & (1 << (39 - column))) != 0;
		} else {
			On = column < 40 && (_pattern & (1 << (column - 20))) != 0;
		}
	}

	void Serialize(Serializer& s) override
	{
		SV(On);
		SV(_pattern);
		SV(_isReflected);
		SV(_useReflection);
	}
};

class AtariTiaAudioChannel : public ISerializable
{
private:
	bool _clockEnable = false;
	bool _noiseFeedback = false;
	bool _noiseCounterBit4 = false;
	bool _pulseCounterHold = false;
	uint8_t _divCounter = 0;
	uint8_t _pulseCounter = 0;
	uint8_t _noiseCounter = 0;

public:
	uint8_t Audc = 0;
	uint8_t Audf = 0;
	uint8_t Audv = 0;

	__forceinline uint8_t GetOutput() { return (_pulseCounter & 0x01) * Audv; }

	void Phase0()
	{
		if(_clockEnable) {
			_noiseCounterBit4 = _noiseCounter & 0x01;

			switch(Audc & 0x03) {
				case 0:
				case 1: _pulseCounterHold = false; break;
				case 2: _pulseCounterHold = (_noiseCounter & 0x1E) != 0x02; break;
				case 3: _pulseCounterHold = !_noiseCounterBit4; break;
			}

			if((Audc & 0x03) == 0) {
				_noiseFeedback = ((_pulseCounter ^ _noiseCounter) & 0x01) || !(_noiseCounter || _pulseCounter != 0x0A) || !(Audc & 0x0C);
			} else {
				_noiseFeedback = (((_noiseCounter >> 2) ^ _noiseCounter) & 0x01) || _noiseCounter == 0;
			}
		}

		_clockEnable = _divCounter == Audf;
		if(_divCounter == Audf || _divCounter == 0x1F) {
			_divCounter = 0;
		} else {
			_divCounter++;
		}
	}

	void Phase1()
	{
		if(!_clockEnable) {
			return;
		}

		bool pulseFeedback = false;
		switch(Audc >> 2) {
			case 0: pulseFeedback = (((_pulseCounter >> 1) ^ _pulseCounter) & 0x01) && _pulseCounter != 0x0A && (Audc & 0x03); break;
			case 1: pulseFeedback = !(_pulseCounter & 0x08); break;
			case 2: pulseFeedback = !_noiseCounterBit4; break;
			case 3: pulseFeedback = !((_pulseCounter & 0x02) || !(_pulseCounter & 0x0E)); break;
		}

		_noiseCounter >>= 1;
		if(_noiseFeedback) {
			_noiseCounter |= 0x10;
		}

		if(!_pulseCounterHold) {
			_pulseCounter = ~(_pulseCounter >> 1) & 0x07;
			if(pulseFeedback) {
				_pulseCounter |= 0x08;
			}
		}
	}

	void Serialize(Serializer& s) override
	{
		SV(Audc);
		SV(Audf);
		SV(Audv);
		SV(_clockEnable);
		SV(_noiseFeedback);
		SV(_noiseCounterBit4);
		SV(_pulseCounterHold);
		SV(_divCounter);
		SV(_pulseCounter);
		SV(_noiseCounter);
	}
};

//What a controller connects to one of the paddle inputs (INPT0-3)
struct AtariPotLine
{
	enum class Type : uint8_t
	{
		Disconnected,
		Ground,
		Vcc
	};

	Type Connection = Type::Disconnected;
	uint32_t Resistance = 0;
};

//INPT0-3: a capacitor charged through the paddle's resistance, discharged by VBLANK bit 7
class AtariTiaPotInput : public ISerializable
{
private:
	static constexpr double MaxResistance = 1000000;
	static constexpr double SeriesResistance = 1800;
	static constexpr double DumpResistance = 50;
	static constexpr double Capacitance = 68e-9;
	static constexpr double SupplyVoltage = 5;
	static constexpr double TripPointLines = 379;

	double _voltage = 0;
	uint64_t _timestamp = 0;
	bool _isDumped = false;
	AtariPotLine _line = {};

public:
	double GetVoltage(uint64_t clock, double clockRate)
	{
		double elapsed = (double)(clock - _timestamp) / clockRate / Capacitance;
		if(_isDumped) {
			return _voltage * exp(-elapsed / DumpResistance);
		}
		switch(_line.Connection) {
			case AtariPotLine::Type::Vcc: return SupplyVoltage * (1 - (1 - _voltage / SupplyVoltage) * exp(-elapsed / (_line.Resistance + SeriesResistance)));
			case AtariPotLine::Type::Ground: return _voltage * exp(-elapsed / (_line.Resistance + SeriesResistance));
			default: return _voltage;
		}
	}

	void Update(uint64_t clock, double clockRate, AtariPotLine line, bool dump)
	{
		_voltage = GetVoltage(clock, clockRate);
		_timestamp = clock;
		_line = line;
		_isDumped = dump;
	}

	bool IsHigh(uint64_t clock, double clockRate)
	{
		double threshold = SupplyVoltage * (1 - exp(-TripPointLines * 228 / clockRate / (MaxResistance + SeriesResistance) / Capacitance));
		return !_isDumped && GetVoltage(clock, clockRate) > threshold;
	}

	void Serialize(Serializer& s) override
	{
		SV(_voltage);
		SV(_timestamp);
		SV(_isDumped);
		SV(_line.Connection);
		SV(_line.Resistance);
	}
};
