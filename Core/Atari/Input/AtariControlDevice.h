#pragma once
#include "pch.h"
#include "Atari/AtariTiaObjects.h"
#include "Shared/BaseControlDevice.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Shared/InputHud.h"
#include "Shared/KeyManager.h"
#include "Utilities/Serializer.h"

//Where the keys of each controller are in KeyMapping::CustomKeys (the joysticks use the standard keys).
//They are always all set, because the emulator can pick the controller by itself for each game.
namespace AtariCustomKeys
{
	static constexpr int Paddles = 0; //Paddle A: left, right, fire - paddle B: left, right, fire
	static constexpr int Driving = 6; //Left, right, fire
	static constexpr int Keypad = 9; //1-9, *, 0, #
	static constexpr int LightGun = 21; //Fire, fire outside of the screen
	static constexpr int Switches = 0; //Select, Reset, Color/B&W (2600) or Pause (7800), left difficulty, right difficulty
}

//A controller connected to one of the 2 joystick ports
class AtariControlDevice : public BaseControlDevice
{
public:
	AtariControlDevice(Emulator* emu, ControllerType type, uint8_t port, KeyMappingSet keyMappings) : BaseControlDevice(emu, type, port, keyMappings)
	{
	}

	//Pins 1 to 4 of the port (0 = connected to ground)
	virtual uint8_t GetDirectionPins() { return 0x0F; }
	virtual void SetDirectionPins(uint8_t value) {}

	//Pin 6
	virtual bool IsFirePressed() { return false; }

	//Pin 5 (0) and pin 9 (1)
	virtual AtariPotLine GetPotLine(uint8_t index) { return {}; }

	uint8_t ReadRam(uint16_t addr) override { return GetDirectionPins(); }
	void WriteRam(uint16_t addr, uint8_t value) override {}
};
