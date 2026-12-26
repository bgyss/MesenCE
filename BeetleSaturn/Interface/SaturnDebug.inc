/* This project's code that needs what is private in ss.c (which includes this file at its end, see patches/mesen.patch):
 * the memory viewer, frozen memory and the debugger's access to the two SH-2 processors. */

#include <stdlib.h>
#include "SaturnGlue.h"
#include "../src/mednafen/ss/cart/backup.h"

/* The part of the memory map that is ordinary memory */
#define ADDRESS_MASK 0x07FFFFFFU

/* patched vdp2.c and sound.c */
uint16_t* VDP2_GetColorRamPointer(void);
uint32_t VDP2_GetLineCounter(void);
void VDP2_SetLineCounter(uint32_t line);
void VDP2_GetPosition(int* line, int* dot);
struct M68K* SOUND_GetCPU(void);
#undef Exception /* A macro of sh7095.inc, and a function of the 68000 */
#include "../src/mednafen/hw_cpu/m68k/m68k.h"
extern uint64_t SaturnDebug_m68kCycles;

void VDP2REND_Write16_DB(uint32_t A, uint16_t DB) MDFN_HOT; /* vdp2_render.c */
MDFN_HIDE extern uint16_t* VDP1_FBDrawWhichPtr; /* vdp1.c */

static uint8_t* GetMappedMemory(uint32_t addr)
{
	return (uint8_t*)(SH7095_FastMap[addr >> SH7095_EXT_MAP_GRAN_BITS] + addr);
}

uint8_t* SaturnGlue_GetMemory(int id, uint32_t* size, bool* swizzled)
{
	*size = 0;
	*swizzled = true;
	switch(id) {
		case SATURN_MEM_WORK_RAM_HIGH: *size = 0x100000; return (uint8_t*)WorkRAMH;
		case SATURN_MEM_WORK_RAM_LOW: *size = 0x100000; return (uint8_t*)WorkRAML;
		case SATURN_MEM_VDP1_RAM: *size = 0x80000; return GetMappedMemory(0x05C00000);
		case SATURN_MEM_VDP1_FRAME_BUFFER: *size = 0x80000; return (uint8_t*)VDP1_FB;
		case SATURN_MEM_VDP2_RAM: *size = 0x80000; return GetMappedMemory(0x05E00000);
		case SATURN_MEM_COLOR_RAM: *size = 0x1000; return (uint8_t*)VDP2_GetColorRamPointer();
		case SATURN_MEM_SOUND_RAM: *size = 0x80000; return GetMappedMemory(0x05A00000);
		case SATURN_MEM_BIOS: *size = 0x80000; return (uint8_t*)BIOSROM;

		case SATURN_MEM_BACKUP_RAM:
			*size = sizeof(BackupRAM);
			*swizzled = false;
			return BackupRAM;

		case SATURN_MEM_CART_RAM:
			if(ActiveCartType == CART_EXTRAM_1M || ActiveCartType == CART_EXTRAM_4M) {
				/* 1 MB: two blocks of 512 KB */
				*size = ActiveCartType == CART_EXTRAM_4M ? 0x400000 : 0x280000;
				return GetMappedMemory(0x02400000);
			} else if(ActiveCartType == CART_BACKUP_MEM) {
				const char* extension;
				return SaturnGlue_GetCartBackup(size, &extension, swizzled);
			}
			return NULL;
	}
	return NULL;
}

/* The color RAM is in another order than the addresses in one of its modes */
static uint32_t GetColorRamOffset(uint32_t offset)
{
	bool is24bit = ((VDP2_Read16_DB(0x05F8000E) >> 12) & 0x03) >= 2;
	if(is24bit) {
		return ((offset >> 1) & 0x7FE) | ((offset & 0x02) << 10) | (offset & 0x01);
	}
	return offset;
}

int32_t SaturnDebug_GetOffset(uint32_t addr, int* memory)
{
	*memory = SATURN_MEM_NONE;
	if((addr >> 29) > 1) {
		/* Cache, registers of the processor */
		return -1;
	}

	addr &= ADDRESS_MASK;
	if(addr >= 0x06000000) {
		*memory = SATURN_MEM_WORK_RAM_HIGH;
		return addr & 0xFFFFF;
	} else if(addr < 0x00100000) {
		*memory = SATURN_MEM_BIOS;
		return addr & 0x7FFFF;
	} else if(addr < 0x00200000) {
		if(addr >= 0x00180000 && (addr & 1)) {
			*memory = SATURN_MEM_BACKUP_RAM;
			return (addr >> 1) & 0x7FFF;
		}
	} else if(addr < 0x00300000) {
		*memory = SATURN_MEM_WORK_RAM_LOW;
		return addr & 0xFFFFF;
	} else if(addr >= 0x02400000 && addr < 0x02800000) {
		if(ActiveCartType == CART_EXTRAM_4M) {
			*memory = SATURN_MEM_CART_RAM;
			return addr & 0x3FFFFF;
		} else if(ActiveCartType == CART_EXTRAM_1M) {
			*memory = SATURN_MEM_CART_RAM;
			return addr & 0x27FFFF;
		}
	} else if(addr >= 0x04000000 && addr < 0x05000000) {
		if(ActiveCartType == CART_BACKUP_MEM && (addr & 1) && addr < 0x04FFFFFE) {
			uint32_t size;
			bool swizzled;
			SaturnGlue_GetMemory(SATURN_MEM_CART_RAM, &size, &swizzled);
			*memory = SATURN_MEM_CART_RAM;
			return (addr >> 1) & (size - 1);
		}
	} else if(addr >= 0x05A00000 && addr < 0x05A80000) {
		*memory = SATURN_MEM_SOUND_RAM;
		return addr & 0x7FFFF;
	} else if(addr >= 0x05C00000 && addr < 0x05C80000) {
		*memory = SATURN_MEM_VDP1_RAM;
		return addr & 0x7FFFF;
	} else if(addr >= 0x05C80000 && addr < 0x05D00000) {
		*memory = SATURN_MEM_VDP1_FRAME_BUFFER;
		return (addr & 0x3FFFF) | (VDP1_FBDrawWhichPtr == VDP1_FB[1] ? 0x40000 : 0);
	} else if(addr >= 0x05E00000 && addr < 0x05F00000) {
		*memory = SATURN_MEM_VDP2_RAM;
		return addr & 0x7FFFF;
	} else if(addr >= 0x05F00000 && addr < 0x05F80000) {
		*memory = SATURN_MEM_COLOR_RAM;
		return GetColorRamOffset(addr & 0xFFF);
	}
	return -1;
}

