#pragma once
#include "pch.h"
#include "Lynx/LynxConsole.h"
#include "Shared/BaseControlDevice.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Shared/InputHud.h"

//The console's own buttons
class LynxController : public BaseControlDevice
{
public:
	//Same order as the bits of the console's register, then Pause
	enum Buttons
	{
		A = 0,
		B,
		Option2,
		Option1,
		Right,
		Left,
		Down,
		Up,
		Pause
	};

private:
	LynxConsole* _console = nullptr;
	uint32_t _turboSpeed = 0;

	//The player's up is another direction for the console, when it has to be held on its side
	Buttons GetDirection(int index)
	{
		static constexpr Buttons directions[4] = { Buttons::Up, Buttons::Right, Buttons::Down, Buttons::Left };
		if(_emu->GetSettings()->GetLynxConfig().AutoRotate) {
			switch(_console->GetRotation()) {
				case LynxRotation::None: break;
				case LynxRotation::Left: index += 1; break;
				case LynxRotation::UpsideDown: index += 2; break;
				case LynxRotation::Right: index += 3; break;
			}
		}
		return directions[index & 0x03];
	}

protected:
	string GetKeyNames() override
	{
		return "ab21RLDUP";
	}

	void InternalSetStateFromInput() override
	{
		bool turboOn = IsTurboOn(_turboSpeed);
		for(KeyMapping& keyMapping : _keyMappings) {
			SetPressedState(GetDirection(0), keyMapping.Up);
			SetPressedState(GetDirection(1), keyMapping.Right);
			SetPressedState(GetDirection(2), keyMapping.Down);
			SetPressedState(GetDirection(3), keyMapping.Left);
			SetPressedState(Buttons::A, keyMapping.A);
			SetPressedState(Buttons::B, keyMapping.B);
			SetPressedState(Buttons::Option1, keyMapping.L);
			SetPressedState(Buttons::Option2, keyMapping.R);
			SetPressedState(Buttons::Pause, keyMapping.Start);
			if(turboOn) {
				SetPressedState(Buttons::A, keyMapping.TurboA);
				SetPressedState(Buttons::B, keyMapping.TurboB);
			}
		}

		//Opposite directions can't be pressed at the same time
		if(IsPressed(Buttons::Up) && IsPressed(Buttons::Down)) {
			ClearBit(Buttons::Up);
			ClearBit(Buttons::Down);
		}
		if(IsPressed(Buttons::Left) && IsPressed(Buttons::Right)) {
			ClearBit(Buttons::Left);
			ClearBit(Buttons::Right);
		}
	}

public:
	LynxController(Emulator* emu, LynxConsole* console, uint8_t port, KeyMappingSet keyMappings) : BaseControlDevice(emu, ControllerType::LynxController, port, keyMappings)
	{
		_console = console;
		_turboSpeed = keyMappings.TurboSpeed;
	}

	uint8_t GetJoystick(bool isLeftHanded)
	{
		uint8_t value = 0;
		for(int i = 0; i < 8; i++) {
			//Left-handed players turn the console: the directions are swapped
			int bit = isLeftHanded && i >= Buttons::Right ? (i ^ 1) : i;
			value |= IsPressed(i) ? (1 << bit) : 0;
		}
		return value;
	}

	bool IsPausePressed() { return IsPressed(Buttons::Pause); }

	uint8_t ReadRam(uint16_t addr) override { return 0; }
	void WriteRam(uint16_t addr, uint8_t value) override {}

	void InternalDrawController(InputHud& hud) override
	{
		hud.DrawOutline(41, 14);

		hud.DrawButton(5, 3, 3, 3, IsPressed(GetDirection(0)));
		hud.DrawButton(8, 6, 3, 3, IsPressed(GetDirection(1)));
		hud.DrawButton(5, 9, 3, 3, IsPressed(GetDirection(2)));
		hud.DrawButton(2, 6, 3, 3, IsPressed(GetDirection(3)));
		hud.DrawButton(5, 6, 3, 3, false);

		hud.DrawButton(14, 2, 5, 3, IsPressed(Buttons::Option1));
		hud.DrawButton(14, 6, 5, 3, IsPressed(Buttons::Pause));
		hud.DrawButton(14, 10, 5, 3, IsPressed(Buttons::Option2));

		hud.DrawButton(26, 7, 4, 4, IsPressed(Buttons::B));
		hud.DrawButton(33, 4, 4, 4, IsPressed(Buttons::A));
	}

	vector<DeviceButtonName> GetKeyNameAssociations() override
	{
		return {
			{ "a", Buttons::A },
			{ "b", Buttons::B },
			{ "option1", Buttons::Option1 },
			{ "option2", Buttons::Option2 },
			{ "pause", Buttons::Pause },
			{ "up", Buttons::Up },
			{ "down", Buttons::Down },
			{ "left", Buttons::Left },
			{ "right", Buttons::Right },
		};
	}
};
