#pragma once
#include "pch.h"
#include "Lynx/LynxTypes.h"

enum class LynxRomType : uint8_t
{
	Cartridge,
	Homebrew, //BS93 file: a program that is loaded directly into the memory
	Headerless //Prototypes whose first 410 or 512 bytes are empty
};

//Type of the banks in LNX2 files
enum class LynxBankType : uint8_t
{
	Unused = 0,
	SaveRam = 1,
	Ram = 2,
	Rom = 3
};

struct LynxBankInfo
{
	LynxBankType Type;
	uint32_t BlockSize;
	uint32_t BlockCount;
	int32_t RomOffset = -1; //Position of its content in the file, if there is one

	uint32_t GetSize() { return BlockSize * BlockCount; }
};

struct LynxGameInfo
{
	LynxRomType Type;

	//Bank 0 and its second half, bank 1 and its second half. The game selects the halves with the AUDIN pin.
	LynxBankInfo Banks[4];

	LynxRotation Rotation;
	LynxEepromType Eeprom;
	bool IsEeprom8Bit;
	bool UsesSdCard;

	uint16_t LoadAddress; //Homebrew
	uint32_t LoaderOffset; //Headerless

	//Finds out the characteristics of the game from its header and from the list of known games. Removes the header
	//from romData, and resizes it to match the size of the banks.
	static bool Load(vector<uint8_t>& romData, LynxGameInfo& info);
	static uint32_t GetHeaderSize(vector<uint8_t>& romData);

private:
	bool LoadLynxHeader(vector<uint8_t>& romData);
	bool LoadLnx2Header(vector<uint8_t>& romData);
	bool LoadHomebrewHeader(vector<uint8_t>& romData);
	void SetEeprom(uint8_t value);
	void SetRotation(uint8_t value);
	void ApplyKnownGame(vector<uint8_t>& romData);
	bool SetBankOffsets(vector<uint8_t>& romData, bool isLnx2);
};
