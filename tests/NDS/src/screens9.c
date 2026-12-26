//Two bitmap screens with numbers: buttons, touch screen, microphone, DMA and TCMs
#include "nds.h"

#define TOP ((vu16*)0x06000000)
#define BOTTOM ((vu16*)0x06200000)

static const u8 font[16][5] = {
	{ 7, 5, 5, 5, 7 },
	{ 2, 6, 2, 2, 7 },
	{ 7, 1, 7, 4, 7 },
	{ 7, 1, 3, 1, 7 },
	{ 5, 5, 7, 1, 1 },
	{ 7, 4, 7, 1, 7 },
	{ 7, 4, 7, 5, 7 },
	{ 7, 1, 1, 2, 2 },
	{ 7, 5, 7, 5, 7 },
	{ 7, 5, 7, 1, 7 },
	{ 7, 5, 7, 5, 5 },
	{ 6, 5, 6, 5, 6 },
	{ 7, 4, 4, 4, 7 },
	{ 6, 5, 5, 5, 6 },
	{ 7, 4, 7, 4, 7 },
	{ 7, 4, 7, 4, 4 }
};

static u32 count;

static void DrawNumber(vu16* screen, int x, int y, u32 value, int digits, u16 color)
{
	for(int i = 0; i < digits; i++, x += 8) {
		int digit = (value >> ((digits - 1 - i) * 4)) & 15;
		for(int j = 0; j < 10; j++) {
			for(int k = 0; k < 6; k++) {
				screen[(y + j) * 256 + x + k] = (font[digit][j / 2] >> (2 - k / 2)) & 1 ? color : 0x8000;
			}
		}
	}
}

static void DrawCross(int x, int y, u16 color)
{
	for(int i = -4; i <= 4; i++) {
		if(x + i >= 0 && x + i < 256) {
			BOTTOM[y * 256 + x + i] = color;
		}
		if(y + i >= 0 && y + i < 192) {
			BOTTOM[(y + i) * 256 + x] = color;
		}
	}
}

static void InitScreen(u32 base)
{
	R32(base) = 0x00010805; //Mode 5, BG3
	R16(base + 0x0E) = 0x4084; //256x256, 16-bit bitmap
	R16(base + 0x30) = 0x100;
	R16(base + 0x32) = 0;
	R16(base + 0x34) = 0;
	R16(base + 0x36) = 0x100;
	R32(base + 0x38) = 0;
	R32(base + 0x3C) = 0;
}

int main(void)
{
	R16(0x04000304) = 0x820F;
	R8(0x04000240) = 0x81; //Bank A: background of the main engine
	R8(0x04000242) = 0x84; //Bank C: background of the other one
	InitScreen(0x04000000);
	InitScreen(0x04001000);

	for(int y = 0; y < 192; y++) {
		for(int x = 0; x < 256; x++) {
			TOP[y * 256 + x] = 0x8000 | (x >> 3) | ((y >> 3) << 5);
			BOTTOM[y * 256 + x] = 0x8000 | ((x >> 3) << 10) | ((y >> 3) << 5);
		}
	}

	u32 frame = 0;
	int lastX = -1;
	int lastY = -1;
	EACH_FRAME
	{
		WAIT_FRAME;
		frame++;
		count++;

		//Main RAM, copied with DMA channel 3
		RESULT9[0] = frame;
		RESULT9[1] = count;
		R32(0x040000D4) = (u32)&RESULT9[0];
		R32(0x040000D8) = (u32)&RESULT9[4];
		R32(0x040000DC) = 0x84000002;
		while(R32(0x040000DC) & 0x80000000);

		//TCMs
		R32(0x0B000000) = frame * 3;
		R32(0x01FF8000) = frame * 5;
		RESULT9[8] = R32(0x0B000000);
		RESULT9[9] = R32(0x01FF8000);

		//Buttons in the order of the registers (X and Y are read by the ARM7), then what the ARM7 found
		u32 keys = (~KEYINPUT & 0x3FF) | ((~RESULT7[1] & 3) << 10);
		RESULT9[10] = keys;
		DrawNumber(TOP, 8, 8, frame, 8, 0xFFFF);
		DrawNumber(TOP, 8, 24, keys, 3, 0x83FF);
		DrawNumber(TOP, 8, 40, RESULT7[0], 8, 0xFC1F);
		DrawNumber(BOTTOM, 8, 8, RESULT7[2], 1, 0xFFFF);
		DrawNumber(BOTTOM, 24, 8, RESULT7[3], 2, 0x801F);
		DrawNumber(BOTTOM, 48, 8, RESULT7[4], 2, 0x83E0);
		DrawNumber(BOTTOM, 8, 24, RESULT7[5], 3, 0xFFE0);
		DrawNumber(BOTTOM, 48, 24, RESULT7[6], 1, 0xFFE0);

		if(lastX >= 0) {
			DrawCross(lastX, lastY, 0x8000);
		}
		if(RESULT7[2]) {
			lastX = RESULT7[3];
			lastY = RESULT7[4];
			DrawCross(lastX, lastY, 0xFFFF);
		}
	}
}
