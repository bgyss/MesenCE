#pragma once
#include "pch.h"
#include "Atari/Input/AtariControlDevice.h"

class AtariJoystick : public AtariControlDevice
{
private:
	uint32_t _turboSpeed = 0;
	bool& _allowInvalidInput;

protected:
	string GetKeyNames() override
	{
		return "UDLRF";
	}

	void InternalSetStateFromInput() override
	{
		bool turboOn = IsTurboOn(_turboSpeed);
		for(KeyMapping& keyMapping : _keyMappings) {
			SetPressedState(Buttons::Up, keyMapping.Up);
			SetPressedState(Buttons::Down, keyMapping.Down);
			SetPressedState(Buttons::Left, keyMapping.Left);
			SetPressedState(Buttons::Right, keyMapping.Right);
			SetPressedState(Buttons::Fire, keyMapping.A);
			if(turboOn) {
				SetPressedState(Buttons::Fire, keyMapping.TurboA);
			}
		}

		if(!_allowInvalidInput) {
			//If both U+D or L+R are pressed at the same time, act as if neither is pressed
			if(IsPressed(Buttons::Up) && IsPressed(Buttons::Down)) {
				ClearBit(Buttons::Down);
				ClearBit(Buttons::Up);
			}
			if(IsPressed(Buttons::Left) && IsPressed(Buttons::Right)) {
				ClearBit(Buttons::Left);
				ClearBit(Buttons::Right);
			}
		}
	}

public:
	enum Buttons
	{
		Up = 0,
		Down,
		Left,
		Right,
		Fire
	};

	AtariJoystick(Emulator* emu, uint8_t port, KeyMappingSet keyMappings, bool& allowInvalidInput) : AtariControlDevice(emu, ControllerType::AtariJoystick, port, keyMappings), _allowInvalidInput(allowInvalidInput)
	{
		_turboSpeed = keyMappings.TurboSpeed;
	}

	uint8_t GetDirectionPins() override
	{
		return (
			(IsPressed(Buttons::Up) ? 0 : 0x01) |
			(IsPressed(Buttons::Down) ? 0 : 0x02) |
			(IsPressed(Buttons::Left) ? 0 : 0x04) |
			(IsPressed(Buttons::Right) ? 0 : 0x08));
	}

	bool IsFirePressed() override { return IsPressed(Buttons::Fire); }

	void InternalDrawController(InputHud& hud) override
	{
		hud.DrawOutline(27, 14);

		hud.DrawButton(5, 3, 3, 3, IsPressed(Buttons::Up));
		hud.DrawButton(5, 9, 3, 3, IsPressed(Buttons::Down));
		hud.DrawButton(2, 6, 3, 3, IsPressed(Buttons::Left));
		hud.DrawButton(8, 6, 3, 3, IsPressed(Buttons::Right));
		hud.DrawButton(5, 6, 3, 3, false);

		hud.DrawButton(19, 6, 4, 4, IsPressed(Buttons::Fire));

		hud.DrawNumber(_port + 1, 13, 2);
	}

	vector<DeviceButtonName> GetKeyNameAssociations() override
	{
		return {
			{ "fire", Buttons::Fire },
			{ "up", Buttons::Up },
			{ "down", Buttons::Down },
			{ "left", Buttons::Left },
			{ "right", Buttons::Right },
		};
	}
};