int64_t SaturnDebug_GetAddress(int memory, uint32_t offset)
{
	switch(memory) {
		case SATURN_MEM_WORK_RAM_HIGH: return 0x06000000 + offset;
		case SATURN_MEM_WORK_RAM_LOW: return 0x00200000 + offset;
		case SATURN_MEM_VDP1_RAM: return 0x05C00000 + offset;
		case SATURN_MEM_VDP2_RAM: return 0x05E00000 + offset;
		case SATURN_MEM_SOUND_RAM: return 0x05A00000 + offset;
		case SATURN_MEM_BACKUP_RAM: return 0x00180001 + offset * 2;
		case SATURN_MEM_BIOS: return offset;

		case SATURN_MEM_VDP1_FRAME_BUFFER:
			/* The other frame buffer is being shown: the processors can't see it */
			return ((offset & 0x40000) != 0) == (VDP1_FBDrawWhichPtr == VDP1_FB[1]) ? (int64_t)(0x05C80000 + (offset & 0x3FFFF)) : -1;

		case SATURN_MEM_COLOR_RAM:
			if(GetColorRamOffset(4) != 4) {
				/* Opposite of GetColorRamOffset */
				return 0x05F00000 + ((offset & 0x7FE) << 1) + ((offset >> 10) & 0x02) + (offset & 0x01);
			}
			return 0x05F00000 + offset;

		case SATURN_MEM_CART_RAM:
			if(ActiveCartType == CART_BACKUP_MEM) {
				return 0x04000001 + offset * 2;
			}
			return (ActiveCartType == CART_EXTRAM_4M || (offset & 0x180000) == 0) ? (int64_t)(0x02400000 + offset) : -1;
	}
	return -1;
}

/* The processors keep copies of the memory in their caches: they must see the new value, too */
static void UpdateCaches(int memory, uint32_t offset, uint8_t value)
{
	unsigned c;
	unsigned way;
	const uint32_t set = (offset >> 4) & 0x3F;
	for(c = 0; c < 2; c++) {
		for(way = 0; way < 4; way++) {
			const uint32_t tag = CPU[c].CacheTags[set][way];
			if(!(tag & 1)) {
				int cachedMemory;
				int32_t cachedOffset = SaturnDebug_GetOffset((tag & (0x7FFFF << 10)) | (offset & 0x3FF), &cachedMemory);
				if(cachedMemory == memory && cachedOffset == (int32_t)offset) {
					CPU[c].CacheData[set][way][NE32ASU8_IDX_ADJ(uint8_t, offset & 0x0F)] = value;
				}
			}
		}
	}
}

/* ---- Frozen memory ---- */

#define FREEZE_BLOCK_SIZE 64

typedef struct FrozenMemory
{
	/* In the same order as the memory (swizzled). Mask: $FF for each frozen byte. */
	uint8_t* Mask;
	uint8_t* Data;
	uint32_t Size;
	uint32_t Count;
} FrozenMemory;

static FrozenMemory frozenMemory[SATURN_MEM_COUNT];
static uint32_t frozenTotal; /* number of frozen bytes */

typedef struct FrozenBlock
{
	int Memory;
	uint32_t Offset;
} FrozenBlock;

/* The blocks with at least 1 frozen byte */
static FrozenBlock* frozenBlocks;
static uint32_t frozenBlockCount;
static uint32_t frozenBlockCapacity;

static void UpdateFrozenBlocks(void)
{
	int id;
	uint32_t i;
	uint32_t j;
	frozenBlockCount = 0;
	for(id = 0; id < SATURN_MEM_COUNT; id++) {
		const FrozenMemory* frozen = &frozenMemory[id];
		if(!frozen->Count) {
			continue;
		}
		for(i = 0; i < frozen->Size; i += FREEZE_BLOCK_SIZE) {
			uint64_t any = 0;
			for(j = 0; j < FREEZE_BLOCK_SIZE; j += 8) {
				uint64_t mask;
				memcpy(&mask, frozen->Mask + i + j, 8);
				any |= mask;
			}
			if(!any) {
				continue;
			}
			if(frozenBlockCount == frozenBlockCapacity) {
				uint32_t capacity = frozenBlockCapacity ? frozenBlockCapacity * 2 : 64;
				FrozenBlock* blocks = (FrozenBlock*)realloc(frozenBlocks, capacity * sizeof(FrozenBlock));
				if(!blocks) {
					return;
				}
				frozenBlocks = blocks;
				frozenBlockCapacity = capacity;
			}
			frozenBlocks[frozenBlockCount].Memory = id;
			frozenBlocks[frozenBlockCount].Offset = i;
			frozenBlockCount++;
		}
	}
}

/* The VDP2 has its own copy of its memories, used by the thread that draws the picture */
static void UpdateVdp2Copy(int memory, uint32_t rawOffset, const uint8_t* data)
{
	if(memory == SATURN_MEM_VDP2_RAM) {
		VDP2REND_Write16_DB(0x05E00000 + (rawOffset & ~1U), *(const uint16_t*)(data + (rawOffset & ~1U)));
	} else if(memory == SATURN_MEM_COLOR_RAM) {
		VDP2REND_Write16_DB((uint32_t)SaturnDebug_GetAddress(memory, rawOffset & ~1U), *(const uint16_t*)(data + (rawOffset & ~1U)));
	}
}

