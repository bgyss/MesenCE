#pragma once
#include "pch.h"
#include "NES/Mappers/Nintendo/MMC3.h"

class BmcGn45 : public MMC3
{
private:
	uint8_t _selectedBlock = 0;
	//MesenCE: was _wramEnabled, which hid MMC3::_wramEnabled: both were saved under the key
	//"wramEnabled" and a loaded state gave this one MMC3's value (same bug as MMC3_49)
	bool _multicartWramEnabled = false;

protected:
	uint16_t RegisterStartAddress() override { return 0x6000; }
	uint16_t RegisterEndAddress() override { return 0xFFFF; }

	void Serialize(Serializer& s) override
	{
		MMC3::Serialize(s);
		SV(_selectedBlock);
		SV(_multicartWramEnabled);
		if(!s.IsSaving()) {
			//MesenCE: MMC3::Serialize maps the banks before this class's fields are loaded
			UpdateState();
		}
	}

	void Reset(bool softReset) override
	{
		MMC3::Reset(softReset);

		if(softReset) {
			_selectedBlock = 0;
			_multicartWramEnabled = false;
			ResetMmc3();
			UpdateState();
		}
	}

	void SelectChrPage(uint16_t slot, uint16_t page, ChrMemoryType memoryType = ChrMemoryType::Default) override
	{
		MMC3::SelectChrPage(slot, (page & 0x7F) | (_selectedBlock << 3), memoryType);
	}

	void SelectPrgPage(uint16_t slot, uint16_t page, PrgMemoryType memoryType = PrgMemoryType::PrgRom) override
	{
		MMC3::SelectPrgPage(slot, (page & 0x0F) | _selectedBlock, memoryType);
	}

	void WriteRegister(uint16_t addr, uint8_t value) override
	{
		if(addr < 0x7000) {
			if(!_multicartWramEnabled) {
				_selectedBlock = addr & 0x30;
				_multicartWramEnabled = (addr & 0x80) != 0;
				UpdateState();
			} else {
				WritePrgRam(addr, value);
			}
		} else if(addr < 0x8000) {
			if(!_multicartWramEnabled) {
				_selectedBlock = value & 0x30;
				UpdateState();
			} else {
				WritePrgRam(addr, value);
			}
		} else {
			MMC3::WriteRegister(addr, value);
		}
	}
};