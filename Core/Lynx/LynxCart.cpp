#include "pch.h"
#include "Lynx/LynxCart.h"
#include "Shared/BatteryManager.h"
#include "Shared/Emulator.h"
#include "Shared/MemoryOperationType.h"
#include "Shared/MemoryType.h"
#include "Utilities/Serializer.h"

LynxCart::LynxCart(Emulator* emu, LynxConsole* console, LynxGameInfo& info, vector<uint8_t>& romData)
{
	_emu = emu;

	_prgRomSize = (uint32_t)romData.size();
	_prgRom = new uint8_t[_prgRomSize];
	memcpy(_prgRom, romData.data(), _prgRomSize);
	_emu->RegisterMemory(MemoryType::LynxPrgRom, _prgRom, _prgRomSize);
	if(info.Type == LynxRomType::Homebrew) {
		return;
	}

	for(LynxBankInfo& bank : info.Banks) {
		if(bank.Type == LynxBankType::Ram) {
			_ramSize += bank.GetSize();
		} else if(bank.Type == LynxBankType::SaveRam) {
			_saveRamSize += bank.GetSize();
		}
	}
	bool hasEeprom = info.Eeprom != LynxEepromType::None && _saveRamSize == 0;
	if(hasEeprom) {
		_saveRamSize = LynxEeprom::GetSize(info.Eeprom);
	}

	if(_ramSize > 0) {
		_ram = new uint8_t[_ramSize];
	}
	if(_saveRamSize > 0) {
		_saveRam = new uint8_t[_saveRamSize];
		memset(_saveRam, 0xFF, _saveRamSize);
		_emu->RegisterMemory(MemoryType::LynxSaveRam, _saveRam, _saveRamSize);
	}
	if(hasEeprom) {
		_eeprom.reset(new LynxEeprom(console, info.Eeprom, info.IsEeprom8Bit, _saveRam));
	}

	uint32_t ramOffset = 0;
	uint32_t saveRamOffset = 0;
	for(int i = 0; i < 4; i++) {
		LynxBankInfo& bank = info.Banks[i];
		if(bank.Type == LynxBankType::Unused) {
			continue;
		}

		if(bank.Type == LynxBankType::Rom) {
			_banks[i].Memory = _prgRom + bank.RomOffset;
		} else {
			bool isSaveRam = bank.Type == LynxBankType::SaveRam;
			uint32_t& offset = isSaveRam ? saveRamOffset : ramOffset;
			_banks[i].Memory = (isSaveRam ? _saveRam : _ram) + offset;
			_banks[i].IsWritable = true;
			offset += bank.GetSize();
			if(bank.RomOffset >= 0) {
				memcpy(_banks[i].Memory, _prgRom + bank.RomOffset, bank.GetSize());
			}
		}

		_banks[i].Mask = bank.GetSize() - 1;
		while((1u << _banks[i].BlockShift) < bank.BlockSize) {
			_banks[i].BlockShift++;
		}
	}

	_state.BlockSize[0] = (uint16_t)info.Banks[0].BlockSize;
	_state.BlockSize[1] = (uint16_t)info.Banks[2].BlockSize;
}

LynxCart::~LynxCart()
{
	delete[] _prgRom;
	delete[] _ram;
	delete[] _saveRam;
}

void LynxCart::LoadBattery()
{
	if(_saveRam) {
		_emu->GetBatteryManager()->LoadBattery(".sav", _saveRam, _saveRamSize);
	}
}

void LynxCart::SaveBattery()
{
	if(_saveRam) {
		_emu->GetBatteryManager()->SaveBattery(".sav", _saveRam, _saveRamSize);
	}
}

void LynxCart::UpdateEeprom()
{
	if(_eeprom) {
		_eeprom->SetPins((_state.Counter & 0x80) != 0, (_state.Counter & 0x02) != 0, _state.AudioOutput);
	}
}

void LynxCart::IncrementCounter()
{
	if(!_state.Strobe) {
		_state.Counter = (_state.Counter + 1) & CounterMask;
		UpdateEeprom();
	}
}

void LynxCart::SetAddressStrobe(bool strobe)
{
	if(strobe) {
		_state.Counter = 0;
		UpdateEeprom();
		if(!_state.Strobe) {
			_state.Block = (_state.Block << 1) | (_state.AddressData ? 1 : 0);
		}
	}
	_state.Strobe = strobe;
}

uint8_t LynxCart::Peek(int port)
{
	Bank& bank = GetBank(port);
	return bank.Memory ? bank.Memory[GetAddress(bank)] : 0xFF;
}

uint8_t LynxCart::Read(int port)
{
	uint8_t value = Peek(port);
	if(_emu->IsDebugging()) {
		AddressInfo addr = GetAbsoluteAddress(port);
		if(addr.Type == MemoryType::LynxPrgRom) {
			_emu->ProcessMemoryAccess<CpuType::Lynx, MemoryType::LynxPrgRom, MemoryOperationType::Read>(addr.Address, value);
		} else if(addr.Type == MemoryType::LynxSaveRam) {
			_emu->ProcessMemoryAccess<CpuType::Lynx, MemoryType::LynxSaveRam, MemoryOperationType::Read>(addr.Address, value);
		}
	}
	IncrementCounter();
	return value;
}

void LynxCart::Write(int port, uint8_t value)
{
	Bank& bank = GetBank(port);
	if(bank.IsWritable) {
		AddressInfo addr = GetAbsoluteAddress(port);
		if(addr.Type == MemoryType::LynxSaveRam) {
			_emu->ProcessMemoryAccess<CpuType::Lynx, MemoryType::LynxSaveRam, MemoryOperationType::Write>(addr.Address, value);
		}
		bank.Memory[GetAddress(bank)] = value;
	}
	IncrementCounter();
}

AddressInfo LynxCart::GetAbsoluteAddress(int port)
{
	Bank& bank = GetBank(port);
	if(bank.Memory) {
		uint8_t* position = bank.Memory + GetAddress(bank);
		if(position >= _prgRom && position < _prgRom + _prgRomSize) {
			return { (int32_t)(position - _prgRom), MemoryType::LynxPrgRom };
		} else if(_saveRam && position >= _saveRam && position < _saveRam + _saveRamSize) {
			return { (int32_t)(position - _saveRam), MemoryType::LynxSaveRam };
		}
	}
	return { -1, MemoryType::None };
}

void LynxCart::Serialize(Serializer& s)
{
	SV(_state.Block);
	SV(_state.Counter);
	SV(_state.Strobe);
	SV(_state.AddressData);
	SV(_state.AudioOutput);
	if(_ram) {
		SVArray(_ram, _ramSize);
	}
	if(_eeprom) {
		SV(_eeprom);
	} else if(_saveRam) {
		SVArray(_saveRam, _saveRamSize);
	}
}
