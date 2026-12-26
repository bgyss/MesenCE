#pragma once
#include "pch.h"
#include "Atari/Carts/Atari2600Cart.h"
#include "Utilities/Serializer.h"

//4 KB banks selected by an access to one of the last addresses (F8, F6, F4, FA, EF, DF, BF, "Superchip"
//versions with 128 bytes of RAM), and games without bank switching
class Atari2600HotspotCart : public Atari2600Cart
{
private:
	uint16_t _hotspot = 0;
	uint32_t _bankCount = 1;
	uint32_t _startBank = 0;
	uint32_t _ramSize = 0;

protected:
	uint8_t _bank = 0;

	void SelectBank(uint32_t bank)
	{
		_bank = (uint8_t)bank;
		if(_prgRomSize < 0x1000) {
			for(uint32_t addr = 0; addr < 0x1000; addr += _prgRomSize) {
				MapRom((uint16_t)addr, _prgRomSize, 0);
			}
		} else {
			MapRom(0, 0x1000, bank * 0x1000);
		}
		if(_ramSize) {
			MapRam((uint16_t)_ramSize, 0, _ramSize, 0);
		}
	}

	void InitBanks() override { SelectBank(_startBank); }

	void OnCartAccess(uint16_t addr, uint8_t value, bool isWrite) override
	{
		if(_bankCount > 1 && addr >= _hotspot && addr < _hotspot + _bankCount) {
			SelectBank(addr - _hotspot);
		}
	}

public:
	Atari2600HotspotCart(uint16_t hotspot, uint32_t bankCount, uint32_t startBank, uint32_t ramSize)
	{
		_hotspot = hotspot;
		_bankCount = bankCount;
		_startBank = startBank;
		_ramSize = ramSize;
	}

	uint32_t GetRamSize() override { return _ramSize; }

	void Serialize(Serializer& s) override
	{
		SV(_bank);
		if(!s.IsSaving()) {
			SelectBank(_bank);
		}
	}
};

//Megaboy: every access to $1FF0 selects the next bank
class Atari2600CartF0 : public Atari2600HotspotCart
{
protected:
	void OnCartAccess(uint16_t addr, uint8_t value, bool isWrite) override
	{
		if(addr == 0xFF0) {
			SelectBank((_bank + 1) & 0x0F);
		}
	}

public:
	Atari2600CartF0() : Atari2600HotspotCart(0, 1, 15, 0) {}
};

//Tarzan
class Atari2600CartJane : public Atari2600HotspotCart
{
protected:
	void OnCartAccess(uint16_t addr, uint8_t value, bool isWrite) override
	{
		switch(addr) {
			case 0xFF0: SelectBank(0); break;
			case 0xFF1: SelectBank(1); break;
			case 0xFF8: SelectBank(2); break;
			case 0xFF9: SelectBank(3); break;
		}
	}

public:
	Atari2600CartJane() : Atari2600HotspotCart(0, 1, 1, 0) {}
};

//Amiga Power Play Arcade cartridges: the bank number is written first
class Atari2600CartFc : public Atari2600HotspotCart
{
private:
	uint32_t _targetBank = 0;

protected:
	void OnCartAccess(uint16_t addr, uint8_t value, bool isWrite) override
	{
		uint32_t bankCount = _prgRomSize / 0x1000;
		if(addr == 0xFFC) {
			SelectBank(_targetBank % bankCount);
		} else if(isWrite && addr == 0xFF8) {
			_targetBank = value & 0x03;
		} else if(isWrite && addr == 0xFF9) {
			if((uint32_t)(value << 2) < bankCount) {
				_targetBank = (_targetBank + (value << 2)) % bankCount;
			} else {
				_targetBank = value % bankCount;
			}
		}
	}

public:
	Atari2600CartFc() : Atari2600HotspotCart(0, 1, 0, 0) {}

	void Serialize(Serializer& s) override
	{
		Atari2600HotspotCart::Serialize(s);
		SV(_targetBank);
	}
};

