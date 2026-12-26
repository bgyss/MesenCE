#pragma once
#include "pch.h"
#include "Atari/AtariTypes.h"
#include "Utilities/ISerializable.h"

class AtariControlManager;

// Atari 2600/7800 RIOT (6532): 128 bytes of RAM, 2 I/O ports and a timer.
//
// The timer's behavior around the moment it expires, and the PA7 edge detection, follow Stella
// (src/emucore/M6532). Copyright (c) 1995-2026 by Bradford W. Mott, Stephen Anthony and the Stella
// Team, GPL version 2 or any later version; this file, as part of MesenCE, under version 3.
class AtariRiot final : public ISerializable
{
public:
	static constexpr uint32_t RamSize = 0x80;

private:
	static constexpr uint8_t TimerFlag = 0x80;
	static constexpr uint8_t EdgeFlag = 0x40;

	AtariControlManager* _controlManager = nullptr;
	AtariRiotState _state = {};
	uint8_t* _ram = nullptr;

	bool _timerWrapped = false; //The timer went from $00 to $FF during the current cycle
	bool _pa7Sync = true;
	bool _pa7Last = true;

	uint8_t ReadPortA();
	uint8_t ReadPortB();
	void UpdateEdgeDetector();
	void UpdatePortAOutput();

public:
	AtariRiot(AtariControlManager* controlManager);
	~AtariRiot();

	uint8_t* GetRam() { return _ram; }
	AtariRiotState& GetState() { return _state; }

	__forceinline void ExecCpuCycle()
	{
		_timerWrapped = false;
		if(_state.InterruptFlags & TimerFlag) {
			//Once it has expired, the timer decrements at every cycle
			_state.Timer--;
			_timerWrapped = _state.Timer == 0xFF;
			_state.SubTimer = (_state.SubTimer + 1) & ((1 << _state.TimerShift) - 1);
		} else if(++_state.SubTimer >= (1 << _state.TimerShift)) {
			_state.SubTimer = 0;
			if(_state.Timer == 0) {
				_state.InterruptFlags |= TimerFlag;
				_timerWrapped = true;
			}
			_state.Timer--;
		}
	}

	//addr: A0-A6 of the RAM (when A9 is 0) or A0-A4 of the registers (when A9 is 1)
	uint8_t Read(uint16_t addr);
	uint8_t Peek(uint16_t addr);
	void Write(uint16_t addr, uint8_t value);

	void Serialize(Serializer& s) override;
};
