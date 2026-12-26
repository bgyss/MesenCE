//Changes blocks of $50 bytes in the memories of the ARM9, for the checks of frozen bytes
#define ARM9
#include "memory.h"

int main(void)
{
	R16(0x04000304) = 0x820F;
	R8(0x04000247) = 1; //The ARM9 has the second half of the shared RAM, the ARM7 the first one
	u32 frame = 0;
	EACH_FRAME
	{
		WAIT_FRAME;
		frame++;
		ChangeBlock(0x02300000, frame, 1); //Main RAM
		ChangeBlock(0x02700100, frame, 1); //The same memory at another address
		ChangeBlock(0x03000100, frame, 1); //Shared RAM
		ChangeBlock(0x01FF9000, frame, 0); //ITCM
		ChangeBlock(0x0B000100, frame, 0); //DTCM
	}
}
