#include "pch.h"
#include "Lynx/LynxControlManager.h"
#include "Lynx/Input/LynxController.h"
#include "Lynx/LynxConsole.h"
#include "Lynx/LynxSuzy.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Utilities/Serializer.h"

LynxControlManager::LynxControlManager(Emulator* emu, LynxConsole* console) : BaseControlManager(emu, CpuType::Lynx)
{
	_console = console;
}

shared_ptr<BaseControlDevice> LynxControlManager::CreateControllerDevice(ControllerType type, uint8_t port)
{
	shared_ptr<BaseControlDevice> device;
	if(type == ControllerType::LynxController) {
		device.reset(new LynxController(_emu, _console, port, _emu->GetSettings()->GetLynxConfig().Controller.Keys));
	}
	return device;
}

void LynxControlManager::UpdateControlDevices()
{
	ControllerConfig& config = _emu->GetSettings()->GetLynxConfig().Controller;
	if(_emu->GetSettings()->IsEqual(_prevConfig, config) && _controlDevices.size() > 0) {
		//Do nothing if the configuration is unchanged
		return;
	}

	auto lock = _deviceLock.AcquireSafe();
	ClearDevices();
	shared_ptr<BaseControlDevice> device(CreateControllerDevice(ControllerType::LynxController, 0));
	_controller = (LynxController*)device.get();
	RegisterControlDevice(device);
}

uint8_t LynxControlManager::ReadJoystick()
{
	return _controller ? _controller->GetJoystick(_console->GetSuzy()->IsLeftHanded()) : 0;
}

uint8_t LynxControlManager::ReadSwitches()
{
	return _controller && _controller->IsPausePressed() ? 0x01 : 0x00;
}

void LynxControlManager::Serialize(Serializer& s)
{
	BaseControlManager::Serialize(s);
	if(!s.IsSaving()) {
		UpdateControlDevices();
	}

	for(uint8_t i = 0; i < _controlDevices.size(); i++) {
		SVI(_controlDevices[i]);
	}
}
