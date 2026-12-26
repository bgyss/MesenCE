#include "pch.h"
#include "Atari/Carts/Atari7800Cart.h"
#include "Atari/AtariConsole.h"
#include "Atari/AtariPokey.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Shared/Audio/SoundMixer.h"
#include "Utilities/Serializer.h"

Atari7800Cart::Atari7800Cart(Emulator* emu, AtariConsole* console, Atari7800GameInfo& info)
{
	_emu = emu;
	_console = console;
	_info = info;
	for(int i = 0; i < 2; i++) {
		if(info.PokeyAddress[i]) {
			_pokey[i].reset(new AtariPokey(emu, nullptr));
			_pokey[i]->SetVolume(&_emu->GetSettings()->GetAtari7800Config().PokeyVolume);
			_emu->GetSoundMixer()->RegisterAudioProvider(_pokey[i].get());
		}
	}
}

Atari7800Cart::~Atari7800Cart()
{
	for(int i = 0; i < 2; i++) {
		if(_pokey[i]) {
			_emu->GetSoundMixer()->UnregisterAudioProvider(_pokey[i].get());
		}
	}
}

void Atari7800Cart::UpdateClockRate()
{
	for(int i = 0; i < 2; i++) {
		if(_pokey[i]) {
			_pokey[i]->SetClockRate(_console->GetMasterClockRate());
		}
	}
}

void Atari7800Cart::PadRom(Atari7800GameInfo& info, vector<uint8_t>& romData)
{
	switch(info.Type) {
		default: {
			//The end of the ROM is always at the end of the address space
			size_t setSize = info.HasBankSets ? romData.size() / 2 : romData.size();
			size_t padding = (PageSize - (setSize % PageSize)) % PageSize;
			if(padding) {
				romData.insert(romData.begin(), padding, 0xFF);
				if(info.HasBankSets) {
					romData.insert(romData.begin() + padding + setSize, padding, 0xFF);
				}
			}
			break;
		}

		case Atari7800GameInfo::Mapper::SuperGame: {
			size_t minSize = BankSize * (info.HasBankSets ? 2 : 1);
			romData.resize((romData.size() + minSize - 1) / minSize * minSize, 0xFF);
			break;
		}

		case Atari7800GameInfo::Mapper::Activision: romData.resize(0x20000, 0xFF); break;
		case Atari7800GameInfo::Mapper::Absolute: romData.resize(0x10000, 0xFF); break;
	}
}

uint32_t Atari7800Cart::GetRamSize(Atari7800GameInfo& info)
{
	switch(info.Low) {
		case Atari7800GameInfo::LowArea::Ram: return BankSize;
		case Atari7800GameInfo::LowArea::RamBanks: return BankSize * 8;
		case Atari7800GameInfo::LowArea::MirroredRam: return PageSize;
		case Atari7800GameInfo::LowArea::BankSetRam: return BankSize * 2;
		default: return 0;
	}
}

void Atari7800Cart::Init(uint8_t* prgRom, uint32_t prgRomSize, uint8_t* ram, uint32_t ramSize)
{
	_prgRom = prgRom;
	_prgRomSize = prgRomSize;
	_ram = ram;
	_ramSize = ramSize;
	UpdateMappings();
}

void Atari7800Cart::Map(int viewer, uint32_t addr, uint32_t size, uint8_t* memory, uint32_t memorySize, uint32_t offset, MemoryType type)
{
	for(uint32_t i = 0; i < size; i += PageSize) {
		Page& page = _pages[viewer][(addr + i) / PageSize];
		page.Offset = (offset + i) % memorySize;
		page.Memory = memory + page.Offset;
		page.Type = type;
	}
}

