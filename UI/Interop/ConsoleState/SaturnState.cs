using System;

namespace Mesen.Interop;

//Mirrors SaturnState in Core/Saturn/SaturnTypes.h. The processors are shown like the 32X's and the Mega Drive's.
public struct SaturnState : BaseState
{
	public M32xSh2State Master;
	public M32xSh2State Slave;
	public MdM68kState SoundCpu;
	public SaturnPpuState Ppu;
}

public struct SaturnPpuState : BaseState
{
	public UInt32 FrameCount;
	public UInt32 Scanline;
	public UInt32 Cycle;
}
