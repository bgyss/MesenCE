#pragma once
#include "pch.h"
#include "Atari/Input/AtariControlDevice.h"

//Atari 7800 joystick (or joypad) with 2 buttons
class Atari7800Joystick : public AtariControlDevice
{
private:
	uint32_t _turboSpeed = 0;
	bool& _allowInvalidInput;

protected:
	string GetKeyNames() override
	{
		return "UDLR12";
	}

	void InternalSetStateFromInput() override
	{
		bool turboOn = IsTurboOn(_turboSpeed);
		for(KeyMapping& keyMapping : _keyMappings) {
			SetPressedState(Buttons::Up, keyMapping.Up);
			SetPressedState(Buttons::Down, keyMapping.Down);
			SetPressedState(Buttons::Left, keyMapping.Left);
			SetPressedState(Buttons::Right, keyMapping.Right);
			SetPressedState(Buttons::Button1, keyMapping.A);
			SetPressedState(Buttons::Button2, keyMapping.B);
			if(turboOn) {
				SetPressedState(Buttons::Button1, keyMapping.TurboA);
				SetPressedState(Buttons::Button2, keyMapping.TurboB);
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
		Button1, //Left button
		Button2
	};

	Atari7800Joystick(Emulator* emu, uint8_t port, KeyMappingSet keyMappings, bool& allowInvalidInput) : AtariControlDevice(emu, ControllerType::Atari7800Joystick, port, keyMappings), _allowInvalidInput(allowInvalidInput)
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

	//Both buttons also act as the 2600's fire button
	bool IsFirePressed() override { return IsPressed(Buttons::Button1) || IsPressed(Buttons::Button2); }

	AtariPotLine GetPotLine(uint8_t index) override
	{
		bool pressed = IsPressed(index == 0 ? Buttons::Button2 : Buttons::Button1);
		return { pressed ? AtariPotLine::Type::Vcc : AtariPotLine::Type::Ground, 0 };
	}

	void InternalDrawController(InputHud& hud) override
	{
		hud.DrawOutline(33, 14);

		hud.DrawButton(5, 3, 3, 3, IsPressed(Buttons::Up));
		hud.DrawButton(5, 9, 3, 3, IsPressed(Buttons::Down));
		hud.DrawButton(2, 6, 3, 3, IsPressed(Buttons::Left));
		hud.DrawButton(8, 6, 3, 3, IsPressed(Buttons::Right));
		hud.DrawButton(5, 6, 3, 3, false);

		hud.DrawButton(19, 6, 4, 4, IsPressed(Buttons::Button1));
		hud.DrawButton(25, 6, 4, 4, IsPressed(Buttons::Button2));

		hud.DrawNumber(_port + 1, 13, 2);
	}

	vector<DeviceButtonName> GetKeyNameAssociations() override
	{
		return {
			{ "button1", Buttons::Button1 },
			{ "button2", Buttons::Button2 },
			{ "up", Buttons::Up },
			{ "down", Buttons::Down },
			{ "left", Buttons::Left },
			{ "right", Buttons::Right },
		};
	}
};
