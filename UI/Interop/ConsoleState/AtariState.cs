using System;
using System.Runtime.InteropServices;

namespace Mesen.Interop;

//Mirrors Core/Atari/AtariTypes.h (field order and types must match)
public enum AtariModel : byte
{
	Atari2600,
	Atari5200,
	Atari7800
}

public enum AtariTvSystem : byte
{
	Ntsc,
	Pal,
	Secam
}

//Mirrors M6502State in Core/Shared/Processors/M6502/M6502Engine.h
public struct AtariCpuState : BaseState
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

//What the video chips of all the consoles have in common
public struct AtariVideoState : BaseState
{
	public UInt32 FrameCount;
	public UInt16 Scanline;
	public UInt16 Cycle;
	[MarshalAs(UnmanagedType.I1)] public bool Vblank;
}

public struct AtariTiaState : BaseState
{
	public UInt32 FrameCount;
	public UInt16 Scanline;
	public UInt16 Cycle;

	[MarshalAs(UnmanagedType.I1)] public bool Vsync;
	[MarshalAs(UnmanagedType.I1)] public bool Vblank;

	public byte ColorP0;
	public byte ColorP1;
	public byte ColorPf;
	public byte ColorBk;

	public byte Ctrlpf;
	public byte Pf0;
	public byte Pf1;
	public byte Pf2;

	public byte Nusiz0;
	public byte Nusiz1;
	public byte Grp0;
	public byte Grp0Old;
	public byte Grp1;
	public byte Grp1Old;
	[MarshalAs(UnmanagedType.I1)] public bool Refp0;
	[MarshalAs(UnmanagedType.I1)] public bool Refp1;
	[MarshalAs(UnmanagedType.I1)] public bool Vdelp0;
	[MarshalAs(UnmanagedType.I1)] public bool Vdelp1;

	[MarshalAs(UnmanagedType.I1)] public bool Enam0;
	[MarshalAs(UnmanagedType.I1)] public bool Enam1;
	[MarshalAs(UnmanagedType.I1)] public bool Resmp0;
	[MarshalAs(UnmanagedType.I1)] public bool Resmp1;

	[MarshalAs(UnmanagedType.I1)] public bool Enabl;
	[MarshalAs(UnmanagedType.I1)] public bool EnablOld;
	[MarshalAs(UnmanagedType.I1)] public bool Vdelbl;

	public byte Hmp0;
	public byte Hmp1;
	public byte Hmm0;
	public byte Hmm1;
	public byte Hmbl;

	public byte PosP0;
	public byte PosP1;
	public byte PosM0;
	public byte PosM1;
	public byte PosBl;

	public UInt16 Collisions;

	public byte Audc0;
	public byte Audc1;
	public byte Audf0;
	public byte Audf1;
	public byte Audv0;
	public byte Audv1;
}

public struct AtariMariaState : BaseState
{
	public UInt32 FrameCount;
	public UInt16 Scanline;
	public UInt16 Cycle;

	[MarshalAs(UnmanagedType.I1)] public bool Vblank;
	[MarshalAs(UnmanagedType.I1)] public bool WaitSync;

	public byte Background;
	[MarshalAs(UnmanagedType.ByValArray, SizeConst = 8 * 3)] public byte[] Colors;
	public byte Ctrl;
	public byte CharBase;
	public UInt16 ZoneListAddr;

	public UInt16 NextZoneAddr;
	public UInt16 DisplayListAddr;
	public byte Offset;
	[MarshalAs(UnmanagedType.I1)] public bool Holey8;
	[MarshalAs(UnmanagedType.I1)] public bool Holey16;
	[MarshalAs(UnmanagedType.I1)] public bool DliEnabled;

	[MarshalAs(UnmanagedType.I1)] public bool WriteMode;
}

public struct AtariRiotState
{
	public byte OutA;
	public byte DdrA;
	public byte OutB;
	public byte DdrB;

	public byte Timer;
	public byte TimerShift;
	public UInt16 SubTimer;
	public byte InterruptFlags;
	[MarshalAs(UnmanagedType.I1)] public bool EdgeDetectPositive;
}

public struct AtariPokeyState
{
	[MarshalAs(UnmanagedType.ByValArray, SizeConst = 4)] public byte[] Audf;
	[MarshalAs(UnmanagedType.ByValArray, SizeConst = 4)] public byte[] Audc;
	public byte Audctl;
	public byte Skctl;
	public byte Irqen;
	public byte Irqst;
	public byte Skstat;
	public byte Kbcode;
	public byte PotCounter;
	[MarshalAs(UnmanagedType.I1)] public bool IsShiftPressed;
	[MarshalAs(UnmanagedType.I1)] public bool IsKeyDown;
}

public struct AtariCartState
{
	[MarshalAs(UnmanagedType.ByValArray, SizeConst = 16)] public byte[] Type;
	[MarshalAs(UnmanagedType.ByValArray, SizeConst = 4)] public Int32[] Offset;
	[MarshalAs(UnmanagedType.ByValArray, SizeConst = 4)] public byte[] IsRam;
}

public struct AtariState : BaseState
{
	public AtariCpuState Cpu;
	public AtariVideoState Video;
	public AtariTiaState Tia;
	public AtariMariaState Maria;
	public AtariRiotState Riot;
	public AtariPokeyState Pokey;
	public AtariCartState Cart;
	public AtariModel Model;
	public AtariTvSystem TvSystem;
	[MarshalAs(UnmanagedType.I1)] public bool HasPokey;
}