/* Other parts of the console than the processors (DMA, sound...) have written to the memory: the frozen bytes get their values back */
static NO_INLINE void RestoreFrozenMemory(void)
{
	uint32_t i;
	uint32_t j;
	int lastId = SATURN_MEM_NONE;
	uint8_t* memory = NULL;
	for(i = 0; i < frozenBlockCount; i++) {
		const int id = frozenBlocks[i].Memory;
		const uint32_t offset = frozenBlocks[i].Offset;
		if(id != lastId) {
			uint32_t size;
			bool swizzled;
			memory = SaturnGlue_GetMemory(id, &size, &swizzled);
			lastId = id;
		}
		for(j = offset; j < offset + FREEZE_BLOCK_SIZE; j += 8) {
			uint64_t mask;
			uint64_t data;
			uint64_t current;
			memcpy(&mask, frozenMemory[id].Mask + j, 8);
			memcpy(&data, frozenMemory[id].Data + j, 8);
			memcpy(&current, memory + j, 8);
			if((current ^ data) & mask) {
				current = (current & ~mask) | (data & mask);
				memcpy(memory + j, &current, 8);
				if(id == SATURN_MEM_VDP2_RAM || id == SATURN_MEM_COLOR_RAM) {
					uint32_t k;
					for(k = 0; k < 8; k += 2) {
						UpdateVdp2Copy(id, j + k, memory);
					}
				}
			}
		}
	}
}

/* Called after everything that can write to memory without the processors (see patches/mesen.patch) */
void SaturnDebug_AfterDma(void)
{
	if(MDFN_UNLIKELY(frozenTotal)) {
		RestoreFrozenMemory();
	}
}

/* Value that is really written by a processor */
static uint32_t FilterWrite(uint32_t addr, uint32_t value, unsigned size)
{
	int id;
	unsigned i;
	const int32_t offset = SaturnDebug_GetOffset(addr & ~(size - 1), &id);
	if(offset >= 0 && frozenMemory[id].Count) {
		const bool swizzled = id != SATURN_MEM_BACKUP_RAM && !(id == SATURN_MEM_CART_RAM && ActiveCartType == CART_BACKUP_MEM);
		if(!swizzled) {
			/* 8-bit memories on a 16-bit bus: only the lower byte is used */
			if(frozenMemory[id].Mask[offset]) {
				value = (value & ~0xFFU) | frozenMemory[id].Data[offset];
			}
			return value;
		}
		for(i = 0; i < size; i++) {
			const uint32_t raw = (offset + i) ^ 1;
			if(frozenMemory[id].Mask[raw]) {
				const unsigned shift = (size - 1 - i) * 8;
				value = (value & ~(0xFFU << shift)) | ((uint32_t)frozenMemory[id].Data[raw] << shift);
			}
		}
	}
	return value;
}

/* ---- The processors' accesses ---- */

static bool hookInstructions[SATURN_CPU_COUNT];
static bool hookAccesses;

/* An address that the console doesn't use */
#define CACHE_ADDRESS 0x05900000U

uint32_t SaturnDebug_ToDebuggerAddress(uint32_t addr)
{
	/* A program can run in the memory of the cache */
	return (addr >> 29) > 1 ? (CACHE_ADDRESS | (addr & 0xFFF)) : (addr & ADDRESS_MASK);
}

/* Value that the processor gets */
static NO_INLINE uint32_t ProcessRead(int cpu, uint32_t addr, uint32_t value, unsigned size)
{
	if((addr >> 29) <= 1) {
		return saturnGlueHost.ProcessRead(saturnGlueHost.Context, cpu, addr & ADDRESS_MASK & ~(size - 1), value, (uint8_t)size, false);
	}
	return value;
}

/* Value that is written */
static NO_INLINE uint32_t ProcessWrite(int cpu, uint32_t addr, uint32_t value, unsigned size)
{
	if(hookAccesses && (addr >> 29) <= 1) {
		value = saturnGlueHost.ProcessWrite(saturnGlueHost.Context, cpu, addr & ADDRESS_MASK & ~(size - 1), value, (uint8_t)size, false);
	}
	return frozenTotal ? FilterWrite(addr, value, size) : value;
}

/* The DMA of the SCU (cpu 0) and of the processors */
bool SaturnDebug_hookDma;
void SaturnDebug_ProcessDma(int cpu, uint32_t addr, uint32_t value, unsigned size, bool isWrite)
{
	if((addr >> 29) <= 1) {
		addr &= ADDRESS_MASK & ~(size - 1);
		if(isWrite) {
			saturnGlueHost.ProcessWrite(saturnGlueHost.Context, cpu, addr, value, (uint8_t)size, true);
		} else {
			saturnGlueHost.ProcessRead(saturnGlueHost.Context, cpu, addr, value, (uint8_t)size, true);
		}
	}
}

/* SH7095 has a table of functions for each kind of access, by the 3 upper bits of the address. While something needs it, the
 * functions below take their place, and call them. */
typedef struct AccessFunctions
{
	uint8_t (MDFN_FASTCALL *Read8[8])(uint32_t A);
	uint16_t (MDFN_FASTCALL *Read16[8])(uint32_t A);
	uint32_t (MDFN_FASTCALL *Read32[8])(uint32_t A);
	uint16_t (MDFN_FASTCALL *Read16I[8])(uint32_t A);
	uint32_t (MDFN_FASTCALL *Read32I[8])(uint32_t A);
	void (MDFN_FASTCALL *Write8[8])(uint32_t A, uint8_t);
	void (MDFN_FASTCALL *Write16[8])(uint32_t A, uint16_t);
	void (MDFN_FASTCALL *Write32[8])(uint32_t A, uint32_t);
} AccessFunctions;

static AccessFunctions access[2];
static bool hookWrites;

