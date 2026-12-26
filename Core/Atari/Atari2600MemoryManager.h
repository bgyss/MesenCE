#pragma once
#include "pch.h"
#include "Atari/AtariMemoryManager.h"
#include "Atari/AtariRiot.h"
#include "Atari/AtariTia.h"
#include "Atari/Carts/Atari2600Cart.h"

// Atari 2600: the 6507 only has 13 address lines, and the chips only look at some of them:
//   A12 = 1                      cartridge
//   A12 = 0, A7 = 0              TIA
//   A12 = 0, A7 = 1, A9 = 0      RIOT RAM (128 bytes, also used as the stack)
//   A12 = 0, A7 = 1, A9 = 1      RIOT I/O ports and timer
class Atari2600MemoryManager final : public AtariMemoryManager
{
private:
	AtariTia* _tia = nullptr;
	AtariRiot* _riot = nullptr;
	Atari2600Cart* _cart = nullptr;
	bool _cartHasClock = false;
	bool _cartWatchesConsole = false;

	uint8_t* _prgRom = nullptr;
	uint32_t _prgRomSize = 0;
	uint8_t* _cartRam = nullptr;
	uint32_t _cartRamSize = 0;

	__forceinline static bool IsCartAddress(uint16_t addr) { return (addr & 0x1000) != 0; }
	__forceinline static bool IsRamAddress(uint16_t addr) { return (addr & 0x1280) == 0x0080; }

protected:
	void ExecCpuCycle(uint16_t addr) override;
	void ExecReadCycles(uint16_t addr) override;
	uint8_t ReadBus(uint16_t addr) override;
	void WriteBus(uint16_t addr, uint8_t value) override;
	uint16_t GetUniqueAddress(uint16_t addr) override;

public:
	Atari2600MemoryManager(Emulator* emu, AtariConsole* console, AtariCpu* cpu, AtariTia* tia, AtariRiot* riot, Atari2600Cart* cart, Atari2600CartType cartType, vector<uint8_t>& romData);
	~Atari2600MemoryManager();

	uint8_t DebugRead(uint16_t addr) override;
	void DebugWrite(uint16_t addr, uint8_t value) override;

	bool IsRegister(uint16_t addr) override { return !IsCartAddress(addr) && !IsRamAddress(addr); }

	AddressInfo GetAbsoluteAddress(uint16_t addr) override;
	int32_t GetRelativeAddress(AddressInfo& absAddress) override;

	void Serialize(Serializer& s) override;
};
