#pragma once
#include "pch.h"
#include "Atari/Input/AtariControlDevice.h"

//Driving controller (Indy 500): a wheel that turns without end, 16 steps per turn
class AtariDrivingController : public AtariControlDevice
{
private:
	static constexpr int32_t UnitsPerStep = 16;
	static constexpr int32_t KeySpeed = 4;

	bool _useMouse = false;
	int32_t _position = 0;

protected:
	bool HasCoordinates() override { return true; }

	string GetKeyNames() override
	{
		return "F";
	}

	void InternalSetStateFromInput() override
	{
		MouseMovement mov = {};
		if(_useMouse) {
			mov.dx = KeyManager::GetMouseMovement(_emu, _emu->GetSettings()->GetInputConfig().MouseSensitivity).dx;
		}
		for(KeyMapping& keyMapping : _keyMappings) {
			uint16_t* keys = keyMapping.CustomKeys + AtariCustomKeys::Driving;
			mov.dx += (KeyManager::IsKeyPressed(keys[1]) ? KeySpeed : 0) - (KeyManager::IsKeyPressed(keys[0]) ? KeySpeed : 0);
			SetPressedState(Buttons::Fire, keys[2]);
		}
		SetMovement(mov);
	}

	void OnAfterSetState() override
	{
		_position = (_position + GetMovement().dx) & (UnitsPerStep * 4 - 1);
	}

	void Serialize(Serializer& s) override
	{
		BaseControlDevice::Serialize(s);
		SV(_position);
	}

public:
	enum Buttons
	{
		Fire = 0
	};

	AtariDrivingController(Emulator* emu, uint8_t port, KeyMappingSet keyMappings, bool useMouse) : AtariControlDevice(emu, ControllerType::AtariDrivingController, port, keyMappings)
	{
		_useMouse = useMouse;
	}

	uint8_t GetDirectionPins() override
	{
		//The position is a 2-bit Gray code
		static constexpr uint8_t grayCode[4] = { 0x03, 0x01, 0x00, 0x02 };
		return 0x0C | grayCode[_position / UnitsPerStep];
	}

	bool IsFirePressed() override { return IsPressed(Buttons::Fire); }

	void InternalDrawController(InputHud& hud) override
	{
		hud.DrawOutline(27, 14);
		hud.DrawButton(3 + (_position / UnitsPerStep) * 3, 6, 3, 3, true);
		hud.DrawButton(19, 6, 4, 4, IsPressed(Buttons::Fire));
		hud.DrawNumber(_port + 1, 13, 2);
	}

	vector<DeviceButtonName> GetKeyNameAssociations() override
	{
		return {
			{ "fire", Buttons::Fire },
			{ "x", BaseControlDevice::DeviceXCoordButtonId, true },
			{ "y", BaseControlDevice::DeviceYCoordButtonId, true },
		};
	}
};