#define DEFINE_ACCESS_HOOKS(cpu) \
	static MDFN_FASTCALL uint8_t HookRead8_##cpu(uint32_t A) \
	{ \
		return (uint8_t)ProcessRead(cpu, A, access[cpu].Read8[A >> 29](A), 1); \
	} \
	static MDFN_FASTCALL uint16_t HookRead16_##cpu(uint32_t A) \
	{ \
		return (uint16_t)ProcessRead(cpu, A, access[cpu].Read16[A >> 29](A), 2); \
	} \
	static MDFN_FASTCALL uint32_t HookRead32_##cpu(uint32_t A) \
	{ \
		return ProcessRead(cpu, A, access[cpu].Read32[A >> 29](A), 4); \
	} \
	static MDFN_FASTCALL uint16_t HookRead16I_##cpu(uint32_t A) \
	{ \
		return (uint16_t)ProcessRead(cpu, A, access[cpu].Read16I[A >> 29](A), 2); \
	} \
	static MDFN_FASTCALL uint32_t HookRead32I_##cpu(uint32_t A) \
	{ \
		return ProcessRead(cpu, A, access[cpu].Read32I[A >> 29](A), 4); \
	} \
	static MDFN_FASTCALL void HookWrite8_##cpu(uint32_t A, uint8_t V) \
	{ \
		access[cpu].Write8[A >> 29](A, (uint8_t)ProcessWrite(cpu, A, V, 1)); \
	} \
	static MDFN_FASTCALL void HookWrite16_##cpu(uint32_t A, uint16_t V) \
	{ \
		access[cpu].Write16[A >> 29](A, (uint16_t)ProcessWrite(cpu, A, V, 2)); \
	} \
	static MDFN_FASTCALL void HookWrite32_##cpu(uint32_t A, uint32_t V) \
	{ \
		access[cpu].Write32[A >> 29](A, ProcessWrite(cpu, A, V, 4)); \
	}

DEFINE_ACCESS_HOOKS(0)
DEFINE_ACCESS_HOOKS(1)

/* The second processor doesn't use the table when the cache is emulated completely */
static INLINE uint32_t SaturnDebug_FilterSlaveRead(uint32_t A, uint32_t V, unsigned size)
{
	return MDFN_UNLIKELY(hookAccesses) ? ProcessRead(1, A, V, size) : V;
}

static INLINE uint32_t SaturnDebug_FilterSlaveWrite(uint32_t A, uint32_t V, unsigned size)
{
	return MDFN_UNLIKELY(hookWrites) ? ProcessWrite(1, A, V, size) : V;
}

/* Called each time that the functions of the regions "first" to "last" were chosen again */
static void SaturnDebug_HookAccesses(SH7095* z, unsigned first, unsigned last)
{
	unsigned i;
	const unsigned cpu = z == &CPU[1];
	if(MDFN_LIKELY(!hookWrites)) {
		return;
	}

	if(hookAccesses) {
		/* The functions with a hook are used for the data that is in the cache, too */
		z->MemReadInlineHit = 0;
		for(i = first; i <= last; i++) {
			access[cpu].Read8[i] = z->MRFP8[i];
			access[cpu].Read16[i] = z->MRFP16[i];
			access[cpu].Read32[i] = z->MRFP32[i];
			access[cpu].Read16I[i] = z->MRFP16_I[i];
			access[cpu].Read32I[i] = z->MRFP32_I[i];
			z->MRFP8[i] = cpu ? HookRead8_1 : HookRead8_0;
			z->MRFP16[i] = cpu ? HookRead16_1 : HookRead16_0;
			z->MRFP32[i] = cpu ? HookRead32_1 : HookRead32_0;
			z->MRFP16_I[i] = cpu ? HookRead16I_1 : HookRead16I_0;
			z->MRFP32_I[i] = cpu ? HookRead32I_1 : HookRead32I_0;
		}
	}

	for(i = first; i <= last; i++) {
		access[cpu].Write8[i] = z->MWFP8[i];
		access[cpu].Write16[i] = z->MWFP16[i];
		access[cpu].Write32[i] = z->MWFP32[i];
		z->MWFP8[i] = cpu ? HookWrite8_1 : HookWrite8_0;
		z->MWFP16[i] = cpu ? HookWrite16_1 : HookWrite16_0;
		z->MWFP32[i] = cpu ? HookWrite32_1 : HookWrite32_0;
	}
}

static void UpdateHooks(void)
{
	unsigned c;
	hookWrites = frozenTotal != 0 || hookAccesses;
	for(c = 0; c < 2; c++) {
		if(CPU[c].cpu_name) {
			/* These call SaturnDebug_HookAccesses */
			SH7095_RecalcMRWFP_0(&CPU[c]);
			SH7095_RecalcMRWFP_1_7(&CPU[c]);
		}
	}
}

void SaturnDebug_SetFrozen(int memory, uint32_t offset, uint32_t count, bool isFrozen)
{
	uint32_t i;
	uint32_t size;
	bool swizzled;
	FrozenMemory* frozen = &frozenMemory[memory];
	const uint8_t* data = SaturnGlue_GetMemory(memory, &size, &swizzled);
	if(!data || offset >= size || memory == SATURN_MEM_BIOS || memory == SATURN_MEM_VDP1_FRAME_BUFFER) {
		return;
	}
	if(count > size - offset) {
		count = size - offset;
	}

	if(frozen->Size != size) {
		/* First use, or another cartridge */
		frozenTotal -= frozen->Count;
		free(frozen->Mask);
		free(frozen->Data);
		memset(frozen, 0, sizeof(*frozen));
		if(isFrozen) {
			frozen->Mask = (uint8_t*)calloc(size, 1);
			frozen->Data = (uint8_t*)calloc(size, 1);
			if(frozen->Mask && frozen->Data) {
				frozen->Size = size;
			}
		}
	}

	if(frozen->Size) {
		for(i = offset; i < offset + count; i++) {
			const uint32_t raw = swizzled ? i ^ 1 : i;
			if((frozen->Mask[raw] != 0) != isFrozen) {
				frozen->Mask[raw] = isFrozen ? 0xFF : 0;
				frozen->Data[raw] = data[raw];
				frozen->Count += isFrozen ? 1 : -1;
				frozenTotal += isFrozen ? 1 : -1;
			}
		}
	}

	UpdateFrozenBlocks();
	if(hookWrites != (frozenTotal != 0 || hookAccesses)) {
		UpdateHooks();
	}
}

void SaturnDebug_GetFrozen(int memory, uint32_t offset, uint32_t count, bool* out)
{
	uint32_t i;
	uint32_t size;
	bool swizzled;
	const FrozenMemory* frozen = &frozenMemory[memory];
	SaturnGlue_GetMemory(memory, &size, &swizzled);
	for(i = 0; i < count; i++) {
		const uint32_t raw = swizzled ? (offset + i) ^ 1 : offset + i;
		out[i] = frozen->Count && raw < frozen->Size && frozen->Mask[raw];
	}
}

