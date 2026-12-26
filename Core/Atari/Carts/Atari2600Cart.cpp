#include "pch.h"
#include "Atari/Carts/Atari2600Cart.h"
#include "Atari/Carts/Atari2600BankedCarts.h"
#include "Atari/Carts/Atari2600CartAr.h"
#include "Atari/Carts/Atari2600CartDpc.h"

void Atari2600Cart::Init(Atari2600CartType type, uint8_t* prgRom, uint32_t prgRomSize, uint8_t* cartRam, uint32_t cartRamSize)
{
	_type = type;
	_prgRom = prgRom;
	_prgRomSize = prgRomSize;
	_cartRam = cartRam;
	_cartRamSize = cartRamSize;
	InitBanks();
}

void Atari2600Cart::MapPages(uint16_t addr, uint32_t size, uint8_t* memory, uint32_t offset, MemoryType type, bool isWritePort)
{
	for(uint32_t i = 0; i < size; i += PageSize) {
		CartPage& page = _pages[((addr + i) & 0xFFF) / PageSize];
		page.Memory = memory + offset + i;
		page.Offset = offset + i;
		page.Type = type;
		page.IsWritePort = isWritePort;
	}
}

void Atari2600Cart::MapRom(uint16_t addr, uint32_t size, uint32_t romOffset)
{
	MapPages(addr, size, _prgRom, romOffset % _prgRomSize, MemoryType::AtariPrgRom, false);
}

void Atari2600Cart::MapRam(uint16_t readAddr, uint16_t writeAddr, uint32_t size, uint32_t ramOffset)
{
	if(writeAddr != readAddr) {
		MapPages(writeAddr, size, _cartRam, ramOffset % _cartRamSize, MemoryType::AtariCartRam, true);
	}
	MapPages(readAddr, size, _cartRam, ramOffset % _cartRamSize, MemoryType::AtariCartRam, false);
}

uint8_t Atari2600Cart::Read(uint16_t addr, uint8_t openBus)
{
	addr &= 0xFFF;
	OnCartAccess(addr, openBus, false);

	CartPage& page = _pages[addr / PageSize];
	if(page.IsWritePort) {
		//Reading the RAM's write addresses writes whatever is left on the data bus
		page.Memory[addr & (PageSize - 1)] = openBus;
	}
	return page.Memory ? page.Memory[addr & (PageSize - 1)] : openBus;
}

uint8_t Atari2600Cart::Peek(uint16_t addr)
{
	CartPage& page = _pages[(addr & 0xFFF) / PageSize];
	return page.Memory ? page.Memory[addr & (PageSize - 1)] : 0;
}

void Atari2600Cart::Write(uint16_t addr, uint8_t value)
{
	addr &= 0xFFF;
	OnCartAccess(addr, value, true);

	CartPage& page = _pages[addr / PageSize];
	if(page.IsWritePort) {
		page.Memory[addr & (PageSize - 1)] = value;
	}
}

void Atari2600Cart::DebugWrite(uint16_t addr, uint8_t value)
{
	CartPage& page = _pages[(addr & 0xFFF) / PageSize];
	if(page.Memory) {
		page.Memory[addr & (PageSize - 1)] = value;
	}
}

AddressInfo Atari2600Cart::GetAbsoluteAddress(uint16_t addr)
{
	CartPage& page = _pages[(addr & 0xFFF) / PageSize];
	if(!page.Memory) {
		return { -1, MemoryType::None };
	}
	return { page.Offset + (addr & (int32_t)(PageSize - 1)), page.Type };
}

int32_t Atari2600Cart::GetRelativeAddress(AddressInfo& absAddress)
{
	for(uint32_t i = 0; i < PageCount; i++) {
		CartPage& page = _pages[i];
		if(page.Memory && !page.IsWritePort && page.Type == absAddress.Type && absAddress.Address >= page.Offset && absAddress.Address < page.Offset + (int32_t)PageSize) {
			return 0xF000 | (i * PageSize) | (absAddress.Address - page.Offset);
		}
	}
	return -1;
}

void Atari2600Cart::GetState(AtariCartState& state)
{
	memset(&state, 0, sizeof(state));
	string name = GetTypeName(_type);
	memcpy(state.Type, name.c_str(), std::min<size_t>(name.size(), sizeof(state.Type) - 1));
	for(int i = 0; i < 4; i++) {
		//The start of the 1st block can be the RAM's addresses: use the last page of each block
		AddressInfo info = GetAbsoluteAddress((uint16_t)(i * 0x400 + 0x3C0));
		state.Offset[i] = info.Address < 0 ? -1 : info.Address - 0x3C0;
		state.IsRam[i] = info.Type == MemoryType::AtariCartRam;
	}
}

