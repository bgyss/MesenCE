#include "pch.h"
#include "Atari/AtariControlManager.h"
#include "Atari/AtariConsole.h"
#include "Atari/AtariTia.h"
#include "Atari/Input/Atari7800Joystick.h"
#include "Atari/Input/Atari7800LightGun.h"
#include "Atari/Input/AtariDrivingController.h"
#include "Atari/Input/AtariJoystick.h"
#include "Atari/Input/AtariKeypad.h"
#include "Atari/Input/AtariPaddles.h"
#include "Atari/Input/AtariSwitches.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Utilities/Serializer.h"

AtariControlManager::AtariControlManager(Emulator* emu, AtariConsole* console) : BaseControlManager(emu, CpuType::Atari)
{
	_console = console;
}

ControllerConfig& AtariControlManager::GetPortConfig(uint8_t port)
{
	EmuSettings* settings = _emu->GetSettings();
	if(_console->GetModel() == AtariModel::Atari7800) {
		return port == 0 ? settings->GetAtari7800Config().Port1 : settings->GetAtari7800Config().Port2;
	}
	return port == 0 ? settings->GetAtari2600Config().Port1 : settings->GetAtari2600Config().Port2;
}

ControllerConfig& AtariControlManager::GetSwitchesConfig()
{
	EmuSettings* settings = _emu->GetSettings();
	return _console->GetModel() == AtariModel::Atari7800 ? settings->GetAtari7800Config().Switches : settings->GetAtari2600Config().Switches;
}

bool AtariControlManager::IsAutoDetectEnabled()
{
	EmuSettings* settings = _emu->GetSettings();
	return _console->GetModel() == AtariModel::Atari7800 ? settings->GetAtari7800Config().AutoDetectControllers : settings->GetAtari2600Config().AutoDetectControllers;
}

ControllerType AtariControlManager::GetPortType(uint8_t port)
{
	ControllerType type = GetPortConfig(port).Type;
	if(IsAutoDetectEnabled() && type != ControllerType::None) {
		ControllerType detectedType = port == 0 ? _gameControllers.Left : _gameControllers.Right;
		return detectedType == ControllerType::None ? type : detectedType;
	}
	return type;
}

shared_ptr<BaseControlDevice> AtariControlManager::CreateControllerDevice(ControllerType type, uint8_t port)
{
	shared_ptr<BaseControlDevice> device;

	KeyMappingSet keys = GetPortConfig(port).Keys;
	bool is7800 = _console->GetModel() == AtariModel::Atari7800;
	bool& allowInvalidInput = is7800 ? _emu->GetSettings()->GetAtari7800Config().AllowInvalidInput : _emu->GetSettings()->GetAtari2600Config().AllowInvalidInput;

	switch(type) {
		default: break;
		case ControllerType::AtariJoystick: device.reset(new AtariJoystick(_emu, port, keys, allowInvalidInput)); break;
		case ControllerType::Atari7800Joystick: device.reset(new Atari7800Joystick(_emu, port, keys, allowInvalidInput)); break;
		case ControllerType::Atari7800LightGun: device.reset(new Atari7800LightGun(_emu, _console, port, keys)); break;
		case ControllerType::AtariKeypad: device.reset(new AtariKeypad(_emu, port, keys)); break;

		//The mouse is used by the first controller that needs it
		case ControllerType::AtariPaddles: device.reset(new AtariPaddles(_emu, port, keys, port == 0 || GetPortType(0) != type)); break;
		case ControllerType::AtariDrivingController: device.reset(new AtariDrivingController(_emu, port, keys, port == 0 || GetPortType(0) != type)); break;
	}

	return device;
}