/* The memory was replaced (save state): the frozen bytes keep their new values */
void SaturnDebug_RefreshFrozen(void)
{
	int id;
	uint32_t size;
	bool swizzled;
	if(frozenTotal) {
		for(id = 0; id < SATURN_MEM_COUNT; id++) {
			if(frozenMemory[id].Count) {
				const uint8_t* data = SaturnGlue_GetMemory(id, &size, &swizzled);
				if(data && size == frozenMemory[id].Size) {
					memcpy(frozenMemory[id].Data, data, size);
				}
			}
		}
	}
}

static void ClearFrozen(void)
{
	int id;
	for(id = 0; id < SATURN_MEM_COUNT; id++) {
		free(frozenMemory[id].Mask);
		free(frozenMemory[id].Data);
		memset(&frozenMemory[id], 0, sizeof(frozenMemory[id]));
	}
	frozenTotal = 0;
	frozenBlockCount = 0;
}

static void UpdatePipelines(int memory, uint32_t offset);

uint8_t SaturnDebug_Read(int memory, uint32_t offset)
{
	uint32_t size;
	bool swizzled;
	const uint8_t* data = SaturnGlue_GetMemory(memory, &size, &swizzled);
	return data && offset < size ? data[swizzled ? offset ^ 1 : offset] : 0;
}

void SaturnDebug_Write(int memory, uint32_t offset, uint8_t value)
{
	uint32_t size;
	bool swizzled;
	uint8_t* data = SaturnGlue_GetMemory(memory, &size, &swizzled);
	if(data && offset < size) {
		const uint32_t raw = swizzled ? offset ^ 1 : offset;
		data[raw] = value;
		if(frozenMemory[memory].Count && raw < frozenMemory[memory].Size) {
			frozenMemory[memory].Data[raw] = value;
		}
		UpdateVdp2Copy(memory, raw, data);
		UpdateCaches(memory, offset, value);
		UpdatePipelines(memory, offset);
		if(memory == SATURN_MEM_BACKUP_RAM) {
			BackupRAM_Dirty = true;
		} else if(memory == SATURN_MEM_CART_RAM && !swizzled) {
			CartNV_Dirty = true;
		}
	}
}

/* ---- The debugger ---- */

typedef struct Sh2Trace
{
	uint32_t LastAddress;
	uint32_t DelaySlotAddress; /* Address after the last instruction: the one of its delay slot */
	bool IsDelaySlotKnown;
	bool IsSleeping; /* In a SLEEP instruction that the debugger already knows */
	bool HasException; /* The processor was interrupted before the instruction at ReturnAddress */
	uint32_t ReturnAddress;
	bool IsProcessed; /* After loading a state: the debugger already knows the next instruction */
} Sh2Trace;

static Sh2Trace trace[2];

static struct EmulateSpecStruct* frameSpec;
static bool isFrameAborted; /* A state was loaded while the frame was running */
static int stopPosition; /* Where the debugger is stopped (SATURN_POSITION_*), 0: where no state can be saved */
static SaturnGluePosition startPosition; /* Of the state that was loaded before the frame */
static int64_t frameCycles; /* Since the start of the frame, already removed from the processors' own clocks */
static uint64_t totalCycles; /* Before this frame */

/* Address of the next instruction, or of the current one while the debugger is stopped before it */
static uint32_t GetNextAddress(const SH7095* z)
{
	const unsigned op = z->Pipe_ID >> 24;
	if((op & 0x80) && (op & 0x7F) < 0x7E) {
		/* Delay slot: the program counter is already at the target of the jump */
		const Sh2Trace* t = &trace[z == &CPU[1]];
		return t->IsDelaySlotKnown ? t->DelaySlotAddress : z->PC - 2;
	}
	return z->PC - 4;
}

static uint16_t FetchInstruction(SH7095* z, uint32_t addr)
{
	if((int32_t)addr < 0) {
		return SH7095_Cache_ReadDataArray_u16(z, addr);
	}
	return *(uint16_t*)(SH7095_FastMap[addr >> SH7095_EXT_MAP_GRAN_BITS] + addr);
}

/* The next instruction was already read by the processor when the debugger stops: it must see a value that was just changed */
static void UpdatePipelines(int memory, uint32_t offset)
{
	unsigned c;
	for(c = 0; c < 2; c++) {
		SH7095* z = &CPU[c];
		const uint32_t next = GetNextAddress(z);
		const uint32_t fetched = z->PC - 2;
		int target;
		if(!z->cpu_name || z->resume_id) {
			continue;
		}
		if(SaturnDebug_GetOffset(next, &target) == (int32_t)(offset & ~1U) && target == memory && ((z->Pipe_ID >> 24) & 0x7F) < 0x7E) {
			const uint16_t instruction = FetchInstruction(z, next);
			z->Pipe_ID = instruction | ((InstrDecodeTab_Lookup(instruction) | ((z->Pipe_ID >> 24) & 0x80)) << 24);
		}
		if(SaturnDebug_GetOffset(fetched & ~3U, &target) == (int32_t)(offset & ~3U) && target == memory) {
			z->Pipe_IF = FetchInstruction(z, fetched);
			z->IBuffer = ((uint32_t)FetchInstruction(z, fetched & ~3U) << 16) | FetchInstruction(z, fetched | 2);
		}
	}
}

