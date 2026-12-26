#include "pch.h"
#include "Lynx/LynxEeprom.h"
#include "Lynx/LynxConsole.h"
#include "Utilities/Serializer.h"

LynxEeprom::LynxEeprom(LynxConsole* console, LynxEepromType type, bool is8Bit, uint8_t* data)
{
	_console = console;
	_data = data;
	_is8Bit = is8Bit;

	//The 93C56 and 93C76 ignore the first bit of the address
	static constexpr uint8_t addressBits[6] = { 0, 6, 8, 8, 10, 10 };
	_addressBits = addressBits[(int)type] + (is8Bit ? 1 : 0);
	_addressMask = GetSize(type) / (is8Bit ? 1 : 2) - 1;

	_state.Type = type;
	_state.Output = true;
}

void LynxEeprom::WriteAll(uint16_t value)
{
	for(uint32_t i = 0; i <= _addressMask; i++) {
		WriteValue(i, value);
	}
}

void LynxEeprom::WriteValue(uint32_t addr, uint16_t value)
{
	if(!_state.WriteEnabled) {
		return;
	}

	if(_is8Bit) {
		_data[addr] = (uint8_t)value;
	} else {
		_data[addr * 2] = (uint8_t)value;
		_data[addr * 2 + 1] = value >> 8;
	}
	_readyClock = _console->GetMasterClock() + WriteDuration;
}

void LynxEeprom::SetPins(bool chipSelect, bool clock, bool input)
{
	if(chipSelect != _state.Selected) {
		_state.Selected = chipSelect;
		_state.BitCount = 0;
		_state.Command = 0;
		_state.Output = true;
	}

	bool risingEdge = clock && !_state.Clock;
	_state.Clock = clock;
	if(chipSelect && risingEdge) {
		ProcessBit(input);
	}
}

//Commands: 1 (start bit), 2 bits for the operation, address, data
void LynxEeprom::ProcessBit(bool input)
{
	uint8_t headerSize = 3 + _addressBits;
	uint8_t valueSize = _is8Bit ? 8 : 16;
	uint8_t commandSize = headerSize + valueSize;
	if(_state.BitCount == 0 && !input) {
		return;
	} else if(_state.BitCount <= commandSize) {
		//Stops after the end of the command, to ignore any other bit
		_state.BitCount++;
	}

	if(_state.BitCount <= headerSize) {
		_state.Command = (_state.Command << 1) | (input ? 1 : 0);
		if(_state.BitCount == headerSize) {
			ProcessCommand();
		}
		return;
	}

	uint32_t addr = _state.Command & _addressMask;
	switch((_state.Command >> _addressBits) & 0x03) {
		case 0:
			if(((_state.Command >> (_addressBits - 2)) & 0x03) == 1) {
				//Write to all addresses
				_state.ReadData = (_state.ReadData << 1) | (input ? 1 : 0);
				if(_state.BitCount == commandSize) {
					WriteAll(_state.ReadData);
				}
			}
			break;

		case 1:
			_state.ReadData = (_state.ReadData << 1) | (input ? 1 : 0);
			if(_state.BitCount == commandSize) {
				WriteValue(addr, _state.ReadData);
			}
			break;

		case 2:
			_state.Output = (_state.ReadData & (1 << (valueSize - 1))) != 0;
			_state.ReadData <<= 1;
			break;
	}
}

void LynxEeprom::ProcessCommand()
{
	uint32_t addr = _state.Command & _addressMask;
	_state.ReadData = 0;
	switch((_state.Command >> _addressBits) & 0x03) {
		case 0:
			switch((_state.Command >> (_addressBits - 2)) & 0x03) {
				case 0: _state.WriteEnabled = false; break;
				case 2: WriteAll(0xFFFF); break;
				case 3: _state.WriteEnabled = true; break;
			}
			break;

		case 2:
			//A 0 is sent before the data
			_state.ReadData = _is8Bit ? _data[addr] : (_data[addr * 2] | (_data[addr * 2 + 1] << 8));
			_state.Output = false;
			break;

		case 3: WriteValue(addr, 0xFFFF); break;
	}
}

bool LynxEeprom::GetOutput()
{
	//Not connected (high) when the chip isn't selected. After a write, shows when it is done.
	bool isReady = _console->GetMasterClock() >= _readyClock;
	return !_state.Selected || (_state.Output && isReady);
}

void LynxEeprom::Serialize(Serializer& s)
{
	SV(_state.Selected);
	SV(_state.Clock);
	SV(_state.WriteEnabled);
	SV(_state.Output);
	SV(_state.BitCount);
	SV(_state.Command);
	SV(_state.ReadData);
	SV(_readyClock);
	SVArray(_data, GetSize(_state.Type));
}
