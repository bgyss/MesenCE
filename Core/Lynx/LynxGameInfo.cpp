#include "pch.h"
#include "Lynx/LynxGameInfo.h"
#include "Utilities/CRC32.h"

namespace
{
	enum GameFlags : uint8_t
	{
		RotateLeft = 0x01,
		RotateRight = 0x02,
		Eeprom93c46 = 0x04,
		SaveRam8k = 0x08,
		HasSecondHalf = 0x10
	};

	struct KnownGame
	{
		uint32_t Crc; //Without header
		uint16_t BlockSize; //0: depends on the file's size
		uint8_t Flags;
	};

	//From Gearlynx's list of games (src/game_db.h, Copyright (c) 2025 Ignacio Sanchez, GPL v3 or later). Contains the games
	//that need something their file may not describe.
	constexpr KnownGame KnownGames[] = {
		{ 0x9D09BC4C, 0, Eeprom93c46 }, //8-Bit Slicks
		{ 0x427D0E97, 0, Eeprom93c46 }, //A Bug's Trip Redux
		{ 0x95A1EA09, 1024, Eeprom93c46 | HasSecondHalf }, //Alpine Games
		{ 0x6BE0E860, 1024, Eeprom93c46 | HasSecondHalf }, //Alpine Games
		{ 0x97501709, 0, RotateLeft }, //Centipede (prototype)
		{ 0x6BCEAA9C, 0, SaveRam8k }, //Eye of the Beholder (prototype)
		{ 0xAE8C70F0, 0, SaveRam8k }, //Eye of the Beholder (prototype)
		{ 0xF1B307CB, 0, SaveRam8k }, //Eye of the Beholder
		{ 0xAC564BAA, 0, RotateRight }, //Gauntlet - The Third Encounter
		{ 0x7F0EC7AD, 0, RotateRight }, //Gauntlet - The Third Encounter
		{ 0xDCD723E3, 512, RotateRight }, //Gauntlet - The Third Encounter (beta)
		{ 0xA53649F1, 0, RotateRight }, //Klax
		{ 0x4D5D94F4, 0, RotateRight }, //Klax (beta)
		{ 0x0271B6E9, 0, RotateLeft }, //Lexis
		{ 0xCA7CF30B, 0, Eeprom93c46 }, //MegaPak 1
		{ 0x006FD398, 0, RotateLeft }, //NFL Football
		{ 0xBB27E6F0, 1024, 0 }, //Ponx
		{ 0xBCD10C3A, 0, RotateLeft }, //Raiden (beta)
		{ 0x689F31A4, 0, RotateLeft }, //Raiden
		{ 0xB8879506, 0, Eeprom93c46 }, //Sky Raider Redux
		{ 0xB2FA93D3, 0, Eeprom93c46 }, //Unnamed
		{ 0x50B0575A, 0, Eeprom93c46 }, //Vikings Saga - Protect The Love
		{ 0x18B006A9, 0, Eeprom93c46 }, //Vikings Saga - Save The Love
		{ 0x7F8B5EFA, 0, Eeprom93c46 } //Wyvern Tales
	};

	constexpr uint32_t HeaderSize = 0x40;
	constexpr uint32_t HomebrewHeaderSize = 10;

	bool HasHeader(vector<uint8_t>& romData, const char* signature)
	{
		//Followed by the version of the format
		return romData.size() > HeaderSize && memcmp(romData.data(), signature, 4) == 0 && romData[8] == 1 && romData[9] == 0;
	}

	//Size of the program, header included
	uint32_t GetHomebrewSize(vector<uint8_t>& romData)
	{
		if(romData.size() <= HomebrewHeaderSize || memcmp(romData.data() + 6, "BS93", 4) != 0) {
			return 0;
		}
		return (romData[4] << 8) | romData[5];
	}

	uint32_t GetPowerOfTwo(uint32_t value)
	{
		uint32_t result = 1;
		while(result < value) {
			result *= 2;
		}
		return result;
	}
}

void LynxGameInfo::SetRotation(uint8_t value)
{
	Rotation = value == 1 ? LynxRotation::Right : (value == 2 ? LynxRotation::Left : LynxRotation::None);
}

void LynxGameInfo::SetEeprom(uint8_t value)
{
	//Bits 0-2: type, bit 6: SD card, bit 7: 8-bit accesses
	uint8_t type = value & 0x07;
	UsesSdCard = (value & 0x40) != 0;
	IsEeprom8Bit = (value & 0x80) != 0;
	if(type == 0 && IsEeprom8Bit) {
		type = 1;
	}
	Eeprom = (value & 0x38) || type > (uint8_t)LynxEepromType::Eeprom93c86 ? LynxEepromType::None : (LynxEepromType)type;
}

bool LynxGameInfo::LoadLynxHeader(vector<uint8_t>& romData)
{
	if(!HasHeader(romData, "LYNX")) {
		return false;
	}

	uint32_t blockSize[2] = { (uint32_t)(romData[4] | (romData[5] << 8)), (uint32_t)(romData[6] | (romData[7] << 8)) };
	SetRotation(romData[58]);
	bool hasSecondHalf = (romData[59] & 0x01) != 0;
	SetEeprom(romData[60]);
	romData.erase(romData.begin(), romData.begin() + HeaderSize);

	for(int i = 0; i < 2; i++) {
		if(blockSize[i]) {
			Banks[i * 2] = { LynxBankType::Rom, GetPowerOfTwo(blockSize[i]), 256 };
			if(hasSecondHalf) {
				Banks[i * 2 + 1] = Banks[i * 2];
			}
		}
	}
	return true;
}

