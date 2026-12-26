#pragma once
#include "pch.h"
#include "Lynx/LynxTypes.h"
#include "Utilities/ISerializable.h"

class LynxConsole;

// 93C46-93C86 serial EEPROM, used by recent games to save data. Their cartridges connect it to the address counter
// (bit 7: chip select, bit 1: clock) and to the AUDIN pin (data).
class LynxEeprom final : public ISerializable
{
private:
	//Time needed to write a value: 3 milliseconds
	static constexpr uint32_t WriteDuration = 48000;

	LynxConsole* _console = nullptr;
	LynxEepromState _state = {};
	bool _is8Bit = false;
	uint8_t _addressBits = 0;
	uint32_t _addressMask = 0;
	uint64_t _readyClock = 0;
	uint8_t* _data = nullptr;

	void WriteAll(uint16_t value);
	void WriteValue(uint32_t addr, uint16_t value);
	void ProcessBit(bool input);
	void ProcessCommand();

public:
	LynxEeprom(LynxConsole* console, LynxEepromType type, bool is8Bit, uint8_t* data);

	static uint32_t GetSize(LynxEepromType type) { return type == LynxEepromType::None ? 0 : (64 << (uint32_t)type); }

	void SetPins(bool chipSelect, bool clock, bool input);
	bool GetOutput();

	LynxEepromState& GetState() { return _state; }

	void Serialize(Serializer& s) override;
};
