#pragma once
#include "pch.h"
#include "Shared/BaseState.h"
#include "Shared/Processors/M6502/M6502Engine.h"

//The CPU has the same registers as a 6502. "Stopped" is set while it sleeps.
typedef M6502State LynxCpuState;

//Graphics chip: sprites, mathematics, buttons and cartridge
struct LynxSuzyState : BaseState
{
	//$FC00-$FC2F, in the order of their addresses
	uint16_t TmpAdr;
	uint16_t TiltAcum;
	uint16_t HOff;
	uint16_t VOff;
	uint16_t VidBas;
	uint16_t CollBas;
	uint16_t VidAdr;
	uint16_t CollAdr;
	uint16_t ScbNext;
	uint16_t SprDLine;
	uint16_t HPosStrt;
	uint16_t VPosStrt;
	uint16_t SprHSiz;
	uint16_t SprVSiz;
	uint16_t Stretch;
	uint16_t Tilt;
	uint16_t SprDOff;
	uint16_t SprVPos;
	uint16_t CollOff;
	uint16_t VSizAcum;
	uint16_t HSizOff;
	uint16_t VSizOff;
	uint16_t ScbAdr;
	uint16_t ProcAdr;

	uint8_t SprCtl0;
	uint8_t SprCtl1;
	uint8_t SprColl;
	uint8_t SprInit;
	uint8_t SuzyBusEn;
	uint8_t SprGo;
	uint8_t PenMap[16];

	//SPRSYS
	bool SignedMath;
	bool Accumulate;
	bool DontCollide;
	bool VStretch;
	bool LeftHand;
	bool UnsafeAccess;
	bool StopSprites;
	bool MathBusy;
	bool MathWarning;
	bool LastCarry;
	bool SpritesBusy;
};

struct LynxTimerState
{
	uint8_t Backup;
	uint8_t ControlA;
	uint8_t Counter;
	uint8_t ControlB;
	uint32_t PendingClocks; //From the timer this one is linked to
};

struct LynxAudioChannelState
{
	uint8_t Volume;
	uint8_t Feedback;
	uint8_t Output;
	uint8_t LfsrLow;
	uint8_t Backup;
	uint8_t Control;
	uint8_t Counter;
	uint8_t Other;

	uint32_t PendingClocks; //From the timer or channel this one is linked to
	uint16_t Lfsr;
	uint16_t TapMask;
};

struct LynxUartState
{
	uint8_t Control; //As written by the game
	bool TxReady;
	bool TxEmpty;
	bool RxReady;
	bool ParityError;
	bool OverrunError;
	bool FramingError;
	bool RxBreak;
	bool ParityBit;
	uint8_t RxData;
};

//Timers, sound, display, interrupts and serial port
struct LynxMikeyState : BaseState
{
	LynxTimerState Timers[8];
	LynxAudioChannelState Channels[4];
	LynxUartState Uart;

	uint16_t Palette[16]; //GBR, 4 bits each

	uint8_t Attenuation[4];
	uint8_t Panning;
	uint8_t Stereo;

	uint8_t IrqPending;
	uint8_t IrqMask;

	uint8_t SysCtl1;
	uint8_t IoDir;
	uint8_t IoData;
	uint8_t DispCtl;
	uint8_t PBackup;
	uint16_t DispAdr;
	uint16_t DisplayAddress; //Used for the current frame

	uint32_t FrameCount;
	uint16_t Scanline; //0-101: picture, then the vertical blank
	uint16_t Cycle; //1 cycle = 1 pixel = 12 clocks. The picture is sent at the end of the line.
	bool InVblank;

	//The games choose the number of lines, and their length
	uint16_t LineCount;
	uint32_t LineLength; //In clocks
};

//Position in which the console has to be held (e.g. Left: the picture has to be turned to the left)
enum class LynxRotation : uint8_t
{
	None,
	Left,
	Right,
	UpsideDown
};

enum class LynxEepromType : uint8_t
{
	None,
	Eeprom93c46,
	Eeprom93c56,
	Eeprom93c66,
	Eeprom93c76,
	Eeprom93c86
};

struct LynxCartState
{
	uint8_t Block; //Shift register, contains the upper bits of the address
	uint16_t Counter; //Lower bits of the address
	bool Strobe;
	bool AddressData;
	bool AudioOutput; //Selects the second half of the banks, or sends data to the EEPROM
	uint16_t BlockSize[2];
};

struct LynxEepromState
{
	LynxEepromType Type;
	bool Selected;
	bool Clock;
	bool WriteEnabled;
	bool Output;
	uint8_t BitCount; //Number of bits received since the start bit
	uint32_t Command;
	uint16_t ReadData;
};

struct LynxMemoryManagerState
{
	uint8_t MapCtl;
};

struct LynxState
{
	LynxCpuState Cpu;
	LynxSuzyState Suzy;
	LynxMikeyState Mikey;
	LynxCartState Cart;
	LynxEepromState Eeprom;
	LynxMemoryManagerState MemoryManager;
};
