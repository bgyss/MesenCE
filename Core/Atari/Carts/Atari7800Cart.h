#pragma once
#include "pch.h"
#include "Atari/AtariTypes.h"
#include "Atari/Carts/Atari7800GameInfo.h"
#include "Debugger/DebugTypes.h"
#include "Utilities/ISerializable.h"

class AtariConsole;
class AtariPokey;
class Emulator;

// Atari 7800 cartridges.
//
// They use $4000-$FFFF (and a few addresses below, for POKEY sound chips). The types, and the bits of the
// file's header that describe them, follow the k7800 core for MiSTer (rtl/cart.sv).
// Copyright (c) 2019-2026 Jamie Blanks, MIT license.
class Atari7800Cart final : public ISerializable
{
private:
	static constexpr uint32_t BankSize = 0x4000;
	static constexpr uint32_t PageSize = 0x1000;
	static constexpr uint32_t PageCount = 0x10000 / PageSize;

	struct Page
	{
		uint8_t* Memory = nullptr;
		int32_t Offset = -1;
		MemoryType Type = MemoryType::None;
	};

	Emulator* _emu = nullptr;
	AtariConsole* _console = nullptr;
	Atari7800GameInfo _info = {};

	uint8_t* _prgRom = nullptr;
	uint32_t _prgRomSize = 0;
	uint8_t* _ram = nullptr;
	uint32_t _ramSize = 0;

	//Memory seen by the CPU [0] and by the video chip [1]
	Page _pages[2][PageCount] = {};
	uint8_t _bank = 0;
	uint8_t _ramBank = 0;

	unique_ptr<AtariPokey> _pokey[2];

	void Map(int viewer, uint32_t addr, uint32_t size, uint8_t* memory, uint32_t memorySize, uint32_t offset, MemoryType type);
	void UpdateMappings();
	void MapRom(int viewer, uint32_t romOffset, uint32_t romSize);

	__forceinline uint16_t GetRamAddress(uint16_t addr);
	__forceinline uint8_t ReadPage(Page& page, uint16_t addr, uint8_t openBus);
	AtariPokey* GetPokey(uint16_t addr, bool isWrite);

public:
	Atari7800Cart(Emulator* emu, AtariConsole* console, Atari7800GameInfo& info);
	~Atari7800Cart();

	void Init(uint8_t* prgRom, uint32_t prgRomSize, uint8_t* ram, uint32_t ramSize);

	static void PadRom(Atari7800GameInfo& info, vector<uint8_t>& romData);
	static uint32_t GetRamSize(Atari7800GameInfo& info);
	Atari7800GameInfo& GetInfo() { return _info; }
	AtariPokey* GetPokeyByIndex(int index) { return _pokey[index].get(); }
	void UpdateClockRate();

	bool IsPokeyAddress(uint16_t addr) { return GetPokey(addr, true) != nullptr; }

	uint8_t Read(uint16_t addr, uint8_t openBus);
	uint8_t ReadDma(uint16_t addr, uint8_t openBus);
	uint8_t Peek(uint16_t addr);
	void Write(uint16_t addr, uint8_t value);
	void DebugWrite(uint16_t addr, uint8_t value);

	AddressInfo GetAbsoluteAddress(uint16_t addr);
	int32_t GetRelativeAddress(AddressInfo& absAddress);
	void GetState(AtariCartState& state);

	void Serialize(Serializer& s) override;
};
