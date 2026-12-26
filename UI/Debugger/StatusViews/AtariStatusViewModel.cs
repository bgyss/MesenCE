using CommunityToolkit.Mvvm.ComponentModel;
using Mesen.Interop;
using Mesen.Utilities;
using System;
using System.Text;

namespace Mesen.Debugger.StatusViews
{
	public partial class AtariStatusViewModel : BaseConsoleStatusViewModel
	{
		[ObservableProperty] public partial byte RegA { get; set; }
		[ObservableProperty] public partial byte RegX { get; set; }
		[ObservableProperty] public partial byte RegY { get; set; }
		[ObservableProperty] public partial byte RegSP { get; set; }
		[ObservableProperty] public partial UInt16 RegPC { get; set; }
		[ObservableProperty] public partial byte RegPS { get; set; }

		[ObservableProperty] public partial bool FlagN { get; set; }
		[ObservableProperty] public partial bool FlagV { get; set; }
		[ObservableProperty] public partial bool FlagD { get; set; }
		[ObservableProperty] public partial bool FlagI { get; set; }
		[ObservableProperty] public partial bool FlagZ { get; set; }
		[ObservableProperty] public partial bool FlagC { get; set; }

		[ObservableProperty] public partial UInt16 Cycle { get; private set; }
		[ObservableProperty] public partial UInt16 Scanline { get; private set; }
		[ObservableProperty] public partial UInt32 FrameCount { get; private set; }
		[ObservableProperty] public partial bool Vsync { get; private set; }
		[ObservableProperty] public partial bool Vblank { get; private set; }
		[ObservableProperty] public partial bool WaitSync { get; private set; }

		[ObservableProperty] public partial bool IsAtari2600 { get; private set; }
		[ObservableProperty] public partial string CycleLabel { get; private set; } = "Color clock:";

		[ObservableProperty] public partial byte Timer { get; private set; }
		[ObservableProperty] public partial UInt32 TimerInterval { get; private set; }

		[ObservableProperty] public partial string StackPreview { get; private set; } = "";

		public AtariStatusViewModel()
		{
			bool preventUpdate = false;

			this.ObserveProp([nameof(FlagC), nameof(FlagD), nameof(FlagI), nameof(FlagN), nameof(FlagV), nameof(FlagZ)], () => {
				if(!preventUpdate) {
					RegPS = (byte)(
						(FlagN ? (byte)NesCpuFlags.Negative : 0) |
						(FlagV ? (byte)NesCpuFlags.Overflow : 0) |
						(FlagD ? (byte)NesCpuFlags.Decimal : 0) |
						(FlagI ? (byte)NesCpuFlags.IrqDisable : 0) |
						(FlagZ ? (byte)NesCpuFlags.Zero : 0) |
						(FlagC ? (byte)NesCpuFlags.Carry : 0)
					);
				}
			});

			this.ObserveProp(nameof(RegPS), () => {
				preventUpdate = true;
				FlagN = (RegPS & (byte)NesCpuFlags.Negative) != 0;
				FlagV = (RegPS & (byte)NesCpuFlags.Overflow) != 0;
				FlagD = (RegPS & (byte)NesCpuFlags.Decimal) != 0;
				FlagI = (RegPS & (byte)NesCpuFlags.IrqDisable) != 0;
				FlagZ = (RegPS & (byte)NesCpuFlags.Zero) != 0;
				FlagC = (RegPS & (byte)NesCpuFlags.Carry) != 0;
				preventUpdate = false;
			});
		}

		protected override void InternalUpdateUiState()
		{
			AtariState state = DebugApi.GetConsoleState<AtariState>(ConsoleType.Atari);
			AtariCpuState cpu = state.Cpu;

			UpdateCycleCount(cpu.CycleCount);

			RegA = cpu.A;
			RegX = cpu.X;
			RegY = cpu.Y;
			RegSP = cpu.SP;
			RegPC = cpu.PC;
			RegPS = cpu.PS;

			StringBuilder sb = new StringBuilder();
			for(UInt32 i = (UInt32)0x100 + cpu.SP + 1; i < 0x200; i++) {
				sb.Append($"${DebugApi.GetMemoryValue(MemoryType.AtariMemory, i):X2} ");
			}
			StackPreview = sb.ToString();

			IsAtari2600 = state.Model == AtariModel.Atari2600;
			CycleLabel = IsAtari2600 ? "Color clock:" : "Clock (7.16 MHz):";
			Cycle = state.Video.Cycle;
			Scanline = state.Video.Scanline;
			FrameCount = state.Video.FrameCount;
			Vblank = state.Video.Vblank;
			Vsync = state.Tia.Vsync;
			WaitSync = state.Maria.WaitSync;

			Timer = state.Riot.Timer;
			TimerInterval = (UInt32)1 << state.Riot.TimerShift;
		}

		protected override void InternalUpdateConsoleState()
		{
			AtariCpuState cpu = DebugApi.GetCpuState<AtariCpuState>(CpuType.Atari);

			cpu.A = RegA;
			cpu.X = RegX;
			cpu.Y = RegY;
			cpu.SP = RegSP;
			cpu.PC = RegPC;
			cpu.PS = RegPS;

			DebugApi.SetCpuState(cpu, CpuType.Atari);
		}
	}
}
