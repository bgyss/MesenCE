//Reads the touch screen, the microphone, the lid and the buttons that only the ARM7 sees, and plays a sound
#include "nds.h"

static u8 TransferSpi(u8 value, u16 control)
{
	while(R16(0x040001C0) & 0x80);
	R16(0x040001C0) = control;
	R16(0x040001C2) = value;
	while(R16(0x040001C0) & 0x80);
	return R16(0x040001C2);
}

static u16 ReadTouchController(u8 command)
{
	TransferSpi(command, 0x8A01);
	u8 high = TransferSpi(0, 0x8A01);
	u8 low = TransferSpi(0, 0x8201);
	return ((high & 0x7F) << 5) | (low >> 3);
}

int main(void)
{
	R16(0x04000304) = 1;
	R32(0x04000504) = 0x200;
	R16(0x04000500) = 0x807F;
	R16(0x04000488) = -(16756991 / (440 * 8)); //Channel 8: square wave, 440 Hz
	R32(0x04000480) = 0x80000000 | (3 << 29) | (3 << 24) | (64 << 16) | 100;

	u32 frame = 0;
	EACH_FRAME
	{
		WAIT_FRAME;
		frame++;
		RESULT7[0] = frame;

		u16 extraKeys = R16(0x04000136);
		RESULT7[1] = extraKeys;
		if(!(extraKeys & 0x40)) {
			RESULT7[3] = ReadTouchController(0xD1) >> 4;
			RESULT7[4] = ReadTouchController(0x91) >> 4;
			RESULT7[2] = 1;
		} else {
			RESULT7[2] = 0;
		}
		RESULT7[5] = ReadTouchController(0xE1); //Microphone
		RESULT7[6] = (extraKeys >> 7) & 1; //Lid

		//The sound changes with the buttons
		R16(0x04000488) = -(16756991 / ((440 + (~KEYINPUT & 0x3FF)) * 8));
	}
}
