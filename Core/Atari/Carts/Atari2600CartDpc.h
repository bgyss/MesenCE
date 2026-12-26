#pragma once
#include "pch.h"
#include "Atari/Carts/Atari2600Cart.h"
#include "Utilities/Serializer.h"

//Pitfall II: 8 KB of code in 2 banks, and the DPC chip, which has 2 KB of graphics read through 8 data
//fetchers, a random number generator, and 3 fetchers that can play square waves
class Atari2600CartDpc : public Atari2600Cart
{
private:
	static constexpr double OscillatorRate = 20000;
	static constexpr double CpuClockRate = 3579545.0 / 3;
	static constexpr uint32_t GraphicsOffset = 0x2000;
	static constexpr uint32_t GraphicsSize = 0x800;

	uint8_t _bank = 1;
	uint8_t _top[8] = {};
	uint8_t _bottom[8] = {};
	uint16_t _counter[8] = {};
	uint8_t _flag[8] = {};
	bool _musicMode[3] = {};
	uint8_t _randomNumber = 1;
	double _oscillator = 0;

	void SelectBank(uint8_t bank)
	{
		_bank = bank;
		//$1000-$107F are the chip's registers
		MapRom(0x80, 0xF80, bank * 0x1000 + 0x80);
	}

	void ClockRandomNumber()
	{
		//Shift register: the new bit is the inverted XOR of bits 7, 5, 4 and 3
		uint8_t bit = ~((_randomNumber >> 7) ^ (_randomNumber >> 5) ^ (_randomNumber >> 4) ^ (_randomNumber >> 3)) & 0x01;
		_randomNumber = (_randomNumber << 1) | bit;
	}

	void ClockMusic()
	{
		for(int i = 5; i < 8; i++) {
			if(!_musicMode[i - 5]) {
				continue;
			}
			uint8_t low = (uint8_t)_counter[i];
			low = _top[i] == 0 ? 0 : (low == 0 ? _top[i] : low - 1);
			if(low <= _bottom[i]) {
				_flag[i] = 0x00;
			} else if(low <= _top[i]) {
				_flag[i] = 0xFF;
			}
			_counter[i] = (_counter[i] & 0x700) | low;
		}
	}

	uint8_t ReadRegister(uint8_t addr, bool isPeek)
	{
		uint8_t index = addr & 0x07;
		uint8_t flag = _flag[index];
		if((uint8_t)_counter[index] == _top[index]) {
			flag = 0xFF;
		} else if((uint8_t)_counter[index] == _bottom[index]) {
			flag = 0x00;
		}

		uint8_t result = 0;
		switch(addr >> 3) {
			case 0:
				if(index < 4) {
					result = _randomNumber;
				} else {
					static constexpr uint8_t amplitude[8] = { 0x00, 0x04, 0x05, 0x09, 0x06, 0x0A, 0x0B, 0x0F };
					int value = 0;
					for(int i = 0; i < 3; i++) {
						uint8_t channelFlag = index == i + 5 ? flag : _flag[i + 5];
						value |= _musicMode[i] && channelFlag ? (1 << i) : 0;
					}
					result = amplitude[value];
				}
				break;

			case 1: result = _prgRom[GraphicsOffset + GraphicsSize - 1 - _counter[index]]; break;
			case 2: result = _prgRom[GraphicsOffset + GraphicsSize - 1 - _counter[index]] & flag; break;
			case 7: result = flag; break;
		}

		if(!isPeek) {
			_flag[index] = flag;
			if(index < 5 || !_musicMode[index - 5]) {
				_counter[index] = (_counter[index] - 1) & 0x7FF;
			}
		}
		return result;
	}

	void WriteRegister(uint8_t addr, uint8_t value)
	{
		uint8_t index = addr & 0x07;
		switch((addr >> 3) & 0x07) {
			case 0:
				_top[index] = value;
				_flag[index] = 0x00;
				break;

			case 1: _bottom[index] = value; break;
			case 2: _counter[index] = (_counter[index] & 0x700) | (index >= 5 && _musicMode[index - 5] ? _top[index] : value); break;

			case 3:
				_counter[index] = ((value & 0x07) << 8) | (_counter[index] & 0xFF);
				if(index >= 5) {
					_musicMode[index - 5] = (value & 0x10) != 0;
				}
				break;

			case 6: _randomNumber = 1; break;
		}
	}

protected:
	void InitBanks() override { SelectBank(_bank); }

	void OnCartAccess(uint16_t addr, uint8_t value, bool isWrite) override
	{
		if(addr == 0xFF8 || addr == 0xFF9) {
			SelectBank(addr & 0x01);
		}
	}

public:
	bool HasClock() override { return true; }

	void ExecCpuCycle() override
	{
		_oscillator += OscillatorRate / CpuClockRate;
		if(_oscillator >= 1) {
			_oscillator -= 1;
			ClockMusic();
		}
	}

	uint8_t Read(uint16_t addr, uint8_t openBus) override
	{
		ClockRandomNumber();
		return (addr & 0xFFF) < 0x40 ? ReadRegister(addr & 0x3F, false) : Atari2600Cart::Read(addr, openBus);
	}

	uint8_t Peek(uint16_t addr) override
	{
		return (addr & 0xFFF) < 0x40 ? ReadRegister(addr & 0x3F, true) : Atari2600Cart::Peek(addr);
	}

	void Write(uint16_t addr, uint8_t value) override
	{
		ClockRandomNumber();
		addr &= 0xFFF;
		if(addr >= 0x40 && addr < 0x80) {
			WriteRegister(addr & 0x3F, value);
		} else {
			Atari2600Cart::Write(addr, value);
		}
	}

	void Serialize(Serializer& s) override
	{
		SV(_bank);
		SVArray(_top, 8);
		SVArray(_bottom, 8);
		SVArray(_counter, 8);
		SVArray(_flag, 8);
		SVArray(_musicMode, 3);
		SV(_randomNumber);
		SV(_oscillator);
		if(!s.IsSaving()) {
			SelectBank(_bank);
		}
	}
};
