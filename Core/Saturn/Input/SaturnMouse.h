#pragma once
#include "pch.h"
#include "Saturn/Input/ISaturnDevice.h"
#include "Shared/BaseControlDevice.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Shared/KeyManager.h"

//Shuttle Mouse
class SaturnMouse : public BaseControlDevice, public ISaturnDevice
{
public:
	enum Buttons
	{
		Left = 0,
		Right,
		Middle,
		Start
	};

protected:
	string GetKeyNames() override { return "LRMS"; }
	bool HasCoordinates() override { return true; }

	void InternalSetStateFromInput() override
	{
		for(KeyMapping& keyMapping : _keyMappings) {
			SetPressedState(Buttons::Left, KeyManager::IsKeyPressed(keyMapping.CustomKeys[0]));
			SetPressedState(Buttons::Right, KeyManager::IsKeyPressed(keyMapping.CustomKeys[1]));
			SetPressedState(Buttons::Middle, KeyManager::IsKeyPressed(keyMapping.CustomKeys[2]));
			SetPressedState(Buttons::Start, KeyManager::IsKeyPressed(keyMapping.CustomKeys[3]));
		}
		SetMovement(KeyManager::GetMouseMovement(_emu, _emu->GetSettings()->GetInputConfig().MouseSensitivity));
	}

public:
	SaturnMouse(Emulator* emu, uint8_t port, KeyMappingSet keyMappings) : BaseControlDevice(emu, ControllerType::SaturnMouse, port, keyMappings)
	{
	}

	uint8_t ReadRam(uint16_t addr) override { return 0; }
	void WriteRam(uint16_t addr, uint8_t value) override {}

	void GetDeviceInput(SaturnDeviceInput& input) override
	{
		MouseMovement movement = GetMovement();
		input.Type = SaturnDeviceType::Mouse;
		input.X = movement.dx;
		input.Y = movement.dy;
		input.Buttons = (IsPressed(Buttons::Left) ? SaturnButtons::A : 0) | (IsPressed(Buttons::Right) ? SaturnButtons::B : 0) | (IsPressed(Buttons::Middle) ? SaturnButtons::C : 0) | (IsPressed(Buttons::Start) ? SaturnButtons::Start : 0);
	}

	vector<DeviceButtonName> GetKeyNameAssociations() override
	{
		return {
			{ "x", BaseControlDevice::DeviceXCoordButtonId, true },
			{ "y", BaseControlDevice::DeviceYCoordButtonId, true },
			{ "left", Buttons::Left },
			{ "right", Buttons::Right },
			{ "middle", Buttons::Middle },
			{ "start", Buttons::Start },
		};
	}
};