//4 KB banks selected by an access to an address of the console's own chips
class Atari2600ConsoleHotspotCart : public Atari2600HotspotCart
{
private:
	Atari2600CartType _type;
	bool _swapHotspots = false;

protected:
	void InitBanks() override
	{
		uint32_t lastBank = _prgRomSize / 0x1000 - 1;
		SelectBank(_type == Atari2600CartType::SB ? lastBank : (_type == Atari2600CartType::H0FA0 ? 1 : 0));
	}

public:
	Atari2600ConsoleHotspotCart(Atari2600CartType type) : Atari2600HotspotCart(0, 1, 0, 0) { _type = type; }

	//For the UA cartridges made by Digivision
	void SwapHotspots() { _swapHotspots = true; }

	bool WatchesConsoleAccess() override { return true; }

	void OnConsoleAccess(uint16_t addr, uint8_t value, bool isWrite) override
	{
		switch(_type) {
			default: break;

			case Atari2600CartType::UA:
				if((addr & 0x260) == 0x220) {
					SelectBank(_swapHotspots ? 1 : 0);
				} else if((addr & 0x260) == 0x240) {
					SelectBank(_swapHotspots ? 0 : 1);
				}
				break;

			case Atari2600CartType::H0840:
				if(addr & 0x800) {
					SelectBank((addr & 0x40) ? 1 : 0);
				}
				break;

			case Atari2600CartType::H0FA0:
				if((addr & 0x6E0) == 0x6A0) {
					SelectBank(0);
				} else if((addr & 0x6E0) == 0x6C0) {
					SelectBank(1);
				}
				break;

			case Atari2600CartType::SB:
				if(addr & 0x800) {
					SelectBank(addr & (_prgRomSize / 0x1000 - 1));
				}
				break;

			case Atari2600CartType::X07:
				if((addr & 0x80F) == 0x80D) {
					SelectBank((addr & 0xF0) >> 4);
				} else if(!(addr & 0x880) && (_bank & 0x0E) == 0x0E) {
					SelectBank(((addr & 0x40) >> 6) | 0x0E);
				}
				break;
		}
	}
};

//Parker Brothers (E0) and Brazilian (03E0) cartridges: 3 switchable 1 KB blocks, the last one is fixed
class Atari2600CartE0 : public Atari2600Cart
{
private:
	Atari2600CartType _type;
	uint8_t _banks[3] = { 4, 5, 6 };

	void SelectBank(int block, uint8_t bank)
	{
		_banks[block] = bank;
		MapRom(block * 0x400, 0x400, bank * 0x400);
	}

protected:
	void InitBanks() override
	{
		for(int i = 0; i < 3; i++) {
			SelectBank(i, _banks[i]);
		}
		MapRom(0xC00, 0x400, 7 * 0x400);
	}

	void OnCartAccess(uint16_t addr, uint8_t value, bool isWrite) override
	{
		if(_type == Atari2600CartType::E0 && addr >= 0xFE0 && addr < 0xFF8) {
			SelectBank((addr - 0xFE0) >> 3, addr & 0x07);
		}
	}

public:
	Atari2600CartE0(Atari2600CartType type) { _type = type; }

	bool WatchesConsoleAccess() override { return _type == Atari2600CartType::H03E0; }

	void OnConsoleAccess(uint16_t addr, uint8_t value, bool isWrite) override
	{
		if((addr & 0xF80) == 0x380) {
			for(int i = 0; i < 3; i++) {
				if(!(addr & (0x10 << i))) {
					SelectBank(i, addr & 0x07);
				}
			}
		}
	}

	void Serialize(Serializer& s) override
	{
		SVArray(_banks, 3);
		if(!s.IsSaving()) {
			InitBanks();
		}
	}
};

//M-Network cartridges: 2 KB banks, 1 KB of RAM in place of the last bank and 4 x 256 bytes of RAM
class Atari2600CartE7 : public Atari2600Cart
{
private:
	uint8_t _bank = 0;
	uint8_t _ramBank = 0;

	uint32_t GetBankCount() { return _prgRomSize / 0x800; }

	void UpdateBanks()
	{
		if(_bank == GetBankCount() - 1) {
			MapRam(0x400, 0, 0x400, 0);
		} else {
			MapRom(0, 0x800, _bank * 0x800);
		}
		MapRom(0x800, 0x800, _prgRomSize - 0x800);
		MapRam(0x900, 0x800, 0x100, 0x400 + _ramBank * 0x100);
	}

protected:
	void InitBanks() override { UpdateBanks(); }

