#pragma once
#include "pch.h"
#include "Shared/BaseControlManager.h"
#include "Shared/SettingTypes.h"

class LynxConsole;
class LynxController;

class LynxControlManager final : public BaseControlManager
{
private:
	LynxConsole* _console = nullptr;
	LynxController* _controller = nullptr;
	ControllerConfig _prevConfig = {};

public:
	LynxControlManager(Emulator* emu, LynxConsole* console);

	shared_ptr<BaseControlDevice> CreateControllerDevice(ControllerType type, uint8_t port) override;
	void UpdateControlDevices() override;

	//Suzy's registers
	uint8_t ReadJoystick();
	uint8_t ReadSwitches();

	void Serialize(Serializer& s) override;
};