static NO_INLINE bool SaturnDebug_ProcessStep(SH7095* z, unsigned cpu)
{
	Sh2Trace* t = &trace[cpu];
	const unsigned op = z->Pipe_ID >> 24;
	uint32_t addr;

	if(!hookInstructions[cpu]) {
		t->IsDelaySlotKnown = false;
		return false;
	}

	if((op & 0x7F) >= 0x7E) {
		/* Not an instruction: interrupt, or the processor waits */
		if(op == 0xFF && !t->HasException) {
			const uint32_t resets = ((1U << SH7095_PEX_POWERON) | (1U << SH7095_PEX_RESET)) << SH7095_EPENDING_PEXBITS_SHIFT;
			t->HasException = (z->Pipe_ID & resets) == 0;
			t->ReturnAddress = z->PC - 4;
		}
		return false;
	}

	if(op & 0x80) {
		/* The debugger didn't see the jump: it started in the middle */
		if(!t->IsDelaySlotKnown) {
			return false;
		}
		addr = t->DelaySlotAddress;
	} else {
		addr = z->PC - 4;
		t->DelaySlotAddress = addr + 2;
		t->IsDelaySlotKnown = true;
	}

	if((uint16_t)z->Pipe_ID == 0x001B) {
		/* SLEEP runs until there is an interrupt */
		if(t->IsSleeping && t->LastAddress == addr) {
			return false;
		}
		t->IsSleeping = true;
	} else {
		t->IsSleeping = false;
	}
	t->LastAddress = addr;

	if(t->IsProcessed) {
		t->IsProcessed = false;
		t->HasException = false;
		return false;
	}

	if(t->HasException) {
		t->HasException = false;
		if(addr != t->ReturnAddress) {
			saturnGlueHost.ProcessInterrupt(saturnGlueHost.Context, cpu, SaturnDebug_ToDebuggerAddress(t->ReturnAddress), SaturnDebug_ToDebuggerAddress(addr));
		}
	}

	stopPosition = cpu == 0 ? SATURN_POSITION_MAIN_INSTRUCTION : (NeedEmuICache ? 0 : SATURN_POSITION_SECOND_INSTRUCTION);
	saturnGlueHost.ProcessInstruction(saturnGlueHost.Context, cpu, SaturnDebug_ToDebuggerAddress(addr), (uint16_t)z->Pipe_ID);
	stopPosition = 0;
	return isFrameAborted;
}

static bool SaturnDebug_HasStepHooks(void)
{
	return hookInstructions[0];
}

/* Same as RunLoop_ICache and RunLoop_NoICache, with the debugger. Returns -1 when a state was loaded. */
static int32_t SaturnDebug_RunLoop(void)
{
	sscpu_timestamp_t eff_ts = 0;
	bool skipMain = startPosition.Type == SATURN_POSITION_SECOND_INSTRUCTION;
	do {
		SMPC_ProcessSlaveOffOn();
		Running = true;
		ForceEventUpdates(eff_ts);
		do {
			do {
				if(NeedEmuICache) {
					SaturnDebug_Step_w0_C1(&CPU[0]);
					if(isFrameAborted) {
						return -1;
					}
					SH7095_DMA_BusTimingKludge(&CPU[0]);
					SH7095_RunSlaveUntil(&CPU[1], CPU[0].timestamp);
				} else {
					if(!skipMain) {
						SaturnDebug_Step_w0_C0(&CPU[0]);
						if(isFrameAborted) {
							return -1;
						}
						SH7095_DMA_BusTimingKludge(&CPU[0]);
					}
					skipMain = false;
					while(CPU[0].timestamp > CPU[1].timestamp) {
						SaturnDebug_Step_w1_C0(&CPU[1]);
						if(isFrameAborted) {
							return -1;
						}
					}
				}

				eff_ts = CPU[0].timestamp;
				if(SH7095_mem_timestamp > eff_ts) {
					eff_ts = SH7095_mem_timestamp;
				} else {
					SH7095_mem_timestamp = eff_ts;
				}
			} while(eff_ts < SS_EventCheckTS);
		} while(SS_EventCheck(eff_ts));
	} while(Running != 0);
	return eff_ts;
}

void SaturnDebug_BeginFrame(void)
{
	isFrameAborted = false;
	stopPosition = 0;
	frameCycles = 0;
}

static void SaturnDebug_StartFrame(struct EmulateSpecStruct* spec, bool clock28m)
{
	unsigned c;
	const uint32_t line = VDP2_GetLineCounter();
	for(c = 0; c < 2; c++) {
		if(!hookInstructions[c]) {
			/* The debugger won't see the jumps */
			trace[c].IsDelaySlotKnown = false;
		}
	}
	frameSpec = spec;
	VDP2_StartFrame(spec, clock28m);
	if(startPosition.Type != SATURN_POSITION_FRAME_END) {
		/* The rest of a frame */
		VDP2_SetLineCounter(line);
		if(spec->InterlaceOn) {
			spec->InterlaceField = startPosition.InterlaceField;
		}
	}
}

bool SaturnDebug_EndFrame(int64_t masterCycles, int64_t* clocks)
{
	frameSpec = NULL;
	if(isFrameAborted) {
		return false;
	}
	startPosition.Type = SATURN_POSITION_FRAME_END;
	*clocks = masterCycles + frameCycles * cur_clock_div;
	totalCycles += *clocks / cur_clock_div;
	frameCycles = 0;
	return true;
}

/* The state of the console can only be saved when all its parts are at the same time, and this time must be 0: this is what is
 * done at the end of a frame (see Emulate) */
static void RebaseFrame(void)
{
	const sscpu_timestamp_t now = CPU[0].timestamp > SH7095_mem_timestamp ? CPU[0].timestamp : SH7095_mem_timestamp;
	struct EmulateSpecStruct spec = *frameSpec;
	spec.skip = true;

	ForceEventUpdates(now);
	SMPC_EndFrame(&spec, now);
	RebaseTS(now);
	CDB_ResetTS();
	SOUND_AdjustTS(-now);
	VDP1_AdjustTS(-now);
	VDP2_AdjustTS(-now);
	SMPC_ResetTS();
	SCU_AdjustTS(-now);
	CART_AdjustTS(-now);
	UpdateInputLastBigTS -= (int64_t)now * cur_clock_div * 1000 * 1000;
	SH7095_mem_timestamp -= now;
	SH7095_AdjustTS(&CPU[0], -now);
	SH7095_AdjustTS(&CPU[1], -now);
	frameCycles += now;

	if(Running <= 0) {
		/* The end of the frame was just reached */
		next_event_ts = 0;
		SS_EventCheckTS = 0;
	}
}

