using System;
using System.Runtime.InteropServices;

namespace Mesen.Interop;

//Mirrors Core/Lynx/LynxTypes.h (field order and types must match)
public enum LynxEepromType : byte
{
	None,
	Eeprom93c46,
	Eeprom93c56,
	Eeprom93c66,
	Eeprom93c76,
	Eeprom93c86
}

//Mirrors M6502State in Core/Shared/Processors/M6502/M6502Engine.h
public struct LynxCpuState : BaseState
{
	public UInt64 CycleCount;
	public UInt16 PC;
	public byte SP;
	public byte A;
	public byte X;
	public byte Y;
	public byte PS;
	[MarshalAs(UnmanagedType.I1)] public bool IrqLine;
	[MarshalAs(UnmanagedType.I1)] public bool NmiLine;
	[MarshalAs(UnmanagedType.I1)] public bool Stopped;
}

public struct LynxSuzyState : BaseState
{
	public UInt16 TmpAdr;
	public UInt16 TiltAcum;
	public UInt16 HOff;
	public UInt16 VOff;
	public UInt16 VidBas;
	public UInt16 CollBas;
	public UInt16 VidAdr;
	public UInt16 CollAdr;
	public UInt16 ScbNext;
	public UInt16 SprDLine;
	public UInt16 HPosStrt;
	public UInt16 VPosStrt;
	public UInt16 SprHSiz;
	public UInt16 SprVSiz;
	public UInt16 Stretch;
	public UInt16 Tilt;
	public UInt16 SprDOff;
	public UInt16 SprVPos;
	public UInt16 CollOff;
	public UInt16 VSizAcum;
	public UInt16 HSizOff;
	public UInt16 VSizOff;
	public UInt16 ScbAdr;
	public UInt16 ProcAdr;

	public byte SprCtl0;
	public byte SprCtl1;
	public byte SprColl;
	public byte SprInit;
	public byte SuzyBusEn;
	public byte SprGo;
	[MarshalAs(UnmanagedType.ByValArray, SizeConst = 16)] public byte[] PenMap;

	[MarshalAs(UnmanagedType.I1)] public bool SignedMath;
	[MarshalAs(UnmanagedType.I1)] public bool Accumulate;
	[MarshalAs(UnmanagedType.I1)] public bool DontCollide;
	[MarshalAs(UnmanagedType.I1)] public bool VStretch;
	[MarshalAs(UnmanagedType.I1)] public bool LeftHand;
	[MarshalAs(UnmanagedType.I1)] public bool UnsafeAccess;
	[MarshalAs(UnmanagedType.I1)] public bool StopSprites;
	[MarshalAs(UnmanagedType.I1)] public bool MathBusy;
	[MarshalAs(UnmanagedType.I1)] public bool MathWarning;
	[MarshalAs(UnmanagedType.I1)] public bool LastCarry;
	[MarshalAs(UnmanagedType.I1)] public bool SpritesBusy;
}

public struct LynxTimerState
{
	public byte Backup;
	public byte ControlA;
	public byte Counter;
	public byte ControlB;
	public UInt32 PendingClocks;
}

public struct LynxAudioChannelState
{
	public byte Volume;
	public byte Feedback;
	public byte Output;
	public byte LfsrLow;
	public byte Backup;
	public byte Control;
	public byte Counter;
	public byte Other;

	public UInt32 PendingClocks;
	public UInt16 Lfsr;
	public UInt16 TapMask;
}

public struct LynxUartState
{
	public byte Control;
	[MarshalAs(UnmanagedType.I1)] public bool TxReady;
	[MarshalAs(UnmanagedType.I1)] public bool TxEmpty;
	[MarshalAs(UnmanagedType.I1)] public bool RxReady;
	[MarshalAs(UnmanagedType.I1)] public bool ParityError;
	[MarshalAs(UnmanagedType.I1)] public bool OverrunError;
	[MarshalAs(UnmanagedType.I1)] public bool FramingError;
	[MarshalAs(UnmanagedType.I1)] public bool RxBreak;
	[MarshalAs(UnmanagedType.I1)] public bool ParityBit;
	public byte RxData;
}

public struct LynxMikeyState : BaseState
{
	[MarshalAs(UnmanagedType.ByValArray, SizeConst = 8)] public LynxTimerState[] Timers;
	[MarshalAs(UnmanagedType.ByValArray, SizeConst = 4)] public LynxAudioChannelState[] Channels;
	public LynxUartState Uart;

	[MarshalAs(UnmanagedType.ByValArray, SizeConst = 16)] public UInt16[] Palette;

	[MarshalAs(UnmanagedType.ByValArray, SizeConst = 4)] public byte[] Attenuation;
	public byte Panning;
	public byte Stereo;

	public byte IrqPending;
	public byte IrqMask;

	public byte SysCtl1;
	public byte IoDir;
	public byte IoData;
	public byte DispCtl;
	public byte PBackup;
	public UInt16 DispAdr;
	public UInt16 DisplayAddress;

	public UInt32 FrameCount;
	public UInt16 Scanline;
	public UInt16 Cycle;
	[MarshalAs(UnmanagedType.I1)] public bool InVblank;

	public UInt16 LineCount;
	public UInt32 LineLength;
}

public struct LynxCartState
{
	public byte Block;
	public UInt16 Counter;
	[MarshalAs(UnmanagedType.I1)] public bool Strobe;
	[MarshalAs(UnmanagedType.I1)] public bool AddressData;
	[MarshalAs(UnmanagedType.I1)] public bool AudioOutput;
	[MarshalAs(UnmanagedType.ByValArray, SizeConst = 2)] public UInt16[] BlockSize;
}

public struct LynxEepromState
{
	public LynxEepromType Type;
	[MarshalAs(UnmanagedType.I1)] public bool Selected;
	[MarshalAs(UnmanagedType.I1)] public bool Clock;
	[MarshalAs(UnmanagedType.I1)] public bool WriteEnabled;
	[MarshalAs(UnmanagedType.I1)] public bool Output;
	public byte BitCount;
	public UInt32 Command;
	public UInt16 ReadData;
}

public struct LynxMemoryManagerState
{
	public byte MapCtl;
}

public struct LynxState : BaseState
{
	public LynxCpuState Cpu;
	public LynxSuzyState Suzy;
	public LynxMikeyState Mikey;
	public LynxCartState Cart;
	public LynxEepromState Eeprom;
	public LynxMemoryManagerState MemoryManager;
}
