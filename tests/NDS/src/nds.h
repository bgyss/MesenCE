//Registers of the Nintendo DS that the test programs use (names from GBATEK)
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef volatile u8 vu8;
typedef volatile u16 vu16;
typedef volatile u32 vu32;

#define R8(a) (*(vu8*)(a))
#define R16(a) (*(vu16*)(a))
#define R32(a) (*(vu32*)(a))

#define VCOUNT R16(0x04000006)
#define KEYINPUT R16(0x04000130)

//Results that the checks read (main RAM + $300000 and $310000)
#define RESULT9 ((vu32*)0x02300000)
#define RESULT7 ((vu32*)0x02310000)

//Both programs do their work once per frame, when the picture has been drawn
#define EACH_FRAME while(1)
#define WAIT_FRAME while(VCOUNT == 192); while(VCOUNT != 192)
