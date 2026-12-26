#include "pch.h"
#include "Atari/AtariRiot.h"
#include "Atari/AtariControlManager.h"
#include "Utilities/Serializer.h"

AtariRiot::AtariRiot(AtariControlManager* controlManager)
{
	_controlManager = controlManager;
	_ram = new uint8_t[RamSize];
	memset(_ram, 0, RamSize);

	//The timer runs from power on, at its slowest speed
	_state.Timer = 0xFF;
	_state.TimerShift = 10;
}

AtariRiot::~AtariRiot()
{
	delete[] _ram;
}

uint8_t AtariRiot::ReadPortA()
{
	return (_state.OutA | ~_state.DdrA) & _controlManager->ReadPortA();
}

uint8_t AtariRiot::ReadPortB()
{
	return (_state.OutB | ~_state.DdrB) & (_controlManager->ReadSwitches() | _state.DdrB);
}

void AtariRiot::UpdateEdgeDetector()
{
	//The level of PA7 is only sampled when the chip is accessed, and used at the following access
	bool stable = _pa7Sync;
	_pa7Sync = (((_state.DdrA & 0x80) ? _state.OutA : _controlManager->ReadPortA()) & 0x80) != 0;
	if(_pa7Last != stable && stable == _state.EdgeDetectPositive) {
		_state.InterruptFlags |= EdgeFlag;
	}
	_pa7Last = stable;
}

void AtariRiot::UpdatePortAOutput()
{
	_controlManager->WritePortA(_state.OutA | ~_state.DdrA);
}

uint8_t AtariRiot::Read(uint16_t addr)
{
	UpdateEdgeDetector();
	uint8_t value = Peek(addr);
	if(addr & 0x200) {
		switch(addr & 0x07) {
			case 0x00:
			case 0x02: _controlManager->SetInputReadFlag(); break;

			case 0x04:
			case 0x06:
				//Reading the timer acknowledges it, except at the very cycle it expires
				if(!_timerWrapped) {
					_state.InterruptFlags &= ~TimerFlag;
				}
				break;

			case 0x05:
			case 0x07: _state.InterruptFlags &= ~EdgeFlag; break;
		}
	}
	return value;
}

uint8_t AtariRiot::Peek(uint16_t addr)
{
	if(!(addr & 0x200)) {
		return _ram[addr & 0x7F];
	}

	switch(addr & 0x07) {
		case 0x00: return ReadPortA();
		case 0x01: return _state.DdrA;
		case 0x02: return ReadPortB();
		case 0x03: return _state.DdrB;

		case 0x04:
		case 0x06:
			return _state.Timer;

		default: return _state.InterruptFlags;
	}
}

void AtariRiot::Write(uint16_t addr, uint8_t value)
{
	UpdateEdgeDetector();
	if(!(addr & 0x200)) {
		_ram[addr & 0x7F] = value;
		return;
	}

	if(addr & 0x04) {
		if(addr & 0x10) {
			static constexpr uint8_t timerShift[4] = { 0, 3, 6, 10 };
			_state.TimerShift = timerShift[addr & 0x03];
			_state.Timer = value;
			_state.SubTimer = (1 << _state.TimerShift) - 1; //The first decrement is at the next cycle
			if(!_timerWrapped) {
				_state.InterruptFlags &= ~TimerFlag;
			}
		} else {
			_state.EdgeDetectPositive = (addr & 0x01) != 0;
		}
	} else {
		switch(addr & 0x03) {
			case 0x00:
				_state.OutA = value;
				UpdatePortAOutput();
				break;
			case 0x01:
				_state.DdrA = value;
				UpdatePortAOutput();
				break;
			case 0x02:
				_state.OutB = value;
				_controlManager->WritePortB(_state.OutB | ~_state.DdrB);
				break;
			case 0x03:
				_state.DdrB = value;
				_controlManager->WritePortB(_state.OutB | ~_state.DdrB);
				break;
		}
	}
}

void AtariRiot::Serialize(Serializer& s)
{
	SVArray(_ram, RamSize);
	SV(_state.OutA);
	SV(_state.DdrA);
	SV(_state.OutB);
	SV(_state.DdrB);
	SV(_state.Timer);
	SV(_state.TimerShift);
	SV(_state.SubTimer);
	SV(_state.InterruptFlags);
	SV(_state.EdgeDetectPositive);
	SV(_timerWrapped);
	SV(_pa7Sync);
	SV(_pa7Last);
}