void AtariControlManager::UpdateControlDevices()
{
	EmuSettings* settings = _emu->GetSettings();
	bool autoDetect = IsAutoDetectEnabled();
	bool isUnchanged = settings->IsEqual(_prevPorts[0], GetPortConfig(0));
	isUnchanged &= settings->IsEqual(_prevPorts[1], GetPortConfig(1));
	isUnchanged &= settings->IsEqual(_prevSwitches, GetSwitchesConfig());
	isUnchanged &= settings->IsEqual(_prevAutoDetect, autoDetect);
	if(isUnchanged && _controlDevices.size() > 0) {
		//Keep the devices if their configuration is unchanged (some of them have a position)
		return;
	}

	auto lock = _deviceLock.AcquireSafe();

	ClearDevices();
	_swapPorts = autoDetect && _gameControllers.SwapPorts;
	_swapPaddles = autoDetect && _gameControllers.SwapPaddles;
	for(int i = 0; i < 2; i++) {
		shared_ptr<BaseControlDevice> device = CreateControllerDevice(GetPortType(i), i);
		_ports[_swapPorts ? (i ^ 1) : i] = (AtariControlDevice*)device.get();
		if(device) {
			RegisterControlDevice(device);
		}
	}

	shared_ptr<BaseControlDevice> switches(new AtariSwitches(_emu, _console->GetModel(), GetSwitchesConfig().Keys));
	_switches = (AtariSwitches*)switches.get();
	RegisterControlDevice(switches);

	WritePortA(_portAOutput);
}

uint8_t AtariControlManager::ReadPortA()
{
	uint8_t pins[2];
	for(int i = 0; i < 2; i++) {
		pins[i] = _ports[i] && _ports[i]->IsConnected() ? _ports[i]->GetDirectionPins() : 0x0F;
		if(_swapPaddles && _ports[i] && _ports[i]->GetControllerType() == ControllerType::AtariPaddles) {
			pins[i] = (pins[i] & 0x03) | ((pins[i] & 0x04) << 1) | ((pins[i] & 0x08) >> 1);
		}
	}
	return (pins[0] << 4) | pins[1];
}

void AtariControlManager::WritePortA(uint8_t value)
{
	_portAOutput = value;
	if(_ports[0]) {
		_ports[0]->SetDirectionPins(value >> 4);
	}
	if(_ports[1]) {
		_ports[1]->SetDirectionPins(value & 0x0F);
	}

	//The keypads connect or disconnect their columns right away
	if(_console->GetTia()) {
		_console->GetTia()->UpdatePots();
	}
}

uint8_t AtariControlManager::ReadSwitches()
{
	uint8_t value = _switches ? _switches->GetValue() : 0x3F;
	return _simulateInput ? (value & ~0x03) : value;
}

bool AtariControlManager::GetFireButton(uint8_t port)
{
	if(_simulateInput) {
		return true;
	} else if(!_ports[port] || !_ports[port]->IsConnected() || !_ports[port]->IsFirePressed()) {
		return false;
	}

	//The 7800's joysticks have 2 buttons, that both use this input, unless the console disables it (bits 2 and 4 of port B)
	bool isFireDisabled = _ports[port]->GetControllerType() == ControllerType::Atari7800Joystick && !(_portBOutput & (port == 0 ? 0x04 : 0x10));
	return !isFireDisabled;
}

AtariPotLine AtariControlManager::GetPotLine(uint8_t index)
{
	AtariControlDevice* device = _ports[index >> 1];
	if(!device || !device->IsConnected()) {
		return {};
	}
	bool swap = _swapPaddles && device->GetControllerType() == ControllerType::AtariPaddles;
	return device->GetPotLine((index & 0x01) ^ (swap ? 1 : 0));
}

void AtariControlManager::Serialize(Serializer& s)
{
	BaseControlManager::Serialize(s);
	SV(_portAOutput);
	SV(_portBOutput);

	if(!s.IsSaving()) {
		UpdateControlDevices();
	}

	for(uint8_t i = 0; i < _controlDevices.size(); i++) {
		SVI(_controlDevices[i]);
	}
}
