#pragma once
#include "pch.h"
#include "Atari/AtariTypes.h"
#include "Atari/AtariTiaObjects.h"
#include "Shared/BaseControlManager.h"
#include "Shared/SettingTypes.h"

class AtariConsole;
class AtariControlDevice;
class AtariSwitches;

//Controllers a game was made for (None: unknown)
struct AtariGameControllers
{
	ControllerType Left = ControllerType::None;
	ControllerType Right = ControllerType::None;
	bool SwapPorts = false;
	bool SwapPaddles = false;
};

class AtariControlManager final : public BaseControlManager
{
private:
	AtariConsole* _console = nullptr;
	ControllerConfig _prevPorts[2] = {};
	ControllerConfig _prevSwitches = {};
	bool _prevAutoDetect = false;

	AtariControlDevice* _ports[2] = {};
	AtariSwitches* _switches = nullptr;
	uint8_t _portAOutput = 0xFF;
	uint8_t _portBOutput = 0xFF;

	AtariGameControllers _gameControllers = {};
	bool _swapPorts = false;
	bool _swapPaddles = false;

	//Presses all the buttons, while the TV format is being detected
	bool _simulateInput = false;

	ControllerConfig& GetPortConfig(uint8_t port);
	ControllerConfig& GetSwitchesConfig();
	bool IsAutoDetectEnabled();
	ControllerType GetPortType(uint8_t port);

public:
	AtariControlManager(Emulator* emu, AtariConsole* console);

	void SetGameControllers(AtariGameControllers controllers) { _gameControllers = controllers; }
	void SetSimulatedInput(bool enabled) { _simulateInput = enabled; }

	shared_ptr<BaseControlDevice> CreateControllerDevice(ControllerType type, uint8_t port) override;
	void UpdateControlDevices() override;

	//RIOT port A: left controller on bits 4-7, right controller on bits 0-3
	uint8_t ReadPortA();
	void WritePortA(uint8_t value);

	//RIOT port B
	uint8_t ReadSwitches();
	void WritePortB(uint8_t value) { _portBOutput = value; }

	//TIA inputs: INPT4-5 and INPT0-3
	bool GetFireButton(uint8_t port);
	AtariPotLine GetPotLine(uint8_t index);

	void Serialize(Serializer& s) override;
};
