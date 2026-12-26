#include "pch.h"
#include "NDS/NdsControlManager.h"
#include "NDS/Input/NdsController.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Utilities/Serializer.h"

NdsControlManager::NdsControlManager(Emulator* emu) : BaseControlManager(emu, CpuType::NdsArm9)
{
}

shared_ptr<BaseControlDevice> NdsControlManager::CreateControllerDevice(ControllerType type, uint8_t port)
{
	shared_ptr<BaseControlDevice> device;
	if(type == ControllerType::NdsController) {
		device.reset(new NdsController(_emu, port, _emu->GetSettings()->GetNdsConfig().Controller.Keys));
	}
	return device;
}

void NdsControlManager::UpdateControlDevices()
{
	NdsConfig cfg = _emu->GetSettings()->GetNdsConfig();
	if(_emu->GetSettings()->IsEqual(_prevConfig, cfg) && _controlDevices.size() > 0) {
		//Do nothing if configuration is unchanged
		return;
	}

	auto lock = _deviceLock.AcquireSafe();
	ClearDevices();

	//The buttons and the touch screen are part of the console: they are always there
	RegisterControlDevice(CreateControllerDevice(ControllerType::NdsController, 0));
	_prevConfig = cfg;
}

NdsInput NdsControlManager::GetInput()
{
	NdsInput input;
	shared_ptr<NdsController> controller = GetControlDevice<NdsController>();
	if(controller) {
		controller->GetInput(input);
	}
	return input;
}

void NdsControlManager::Serialize(Serializer& s)
{
	BaseControlManager::Serialize(s);
	for(uint8_t i = 0; i < _controlDevices.size(); i++) {
		SVI(_controlDevices[i]);
	}
}