const char* Atari2600Cart::GetTypeName(Atari2600CartType type)
{
	switch(type) {
		default: return "?";
		case Atari2600CartType::Rom2K: return "2K";
		case Atari2600CartType::Rom4K: return "4K";
		case Atari2600CartType::Rom4KSC: return "4KSC";
		case Atari2600CartType::F8: return "F8";
		case Atari2600CartType::F8SC: return "F8SC";
		case Atari2600CartType::F6: return "F6";
		case Atari2600CartType::F6SC: return "F6SC";
		case Atari2600CartType::F4: return "F4";
		case Atari2600CartType::F4SC: return "F4SC";
		case Atari2600CartType::FA: return "FA";
		case Atari2600CartType::F0: return "F0";
		case Atari2600CartType::EF: return "EF";
		case Atari2600CartType::EFSC: return "EFSC";
		case Atari2600CartType::DF: return "DF";
		case Atari2600CartType::DFSC: return "DFSC";
		case Atari2600CartType::BF: return "BF";
		case Atari2600CartType::BFSC: return "BFSC";
		case Atari2600CartType::JANE: return "JANE";
		case Atari2600CartType::FC: return "FC";
		case Atari2600CartType::UA: return "UA";
		case Atari2600CartType::H0840: return "0840";
		case Atari2600CartType::H0FA0: return "0FA0";
		case Atari2600CartType::SB: return "SB";
		case Atari2600CartType::X07: return "X07";
		case Atari2600CartType::E0: return "E0";
		case Atari2600CartType::H03E0: return "03E0";
		case Atari2600CartType::E7: return "E7";
		case Atari2600CartType::Bank3F: return "3F";
		case Atari2600CartType::Bank3E: return "3E";
		case Atari2600CartType::Bank3EX: return "3EX";
		case Atari2600CartType::Bank3EP: return "3E+";
		case Atari2600CartType::FE: return "FE";
		case Atari2600CartType::WD: return "WD";
		case Atari2600CartType::CV: return "CV";
		case Atari2600CartType::DPC: return "DPC";
		case Atari2600CartType::AR: return "AR";
		case Atari2600CartType::FA2: return "FA2";
		case Atari2600CartType::DPCP: return "DPC+";
		case Atari2600CartType::CDF: return "CDF";
		case Atari2600CartType::BUS: return "BUS";
		case Atari2600CartType::CTY: return "CTY";
		case Atari2600CartType::ELF: return "ELF";
		case Atari2600CartType::MVC: return "MVC";
		case Atari2600CartType::MDM: return "MDM";
		case Atari2600CartType::GL: return "GL";
		case Atari2600CartType::Bank4A50: return "4A50";
		case Atari2600CartType::TVBOY: return "TVBOY";
		case Atari2600CartType::EFF: return "EFF";
		case Atari2600CartType::DEVC: return "DEVC";
	}
}

bool Atari2600Cart::IsSupported(Atari2600CartType type)
{
	return type != Atari2600CartType::Unknown && type < Atari2600CartType::FA2;
}

unique_ptr<Atari2600Cart> Atari2600Cart::Create(Atari2600CartType type, vector<uint8_t>& rom)
{
	typedef Atari2600CartType T;
	uint32_t size = (uint32_t)rom.size();
	Atari2600Cart* cart = nullptr;

	switch(type) {
		default: break;

		case T::Rom2K:
		case T::Rom4K: cart = new Atari2600HotspotCart(0, 1, 0, 0); break;
		case T::Rom4KSC: cart = new Atari2600HotspotCart(0, 1, 0, 0x80); break;

		case T::F8: cart = new Atari2600HotspotCart(0xFF8, 2, 1, 0); break;
		case T::F8SC: cart = new Atari2600HotspotCart(0xFF8, 2, 1, 0x80); break;
		case T::F6: cart = new Atari2600HotspotCart(0xFF6, 4, 0, 0); break;
		case T::F6SC: cart = new Atari2600HotspotCart(0xFF6, 4, 0, 0x80); break;
		case T::F4: cart = new Atari2600HotspotCart(0xFF4, 8, 0, 0); break;
		case T::F4SC: cart = new Atari2600HotspotCart(0xFF4, 8, 0, 0x80); break;
		case T::FA: cart = new Atari2600HotspotCart(0xFF8, 3, 2, 0x100); break;
		case T::EF: cart = new Atari2600HotspotCart(0xFE0, 16, 1, 0); break;
		case T::EFSC: cart = new Atari2600HotspotCart(0xFE0, 16, 15, 0x80); break;
		case T::DF: cart = new Atari2600HotspotCart(0xFC0, 32, 15, 0); break;
		case T::DFSC: cart = new Atari2600HotspotCart(0xFC0, 32, 15, 0x80); break;
		case T::BF: cart = new Atari2600HotspotCart(0xF80, 64, 1, 0); break;
		case T::BFSC: cart = new Atari2600HotspotCart(0xF80, 64, 15, 0x80); break;

		case T::F0: cart = new Atari2600CartF0(); break;
		case T::JANE: cart = new Atari2600CartJane(); break;
		case T::FC: cart = new Atari2600CartFc(); break;

		case T::UA:
		case T::H0840:
		case T::H0FA0:
		case T::SB:
		case T::X07: cart = new Atari2600ConsoleHotspotCart(type); break;

		case T::E0:
		case T::H03E0: cart = new Atari2600CartE0(type); break;
		case T::E7: cart = new Atari2600CartE7(); break;
		case T::Bank3F:
		case T::Bank3E: cart = new Atari2600Cart3E(type == T::Bank3E ? 32 : 0); break;
		case T::Bank3EX: cart = new Atari2600Cart3E(rom[size - 6] + 1); break;
		case T::Bank3EP: cart = new Atari2600Cart3EPlus(); break;
		case T::FE: cart = new Atari2600CartFe(); break;
		case T::WD: cart = new Atari2600CartWd(); break;
		case T::CV: cart = new Atari2600CartCv(); break;
		case T::DPC: cart = new Atari2600CartDpc(); break;
		case T::AR: cart = new Atari2600CartAr(); break;
	}
	return unique_ptr<Atari2600Cart>(cart);
}
