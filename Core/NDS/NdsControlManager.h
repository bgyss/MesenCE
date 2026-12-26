#pragma once
#include "pch.h"
#include "MelonDS/Interface/NdsCore.h"
#include "Shared/BaseControlManager.h"
#include "Shared/SettingTypes.h"

class Emulator;

class NdsControlManager final : public BaseControlManager
{
private:
	NdsConfig _prevConfig = {};

public:
	NdsControlManager(Emulator* emu);

	shared_ptr<BaseControlDevice> CreateControllerDevice(ControllerType type, uint8_t port) override;
	void UpdateControlDevices() override;

	NdsInput GetInput();

	void Serialize(Serializer& s) override;
};
