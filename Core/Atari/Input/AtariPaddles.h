#pragma once
#include "pch.h"
#include "Atari/Input/AtariControlDevice.h"

//A pair of paddles (one port). The mouse moves the first paddle, both can be used with keys.
class AtariPaddles : public AtariControlDevice
{
private:
	//Position of a paddle, in tenths of a kiloohm. 0 is all the way to the right.
	static constexpr int32_t MaxPosition = 10000;
	static constexpr int32_t InitialPosition = 2500;
	//How far a paddle turns when the mouse moves by one pixel: most games then follow the mouse
	static constexpr int32_t MouseScale = 16;
	static constexpr int16_t MaxKeySpeed = 8;

	bool _useMouse = false;
	int32_t _position[2] = { InitialPosition, InitialPosition };
	int16_t _keySpeed[2] = {};

	int16_t GetKeyMovement(int paddle)
	{
		int direction = 0;
		for(KeyMapping& keyMapping : _keyMappings) {
			uint16_t* keys = keyMapping.CustomKeys + AtariCustomKeys::Paddles + paddle * 3;
			direction += (KeyManager::IsKeyPressed(keys[1]) ? 1 : 0) - (KeyManager::IsKeyPressed(keys[0]) ? 1 : 0);
		}

		//Start slowly, to allow small movements
		_keySpeed[paddle] = direction == 0 ? 0 : std::min<int16_t>(_keySpeed[paddle] + 1, MaxKeySpeed);
		return direction == 0 ? 0 : (direction > 0 ? _keySpeed[paddle] : -_keySpeed[paddle]);
	}

protected:
	bool HasCoordinates() override { return true; }

	string GetKeyNames() override
	{
		return "AB";
	}

	void InternalSetStateFromInput() override
	{
		for(KeyMapping& keyMapping : _keyMappings) {
			SetPressedState(Buttons::FireA, keyMapping.CustomKeys[AtariCustomKeys::Paddles + 2]);
			SetPressedState(Buttons::FireB, keyMapping.CustomKeys[AtariCustomKeys::Paddles + 5]);
		}

		//The horizontal movement is the first paddle's, the vertical movement the second one's
		MouseMovement mov = {};
		if(_useMouse) {
			mov.dx = KeyManager::GetMouseMovement(_emu, _emu->GetSettings()->GetInputConfig().MouseSensitivity).dx;
		}
		mov.dx += GetKeyMovement(0);
		mov.dy = GetKeyMovement(1);
		SetMovement(mov);
	}

	void OnAfterSetState() override
	{
		MouseMovement mov = GetMovement();
		_position[0] = std::clamp(_position[0] - mov.dx * MouseScale, 0, MaxPosition);
		_position[1] = std::clamp(_position[1] - mov.dy * MouseScale, 0, MaxPosition);
	}

	void Serialize(Serializer& s) override
	{
		BaseControlDevice::Serialize(s);
		SVArray(_position, 2);
		SVArray(_keySpeed, 2);
	}

public:
	enum Buttons
	{
		FireA = 0,
		FireB
	};

	AtariPaddles(Emulator* emu, uint8_t port, KeyMappingSet keyMappings, bool useMouse) : AtariControlDevice(emu, ControllerType::AtariPaddles, port, keyMappings)
	{
		_useMouse = useMouse;
	}

	uint8_t GetDirectionPins() override
	{
		//The fire buttons are on the pins of the joystick's right and left directions
		return 0x03 | (IsPressed(Buttons::FireA) ? 0 : 0x08) | (IsPressed(Buttons::FireB) ? 0 : 0x04);
	}

	AtariPotLine GetPotLine(uint8_t index) override
	{
		return { AtariPotLine::Type::Vcc, (uint32_t)_position[index] * 100 };
	}

	void InternalDrawController(InputHud& hud) override
	{
		hud.DrawOutline(35, 14);
		for(int i = 0; i < 2; i++) {
			int x = 3 + i * 16;
			int pos = (MaxPosition - _position[i]) * 10 / MaxPosition;
			hud.DrawButton(x, 9, 13, 2, false);
			hud.DrawButton(x + pos, 8, 3, 4, true);
			hud.DrawButton(x, 3, 3, 3, IsPressed(i == 0 ? Buttons::FireA : Buttons::FireB));
		}
		hud.DrawNumber(_port + 1, 16, 2);
	}

	vector<DeviceButtonName> GetKeyNameAssociations() override
	{
		return {
			{ "fireA", Buttons::FireA },
			{ "fireB", Buttons::FireB },
			{ "x", BaseControlDevice::DeviceXCoordButtonId, true },
			{ "y", BaseControlDevice::DeviceYCoordButtonId, true },
		};
	}
};
