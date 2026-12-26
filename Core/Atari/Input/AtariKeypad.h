#pragma once
#include "pch.h"
#include "Atari/Input/AtariControlDevice.h"

//Keyboard controller, kid's controller, video touch pad (Star Raiders): a 12-key pad.
//The game selects a row with the direction pins and reads the 3 columns on the other inputs.
class AtariKeypad : public AtariControlDevice
{
private:
	static constexpr uint32_t PullUpResistance = 4700;

	uint8_t _rows = 0x0F;

	bool IsColumnPressed(int column)
	{
		for(int row = 0; row < 4; row++) {
			if(!(_rows & (1 << row)) && IsPressed(row * 3 + column)) {
				return true;
			}
		}
		return false;
	}

protected:
	string GetKeyNames() override
	{
		return "123456789*0#";
	}

	void InternalSetStateFromInput() override
	{
		for(KeyMapping& keyMapping : _keyMappings) {
			for(int i = 0; i < 12; i++) {
				SetPressedState(i, keyMapping.CustomKeys[AtariCustomKeys::Keypad + i]);
			}
		}
	}

	void Serialize(Serializer& s) override
	{
		BaseControlDevice::Serialize(s);
		SV(_rows);
	}

public:
	AtariKeypad(Emulator* emu, uint8_t port, KeyMappingSet keyMappings) : AtariControlDevice(emu, ControllerType::AtariKeypad, port, keyMappings)
	{
	}

	uint8_t GetDirectionPins() override { return _rows; }
	void SetDirectionPins(uint8_t value) override { _rows = value & 0x0F; }

	bool IsFirePressed() override { return IsColumnPressed(2); }

	AtariPotLine GetPotLine(uint8_t index) override
	{
		if(IsColumnPressed(index)) {
			return { AtariPotLine::Type::Ground, 0 };
		}
		return { AtariPotLine::Type::Vcc, PullUpResistance };
	}

	void InternalDrawController(InputHud& hud) override
	{
		hud.DrawOutline(21, 24);
		for(int i = 0; i < 12; i++) {
			hud.DrawButton(4 + (i % 3) * 5, 7 + (i / 3) * 4, 3, 3, IsPressed(i));
		}
		hud.DrawNumber(_port + 1, 9, 1);
	}

	vector<DeviceButtonName> GetKeyNameAssociations() override
	{
		return {
			{ "one", 0 },
			{ "two", 1 },
			{ "three", 2 },
			{ "four", 3 },
			{ "five", 4 },
			{ "six", 5 },
			{ "seven", 6 },
			{ "eight", 7 },
			{ "nine", 8 },
			{ "star", 9 },
			{ "zero", 10 },
			{ "pound", 11 },
		};
	}
};
