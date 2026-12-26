#include "pch.h"
#include "Atari/Carts/Atari2600Cart.h"
#include "Atari/Carts/Atari2600CartAr.h"
#include "Atari/Carts/Atari2600RomSearch.h"

// Recognizes the bank switching type of a cartridge from its size and its contents.
//
// Ported from Stella (src/emucore/CartDetector). Copyright (c) 1995-2026 by Bradford W. Mott, Stephen
// Anthony and the Stella Team, GPL version 2 or any later version; this file, as part of MesenCE, is
// distributed under version 3.

typedef Atari2600CartType T;

namespace
{
	static constexpr uint32_t KB = 1024;

	class CartDetector
	{
	private:
		vector<uint8_t>& _rom;
		Atari2600RomSearch _search;

		//The first 128 bytes of each bank are the RAM's addresses: they are the same as the next 128 bytes
		bool IsSuperchip()
		{
			for(size_t i = 0; i + 256 <= _rom.size(); i += 4 * KB) {
				if(memcmp(_rom.data() + i, _rom.data() + i + 128, 128) != 0) {
					return false;
				}
			}
			return true;
		}

		bool Is3F() { return _search.Has({ 0x85, 0x3F }, 2); }
		bool Is3E() { return _search.Has({ 0x85, 0x3E }) && Is3F(); }
		bool Is3EX() { return _search.Has({ '3', 'E', 'X' }, 2); }
		bool IsE0() { return _search.HasAny({ { 0x8D, 0xE0, 0x1F }, { 0x8D, 0xE0, 0x5F }, { 0x8D, 0xE9, 0xFF }, { 0x0C, 0xE0, 0x1F }, { 0xAD, 0xE0, 0x1F }, { 0xAD, 0xE9, 0xFF }, { 0xAD, 0xED, 0xFF }, { 0xAD, 0xF3, 0xBF } }); }
		bool IsE7() { return _search.HasAny({ { 0xAD, 0xE2, 0xFF }, { 0xAD, 0xE5, 0xFF }, { 0xAD, 0xE5, 0x1F }, { 0xAD, 0xE7, 0x1F }, { 0x0C, 0xE7, 0x1F }, { 0x8D, 0xE7, 0xFF }, { 0x8D, 0xE7, 0x1F } }); }
		bool IsE78K() { return _search.HasAny({ { 0xAD, 0xE4, 0xFF }, { 0xAD, 0xE5, 0xFF }, { 0xAD, 0xE6, 0xFF } }); }
		bool IsUA() { return _search.HasAny({ { 0x8D, 0x40, 0x02 }, { 0xAD, 0x40, 0x02 }, { 0xBD, 0x1F, 0x02 }, { 0x2C, 0xC0, 0x02 }, { 0x8D, 0xC0, 0x02 }, { 0xAD, 0xC0, 0x02 } }) || _search.Has({ 0x2C, 0xB0, 0x0F }, 2); }
		bool Is0FA0() { return _search.HasAny({ { 0x2C, 0xC0, 0x0F }, { 0x8D, 0xC0, 0x0F }, { 0xAD, 0xC0, 0x0F }, { 0x2C, 0xC0, 0xEF } }); }
		bool Is0840() { return _search.HasAny({ { 0xAD, 0x00, 0x08 }, { 0xAD, 0x40, 0x08 }, { 0x2C, 0x00, 0x08 }, { 0x0C, 0x00, 0x08, 0x4C }, { 0x0C, 0xFF, 0x0F, 0x4C } }, 2); }
		bool Is03E0() { return _search.HasAny({ { 0x0D, 0xE0, 0x03, 0x0D }, { 0xAD, 0xE0, 0x03, 0xAD } }); }
		bool IsFE() { return _search.HasAny({ { 0x20, 0x00, 0xD0, 0xC6, 0xC5 }, { 0x20, 0xC3, 0xF8, 0xA5, 0x82 }, { 0xD0, 0xFB, 0x20, 0x73, 0xFE }, { 0xD0, 0xFB, 0x20, 0x68, 0xFE }, { 0x20, 0x00, 0xF0, 0x84, 0xD6 } }); }
		bool IsFC() { return _search.HasAny({ { 0x8D, 0xF8, 0x1F, 0x4A, 0x4A, 0x8D }, { 0x8D, 0xF8, 0xFF, 0x8D, 0xFC, 0xFF }, { 0x8C, 0xF9, 0xFF, 0xAD, 0xFC, 0xFF } }); }
		bool IsCV() { return _search.HasAny({ { 0x9D, 0xFF, 0xF3 }, { 0x99, 0x00, 0xF4 } }); }
		bool IsGL() { return _search.Has({ 0xAD, 0xB8, 0x0C }); }
		bool IsCDF() { return _search.Has({ 'C', 'D', 'F' }, 3) || _search.Has({ 'P', 'L', 'U', 'S', 'C', 'D', 'F', 'J' }); }
		bool IsCTY() { return _search.Has({ 'L', 'E', 'N', 'I', 'N' }); }
		bool IsX07() { return _search.HasAny({ { 0xAD, 0x0D, 0x08 }, { 0xAD, 0x1D, 0x08 }, { 0xAD, 0x2D, 0x08 }, { 0x0C, 0x0D, 0x08 }, { 0x0C, 0x1D, 0x08 }, { 0x0C, 0x2D, 0x08 } }); }
		bool Is4KSC()
		{
			return std::all_of(_rom.begin(), _rom.begin() + 256, [this](uint8_t value) { return value == _rom[0]; }) && _rom[_rom.size() - 6] == 'S' && _rom[_rom.size() - 5] == 'C';
		}

