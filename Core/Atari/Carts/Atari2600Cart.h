#pragma once
#include "pch.h"
#include "Atari/AtariTypes.h"
#include "Debugger/DebugTypes.h"
#include "Shared/MemoryType.h"
#include "Utilities/ISerializable.h"

enum class Atari2600CartType
{
	Unknown,
	Rom2K,
	Rom4K,
	Rom4KSC,
	F8,
	F8SC,
	F6,
	F6SC,
	F4,
	F4SC,
	FA,
	F0,
	EF,
	EFSC,
	DF,
	DFSC,
	BF,
	BFSC,
	JANE,
	FC,
	UA,
	H0840,
	H0FA0,
	SB,
	X07,
	E0,
	H03E0,
	E7,
	Bank3F,
	Bank3E,
	Bank3EX,
	Bank3EP,
	FE,
	WD,
	CV,
	DPC,
	AR,

	//Recognized, but not supported
	FA2,
	DPCP,
	CDF,
	BUS,
	CTY,
	ELF,
	MVC,
	MDM,
	GL,
	Bank4A50,
	TVBOY,
	EFF,
	DEVC
};

// Base class of the Atari 2600 cartridges.
//
// The console only gives them 4 KB ($1000-$1FFF), and no read/write signal: bigger games switch
// banks when some addresses are accessed, and cartridge RAM has separate addresses to read and to
// write. The bank switching schemes follow Stella (src/emucore/Cart*). Copyright (c) 1995-2026 by
// Bradford W. Mott, Stephen Anthony and the Stella Team, GPL version 2 or any later version; the
// files of this folder, as part of MesenCE, are distributed under version 3.
class Atari2600Cart : public ISerializable
{
private:
	static constexpr uint32_t PageSize = 64;
	static constexpr uint32_t PageCount = 0x1000 / PageSize;

	struct CartPage
	{
		uint8_t* Memory = nullptr;
		int32_t Offset = -1;
		MemoryType Type = MemoryType::None;
		bool IsWritePort = false; //Any access writes to the RAM
	};

	CartPage _pages[PageCount] = {};
	Atari2600CartType _type = Atari2600CartType::Unknown;

	void MapPages(uint16_t addr, uint32_t size, uint8_t* memory, uint32_t offset, MemoryType type, bool isWritePort);

protected:
	uint8_t* _prgRom = nullptr;
	uint32_t _prgRomSize = 0;
	uint8_t* _cartRam = nullptr;
	uint32_t _cartRamSize = 0;

	//addr is relative to the start of the cartridge's 4 KB
	void MapRom(uint16_t addr, uint32_t size, uint32_t romOffset);
	void MapRam(uint16_t readAddr, uint16_t writeAddr, uint32_t size, uint32_t ramOffset);

	//Called before each access to $1000-$1FFF (addr = $0000-$0FFF), to let the cartridge switch banks
	virtual void OnCartAccess(uint16_t addr, uint8_t value, bool isWrite) {}

	virtual void InitBanks() = 0;

public:
	virtual ~Atari2600Cart() {}

	void Init(Atari2600CartType type, uint8_t* prgRom, uint32_t prgRomSize, uint8_t* cartRam, uint32_t cartRamSize);

	virtual uint32_t GetRamSize() { return 0; }

	//Set when the cartridge also reacts to accesses to the console's chips ($0000-$0FFF)
	virtual bool WatchesConsoleAccess() { return false; }
	virtual void OnConsoleAccess(uint16_t addr, uint8_t value, bool isWrite) {}

	//Called once per CPU cycle by the cartridges that contain a clocked chip
	virtual bool HasClock() { return false; }
	virtual void ExecCpuCycle() {}

	virtual uint8_t Read(uint16_t addr, uint8_t openBus);
	virtual uint8_t Peek(uint16_t addr);
	virtual void Write(uint16_t addr, uint8_t value);
	virtual void DebugWrite(uint16_t addr, uint8_t value);

	AddressInfo GetAbsoluteAddress(uint16_t addr);
	int32_t GetRelativeAddress(AddressInfo& absAddress);
	void GetState(AtariCartState& state);

	static const char* GetTypeName(Atari2600CartType type);
	static bool IsSupported(Atari2600CartType type);
	static Atari2600CartType DetectType(vector<uint8_t>& rom);
	static unique_ptr<Atari2600Cart> Create(Atari2600CartType type, vector<uint8_t>& rom);
};
