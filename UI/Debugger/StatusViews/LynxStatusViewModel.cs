using CommunityToolkit.Mvvm.ComponentModel;
using Mesen.Interop;
using Mesen.Utilities;
using System;
using System.Text;

namespace Mesen.Debugger.StatusViews
{
	public partial class LynxStatusViewModel : BaseConsoleStatusViewModel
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
		[ObservableProperty] public partial bool Vblank { get; private set; }

		[ObservableProperty] public partial bool IrqLine { get; private set; }
		[ObservableProperty] public partial bool Stopped { get; private set; }
		[ObservableProperty] public partial bool SpritesBusy { get; private set; }

		[ObservableProperty] public partial string StackPreview { get; private set; } = "";

		public LynxStatusViewModel()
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
			LynxState state = DebugApi.GetConsoleState<LynxState>(ConsoleType.Lynx);
			LynxCpuState cpu = state.Cpu;

			UpdateCycleCount(cpu.CycleCount);

			RegA = cpu.A;
			RegX = cpu.X;
			RegY = cpu.Y;
			RegSP = cpu.SP;
			RegPC = cpu.PC;
			RegPS = cpu.PS;

			StringBuilder sb = new StringBuilder();
			for(UInt32 i = (UInt32)0x100 + cpu.SP + 1; i < 0x200; i++) {
				sb.Append($"${DebugApi.GetMemoryValue(MemoryType.LynxMemory, i):X2} ");
			}
			StackPreview = sb.ToString();

			Cycle = state.Mikey.Cycle;
			Scanline = state.Mikey.Scanline;
			FrameCount = state.Mikey.FrameCount;
			Vblank = state.Mikey.InVblank;

			IrqLine = cpu.IrqLine;
			Stopped = cpu.Stopped;
			SpritesBusy = state.Suzy.SpritesBusy;
		}

		protected override void InternalUpdateConsoleState()
		{
			LynxCpuState cpu = DebugApi.GetCpuState<LynxCpuState>(CpuType.Lynx);

			cpu.A = RegA;
			cpu.X = RegX;
			cpu.Y = RegY;
			cpu.SP = RegSP;
			cpu.PC = RegPC;
			cpu.PS = RegPS;

			DebugApi.SetCpuState(cpu, CpuType.Lynx);
		}
	}
}
