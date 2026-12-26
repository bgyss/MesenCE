#pragma once
#include "pch.h"
#include "Saturn/Input/ISaturnDevice.h"
#include "Shared/BaseControlDevice.h"
#include "Shared/Emulator.h"
#include "Shared/InputHud.h"
#include "Shared/KeyManager.h"

//Virtua Gun / Stunner. It points to the place of the mouse. Shooting outside of the picture reloads in most games: the mouse can be
//outside of the picture, or the second key can be used.
class SaturnLightGun : public BaseControlDevice, public ISaturnDevice
{
public:
	enum Buttons
	{
		Trigger = 0,
		Start,
		Reload
	};

protected:
	string GetKeyNames() override { return "TSR"; }
	bool HasCoordinates() override { return true; }

	void InternalSetStateFromInput() override
	{
		for(KeyMapping& keyMapping : _keyMappings) {
			SetPressedState(Buttons::Trigger, KeyManager::IsKeyPressed(keyMapping.CustomKeys[0]));
			SetPressedState(Buttons::Reload, KeyManager::IsKeyPressed(keyMapping.CustomKeys[1]));
			SetPressedState(Buttons::Start, KeyManager::IsKeyPressed(keyMapping.CustomKeys[2]));
		}
		SetCoordinates(KeyManager::GetMousePosition());
	}

public:
	SaturnLightGun(Emulator* emu, uint8_t port, KeyMappingSet keyMappings) : BaseControlDevice(emu, ControllerType::SaturnLightGun, port, keyMappings)
	{
	}

	uint8_t ReadRam(uint16_t addr) override { return 0; }
	void WriteRam(uint16_t addr, uint8_t value) override {}

	void GetDeviceInput(SaturnDeviceInput& input) override
	{
		MousePosition pos = GetCoordinates();
		bool isInside = pos.X >= 0 && pos.Y >= 0 && pos.X < input.PictureWidth && pos.Y < input.PictureHeight;
		input.Type = SaturnDeviceType::LightGun;
		input.X = pos.X;
		input.Y = pos.Y;
		input.Offscreen = !isInside || IsPressed(Buttons::Reload);
		input.Buttons = (IsPressed(Buttons::Trigger) || IsPressed(Buttons::Reload) ? SaturnButtons::A : 0) | (IsPressed(Buttons::Start) ? SaturnButtons::Start : 0);
	}

	void InternalDrawController(InputHud& hud) override
	{
		hud.DrawOutline(11, 14);
		hud.DrawButton(1, 1, 3, 5, IsPressed(Buttons::Trigger) || IsPressed(Buttons::Reload));
		hud.DrawButton(5, 1, 2, 4, IsPressed(Buttons::Start));
		hud.DrawMousePosition(GetCoordinates());
	}

	vector<DeviceButtonName> GetKeyNameAssociations() override
	{
		return {
			{ "x", BaseControlDevice::DeviceXCoordButtonId, true },
			{ "y", BaseControlDevice::DeviceYCoordButtonId, true },
			{ "trigger", Buttons::Trigger },
			{ "start", Buttons::Start },
			{ "reload", Buttons::Reload },
		};
	}
};
