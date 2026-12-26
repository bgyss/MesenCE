//Changes blocks of $50 bytes in the memories of the ARM7, for the checks of frozen bytes.
//This program is at the start of the shared RAM: save states have to restore which processor uses which part of it.
#include "memory.h"

int main(void)
{
	R16(0x04000304) = 1;
	while(R8(0x04000241) != 1); //Wait for the shared RAM
	u32 frame = 0;
	EACH_FRAME
	{
		WAIT_FRAME;
		frame++;
		ChangeBlock(0x02310000, frame, 1); //Main RAM
		ChangeBlock(0x03000800, frame, 1); //Shared RAM
		ChangeBlock(0x0380C000, frame, 1); //ARM7's own RAM
	}
}
