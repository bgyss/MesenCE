//Changes each byte of a block in every frame, with all the types of writes
#include "nds.h"

static void ChangeBlock(u32 base, u32 frame, int useDma)
{
	u32 value = (frame & 0xFF) * 0x01010101;
	static u32 source[4];
	for(int i = 0; i < 4; i++) {
		source[i] = value;
	}

	R32(base) = value;
	R16(base + 0x04) = value;
	R16(base + 0x06) = value;
	for(int i = 0; i < 4; i++) {
		R8(base + 0x08 + i) = value;
	}
	asm volatile("mov r4, %1\n mov r5, %1\n mov r6, %1\n mov r7, %1\n mov r3, %0\n stmia r3!, {r4-r7}" ::"r"(base + 0x10), "r"(value) : "r3", "r4", "r5", "r6", "r7", "memory");
	u32 previous;
	asm volatile("swp %0, %1, [%2]" : "=&r"(previous) : "r"(value), "r"(base + 0x20) : "memory");
	for(int i = 0; i < 4; i++) {
		asm volatile("swpb %0, %1, [%2]" : "=&r"(previous) : "r"(value), "r"(base + 0x24 + i) : "memory");
	}
#ifdef ARM9
	asm volatile("mov r4, %1\n mov r5, %1\n strd r4, [%0]" ::"r"(base + 0x28), "r"(value) : "r4", "r5", "memory");
#else
	R32(base + 0x28) = value;
	R32(base + 0x2C) = value;
#endif
	if(useDma) {
		R32(0x040000D4) = (u32)source;
		R32(0x040000D8) = base + 0x30;
		R32(0x040000DC) = 0x84000004; //4 words
		while(R32(0x040000DC) & 0x80000000);
		R32(0x040000D4) = (u32)source;
		R32(0x040000D8) = base + 0x40;
		R32(0x040000DC) = 0x80000008; //8 half-words
		while(R32(0x040000DC) & 0x80000000);
	} else {
		for(int i = 0; i < 8; i++) {
			R32(base + 0x30 + i * 4) = value;
		}
	}
}
