//Tile maps, sprites and palettes of both engines
#include "nds.h"

static void Init(u32 registers, u32 background, u32 sprites, u32 palette, u32 oam)
{
	R32(registers) = registers == 0x04000000 ? 0x00011110 : 0x00011110; //Mode 0, BG0 and sprites, 1D mapping
	R16(registers + 0x08) = 0x0100; //BG0: tiles at 0, map at $800
	for(int i = 0; i < 16; i++) {
		R16(palette + i * 2) = i * 0x0842;
		R16(palette + 0x200 + i * 2) = (31 - i) | (i << 6) | (i << 10);
	}

	//Tile 1: a frame, tile 2: diagonal lines
	for(int i = 0; i < 8; i++) {
		R32(background + i * 4) = 0;
		R32(background + 0x20 + i * 4) = i == 0 || i == 7 ? 0x55555555 : 0x50000005;
		R32(background + 0x40 + i * 4) = 0x0000000C << (i * 4);
	}
	for(int i = 0; i < 32 * 24; i++) {
		R16(background + 0x800 + i * 2) = ((i ^ (i >> 5)) & 1) + 1;
	}

	//Sprites of 16x16 pixels
	for(int i = 0; i < 0x20; i++) {
		R32(sprites + i * 4) = 0x11111111 * ((i % 8) + 1);
	}
	for(int i = 0; i < 128; i++) {
		R16(oam + i * 8) = i < 32 ? 0 : 0x0200;
		R16(oam + i * 8 + 2) = 0x4000;
		R16(oam + i * 8 + 4) = 0;
	}
}

int main(void)
{
	R16(0x04000304) = 0x820F;
	R8(0x04000240) = 0x81; //A: main background
	R8(0x04000241) = 0x82; //B: main sprites
	R8(0x04000242) = 0x84; //C: background of the other engine
	R8(0x04000243) = 0x84; //D: sprites of the other engine
	Init(0x04000000, 0x06000000, 0x06400000, 0x05000000, 0x07000000);
	Init(0x04001000, 0x06200000, 0x06600000, 0x05000400, 0x07000400);

	EACH_FRAME
	{
		WAIT_FRAME;
		u32 frame = ++RESULT9[0];
		R16(0x04000010) = frame;
		R16(0x04001012) = frame;
		for(int i = 0; i < 32; i++) {
			int x = (i * 37 + frame * (1 + i % 3)) & 0xFF;
			int y = (i * 23 + frame * (1 + i % 2)) % 176;
			R16(0x07000000 + i * 8) = y;
			R16(0x07000002 + i * 8) = 0x4000 | x;
			R16(0x07000400 + i * 8) = 175 - y;
			R16(0x07000402 + i * 8) = 0x4000 | x;
		}
	}
}
