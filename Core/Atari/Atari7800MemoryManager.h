#pragma once
#include "pch.h"
#include "Atari/AtariMaria.h"
#include "Atari/AtariMemoryManager.h"
#include "Atari/AtariRiot.h"
#include "Atari/AtariTia.h"
#include "Atari/Carts/Atari7800Cart.h"

class AtariPokey;

// Atari 7800: the chips of the 2600 are still there, but only use a few addresses (in blocks of 32 bytes):
//   $0000-$001F  TIA (sound and buttons), also at $0100, $0200, $0300
//   $0020-$003F  MARIA, also at $0120, $0220, $0320
//   $0280-$02FF  RIOT I/O ports and timer, also at $0380
//   $0480-$04FF  RIOT RAM (128 bytes), also at $0580
//   $1800-$27FF  RAM (4 KB). $2040-$20FF and $2140-$21FF are also the zero page and the stack ($0040, $0140)
// The rest of the address space is the cartridge's.
class Atari7800MemoryManager final : public AtariMemoryManager
{
public:
	static constexpr uint32_t WorkRamSize = 0x1000;

private:
	enum class Area : uint8_t
	{
		Cart,
		WorkRam,
		Maria,

		//The CPU slows down when it accesses these chips
		Tia,
		RiotRam,
		RiotIo
	};

	static constexpr uint32_t ConsoleAreaEnd = 0x2800;
	static constexpr uint32_t BlockSize = 0x20;
	static constexpr uint32_t ClocksPerCycle = 4;

	AtariMaria* _maria = nullptr;
	AtariTia* _tia = nullptr;
	AtariRiot* _riot = nullptr;
	Atari7800Cart* _cart = nullptr;
	AtariPokey* _pokey[2] = {};

	Area _areas[ConsoleAreaEnd / BlockSize] = {};

	uint8_t* _prgRom = nullptr;
	uint32_t _prgRomSize = 0;
	uint8_t* _workRam = nullptr;
	uint8_t* _cartRam = nullptr;
	uint32_t _cartRamSize = 0;

	uint16_t _dmaAddr = 0; //Last address used by MARIA

	//The CPU accesses the bus in the middle of its cycles. Each half lasts 2 clocks (7.16 MHz), but accessing
	//the slow chips makes the end of the cycle and the start of the next one last 3 clocks.
	uint8_t _cycleStartLength = 2;
	uint8_t _cycleEndLength = 2;

	__forceinline Area GetArea(uint16_t addr) { return addr < ConsoleAreaEnd ? _areas[addr / BlockSize] : Area::Cart; }
	__forceinline static uint16_t GetWorkRamOffset(uint16_t addr) { return addr < 0x200 ? (0x800 | addr) : (addr - 0x1800); }

	__forceinline void RunVideo(uint32_t clocks);
	__forceinline void ExecChipCycle(uint32_t clocks);
	void RunAudio();
	void ExecDma();

protected:
	void ExecCpuCycle(uint16_t addr) override;
	void ExecReadCycles(uint16_t addr) override;
	uint8_t ReadBus(uint16_t addr) override;
	void WriteBus(uint16_t addr, uint8_t value) override;
	uint16_t GetUniqueAddress(uint16_t addr) override;

public:
	Atari7800MemoryManager(Emulator* emu, AtariConsole* console, AtariCpu* cpu, AtariMaria* maria, AtariTia* tia, AtariRiot* riot, Atari7800Cart* cart, vector<uint8_t>& romData);
	~Atari7800MemoryManager();

	uint8_t ReadDma(uint16_t addr);

	uint8_t DebugRead(uint16_t addr) override;
	void DebugWrite(uint16_t addr, uint8_t value) override;

	bool IsRegister(uint16_t addr) override;

	AddressInfo GetAbsoluteAddress(uint16_t addr) override;
	int32_t GetRelativeAddress(AddressInfo& absAddress) override;

	void Serialize(Serializer& s) override;
};
