#pragma once
#include "pch.h"

// Replaces the console's boot ROM, so that games can be played without a copy of it. Only the parts that games use are
// there, at the same addresses. The clearing of the memory and the decryption are done by the emulator (see
// LynxConsole::ProcessBootRomCall).
//
// The registers' values at the end of each part are the ones used by Felix (libFelix/BootROMTraps.cpp, Copyright (c)
// 2020-2021 Waldemar Pawlaszek, MIT license).
class LynxBootRom
{
public:
	static constexpr uint32_t Size = 0x200;
	static constexpr uint16_t StartAddress = 0xFE19;
	static constexpr uint16_t DecryptAddress = 0xFE4A;

	//Cartridges start with a loader of up to 5 blocks
	static constexpr uint32_t EncryptedBlockSize = 51;
	static constexpr uint32_t MaxBlockCount = 5;

	static void Create(uint8_t* bootRom);
	static vector<uint8_t> DecryptLoader(const vector<uint8_t>& encryptedLoader);
};