bool SaturnDebug_BeforeSaveState(SaturnGluePosition* position)
{
	unsigned c;
	memset(position, 0, sizeof(*position));
	if(frameSpec) {
		if(!stopPosition) {
			return false;
		}
		RebaseFrame();
		position->Type = stopPosition;
		position->InterlaceField = frameSpec->InterlaceField;
		position->FrameClocks = (uint64_t)frameCycles * cur_clock_div;
	}
	for(c = 0; c < 2; c++) {
		position->IsDelaySlotKnown[c] = trace[c].IsDelaySlotKnown;
		position->DelaySlotAddress[c] = trace[c].DelaySlotAddress;
	}
	position->Cycles = SaturnDebug_GetCycles(SATURN_CPU_MAIN);
	position->SoundCycles = SaturnDebug_GetCycles(SATURN_CPU_SOUND);
	return true;
}

bool SaturnDebug_BeforeLoadState(void)
{
	if(frameSpec) {
		if(!stopPosition) {
			return false;
		}
		/* Some of the clocks aren't in the states: they are always 0 when a state is loaded */
		RebaseFrame();
	}
	return true;
}

void SaturnDebug_AfterLoadState(const SaturnGluePosition* position)
{
	unsigned c;
	if(frameSpec) {
		isFrameAborted = true;
	}

	startPosition = *position;
	if(startPosition.Type >= SATURN_POSITION_COUNT) {
		startPosition.Type = SATURN_POSITION_FRAME_END;
	}
	memset(trace, 0, sizeof(trace));
	for(c = 0; c < 2; c++) {
		trace[c].IsDelaySlotKnown = position->IsDelaySlotKnown[c] != 0;
		trace[c].DelaySlotAddress = position->DelaySlotAddress[c];
	}
	trace[0].IsProcessed = startPosition.Type == SATURN_POSITION_MAIN_INSTRUCTION;
	trace[1].IsProcessed = startPosition.Type == SATURN_POSITION_SECOND_INSTRUCTION;

	/* The processors' clocks aren't always exactly 0 in a state */
	frameCycles = 0;
	totalCycles = position->Cycles - CPU[0].timestamp;
	SaturnDebug_m68kCycles = position->SoundCycles - SOUND_GetCPU()->timestamp;
}

/* ---- The 68000 ---- */

bool SaturnDebug_hookM68k;

void SaturnDebug_ProcessM68kInstruction(uint32_t pc)
{
	const uint16_t* ram = (const uint16_t*)GetMappedMemory(0x05A00000);
	saturnGlueHost.ProcessInstruction(saturnGlueHost.Context, SATURN_CPU_SOUND, pc, pc < 0x80000 ? ram[pc >> 1] : 0);
}

void SaturnDebug_ProcessM68kInterrupt(uint32_t returnAddress, uint32_t address)
{
	saturnGlueHost.ProcessInterrupt(saturnGlueHost.Context, SATURN_CPU_SOUND, returnAddress, address);
}

/* The functions of sound.c, while the ones below take their place */
static uint8_t (MDFN_FASTCALL *soundRead8)(uint32_t A);
static uint16_t (MDFN_FASTCALL *soundRead16)(uint32_t A);
static void (MDFN_FASTCALL *soundWrite8)(uint32_t A, uint8_t V);
static void (MDFN_FASTCALL *soundWrite16)(uint32_t A, uint16_t V);
static void (MDFN_FASTCALL *soundReadWrite)(uint32_t A, uint8_t (MDFN_FASTCALL *cb)(M68K*, uint8_t));

static MDFN_FASTCALL uint8_t HookSoundRead8(uint32_t A)
{
	return (uint8_t)saturnGlueHost.ProcessRead(saturnGlueHost.Context, SATURN_CPU_SOUND, A, soundRead8(A), 1, false);
}

static MDFN_FASTCALL uint16_t HookSoundRead16(uint32_t A)
{
	return (uint16_t)saturnGlueHost.ProcessRead(saturnGlueHost.Context, SATURN_CPU_SOUND, A, soundRead16(A), 2, false);
}

static MDFN_FASTCALL void HookSoundWrite8(uint32_t A, uint8_t V)
{
	soundWrite8(A, (uint8_t)saturnGlueHost.ProcessWrite(saturnGlueHost.Context, SATURN_CPU_SOUND, A, V, 1, false));
}

static MDFN_FASTCALL void HookSoundWrite16(uint32_t A, uint16_t V)
{
	soundWrite16(A, (uint16_t)saturnGlueHost.ProcessWrite(saturnGlueHost.Context, SATURN_CPU_SOUND, A, V, 2, false));
}

/* TAS reads and writes the same byte */
static uint8_t (MDFN_FASTCALL *readWriteCallback)(M68K*, uint8_t);
static uint32_t readWriteAddress;

static MDFN_FASTCALL uint8_t HookReadWriteCallback(M68K* z, uint8_t value)
{
	value = (uint8_t)saturnGlueHost.ProcessRead(saturnGlueHost.Context, SATURN_CPU_SOUND, readWriteAddress, value, 1, false);
	value = readWriteCallback(z, value);
	return (uint8_t)saturnGlueHost.ProcessWrite(saturnGlueHost.Context, SATURN_CPU_SOUND, readWriteAddress, value, 1, false);
}

static MDFN_FASTCALL void HookSoundReadWrite(uint32_t A, uint8_t (MDFN_FASTCALL *cb)(M68K*, uint8_t))
{
	readWriteAddress = A;
	readWriteCallback = cb;
	soundReadWrite(A, HookReadWriteCallback);
}

static void UpdateSoundHooks(void)
{
	M68K* z = SOUND_GetCPU();
	if(hookAccesses && z->BusRead8 != HookSoundRead8) {
		soundRead8 = z->BusRead8;
		soundRead16 = z->BusRead16;
		soundWrite8 = z->BusWrite8;
		soundWrite16 = z->BusWrite16;
		soundReadWrite = z->BusRMW;
		z->BusRead8 = HookSoundRead8;
		z->BusRead16 = HookSoundRead16;
		z->BusWrite8 = HookSoundWrite8;
		z->BusWrite16 = HookSoundWrite16;
		z->BusRMW = HookSoundReadWrite;
	} else if(!hookAccesses && z->BusRead8 == HookSoundRead8) {
		z->BusRead8 = soundRead8;
		z->BusRead16 = soundRead16;
		z->BusWrite8 = soundWrite8;
		z->BusWrite16 = soundWrite16;
		z->BusRMW = soundReadWrite;
	}
}