	void OnCartAccess(uint16_t addr, uint8_t value, bool isWrite) override
	{
		if(addr < 0xFE0 || addr > 0xFEB) {
			return;
		}

		if(addr >= 0xFE8) {
			_ramBank = addr & 0x03;
		} else {
			switch(GetBankCount()) {
				case 4:
					if(addr < 0xFE4) {
						return;
					}
					_bank = addr & 0x03;
					break;

				case 6: {
					static constexpr uint8_t banks[8] = { 0, 1, 0, 1, 2, 3, 4, 5 };
					_bank = banks[addr & 0x07];
					break;
				}

				default: _bank = addr & 0x07; break;
			}
		}
		UpdateBanks();
	}

public:
	uint32_t GetRamSize() override { return 0x800; }

	void Serialize(Serializer& s) override
	{
		SV(_bank);
		SV(_ramBank);
		if(!s.IsSaving()) {
			UpdateBanks();
		}
	}
};

//Tigervision (3F), and its homebrew extensions with RAM (3E, 3EX): a switchable 2 KB bank, the last
//2 KB are fixed. A bank is selected by writing its number to $3F (ROM) or $3E (RAM).
class Atari2600Cart3E : public Atari2600Cart
{
private:
	uint32_t _ramBankCount = 0;
	bool _isRam = false;
	uint16_t _bank = 0;

	void UpdateBanks()
	{
		if(_isRam) {
			MapRam(0, 0x400, 0x400, _bank * 0x400);
		} else {
			MapRom(0, 0x800, _bank * 0x800);
		}
	}

protected:
	void InitBanks() override
	{
		UpdateBanks();
		MapRom(0x800, 0x800, _prgRomSize - 0x800);
	}

public:
	Atari2600Cart3E(uint32_t ramBankCount) { _ramBankCount = ramBankCount; }

	uint32_t GetRamSize() override { return _ramBankCount * 0x400; }
	bool WatchesConsoleAccess() override { return true; }

	void OnConsoleAccess(uint16_t addr, uint8_t value, bool isWrite) override
	{
		if(!isWrite) {
			return;
		}

		if(_ramBankCount && addr == 0x3E) {
			_isRam = true;
			_bank = value % _ramBankCount;
			UpdateBanks();
		} else if(addr == 0x3F || (!_ramBankCount && addr < 0x3F)) {
			_isRam = false;
			_bank = value % (_prgRomSize / 0x800);
			UpdateBanks();
		}
	}

	void Serialize(Serializer& s) override
	{
		SV(_isRam);
		SV(_bank);
		if(!s.IsSaving()) {
			UpdateBanks();
		}
	}
};

//3E+: 4 blocks of 1 KB, each one shows 1 KB of ROM or 512 bytes of RAM
class Atari2600Cart3EPlus : public Atari2600Cart
{
private:
	static constexpr uint32_t RamBankCount = 64;
	bool _isRam[4] = {};
	uint8_t _bank[4] = {};

	void UpdateBank(int block)
	{
		uint16_t addr = block * 0x400;
		if(_isRam[block]) {
			MapRam(addr, addr + 0x200, 0x200, _bank[block] * 0x200);
		} else {
			MapRom(addr, 0x400, _bank[block] * 0x400);
		}
	}

protected:
	void InitBanks() override
	{
		for(int i = 0; i < 4; i++) {
			UpdateBank(i);
		}
	}

public:
	uint32_t GetRamSize() override { return RamBankCount * 0x200; }
	bool WatchesConsoleAccess() override { return true; }

	void OnConsoleAccess(uint16_t addr, uint8_t value, bool isWrite) override
	{
		if(isWrite && (addr == 0x3E || addr == 0x3F)) {
			int block = value >> 6;
			_isRam[block] = addr == 0x3E;
			_bank[block] = value & 0x3F;
			UpdateBank(block);
		}
	}