void Atari7800Cart::MapRom(int viewer, uint32_t romOffset, uint32_t romSize)
{
	auto map = [=](uint32_t addr, uint32_t size, uint32_t offset) {
		Map(viewer, addr, size, _prgRom, _prgRomSize, romOffset + offset, MemoryType::AtariPrgRom);
	};

	switch(_info.Type) {
		default:
		case Atari7800GameInfo::Mapper::Linear: map(0x10000 - romSize, romSize, 0); break;

		case Atari7800GameInfo::Mapper::SuperGame: {
			uint32_t bankCount = romSize / BankSize;
			uint32_t bankMask = 1;
			while(bankMask * 2 <= bankCount) {
				bankMask *= 2;
			}
			uint32_t bank = _bank & (bankMask - 1);

			if(_info.Low == Atari7800GameInfo::LowArea::FirstBank) {
				map(0x4000, BankSize, 0);
				bank++;
			} else {
				map(0x4000, BankSize, (_info.Low == Atari7800GameInfo::LowArea::Bank6 ? 6 : (bankCount - 2)) * BankSize);
			}
			map(0x8000, BankSize, bank * BankSize);
			map(0xC000, BankSize, (bankCount - 1) * BankSize);
			break;
		}

		case Atari7800GameInfo::Mapper::Activision:
			//The two halves of the last 2 banks are swapped
			map(0x4000, 0x2000, 0x1A000);
			map(0x6000, 0x2000, 0x18000);
			map(0x8000, 0x2000, 0x1E000);
			map(0xA000, BankSize, _bank * BankSize);
			map(0xE000, 0x2000, 0x1C000);
			break;

		case Atari7800GameInfo::Mapper::Absolute:
			map(0x4000, BankSize, (_bank >> 1) * BankSize);
			map(0x8000, 0x8000, 0x8000);
			break;
	}
}

void Atari7800Cart::UpdateMappings()
{
	uint32_t romSize = _info.HasBankSets ? _prgRomSize / 2 : _prgRomSize;
	MapRom(0, 0, romSize);
	MapRom(1, _info.HasBankSets ? romSize : 0, romSize);

	switch(_info.Low) {
		default: break;

		case Atari7800GameInfo::LowArea::Ram:
		case Atari7800GameInfo::LowArea::RamBanks:
		case Atari7800GameInfo::LowArea::MirroredRam:
			Map(0, 0x4000, BankSize, _ram, _ramSize, _ramBank * BankSize, MemoryType::AtariCartRam);
			Map(1, 0x4000, BankSize, _ram, _ramSize, _ramBank * BankSize, MemoryType::AtariCartRam);
			break;

		case Atari7800GameInfo::LowArea::BankSetRam:
			Map(0, 0x4000, BankSize, _ram, _ramSize, 0, MemoryType::AtariCartRam);
			Map(1, 0x4000, BankSize, _ram, _ramSize, BankSize, MemoryType::AtariCartRam);
			break;
	}
}

uint16_t Atari7800Cart::GetRamAddress(uint16_t addr)
{
	return _info.Low == Atari7800GameInfo::LowArea::MirroredRam ? (addr & 0xEFF) : (addr & 0xFFF);
}

AtariPokey* Atari7800Cart::GetPokey(uint16_t addr, bool isWrite)
{
	if(_info.PokeyAddress[1] && (addr & 0xFFF0) == _info.PokeyAddress[1]) {
		return _pokey[1].get();
	}

	bool isSelected = false;
	switch(_info.PokeyAddress[0]) {
		default: break;
		case 0x0450: isSelected = (addr & 0xFFF0) == 0x0450; break;
		case 0x0800: isSelected = (addr & 0xF800) == 0x0800; break;
		case 0x4000:
			//On the largest cartridges, the chip can only be written to: there is something else to read
			isSelected = (addr & 0xC000) == 0x4000 && (isWrite || (_info.Low != Atari7800GameInfo::LowArea::FirstBank && !_info.HasBankSets));
			break;
	}
	return isSelected ? _pokey[0].get() : nullptr;
}

uint8_t Atari7800Cart::ReadPage(Page& page, uint16_t addr, uint8_t openBus)
{
	if(!page.Memory) {
		return openBus;
	}
	return page.Memory[page.Type == MemoryType::AtariCartRam ? GetRamAddress(addr) : (addr & 0xFFF)];
}

uint8_t Atari7800Cart::Read(uint16_t addr, uint8_t openBus)
{
	if(addr < 0x8000) {
		AtariPokey* pokey = GetPokey(addr, false);
		if(pokey) {
			return pokey->Read(addr & 0x0F);
		}
	}
	return ReadPage(_pages[0][addr / PageSize], addr, openBus);
}

