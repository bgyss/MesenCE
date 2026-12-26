#pragma once

/* C functions between Beetle Saturn's code (C) and SaturnCore (C++). Everything is global in Beetle Saturn: only one console can
 * exist at a time. SaturnCore hides this. */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

	/* Same order as SaturnMemoryId */
	enum
	{
		SATURN_MEM_NONE,
		SATURN_MEM_WORK_RAM_HIGH,
		SATURN_MEM_WORK_RAM_LOW,
		SATURN_MEM_VDP1_RAM,
		SATURN_MEM_VDP1_FRAME_BUFFER,
		SATURN_MEM_VDP2_RAM,
		SATURN_MEM_COLOR_RAM,
		SATURN_MEM_SOUND_RAM,
		SATURN_MEM_BACKUP_RAM,
		SATURN_MEM_CART_RAM,
		SATURN_MEM_BIOS,
		SATURN_MEM_COUNT
	};

	/* The processors, same order as SaturnCpuId */
	enum
	{
		SATURN_CPU_MAIN,
		SATURN_CPU_SECOND,
		SATURN_CPU_SOUND, /* 68000 */
		SATURN_CPU_COUNT
	};

	/* Where the console is when a state is saved */
	enum
	{
		SATURN_POSITION_FRAME_END,
		/* In the middle of a frame, stopped by the debugger before an instruction (which the debugger already knows) */
		SATURN_POSITION_MAIN_INSTRUCTION,
		SATURN_POSITION_SECOND_INSTRUCTION,
		SATURN_POSITION_COUNT
	};

	/* Same order as SaturnCartridgeType */
	enum
	{
		SATURN_CART_AUTO,
		SATURN_CART_NONE,
		SATURN_CART_BACKUP_RAM,
		SATURN_CART_RAM_1M,
		SATURN_CART_RAM_4M,
		SATURN_CART_ROM
	};

	/* Same order as SaturnCacheMode */
	enum
	{
		SATURN_CACHE_AUTO,
		SATURN_CACHE_FAST,
		SATURN_CACHE_ACCURATE
	};

	typedef struct SaturnGlueHost
	{
		void* Context;
		void (*Log)(void* context, bool isError, const char* message);

		/* Debugger. The addresses are those of SaturnDebug_ToDebuggerAddress. ProcessRead and ProcessWrite return the value to use. */
		void (*ProcessInstruction)(void* context, int cpu, uint32_t pc, uint16_t opCode);
		void (*ProcessInterrupt)(void* context, int cpu, uint32_t returnAddress, uint32_t address);
		uint32_t (*ProcessRead)(void* context, int cpu, uint32_t addr, uint32_t value, uint8_t size, bool isDma);
		uint32_t (*ProcessWrite)(void* context, int cpu, uint32_t addr, uint32_t value, uint8_t size, bool isDma);
	} SaturnGlueHost;

	typedef struct SaturnGlueOptions
	{
		const char* DiscPath; /* UTF-8 */
		const char* FirmwareFolder;
		int Region; /* SMPC_AREA_*, 0: the disc's */
		int Cartridge; /* SATURN_CART_* */
		int CacheMode; /* SATURN_CACHE_* */
		int Language; /* SMPC_RTC_LANG_* */
		int DateTime[6]; /* year, month (1 to 12), day, hour, minute, second */
		bool Multitap[2];
		bool UseJit;
	} SaturnGlueOptions;

	typedef struct SaturnGlueGameInfo
	{
		int Region; /* SMPC_AREA_* */
		bool IsPal;
		char ProductId[17];
		char Title[113];
		char Areas[17];
	} SaturnGlueGameInfo;

	typedef struct SaturnGlueFrame
	{
		const uint32_t* Pixels; /* $00RRGGBB */
		int Pitch; /* in pixels */
		int Lines; /* visible lines of the picture, twice as many when it's interlaced */
		bool Interlaced;
		/* Width of each line, with the borders: 330 (320 pixels and 2 borders), 352, 660, 704, or 4 for an empty line */
		const int32_t* LineWidths;
		const int16_t* Audio;
		int AudioCount; /* pairs of samples */
		int64_t Clocks; /* duration of the frame, in master clocks */
	} SaturnGlueFrame;

	/* What the debugger needs in a state, and that isn't in the engine's state */
	typedef struct SaturnGluePosition
	{
		uint8_t Type; /* SATURN_POSITION_* */
		uint8_t InterlaceField;
		uint8_t IsDelaySlotKnown[2];
		uint32_t DelaySlotAddress[2]; /* Address after the last instruction of each SH-2 */
		uint64_t FrameClocks; /* Master clocks since the start of the frame */
		uint64_t Cycles; /* Cycles of the SH-2s and of the 68000 since the start of the game */
		uint64_t SoundCycles;
	} SaturnGluePosition;

	void SaturnGlue_SetHost(const SaturnGlueHost* host);

	/* Reads the disc's header without touching the console. Returns false when the file can't be opened. */
	bool SaturnGlue_ReadDisc(const char* path, bool* isSaturn, SaturnGlueGameInfo* info);

	bool SaturnGlue_Load(const SaturnGlueOptions* options, SaturnGlueGameInfo* info);
	void SaturnGlue_Unload(void);
	void SaturnGlue_Reset(void);

	/* Returns false when a state was loaded by the debugger while the frame was running: nothing else of this frame must be used */
	bool SaturnGlue_RunFrame(SaturnGlueFrame* frame);

	void SaturnGlue_SetVideoOptions(int deinterlace, bool blendHorizontally, bool transparentMeshes);

	/* type: name of a device ("gamepad", "gun"...). data must stay valid. */
	void SaturnGlue_SetInput(int port, const char* type, uint8_t* data);

	/* Position of a light gun that points to a pixel of the last picture */
	void SaturnGlue_GetGunPosition(int x, int y, int width, int height, int16_t* gunX, int16_t* gunY);

	/* Puts a disc in the drive, or opens the drive (null). Returns false when the file can't be opened. */
	bool SaturnGlue_SetDisc(const char* path);

	/* swizzled: the bytes of each 16-bit word are swapped (offset ^ 1) */
	uint8_t* SaturnGlue_GetMemory(int id, uint32_t* size, bool* swizzled);

	/* Backup memory of the cartridge, null when there is none. The type of cartridge decides the extension of the file. */
	uint8_t* SaturnGlue_GetCartBackup(uint32_t* size, const char** extension, bool* swizzled);
	bool SaturnGlue_WasBackupWritten(void);
	bool SaturnGlue_WasCartBackupWritten(void);

	/* Returns the size of the state, 0 when it failed. *data is allocated with malloc(). In the middle of a frame, this only works
	 * when the debugger is stopped before an instruction of the main processor, or of the second processor (without the complete
	 * emulation of the cache). */
	uint32_t SaturnGlue_SaveState(uint8_t** data, SaturnGluePosition* position);
	bool SaturnGlue_LoadState(const uint8_t* data, uint32_t size, const SaturnGluePosition* position);

	/* Values written at each frame. size: 1, 2 or 4 bytes. isCondition: nothing is written, but the next cheat is only used when the
	 * memory has this value. */
	void SaturnGlue_ClearCheats(void);
	void SaturnGlue_AddCheat(uint32_t address, uint32_t value, uint8_t size, bool isCondition);

	/* ---- Implemented in SaturnDebug.inc, which is a part of ss.c ---- */

	/* Offset in *memory of what the main processors see at an address, -1 when it isn't memory */
	int32_t SaturnDebug_GetOffset(uint32_t addr, int* memory);
	/* Address of some memory for the main processors, -1 when they don't see it */
	int64_t SaturnDebug_GetAddress(int memory, uint32_t offset);

	uint8_t SaturnDebug_Read(int memory, uint32_t offset);

	/* Writes a byte without any effect on the console other than the new value: the processors' caches are updated, too */
	void SaturnDebug_Write(int memory, uint32_t offset, uint8_t value);

	/* Bytes that keep their value. */
	void SaturnDebug_SetFrozen(int memory, uint32_t offset, uint32_t count, bool frozen);
	void SaturnDebug_GetFrozen(int memory, uint32_t offset, uint32_t count, bool* out);
	/* After a state is loaded: the frozen bytes keep their new values */
	void SaturnDebug_RefreshFrozen(void);

	/* What the debugger needs: instructions of each processor, and accesses to memory. The console is much slower with the
	 * instructions. Those of the main processor are always given when those of another processor are. */
	void SaturnDebug_SetHooks(bool mainInstructions, bool secondInstructions, bool soundInstructions, bool accesses);

	/* Nothing is frozen, no hooks */
	void SaturnDebug_Clear(void);

	/* The debugger only has 27-bit addresses: this removes the bits that select the cache. The cache's own memory is shown at an
	 * address that isn't used by the console. */
	uint32_t SaturnDebug_ToDebuggerAddress(uint32_t addr);

	typedef struct SaturnGlueSh2
	{
		uint32_t R[16];
		uint32_t PC; /* Next instruction, or the current one */
		uint32_t PR;
		uint32_t GBR;
		uint32_t VBR;
		uint32_t MACH;
		uint32_t MACL;
		uint32_t SR;
		uint16_t OpCode;
		bool IsSleeping;
		bool IsOff;
	} SaturnGlueSh2;

	typedef struct SaturnGlueM68k
	{
		uint32_t D[8];
		uint32_t A[8];
		uint32_t Usp;
		uint32_t Ssp;
		uint32_t PC;
		uint16_t SR;
		uint8_t IrqLevel;
		bool IsStopped;
		bool IsHalted;
	} SaturnGlueM68k;

	/* cpu: SATURN_CPU_MAIN or SATURN_CPU_SECOND. The program counter is only changed by SaturnDebug_SetProgramCounter. */
	void SaturnDebug_GetSh2(int cpu, SaturnGlueSh2* state);
	void SaturnDebug_SetSh2(int cpu, const SaturnGlueSh2* state);
	void SaturnDebug_GetM68k(SaturnGlueM68k* state);
	void SaturnDebug_SetM68k(const SaturnGlueM68k* state);
	void SaturnDebug_SetProgramCounter(int cpu, uint32_t addr);

	/* A state was loaded while the frame was running: the current instruction won't be run */
	bool SaturnDebug_IsFrameAborted(void);

	/* Cycles of a processor since the start of the game */
	uint64_t SaturnDebug_GetCycles(int cpu);
	/* Master clocks since the start of the frame that is running, 0 between two frames. cpu: SATURN_CPU_MAIN or SATURN_CPU_SECOND,
	 * they aren't always at the same time. */
	int64_t SaturnDebug_GetFrameClocks(int cpu);
	/* The instructions use the emulated cache, too */
	bool SaturnDebug_HasInstructionCache(void);
	/* Line (0: the first one of the picture) and pixel that are being drawn */
	void SaturnDebug_GetScreenPosition(int* line, int* dot);

	/* Between SaturnGlue.c and SaturnDebug.inc */
	extern SaturnGlueHost saturnGlueHost;
	void SaturnDebug_BeginFrame(void);
	/* Returns false when a state was loaded while the frame was running. clocks: duration of the frame. */
	bool SaturnDebug_EndFrame(int64_t masterCycles, int64_t* clocks);
	bool SaturnDebug_BeforeSaveState(SaturnGluePosition* position);
	bool SaturnDebug_BeforeLoadState(void);
	void SaturnDebug_AfterLoadState(const SaturnGluePosition* position);

#ifdef __cplusplus
}
#endif