void SaturnDebug_SetHooks(bool mainInstructions, bool secondInstructions, bool soundInstructions, bool accesses)
{
	hookInstructions[SATURN_CPU_MAIN] = mainInstructions || secondInstructions || soundInstructions;
	hookInstructions[SATURN_CPU_SECOND] = secondInstructions;
	hookInstructions[SATURN_CPU_SOUND] = soundInstructions;
	SaturnDebug_hookSlaveSteps = secondInstructions;
	SaturnDebug_hookM68k = soundInstructions;
	if(hookAccesses != accesses) {
		hookAccesses = accesses;
		SaturnDebug_hookDma = accesses;
		UpdateHooks();
		UpdateSoundHooks();
	}
}

void SaturnDebug_Clear(void)
{
	ClearFrozen();
	SaturnDebug_SetHooks(false, false, false, false);
	UpdateHooks();
	memset(trace, 0, sizeof(trace));
	memset(&startPosition, 0, sizeof(startPosition));
	totalCycles = 0;
	SaturnDebug_m68kCycles = 0;
}

/* ---- Registers ---- */

void SaturnDebug_GetSh2(int cpu, SaturnGlueSh2* state)
{
	const SH7095* z = &CPU[cpu];
	memcpy(state->R, z->R, sizeof(state->R));
	state->PC = SaturnDebug_ToDebuggerAddress(GetNextAddress(z));
	state->PR = z->PR;
	state->GBR = z->GBR;
	state->VBR = z->VBR;
	state->MACH = z->MACH;
	state->MACL = z->MACL;
	state->SR = z->SR;
	state->OpCode = (uint16_t)z->Pipe_ID;
	state->IsSleeping = (uint16_t)z->Pipe_ID == 0x001B && ((z->Pipe_ID >> 24) & 0x7F) < 0x7E;
	state->IsOff = z->timestamp == SS_EVENT_DISABLED_TS;
}

void SaturnDebug_SetSh2(int cpu, const SaturnGlueSh2* state)
{
	SH7095* z = &CPU[cpu];
	memcpy(z->R, state->R, sizeof(state->R));
	z->PR = state->PR;
	z->GBR = state->GBR;
	z->VBR = state->VBR;
	z->MACH = state->MACH;
	z->MACL = state->MACL;
	z->SR = state->SR & 0x3F3;
	SH7095_RecalcPendingIntPEX(z);
}

void SaturnDebug_GetM68k(SaturnGlueM68k* state)
{
	M68K* z = SOUND_GetCPU();
	memcpy(state->D, z->D, sizeof(state->D));
	memcpy(state->A, z->A, sizeof(state->A));
	state->SR = GetSR(z);
	state->Usp = (state->SR & 0x2000) ? z->SP_Inactive : z->A[7];
	state->Ssp = (state->SR & 0x2000) ? z->A[7] : z->SP_Inactive;
	state->PC = z->PC;
	state->IrqLevel = z->IPL;
	state->IsStopped = (z->XPending & XPENDING_MASK_STOPPED) != 0;
	state->IsHalted = (z->XPending & (XPENDING_MASK_ERRORHALTED | XPENDING_MASK_DTACKHALTED | XPENDING_MASK_EXTHALTED)) != 0;
}

void SaturnDebug_SetM68k(const SaturnGlueM68k* state)
{
	M68K* z = SOUND_GetCPU();
	memcpy(z->D, state->D, sizeof(state->D));
	memcpy(z->A, state->A, sizeof(state->A));
	if((GetSR(z) & 0x2000) == (state->SR & 0x2000)) {
		z->SP_Inactive = (state->SR & 0x2000) ? state->Usp : state->Ssp;
	}
	SetSR(z, state->SR);
}

void SaturnDebug_SetProgramCounter(int cpu, uint32_t addr)
{
	if(cpu == SATURN_CPU_SOUND) {
		SOUND_GetCPU()->PC = addr & ~1U;
	} else {
		SH7095* z = &CPU[cpu];
		const uint32_t current = GetNextAddress(z);
		uint16_t instruction;
		addr &= ADDRESS_MASK & ~1U;
		if((addr & ~0xFFFU) == CACHE_ADDRESS) {
			addr = 0xC0000000U | (addr & 0xFFF);
		} else if((current >> 29) == 1) {
			/* The program doesn't use the cache */
			addr |= 0x20000000U;
		}

		instruction = FetchInstruction(z, addr);
		z->PC = addr + 4;
		z->Pipe_ID = instruction | (InstrDecodeTab_Lookup(instruction) << 24) | z->EPending;
		z->Pipe_IF = FetchInstruction(z, addr + 2);
		z->IBuffer = ((uint32_t)FetchInstruction(z, (addr + 2) & ~3U) << 16) | FetchInstruction(z, addr | 2);
		trace[cpu].HasException = false;
		trace[cpu].DelaySlotAddress = addr + 2;
		trace[cpu].IsDelaySlotKnown = true;
	}
}

bool SaturnDebug_IsFrameAborted(void)
{
	return isFrameAborted;
}

/* ---- Time ---- */

int64_t SaturnDebug_GetFrameClocks(int cpu)
{
	if(CPU[cpu].timestamp == SS_EVENT_DISABLED_TS) {
		cpu = 0;
	}
	/* Between two frames, too: the processors don't stop exactly at the end of the frame */
	return (frameCycles + CPU[cpu].timestamp) * cur_clock_div;
}

bool SaturnDebug_HasInstructionCache(void)
{
	return NeedEmuICache;
}

uint64_t SaturnDebug_GetCycles(int cpu)
{
	if(cpu == SATURN_CPU_SOUND) {
		return SaturnDebug_m68kCycles + SOUND_GetCPU()->timestamp;
	}
	if(cpu == SATURN_CPU_SECOND && CPU[1].timestamp == SS_EVENT_DISABLED_TS) {
		cpu = SATURN_CPU_MAIN;
	}
	return totalCycles + frameCycles + CPU[cpu].timestamp;
}

void SaturnDebug_GetScreenPosition(int* line, int* dot)
{
	VDP2_GetPosition(line, dot);
}
