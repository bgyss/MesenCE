#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

//The only door between MesenCE and melonDS's engine (../src). melonDS's headers aren't used here:
//they need other compiler options, and some of them have the same names as MesenCE's.

enum class NdsCpuId : uint8_t
{
	Arm9,
	Arm7
};

enum class NdsMemoryId : uint8_t
{
	None,
	MainRam, //4 MB, for both processors
	SharedWram, //32 KB, given to one processor or the other in two blocks
	Arm7Wram, //64 KB
	Itcm, //32 KB, inside the ARM9
	Dtcm, //16 KB, inside the ARM9
	PaletteRam,
	VideoRam, //656 KB: banks A to I, in the order used by the LCDC addresses ($06800000)
	SpriteRam,
	PrgRom,
	SaveRam,
	Arm9Bios,
	Arm7Bios,
	Count
};

struct NdsAddress
{
	int32_t Offset = -1;
	NdsMemoryId Memory = NdsMemoryId::None;
};

//The names are those of the bits in the DS's key registers, 1 = pressed
namespace NdsButtons
{
	enum NdsButtons : uint32_t
	{
		A = 1 << 0,
		B = 1 << 1,
		Select = 1 << 2,
		Start = 1 << 3,
		Right = 1 << 4,
		Left = 1 << 5,
		Up = 1 << 6,
		Down = 1 << 7,
		R = 1 << 8,
		L = 1 << 9,
		X = 1 << 10,
		Y = 1 << 11
	};
}

struct NdsInput
{
	uint32_t Buttons = 0;
	bool Touched = false;
	uint8_t TouchX = 0;
	uint8_t TouchY = 0;
	bool LidClosed = false;
	bool Microphone = false; //Blow in the microphone
};

enum class NdsLanguage : uint8_t
{
	Japanese,
	English,
	French,
	German,
	Italian,
	Spanish
};

struct NdsDateTime
{
	int Year = 2000; //2000 to 2099
	int Month = 1;
	int Day = 1;
	int Hour = 0;
	int Minute = 0;
	int Second = 0;
};

//What the owner of the console chose in its menu
struct NdsUserSettings
{
	std::u16string Nickname = u"Mesen"; //10 characters at most
	NdsLanguage Language = NdsLanguage::English;
	uint8_t FavoriteColor = 0; //0 to 15
	uint8_t BirthdayMonth = 1;
	uint8_t BirthdayDay = 1;
	NdsDateTime DateTime;
};

struct NdsRegisters
{
	uint32_t R[16]; //Of the current mode. R15: address of the next instruction
	uint32_t Cpsr;
	uint32_t UserR8ToR14[7]; //The other registers with the same numbers, in each mode
	uint32_t FiqR8ToR14[7];
	uint32_t FiqSpsr;
	uint32_t SvcR13R14[2];
	uint32_t SvcSpsr;
	uint32_t AbtR13R14[2];
	uint32_t AbtSpsr;
	uint32_t IrqR13R14[2];
	uint32_t IrqSpsr;
	uint32_t UndR13R14[2];
	uint32_t UndSpsr;
	bool Halted;
};

//The next instruction of a processor
struct NdsInstruction
{
	uint32_t Address;
	uint32_t OpCode; //Thumb: 16 bits, or the 2 halves of a BL/BLX instruction (the first half is in the lower 16 bits)
	bool Thumb;
	bool SecondHalf; //The first half of this BL/BLX instruction was already run
};

//What the engine calls. The functions of the debugger are only called after SetHooks()
class INdsCoreHost
{
public:
	virtual ~INdsCoreHost() = default;

	//Before each instruction. A state can be loaded there: the frame that was running is then replaced by the state's.
	virtual void ProcessInstruction(NdsCpuId cpu, const NdsInstruction& instruction) = 0;

	//Before the first instruction of an interrupt
	virtual void ProcessInterrupt(NdsCpuId cpu, uint32_t returnAddress, uint32_t address) = 0;

	//Accesses made by the processors, except to the ARM9's TCMs. isDma: by a DMA channel or the sound circuit.
	//The value can be changed.
	virtual void ProcessRead(NdsCpuId cpu, uint32_t addr, uint32_t& value, uint8_t size, bool isDma) = 0;
	virtual void ProcessWrite(NdsCpuId cpu, uint32_t addr, uint32_t& value, uint8_t size, bool isDma) = 0;

	virtual void ProcessLogMessage(const char* message) = 0;
};

