#pragma once
#include "pch.h"
#include "Debugger/AddressInfo.h"
#include "Lynx/LynxEeprom.h"
#include "Lynx/LynxGameInfo.h"
#include "Lynx/LynxTypes.h"
#include "Utilities/ISerializable.h"

class Emulator;
class LynxConsole;

// The cartridge isn't part of the CPU's address space: the game chooses a block (by sending its number bit by bit to a
// shift register), then reads the data one byte at a time through one of the 2 cartridge ports.
class LynxCart final : public ISerializable
{
private:
	static constexpr uint16_t CounterMask = 0x7FF;

	struct Bank
	{
		uint8_t* Memory = nullptr;
		uint32_t Mask = 0;
		uint8_t BlockShift = 0;
		bool IsWritable = false;
	};

	Emulator* _emu = nullptr;
	unique_ptr<LynxEeprom> _eeprom;

	LynxCartState _state = {};
	Bank _banks[4];

	uint8_t* _prgRom = nullptr;
	uint32_t _prgRomSize = 0;
	uint8_t* _ram = nullptr; //Neither saved nor shown by the debugger: only LNX2 files can have some
	uint32_t _ramSize = 0;
	uint8_t* _saveRam = nullptr;
	uint32_t _saveRamSize = 0;

	Bank& GetBank(int port) { return _banks[port * 2 + (_state.AudioOutput && _banks[port * 2 + 1].Memory ? 1 : 0)]; }
	uint32_t GetAddress(Bank& bank) { return ((_state.Block << bank.BlockShift) | (_state.Counter & ((1 << bank.BlockShift) - 1))) & bank.Mask; }
	void IncrementCounter();
	void UpdateEeprom();

public:
	LynxCart(Emulator* emu, LynxConsole* console, LynxGameInfo& info, vector<uint8_t>& romData);
	~LynxCart();

	void LoadBattery();
	void SaveBattery();

	uint8_t Read(int port);
	uint8_t Peek(int port);
	void Write(int port, uint8_t value);

	//Position of the next byte to read, in the ROM or in the save RAM
	AddressInfo GetAbsoluteAddress(int port);

	//Pins controlled by Mikey
	void SetAddressStrobe(bool strobe);
	void SetAddressData(bool data) { _state.AddressData = data; }
	void SetAudioOutput(bool value) { _state.AudioOutput = value; }
	bool GetAudioInput() { return !_eeprom || _eeprom->GetOutput(); }

	LynxCartState& GetState() { return _state; }
	LynxEeprom* GetEeprom() { return _eeprom.get(); }

	void Serialize(Serializer& s) override;
};
