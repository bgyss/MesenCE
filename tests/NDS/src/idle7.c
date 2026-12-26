//Program of the ARM7 when a test doesn't need it. Cheats are applied in its VBlank interrupt, like in the games.
#include "nds.h"

static void HandleInterrupt(void)
{
	R32(0x04000214) = 1;
	RESULT7[1]++;
}

int main(void)
{
	R16(0x04000304) = 1;
	R32(0x0380FFFC) = (u32)HandleInterrupt; //Called by the BIOS
	R16(0x04000004) = 0x0008; //VBlank interrupt
	R32(0x04000210) = 1;
	R32(0x04000208) = 1;
	EACH_FRAME
	{
		WAIT_FRAME;
		RESULT7[0]++;
	}
}
