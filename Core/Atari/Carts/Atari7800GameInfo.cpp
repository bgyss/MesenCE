#include "pch.h"
#include "Atari/Carts/Atari7800GameInfo.h"
#include "Utilities/CRC32.h"

namespace
{
	static constexpr uint32_t HeaderSize = 128;

	struct GameEntry
	{
		uint32_t Crc;
		uint16_t Flags; //Same as the header's
		bool IsPal;
		bool HasLightGun;
	};

	static constexpr GameEntry _gameList[] = {
#include "Atari/Carts/Atari7800GameDatabase.inc"
	};

	const GameEntry* FindGame(vector<uint8_t>& romData)
	{
		uint32_t crc = CRC32::GetCRC(romData);
		for(const GameEntry& entry : _gameList) {
			if(entry.Crc == crc) {
				return &entry;
			}
		}
		return nullptr;
	}

	ControllerType GetController(uint8_t type)
	{
		switch(type) {
			default: return ControllerType::None;
			case 1: return ControllerType::Atari7800Joystick;
			case 2: return ControllerType::Atari7800LightGun;
			case 3: return ControllerType::AtariPaddles;
			case 5: return ControllerType::AtariJoystick;
			case 6: return ControllerType::AtariDrivingController;
			case 7: return ControllerType::AtariKeypad;
		}
	}
}

uint32_t Atari7800GameInfo::GetHeaderSize(vector<uint8_t>& romData)
{
	return romData.size() > HeaderSize && memcmp(romData.data() + 1, "ATARI7800", 9) == 0 ? HeaderSize : 0;
}

bool Atari7800GameInfo::IsAtari7800Rom(vector<uint8_t>& romData)
{
	return GetHeaderSize(romData) || FindGame(romData);
}

Atari7800GameInfo Atari7800GameInfo::Load(vector<uint8_t>& romData)
{
	Atari7800GameInfo info = {};
	uint16_t flags = 0;

	if(GetHeaderSize(romData)) {
		flags = (romData[53] << 8) | romData[54];
		info.LeftController = GetController(romData[55]);
		info.RightController = GetController(romData[56]);
		info.IsPal = (romData[57] & 0x01) != 0;
		romData.erase(romData.begin(), romData.begin() + HeaderSize);
	}

	//Some files have a wrong header
	const GameEntry* game = FindGame(romData);
	if(game) {
		flags = game->Flags;
		info.IsPal = game->IsPal;
		if(game->HasLightGun) {
			info.LeftController = ControllerType::Atari7800LightGun;
		}
	}

	info.HasBankSets = (flags & 0x2000) != 0;
	info.HasYm2151 = (flags & 0x0800) != 0;

	if(flags & 0x0100) {
		info.Type = Mapper::Activision;
	} else if(flags & 0x0200) {
		info.Type = Mapper::Absolute;
	} else if(flags & 0x1000) {
		info.Type = Mapper::Unsupported;
	} else if((flags & 0x0002) || romData.size() / (info.HasBankSets ? 2 : 1) >= 0x10000) {
		info.Type = Mapper::SuperGame;
	}

	if(flags & 0x4000) {
		info.Low = LowArea::BankSetRam;
	} else if(flags & 0x0004) {
		info.Low = LowArea::Ram;
	} else if(flags & 0x0020) {
		info.Low = LowArea::RamBanks;
	} else if(flags & 0x0080) {
		info.Low = LowArea::MirroredRam;
	} else if(flags & 0x0010) {
		info.Low = LowArea::Bank6;
	} else if(flags & 0x0008) {
		info.Low = LowArea::FirstBank;
	}

	if(flags & 0x0040) {
		info.PokeyAddress[0] = 0x0450;
	} else if(flags & 0x8000) {
		info.PokeyAddress[0] = 0x0800;
	} else if(flags & 0x0001) {
		info.PokeyAddress[0] = 0x4000;
	}
	if(flags & 0x0400) {
		info.PokeyAddress[1] = 0x0440;
	}
	return info;
}
