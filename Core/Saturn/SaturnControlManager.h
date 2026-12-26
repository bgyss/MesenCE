#pragma once
#include "pch.h"
#include "BeetleSaturn/Interface/SaturnCore.h"
#include "Shared/BaseControlManager.h"
#include "Shared/SettingTypes.h"

class Emulator;

class SaturnControlManager final : public BaseControlManager
{
private:
	SaturnConfig _prevConfig = {};

public:
	SaturnControlManager(Emulator* emu);

	shared_ptr<BaseControlDevice> CreateControllerDevice(ControllerType type, uint8_t port) override;
	void UpdateControlDevices() override;

	void GetInput(SaturnInput& input, FrameInfo pictureSize);

	void Serialize(Serializer& s) override;
};