	void Serialize(Serializer& s) override
	{
		SVArray(_isRam, 4);
		SVArray(_bank, 4);
		if(!s.IsSaving()) {
			InitBanks();
		}
	}
};

//Activision (Decathlon, Robot Tank...): the bank is taken from the data bus after an access to $01FE,
//which happens when JSR and RTS push or pull the return address
class Atari2600CartFe : public Atari2600Cart
{
private:
	uint8_t _bank = 0;
	bool _switchPending = false;

	void ProcessAccess(uint16_t addr, uint8_t value)
	{
		if(_switchPending) {
			_bank = ((value >> 5) ^ 0x07) & 0x01;
			MapRom(0, 0x1000, _bank * 0x1000);
		}
		_switchPending = addr == 0x1FE;
	}

protected:
	void InitBanks() override { MapRom(0, 0x1000, _bank * 0x1000); }

public:
	bool WatchesConsoleAccess() override { return true; }
	void OnConsoleAccess(uint16_t addr, uint8_t value, bool isWrite) override { ProcessAccess(addr, value); }

	uint8_t Read(uint16_t addr, uint8_t openBus) override
	{
		uint8_t value = Peek(addr);
		ProcessAccess(addr | 0x1000, value);
		return value;
	}

	void Write(uint16_t addr, uint8_t value) override { ProcessAccess(addr | 0x1000, value); }

	void Serialize(Serializer& s) override
	{
		SV(_bank);
		SV(_switchPending);
		if(!s.IsSaving()) {
			InitBanks();
		}
	}
};

//Wickstead Design (Pink Panther prototype): 8 arrangements of the 1 KB banks, selected by reading
//$30-$3F, with 64 bytes of RAM. The change is only effective 3 cycles later.
class Atari2600CartWd : public Atari2600Cart
{
private:
	uint8_t _config = 0;
	uint8_t _pendingConfig = 0;
	uint8_t _delay = 0;

	void UpdateBanks()
	{
		static constexpr uint8_t banks[8][4] = {
			{ 0, 0, 1, 3 },
			{ 0, 1, 2, 3 },
			{ 4, 5, 6, 7 },
			{ 7, 4, 2, 3 },
			{ 0, 0, 6, 7 },
			{ 0, 1, 7, 6 },
			{ 2, 3, 4, 5 },
			{ 6, 0, 5, 1 }
		};
		for(int i = 0; i < 4; i++) {
			MapRom(i * 0x400, 0x400, banks[_config][i] * 0x400);
		}
		MapRam(0, 0x40, 0x40, 0);
	}

protected:
	void InitBanks() override { UpdateBanks(); }

public:
	uint32_t GetRamSize() override { return 0x40; }
	bool WatchesConsoleAccess() override { return true; }
	bool HasClock() override { return true; }

	void ExecCpuCycle() override
	{
		if(_delay && --_delay == 0) {
			_config = _pendingConfig;
			UpdateBanks();
		}
	}

	void OnConsoleAccess(uint16_t addr, uint8_t value, bool isWrite) override
	{
		if(!isWrite && addr >= 0x30 && addr <= 0x3F) {
			_pendingConfig = addr & 0x07;
			_delay = 4;
		}
	}

	void Serialize(Serializer& s) override
	{
		SV(_config);
		SV(_pendingConfig);
		SV(_delay);
		if(!s.IsSaving()) {
			UpdateBanks();
		}
	}
};

//CommaVid (Magicard, Video Life): 2 KB of ROM and 1 KB of RAM
class Atari2600CartCv : public Atari2600Cart
{
protected:
	void InitBanks() override
	{
		if(_prgRomSize >= 0x1000) {
			//Some dumps also contain what the RAM must hold
			memcpy(_cartRam, _prgRom, 0x400);
		}
		MapRam(0, 0x400, 0x400, 0);
		for(uint32_t addr = 0x800; addr < 0x1000; addr += std::min(_prgRomSize, 0x800u)) {
			MapRom((uint16_t)addr, std::min(_prgRomSize, 0x800u), _prgRomSize >= 0x1000 ? addr : 0);
		}
	}

public:
	uint32_t GetRamSize() override { return 0x400; }
	void Serialize(Serializer& s) override {}
};
