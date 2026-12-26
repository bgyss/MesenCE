#pragma once
#include "pch.h"
#include "Atari/Carts/Atari2600Cart.h"
#include "Utilities/Serializer.h"

class AtariMemoryManager;

//Starpath/Arcadia Supercharger: 6 KB of RAM, filled with games that come from tapes, and a 2 KB BIOS.
//The files contain the data of each load (8448 bytes): instead of the original BIOS and the sound of
//the tape, a small replacement BIOS (from Stella) asks the emulator to copy the data to the RAM.
class Atari2600CartAr : public Atari2600Cart
{
public:
	static constexpr uint32_t LoadSize = 8448;

private:
	static constexpr uint32_t BankSize = 0x800;
	static constexpr uint32_t RamSize = BankSize * 3;
	static constexpr uint32_t HeaderSize = 256;

	uint8_t _config = 0;
	bool _writeEnabled = false;
	bool _writePending = false;
	uint8_t _dataHold = 0;

	//A write takes effect 5 bus accesses (to different addresses) after the one that sets its value
	uint32_t _accessCount = 0;
	uint32_t _writeAccessCount = 0;
	uint16_t _lastAccess = 0xFFFF;

	uint32_t _offset[2] = {};
	AtariMemoryManager* _memoryManager = nullptr;

	void SetConfig(uint8_t config);
	void CountAccess(uint16_t addr);
	void ProcessAccess(uint16_t addr);
	void LoadGame(uint8_t loadNumber);
	void InitBios();

protected:
	void InitBanks() override;

public:
	void SetMemoryManager(AtariMemoryManager* memoryManager) { _memoryManager = memoryManager; }

	uint32_t GetRamSize() override { return RamSize + BankSize; }
	bool WatchesConsoleAccess() override { return true; }
	void OnConsoleAccess(uint16_t addr, uint8_t value, bool isWrite) override { CountAccess(addr); }

	uint8_t Read(uint16_t addr, uint8_t openBus) override;
	void Write(uint16_t addr, uint8_t value) override;

	//Adds the header to files that only contain the game's data
	static void PrepareRom(vector<uint8_t>& rom);

	void Serialize(Serializer& s) override;
};
