using System;

namespace Mesen.Interop;

//Mirrors NdsState in Core/NDS/NdsTypes.h. Both processors are shown like the GBA's.
public struct NdsState : BaseState
{
	public GbaCpuState Arm9;
	public GbaCpuState Arm7;
	public NdsPpuState Ppu;
}

public struct NdsPpuState : BaseState
{
	public UInt32 FrameCount;
	public UInt32 Scanline;
	public UInt32 Cycle;
}
