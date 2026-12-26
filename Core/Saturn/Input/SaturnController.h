#pragma once
#include "pch.h"
#include "Saturn/Input/ISaturnDevice.h"
#include "Shared/BaseControlDevice.h"
#include "Shared/Emulator.h"
#include "Shared/InputHud.h"

//Standard control pad
class SaturnController : public BaseControlDevice, public ISaturnDevice
{
public:
	enum Buttons
	{
		Up = 0,
		Down,
		Left,
		Right,
		Start,
		A,
		B,
		C,
		X,
		Y,
		Z,
		L,
		R
	};

private:
	uint32_t _turboSpeed = 0;

protected:
	string GetKeyNames() override
	{
		return "UDLRSABCXYZlr";
	}

	void InternalSetStateFromInput() override
	{
		bool turboOn = IsTurboOn(_turboSpeed);

		//Same keys as the Mega Drive's 6-button pad. U and D: the buttons on top of the pad.
		for(KeyMapping& keyMapping : _keyMappings) {
			SetPressedState(Buttons::Up, keyMapping.Up);
			SetPressedState(Buttons::Down, keyMapping.Down);
			SetPressedState(Buttons::Left, keyMapping.Left);
			SetPressedState(Buttons::Right, keyMapping.Right);
			SetPressedState(Buttons::Start, keyMapping.Start);
			SetPressedState(Buttons::A, keyMapping.A);
			SetPressedState(Buttons::B, keyMapping.B);
			SetPressedState(Buttons::C, keyMapping.X);
			SetPressedState(Buttons::X, keyMapping.Y);
			SetPressedState(Buttons::Y, keyMapping.L);
			SetPressedState(Buttons::Z, keyMapping.R);
			SetPressedState(Buttons::L, keyMapping.U);
			SetPressedState(Buttons::R, keyMapping.D);

			if(turboOn) {
				SetPressedState(Buttons::A, keyMapping.TurboA);
				SetPressedState(Buttons::B, keyMapping.TurboB);
				SetPressedState(Buttons::C, keyMapping.TurboX);
				SetPressedState(Buttons::X, keyMapping.TurboY);
				SetPressedState(Buttons::Y, keyMapping.TurboL);
				SetPressedState(Buttons::Z, keyMapping.TurboR);
			}
		}

		//If both U+D or L+R are pressed at the same time, act as if neither is pressed. There is no setting for this: the console
		//recognizes the type of the controller from these buttons, and would find something else than a control pad.
		if(IsPressed(Buttons::Up) && IsPressed(Buttons::Down)) {
			ClearBit(Buttons::Down);
			ClearBit(Buttons::Up);
		}
		if(IsPressed(Buttons::Left) && IsPressed(Buttons::Right)) {
			ClearBit(Buttons::Left);
			ClearBit(Buttons::Right);
		}
	}

public:
	SaturnController(Emulator* emu, uint8_t port, KeyMappingSet keyMappings) : BaseControlDevice(emu, ControllerType::SaturnController, port, keyMappings)
	{
		_turboSpeed = keyMappings.TurboSpeed;
	}

	uint8_t ReadRam(uint16_t addr) override { return 0; }
	void WriteRam(uint16_t addr, uint8_t value) override {}

	void GetDeviceInput(SaturnDeviceInput& input) override
	{
		static constexpr uint32_t bits[] = {
			SaturnButtons::Up, SaturnButtons::Down, SaturnButtons::Left, SaturnButtons::Right, SaturnButtons::Start, SaturnButtons::A, SaturnButtons::B, SaturnButtons::C, SaturnButtons::X, SaturnButtons::Y, SaturnButtons::Z, SaturnButtons::L, SaturnButtons::R
		};

		input.Type = SaturnDeviceType::ControlPad;
		for(uint8_t i = 0; i <= Buttons::R; i++) {
			if(IsPressed(i)) {
				input.Buttons |= bits[i];
			}
		}
	}

	void InternalDrawController(InputHud& hud) override
	{
		hud.DrawOutline(37, 14);

		hud.DrawButton(5, 3, 3, 3, IsPressed(Buttons::Up));
		hud.DrawButton(5, 9, 3, 3, IsPressed(Buttons::Down));
		hud.DrawButton(2, 6, 3, 3, IsPressed(Buttons::Left));
		hud.DrawButton(8, 6, 3, 3, IsPressed(Buttons::Right));
		hud.DrawButton(5, 6, 3, 3, false);

		hud.DrawButton(24, 9, 3, 3, IsPressed(Buttons::A));
		hud.DrawButton(28, 8, 3, 3, IsPressed(Buttons::B));
		hud.DrawButton(32, 7, 3, 3, IsPressed(Buttons::C));
		hud.DrawButton(24, 5, 3, 3, IsPressed(Buttons::X));
		hud.DrawButton(28, 4, 3, 3, IsPressed(Buttons::Y));
		hud.DrawButton(32, 3, 3, 3, IsPressed(Buttons::Z));

		hud.DrawButton(3, 0, 6, 2, IsPressed(Buttons::L));
		hud.DrawButton(28, 0, 6, 2, IsPressed(Buttons::R));

		hud.DrawButton(16, 9, 4, 2, IsPressed(Buttons::Start));
		hud.DrawNumber(_port + 1, 17, 3);
	}

	vector<DeviceButtonName> GetKeyNameAssociations() override
	{
		return {
			{ "up", Buttons::Up },
			{ "down", Buttons::Down },
			{ "left", Buttons::Left },
			{ "right", Buttons::Right },
			{ "start", Buttons::Start },
			{ "a", Buttons::A },
			{ "b", Buttons::B },
			{ "c", Buttons::C },
			{ "x", Buttons::X },
			{ "y", Buttons::Y },
			{ "z", Buttons::Z },
			{ "l", Buttons::L },
			{ "r", Buttons::R },
		};
	}
};
