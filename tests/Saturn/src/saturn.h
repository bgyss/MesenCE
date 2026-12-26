/* What the test programs use of the Saturn. Sources: Sega's "Saturn Overview", "VDP1/VDP2/SCU/SMPC/SCSP User's Manual". */
#pragma once

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed char s8;
typedef signed short s16;
typedef signed int s32;

#define REG8(addr) (*(volatile u8*)(addr))
#define REG16(addr) (*(volatile u16*)(addr))
#define REG32(addr) (*(volatile u32*)(addr))

/* +$20000000: without the cache */
#define UNCACHED 0x20000000
#define WORK_RAM_LOW 0x00200000
#define WORK_RAM_HIGH 0x06000000
#define BACKUP_RAM 0x20180000
#define CART_CS0 0x22400000
#define CART_CS1 0x24000000
#define SOUND_RAM 0x25A00000
#define SCSP 0x25B00000
#define VDP1_RAM 0x25C00000
#define VDP1_REG 0x25D00000
#define VDP2_RAM 0x25E00000
#define COLOR_RAM 0x25F00000
#define VDP2_REG 0x25F80000
#define SCU 0x25FE0000

/* Results of the programs, read by saturn-check */
#define RESULT(i) REG32(0x26010000 + (i) * 4)

#define SMPC_IREG(i) REG8(0x20100001 + (i) * 2)
#define SMPC_COMREG REG8(0x2010001F)
#define SMPC_OREG(i) REG8(0x20100021 + (i) * 2)
#define SMPC_SR REG8(0x20100061)
#define SMPC_SF REG8(0x20100063)
#define SMPC_PDR(port) REG8(0x20100075 + (port) * 2)
#define SMPC_DDR(port) REG8(0x20100079 + (port) * 2)
#define SMPC_IOSEL REG8(0x2010007D)
#define SMPC_EXLE REG8(0x2010007F)

#define VDP2(offset) REG16(VDP2_REG + (offset))
#define VDP1(offset) REG16(VDP1_REG + (offset))

#define RGB(r, g, b) ((u16)(0x8000 | (r) | ((g) << 5) | ((b) << 10)))

static inline void smpc_command(u8 command)
{
	while(SMPC_SF & 1) {
	}
	SMPC_SF = 1;
	SMPC_COMREG = command;
	while(SMPC_SF & 1) {
	}
}

static inline void fill16(u32 addr, u16 value, u32 count)
{
	u32 i;
	for(i = 0; i < count; i++) {
		REG16(addr + i * 2) = value;
	}
}

static inline int in_vblank(void)
{ return VDP2(0x04) & 0x08; }

static inline void wait_vblank(void)
{
	while(in_vblank()) {
	}
	while(!in_vblank()) {
	}
}