class NdsCore
{
private:
	struct Impl;
	std::unique_ptr<Impl> _impl;

	NdsCore();

public:
	static constexpr uint32_t ScreenWidth = 256;
	static constexpr uint32_t ScreenHeight = 192;
	static constexpr uint32_t AudioRate = 48000;

	//Speed of the bus and of the ARM7. The ARM9 is twice as fast.
	static constexpr uint32_t ClockRate = 33513982;
	static constexpr uint32_t ClocksPerFrame = 355 * 6 * 263;

	~NdsCore();

	//Returns null when the file isn't a DS game. The replacement for the BIOS that comes with melonDS is used.
	static std::unique_ptr<NdsCore> Create(INdsCoreHost* host, const uint8_t* rom, uint32_t romSize, const std::vector<uint8_t>& saveData, const NdsUserSettings& settings);

	//The 3D picture can be drawn by a second thread: the result is the same
	void SetThreaded3D(bool enabled);

	void SetInput(const NdsInput& input);

	//Returns false when the debugger loaded a state (or changed the mode of a processor) while the frame was running: call it
	//again to run the rest of the frame
	bool RunFrame();

	//True until RunFrame() returns, after loading a state while the frame was running
	bool IsFrameAborted();

	//False when the game has turned the console off
	bool IsPoweredOn();

	//True when the game read the buttons during the last frame
	bool WasInputRead();

	//True when the game wrote its save memory since the last call
	bool WasSaveMemoryWritten();

	//256x192 pixels, $AARRGGBB. The pictures stay valid until the next frame.
	void GetScreens(const uint32_t*& top, const uint32_t*& bottom);

	//Stereo samples of the last frame, at AudioRate. Returns the number of pairs of samples.
	uint32_t ReadAudio(int16_t* out, uint32_t maxCount);

	//Number of bus clocks since the start
	uint64_t GetClock();
	uint32_t GetScanline();

	//The processor's own time: each instruction takes at least 1 clock (ARM9: 2 for each bus clock)
	uint64_t GetCpuClock(NdsCpuId cpu);

	uint8_t* GetMemory(NdsMemoryId id, uint32_t& size);

	//Writes like the memory viewer: no register is touched, and the picture is updated
	void DebugWrite(NdsMemoryId id, uint32_t offset, uint8_t value);

	//Memory that is seen by a processor at an address. Offset is -1 for registers and for unused addresses.
	NdsAddress GetAbsoluteAddress(NdsCpuId cpu, uint32_t addr);

	//Address at which a processor sees some memory, or -1
	int64_t GetRelativeAddress(NdsCpuId cpu, NdsAddress address);

	//Byte of a register ($04000000), without the effects that reading it has for the console. 0 when it can't be read.
	uint8_t PeekRegister(NdsCpuId cpu, uint32_t addr);

	NdsRegisters GetRegisters(NdsCpuId cpu);
	const uint32_t* GetRegisterValues(NdsCpuId cpu); //R0 to R14
	uint32_t GetRegister(NdsCpuId cpu, int index) { return GetRegisterValues(cpu)[index]; }
	uint32_t GetCpsr(NdsCpuId cpu);
	bool IsHalted(NdsCpuId cpu);

	//Changes R0 to R15 and the CPSR
	void SetRegisters(NdsCpuId cpu, const NdsRegisters& regs);
	void SetProgramCounter(NdsCpuId cpu, uint32_t addr, bool thumb);

	NdsInstruction GetNextInstruction(NdsCpuId cpu);

	//True when the host was already called for the next instruction of this processor
	bool WasInstructionProcessed(NdsCpuId cpu);

	//The debugger's functions are called for the instructions and/or for the memory accesses
	void SetHooks(bool arm9Instructions, bool arm7Instructions, bool accesses);

	//Frozen bytes keep their value, whatever the game writes
	void SetFrozen(NdsMemoryId id, uint32_t offset, uint32_t count, bool frozen);
	void GetFrozen(NdsMemoryId id, uint32_t offset, uint32_t count, bool* out);

	//Action Replay codes: pairs of 32-bit values
	void SetCheats(const std::vector<std::vector<uint32_t>>& codes);

	//These can be called between two frames, or before an instruction (INdsCoreHost::ProcessInstruction). SetThreaded3D()
	//must be off for the second case. A state can always be loaded between two frames.
	void SaveState(std::vector<uint8_t>& out);
	bool LoadState(const uint8_t* data, uint32_t size);
};
