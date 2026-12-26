#include "pch.h"
#include "Saturn/SaturnControlManager.h"
#include "Saturn/Input/ISaturnDevice.h"
#include "Saturn/Input/SaturnController.h"
#include "Saturn/Input/SaturnLightGun.h"
#include "Saturn/Input/SaturnMouse.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Utilities/Serializer.h"

SaturnControlManager::SaturnControlManager(Emulator* emu) : BaseControlManager(emu, CpuType::SaturnMaster)
{
}

shared_ptr<BaseControlDevice> SaturnControlManager::CreateControllerDevice(ControllerType type, uint8_t port)
{
	SaturnConfig& cfg = _emu->GetSettings()->GetSaturnConfig();
	KeyMappingSet keys = port == 0 ? cfg.Port1.Keys : cfg.Port2.Keys;
	switch(type) {
		case ControllerType::SaturnController: return shared_ptr<BaseControlDevice>(new SaturnController(_emu, port, keys));
		case ControllerType::SaturnMouse: return shared_ptr<BaseControlDevice>(new SaturnMouse(_emu, port, keys));
		case ControllerType::SaturnLightGun: return shared_ptr<BaseControlDevice>(new SaturnLightGun(_emu, port, keys));
		default: return nullptr;
	}
}

void SaturnControlManager::UpdateControlDevices()
{
	SaturnConfig cfg = _emu->GetSettings()->GetSaturnConfig();
	if(_emu->GetSettings()->IsEqual(_prevConfig, cfg) && _controlDevices.size() > 0) {
		//Do nothing if configuration is unchanged
		return;
	}

	auto lock = _deviceLock.AcquireSafe();
	ClearDevices();
	for(uint8_t i = 0; i < 2; i++) {
		shared_ptr<BaseControlDevice> device = CreateControllerDevice(i == 0 ? cfg.Port1.Type : cfg.Port2.Type, i);
		if(device) {
			RegisterControlDevice(device);
		}
	}
	_prevConfig = cfg;
}

void SaturnControlManager::GetInput(SaturnInput& input, FrameInfo pictureSize)
{
	for(shared_ptr<BaseControlDevice>& device : _controlDevices) {
		ISaturnDevice* saturnDevice = dynamic_cast<ISaturnDevice*>(device.get());
		if(saturnDevice) {
			SaturnDeviceInput& deviceInput = input.Devices[device->GetPort() == 0 ? 0 : 6];
			deviceInput.PictureWidth = std::max<uint32_t>(1, pictureSize.Width);
			deviceInput.PictureHeight = std::max<uint32_t>(1, pictureSize.Height);
			saturnDevice->GetDeviceInput(deviceInput);
		}
	}
}

void SaturnControlManager::Serialize(Serializer& s)
{
	BaseControlManager::Serialize(s);
	if(!s.IsSaving()) {
		UpdateControlDevices();
	}
	for(uint8_t i = 0; i < _controlDevices.size(); i++) {
		SVI(_controlDevices[i]);
	}
}
