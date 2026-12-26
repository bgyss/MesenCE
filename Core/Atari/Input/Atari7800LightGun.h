#pragma once
#include "pch.h"
#include "Atari/AtariConsole.h"
#include "Atari/AtariMaria.h"
#include "Atari/Input/AtariControlDevice.h"

//Atari XG-1 light gun. The trigger is on the pin of the joystick's "up" direction, the light sensor is on the fire button's.
class Atari7800LightGun : public AtariControlDevice
{
private:
	//The sensor sees the beam a few lines above the point the gun is aimed at, and reacts slowly.
	//Games correct this: these values make the shots land where the mouse is (same as the k7800 core
	//for MiSTer: Copyright (c) 2019-2026 Jamie Blanks, MIT license).
	static constexpr int32_t LinesAbove = 14;
	static constexpr int32_t LineCount = 8;
	static constexpr int32_t SensorDelay = 49;
	static constexpr int32_t PulseLength = 65;

	AtariConsole* _console = nullptr;

protected:
	bool HasCoordinates() override { return true; }

	string GetKeyNames() override
	{
		return "F";
	}

	void InternalSetStateFromInput() override
	{
		MousePosition pos = KeyManager::GetMousePosition();
		for(KeyMapping& keyMapping : _keyMappings) {
			SetPressedState(Buttons::Fire, keyMapping.CustomKeys[AtariCustomKeys::LightGun]);
			if(KeyManager::IsKeyPressed(keyMapping.CustomKeys[AtariCustomKeys::LightGun + 1])) {
				//Shoot outside of the screen
				pos.X = -1;
				pos.Y = -1;
			}
		}
		SetCoordinates(pos);
	}

public:
	enum Buttons
	{
		Fire = 0
	};

	Atari7800LightGun(Emulator* emu, AtariConsole* console, uint8_t port, KeyMappingSet keyMappings) : AtariControlDevice(emu, ControllerType::Atari7800LightGun, port, keyMappings)
	{
		_console = console;
	}

	uint8_t GetDirectionPins() override
	{
		return 0x0E | (IsPressed(Buttons::Fire) ? 0x01 : 0);
	}

	bool IsFirePressed() override
	{
		MousePosition pos = GetCoordinates();
		AtariMaria* maria = _console->GetMaria();
		if(!maria || pos.X < 0 || pos.Y < 0) {
			return false;
		}

		int32_t lineLength = (int32_t)maria->GetCyclesPerLine();
		int32_t line = maria->GetScanline() - (int32_t)maria->GetFirstVisibleLine() - (pos.Y - LinesAbove);
		int32_t clocks = line * lineLength + maria->GetCycle() - (int32_t)maria->GetFirstVisibleCycle() - pos.X - SensorDelay;
		return clocks >= 0 && clocks / lineLength < LineCount && clocks % lineLength < PulseLength;
	}

	AtariPotLine GetPotLine(uint8_t index) override { return { AtariPotLine::Type::Ground, 0 }; }

	void InternalDrawController(InputHud& hud) override
	{
		hud.DrawOutline(11, 14);
		hud.DrawButton(2, 1, 7, 5, IsPressed(Buttons::Fire));
		hud.DrawNumber(_port + 1, 4, 7);
		hud.DrawMousePosition(GetCoordinates());
	}

	vector<DeviceButtonName> GetKeyNameAssociations() override
	{
		return {
			{ "x", BaseControlDevice::DeviceXCoordButtonId, true },
			{ "y", BaseControlDevice::DeviceYCoordButtonId, true },
			{ "trigger", Buttons::Fire },
		};
	}
};