		bool Is4A50()
		{
			size_t size = _rom.size();
			if(_rom[size - 6] == 0x50 && _rom[size - 5] == 0x4A) {
				return true;
			}
			size_t start = _rom[0xFFFC] | (_rom[0xFFFD] << 8);
			return (_rom[0xFFFD] & 0x1F) == 0x1F && start + 2 < size && _rom[start] == 0x0C && (_rom[start + 2] & 0xFE) == 0x6E;
		}

		bool IsEFF()
		{
			return (
				_search.EndsWith({ 'E', 'F', 'F', 'B' }) || _search.EndsWith({ 'E', 'F', 'F', 0 }) ||
				(_search.Has({ 0x0C, 0xE0, 0xFF }) && _search.Has({ 0x0C, 0xF0, 0x1F }) && _search.Has({ 0xAD, 0xF4, 0x1F })));
		}

		//The last bytes tell the type and whether there is RAM: e.g. "EFEF" or "EFSC"
		T GetTypeFromName(char c1, T type, T superchipType)
		{
			uint8_t c = (uint8_t)c1;
			if(_search.EndsWith({ c, 'F', c, 'F' }) || _search.EndsWith({ c, 'F', 0, 0 })) {
				return type;
			}
			return _search.EndsWith({ c, 'F', 'S', 'C' }) ? superchipType : T::Unknown;
		}

		T DetectEF()
		{
			T type = GetTypeFromName('E', T::EF, T::EFSC);
			if(type == T::Unknown && _search.HasAny({ { 0x0C, 0xE0, 0xFF }, { 0xAD, 0xE0, 0xFF }, { 0x0C, 0xE0, 0x1F }, { 0xAD, 0xE0, 0x1F } })) {
				type = IsSuperchip() ? T::EFSC : T::EF;
			}
			return type;
		}

		T Detect4K()
		{
			if(IsCV()) {
				return T::CV;
			} else if(Is4KSC()) {
				return T::Rom4KSC;
			} else if(IsFC()) {
				return T::FC;
			}
			return IsGL() ? T::GL : T::Rom4K;
		}

		T Detect8K()
		{
			bool isF8 = _search.HasAny({ { 0x8D, 0xF9, 0x1F }, { 0x8D, 0xF9, 0xFF } }, 2);
			if(IsSuperchip()) {
				return T::F8SC;
			} else if(memcmp(_rom.data(), _rom.data() + 4 * KB, 4 * KB) == 0) {
				return T::Rom4K;
			} else if(IsE0()) {
				return T::E0;
			} else if(Is3EX()) {
				return T::Bank3EX;
			} else if(Is3E()) {
				return T::Bank3E;
			} else if(Is3F()) {
				return T::Bank3F;
			} else if(IsUA()) {
				return T::UA;
			} else if(Is0FA0()) {
				return T::H0FA0;
			} else if(IsFE() && !isF8) {
				return T::FE;
			} else if(Is0840()) {
				return T::H0840;
			} else if(IsE78K()) {
				return T::E7;
			} else if(_search.Has({ 0xA5, 0x39, 0x4C })) {
				return T::WD;
			} else if(IsFC()) {
				return T::FC;
			}
			return Is03E0() ? T::H03E0 : T::F8;
		}

		T Detect16K()
		{
			if(IsSuperchip()) {
				return T::F6SC;
			} else if(IsE7()) {
				return T::E7;
			} else if(IsFC()) {
				return T::FC;
			} else if(Is3EX()) {
				return T::Bank3EX;
			} else if(Is3E()) {
				return T::Bank3E;
			}
			return _search.Has({ 0xAD, 0xF1, 0xFF, 0x60 }) ? T::JANE : T::F6;
		}