uint8_t Atari7800Cart::ReadDma(uint16_t addr, uint8_t openBus)
{
	return ReadPage(_pages[1][addr / PageSize], addr, openBus);
}

uint8_t Atari7800Cart::Peek(uint16_t addr)
{
	AtariPokey* pokey = GetPokey(addr, false);
	return pokey ? pokey->Peek(addr & 0x0F) : ReadPage(_pages[0][addr / PageSize], addr, 0);
}

void Atari7800Cart::Write(uint16_t addr, uint8_t value)
{
	if(addr < 0x8000) {
		AtariPokey* pokey = GetPokey(addr, true);
		if(pokey) {
			pokey->Write(addr & 0x0F, value);
			return;
		}

		Page& page = _pages[0][addr / PageSize];
		if(page.Type == MemoryType::AtariCartRam) {
			page.Memory[GetRamAddress(addr)] = value;
		}
		return;
	}

	switch(_info.Type) {
		default: break;

		case Atari7800GameInfo::Mapper::SuperGame:
			if(addr < 0xC000) {
				if(_info.Low == Atari7800GameInfo::LowArea::RamBanks) {
					_ramBank = value >> 5;
					value &= 0x1F;
				}
				_bank = value;
				UpdateMappings();
			}
			break;

		case Atari7800GameInfo::Mapper::Activision:
			if((addr & 0xFFF0) == 0xFF80) {
				_bank = addr & 0x07;
				UpdateMappings();
			}
			break;

		case Atari7800GameInfo::Mapper::Absolute:
			_bank = value & 0x03;
			UpdateMappings();
			break;
	}

	if(addr >= 0xC000 && _info.Low == Atari7800GameInfo::LowArea::BankSetRam) {
		//The RAM of the video chip
		_ram[BankSize | (addr & (BankSize - 1))] = value;
	}
}

void Atari7800Cart::DebugWrite(uint16_t addr, uint8_t value)
{
	Page& page = _pages[0][addr / PageSize];
	if(GetPokey(addr, true)) {
		GetPokey(addr, true)->Write(addr & 0x0F, value);
	} else if(page.Memory) {
		page.Memory[page.Type == MemoryType::AtariCartRam ? GetRamAddress(addr) : (addr & 0xFFF)] = value;
	}
}

AddressInfo Atari7800Cart::GetAbsoluteAddress(uint16_t addr)
{
	Page& page = _pages[0][addr / PageSize];
	if(!page.Memory || GetPokey(addr, false)) {
		return { -1, MemoryType::None };
	}
	return { page.Offset + (page.Type == MemoryType::AtariCartRam ? GetRamAddress(addr) : (addr & 0xFFF)), page.Type };
}

int32_t Atari7800Cart::GetRelativeAddress(AddressInfo& absAddress)
{
	//Search from the end: games run from the bank that is always there
	for(int i = PageCount - 1; i >= 0; i--) {
		Page& page = _pages[0][i];
		if(page.Memory && page.Type == absAddress.Type && absAddress.Address >= page.Offset && absAddress.Address < page.Offset + (int32_t)PageSize) {
			return i * PageSize + (absAddress.Address - page.Offset);
		}
	}
	return -1;
}

void Atari7800Cart::GetState(AtariCartState& state)
{
	static constexpr const char* names[] = { "Linear", "SuperGame", "Activision", "Absolute", "?" };
	string name = names[(int)_info.Type];
	memcpy(state.Type, name.c_str(), std::min<size_t>(name.size(), sizeof(state.Type) - 1));

	static constexpr uint16_t blocks[4] = { 0x4000, 0x8000, 0xA000, 0xE000 };
	for(int i = 0; i < 4; i++) {
		Page& page = _pages[0][blocks[i] / PageSize];
		state.Offset[i] = page.Memory ? page.Offset : -1;
		state.IsRam[i] = page.Type == MemoryType::AtariCartRam;
	}
}

void Atari7800Cart::Serialize(Serializer& s)
{
	SV(_bank);
	SV(_ramBank);
	for(int i = 0; i < 2; i++) {
		if(_pokey[i]) {
			SVI(_pokey[i]);
		}
	}

	if(!s.IsSaving()) {
		UpdateMappings();
	}
}