bool LynxGameInfo::LoadLnx2Header(vector<uint8_t>& romData)
{
	if(!HasHeader(romData, "LNX2")) {
		return false;
	}

	for(int i = 0; i < 4; i++) {
		//Bits 0-2: size of the blocks, bits 3-5: number of blocks, bits 6-7: type
		uint8_t descriptor = romData[4 + i];
		Banks[i] = { (LynxBankType)(descriptor >> 6), 16u << (descriptor & 0x07), 2u << ((descriptor >> 3) & 0x07) };
	}
	SetRotation(romData[58]);
	SetEeprom(romData[60]);
	romData.erase(romData.begin(), romData.begin() + HeaderSize);
	return true;
}

bool LynxGameInfo::LoadHomebrewHeader(vector<uint8_t>& romData)
{
	uint32_t size = GetHomebrewSize(romData);
	if(size <= HomebrewHeaderSize) {
		return false;
	}

	Type = LynxRomType::Homebrew;
	LoadAddress = (romData[2] << 8) | romData[3];
	romData.erase(romData.begin(), romData.begin() + HomebrewHeaderSize);
	if(romData.size() > size - HomebrewHeaderSize) {
		romData.resize(size - HomebrewHeaderSize);
	}
	return true;
}

uint32_t LynxGameInfo::GetHeaderSize(vector<uint8_t>& romData)
{
	if(GetHomebrewSize(romData) > HomebrewHeaderSize) {
		return HomebrewHeaderSize;
	}
	return HasHeader(romData, "LYNX") || HasHeader(romData, "LNX2") ? HeaderSize : 0;
}

void LynxGameInfo::ApplyKnownGame(vector<uint8_t>& romData)
{
	uint32_t crc = CRC32::GetCRC(romData);
	for(const KnownGame& game : KnownGames) {
		if(game.Crc == crc) {
			if(game.BlockSize) {
				Banks[0] = { LynxBankType::Rom, game.BlockSize, 256 };
			}
			if(game.Flags & GameFlags::HasSecondHalf) {
				Banks[1] = Banks[0];
			}
			if(game.Flags & GameFlags::SaveRam8k) {
				Banks[2] = { LynxBankType::SaveRam, 32, 256 };
			}
			if(game.Flags & GameFlags::Eeprom93c46) {
				Eeprom = LynxEepromType::Eeprom93c46;
				IsEeprom8Bit = false;
			}
			if(game.Flags & (GameFlags::RotateLeft | GameFlags::RotateRight)) {
				Rotation = (game.Flags & GameFlags::RotateLeft) ? LynxRotation::Left : LynxRotation::Right;
			}
			break;
		}
	}
}

bool LynxGameInfo::SetBankOffsets(vector<uint8_t>& romData, bool isLnx2)
{
	static constexpr uint32_t maxSize = 0x200000;
	static constexpr uint8_t order[2][4] = { { 0, 2, 1, 3 }, { 0, 1, 2, 3 } };
	uint32_t offset = 0;
	for(int i = 0; i < 4; i++) {
		LynxBankInfo& bank = Banks[order[isLnx2 ? 1 : 0][i]];
		if(bank.Type == LynxBankType::Unused || (!isLnx2 && bank.Type != LynxBankType::Rom)) {
			continue;
		} else if(!isLnx2 && i >= 2 && offset >= romData.size()) {
			//The file doesn't contain the second half
			bank = {};
			continue;
		}
		bank.RomOffset = offset;
		offset += bank.GetSize();
	}

	if(offset == 0 || offset > maxSize) {
		return false;
	}
	romData.resize(offset, 0xFF);
	return true;
}

bool LynxGameInfo::Load(vector<uint8_t>& romData, LynxGameInfo& info)
{
	info = {};
	if(info.LoadHomebrewHeader(romData)) {
		return romData.size() <= 0x10000;
	}

	bool isLnx2 = info.LoadLnx2Header(romData);
	if(!isLnx2) {
		if(!info.LoadLynxHeader(romData)) {
			//Without a header, everything belongs to the first bank
			info.Banks[0] = { LynxBankType::Rom, GetPowerOfTwo(((uint32_t)romData.size() + 255) / 256), 256 };
		}
		info.ApplyKnownGame(romData);
	}
	if(!info.SetBankOffsets(romData, isLnx2)) {
		return false;
	}

	uint32_t emptyBytes = 0;
	while(emptyBytes < 512 && emptyBytes < romData.size() && romData[emptyBytes] == 0) {
		emptyBytes++;
	}
	if(emptyBytes >= 410) {
		info.Type = LynxRomType::Headerless;
		info.LoadAddress = 0x200;
		info.LoaderOffset = emptyBytes == 512 ? 512 : 410;
	}
	return true;
}