		T Detect32K()
		{
			if(IsCTY()) {
				return T::CTY;
			} else if(IsCDF()) {
				return T::CDF;
			} else if(_search.Has({ 'D', 'P', 'C', '+' }, 2)) {
				return T::DPCP;
			} else if(IsSuperchip()) {
				return T::F4SC;
			} else if(Is3EX()) {
				return T::Bank3EX;
			} else if(Is3E()) {
				return T::Bank3E;
			} else if(Is3F()) {
				return T::Bank3F;
			} else if(_search.Has({ 'B', 'U', 'S' }, 2)) {
				return T::BUS;
			} else if(std::all_of(_rom.begin() + 29 * KB, _rom.end(), [](uint8_t value) { return value == 0; })) {
				return T::FA2;
			}
			return IsFC() ? T::FC : T::F4;
		}

		//Types that exist in every size from 64 KB
		T DetectLarge()
		{
			if(IsCDF()) {
				return T::CDF;
			} else if(Is3EX()) {
				return T::Bank3EX;
			}
			return Is3E() ? T::Bank3E : T::Unknown;
		}

		T Detect64K()
		{
			if(IsEFF()) {
				return T::EFF;
			}

			T type = DetectLarge();
			if(type == T::Unknown && Is3F()) {
				type = T::Bank3F;
			}
			if(type == T::Unknown && Is4A50()) {
				type = T::Bank4A50;
			}
			if(type == T::Unknown) {
				type = DetectEF();
			}
			if(type == T::Unknown) {
				type = IsX07() ? T::X07 : T::F0;
			}
			return type;
		}

		T Detect128K()
		{
			T type = DetectLarge();
			if(type == T::Unknown) {
				type = GetTypeFromName('D', T::DF, T::DFSC);
			}
			if(type == T::Unknown && Is3F()) {
				type = T::Bank3F;
			}
			if(type == T::Unknown) {
				type = Is4A50() ? T::Bank4A50 : T::SB;
			}
			return type;
		}

		T Detect256K()
		{
			T type = DetectLarge();
			if(type == T::Unknown) {
				type = GetTypeFromName('B', T::BF, T::BFSC);
			}
			if(type == T::Unknown) {
				type = Is3F() ? T::Bank3F : T::SB;
			}
			return type;
		}

		T DetectFromSize()
		{
			size_t size = _rom.size();
			if(size % Atari2600CartAr::LoadSize == 0) {
				return T::AR;
			} else if(size == 6 * KB) {
				return IsGL() ? T::GL : T::AR;
			} else if(size <= 2 * KB || (size == 4 * KB && memcmp(_rom.data(), _rom.data() + 2 * KB, 2 * KB) == 0)) {
				return IsCV() ? T::CV : T::Rom2K;
			} else if(size == 8 * KB + 3) {
				return T::WD;
			} else if(size >= 10 * KB && size <= 10 * KB + 256) {
				return T::DPC;
			}

			switch(size) {
				case 4 * KB: return Detect4K();
				case 8 * KB: return Detect8K();
				case 12 * KB: return IsE7() ? T::E7 : T::FA;
				case 16 * KB: return Detect16K();
				case 24 * KB:
				case 28 * KB: return _search.Has({ 0xA9, 0xFD, 0x85, 0x08 }) ? T::DEVC : T::FA2;
				case 29 * KB: return _search.Has({ 0xA0, 0xC1, 0x1F, 0xE0 }, 1, 0, KB) || _search.Has({ 0x00, 0x80, 0x02, 0xE0 }, 1, 0, KB) ? T::FA2 : T::DPCP;
				case 32 * KB: return Detect32K();
				case 60 * KB: return IsCTY() ? T::CTY : T::F4;
				case 64 * KB: return Detect64K();
				case 128 * KB: return Detect128K();
				case 256 * KB: return Detect256K();
				case 512 * KB:
					if(_search.Has({ 0x91, 0x82, 0x6C, 0xFC, 0xFF })) {
						return T::TVBOY;
					}
					break;
			}

			T type = DetectLarge();
			if(type == T::Unknown && Is3F()) {
				type = T::Bank3F;
			}
			return type;
		}

	public:
		CartDetector(vector<uint8_t>& rom) : _rom(rom), _search(rom) {}

		T Detect()
		{
			if(_rom.size() >= 52 && _rom[0] == 0x7F && _rom[1] == 'E' && _rom[2] == 'L' && _rom[3] == 'F') {
				return T::ELF;
			} else if(_search.Has({ 'T', 'J', '3', 'E' })) {
				return T::Bank3EP;
			} else if(_search.Has({ 'M', 'D', 'M', 'C' }, 1, 0, 8 * KB)) {
				return T::MDM;
			} else if(_search.Has({ 'M', 'V', 'C', 0 }, 1, 0, 5)) {
				return T::MVC;
			}

			T type = DetectFromSize();
			return type == T::Unknown ? T::Rom4K : type;
		}
	};
}

Atari2600CartType Atari2600Cart::DetectType(vector<uint8_t>& rom)
{
	return CartDetector(rom).Detect();
}
