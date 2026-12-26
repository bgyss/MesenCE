//Counts how many times the console was turned on, in the EEPROM of the cartridge (8 KB)
#include "nds.h"

static u8 Transfer(u8 value, int last)
{
	R16(0x040001A0) = 0xA000 | (last ? 0 : 0x40);
	R16(0x040001A2) = value;
	while(R16(0x040001A0) & 0x80);
	return R16(0x040001A2);
}

static void WaitForWrite(void)
{
	u8 status;
	do {
		Transfer(0x05, 0);
		status = Transfer(0, 1);
	} while(status & 1);
}

static u32 ReadWord(u16 address)
{
	Transfer(0x03, 0);
	Transfer(address >> 8, 0);
	Transfer(address, 0);
	u32 value = 0;
	for(int i = 0; i < 4; i++) {
		value |= (u32)Transfer(0, i == 3) << (i * 8);
	}
	return value;
}

static void WriteWord(u16 address, u32 value)
{
	Transfer(0x06, 1);
	Transfer(0x02, 0);
	Transfer(address >> 8, 0);
	Transfer(address, 0);
	for(int i = 0; i < 4; i++) {
		Transfer(value >> (i * 8), i == 3);
	}
	WaitForWrite();
}

int main(void)
{
	R16(0x04000304) = 0x820F;
	R16(0x04000204) &= ~0x0800; //The cartridge is used by the ARM9

	u32 count = ReadWord(0);
	RESULT9[0] = count;
	count = count == 0xFFFFFFFF ? 1 : count + 1;
	WriteWord(0, count);
	WriteWord(0x1FFC, ~count);
	RESULT9[1] = ReadWord(0);
	RESULT9[2] = ReadWord(0x1FFC);
	RESULT9[3] = 0x600D;
	EACH_FRAME
	{
		WAIT_FRAME;
		RESULT9[4]++;
	}
}
