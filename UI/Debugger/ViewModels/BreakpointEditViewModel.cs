using Avalonia.Controls;
using CommunityToolkit.Mvvm.ComponentModel;
using Mesen.Debugger.Labels;
using Mesen.Debugger.Utilities;
using Mesen.Debugger.Windows;
using Mesen.Interop;
using Mesen.Localization;
using Mesen.Utilities;
using Mesen.ViewModels;
using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Linq;

namespace Mesen.Debugger.ViewModels
{
	public partial class BreakpointEditViewModel : DisposableViewModel
	{
		[ObservableProperty] public partial Breakpoint Breakpoint { get; set; }

		//Addresses shown to the user (see MemoryTypeExtensions.GetBaseAddress), the breakpoint contains the positions in the memory
		[ObservableProperty] public partial UInt32 StartAddress { get; set; }
		[ObservableProperty] public partial UInt32 EndAddress { get; set; }
		[ObservableProperty] public partial int AddressDigits { get; private set; }

		public Control? HelpTooltip { get; } = null;
		public string WindowTitle { get; } = "";
		[ObservableProperty] public partial bool IsConditionValid { get; private set; }
		[ObservableProperty] public partial bool OkEnabled { get; private set; }
		[ObservableProperty] public partial string MaxAddress { get; private set; } = "";
		[ObservableProperty] public partial bool CanExec { get; private set; } = false;
		[ObservableProperty] public partial bool HasDummyOperations { get; private set; } = false;

		public Enum[] AvailableMemoryTypes { get; private set; } = Array.Empty<Enum>();

		[Obsolete("For designer only")]
		public BreakpointEditViewModel() : this(null!) { }

		public BreakpointEditViewModel(Breakpoint bp)
		{
			Breakpoint = bp;

			if(Design.IsDesignMode) {
				return;
			}

			WindowTitle = ResourceHelper.GetViewLabel(nameof(BreakpointEditWindow), bp.Forbid ? "wndTitleForbid" : "wndTitle");

			HasDummyOperations = bp.CpuType.HasDummyOperations() && !bp.Forbid;
			HelpTooltip = ExpressionTooltipHelper.GetHelpTooltip(bp.CpuType, false);
			AvailableMemoryTypes = Enum.GetValues<MemoryType>().Where(t => {
				if(bp.Forbid && !t.SupportsExecBreakpoints()) {
					return false;
				}
				return bp.CpuType.CanAccessMemoryType(t) && t.SupportsBreakpoints() && DebugApi.GetMemorySize(t) > 0;
			}).Cast<Enum>().ToArray();
			if(!AvailableMemoryTypes.Contains(Breakpoint.MemoryType)) {
				Breakpoint.MemoryType = (MemoryType)AvailableMemoryTypes[0];
			}

			UInt32 baseAddress = (UInt32)Breakpoint.MemoryType.GetBaseAddress();
			StartAddress = baseAddress + Breakpoint.StartAddress;
			EndAddress = baseAddress + Breakpoint.EndAddress;

			UInt32 prevStart = StartAddress;
			AddDisposable(this.ObserveProp(nameof(StartAddress), () => {
				if(prevStart == EndAddress) {
					EndAddress = StartAddress;
				}
				prevStart = StartAddress;
			}));
			AddDisposable(this.ObserveProp([nameof(StartAddress), nameof(EndAddress)], () => {
				UpdatePositions();
			}));

			AddDisposable(Breakpoint.ObserveProp(nameof(Breakpoint.MemoryType), () => {
				CanExec = Breakpoint.MemoryType.SupportsExecBreakpoints();

				int maxAddress = DebugApi.GetMemorySize(Breakpoint.MemoryType) - 1;
				if(maxAddress <= 0) {
					MaxAddress = "(unavailable)";
				} else {
					MaxAddress = "(Max: $" + Breakpoint.MemoryType.GetAddressText(maxAddress, "X4") + ")";
				}

				UInt32 start = Breakpoint.MemoryType.ConvertAddress(StartAddress, Breakpoint.StartAddress);
				UInt32 end = Breakpoint.MemoryType.ConvertAddress(EndAddress, Breakpoint.EndAddress);
				AddressDigits = Breakpoint.MemoryType.GetAddressDigits();
				StartAddress = start;
				EndAddress = end;
				UpdatePositions();
			}));

			AddDisposable(Breakpoint.ObserveProp(nameof(Breakpoint.Condition), () => {
				if(!string.IsNullOrWhiteSpace(Breakpoint.Condition)) {
					EvalResultType resultType;
					DebugApi.EvaluateExpression(Breakpoint.Condition.Replace(Environment.NewLine, " "), Breakpoint.CpuType, out resultType, false);
					if(resultType == EvalResultType.Invalid) {
						IsConditionValid = false;
						return;
					}
				}
				IsConditionValid = true;
				UpdateButtonState();
			}));

			AddDisposable(Breakpoint.ObserveProp([
				nameof(Breakpoint.BreakOnExec),
				nameof(Breakpoint.BreakOnRead),
				nameof(Breakpoint.BreakOnWrite),
				nameof(Breakpoint.MemoryType),
				nameof(Breakpoint.StartAddress),
				nameof(Breakpoint.EndAddress)
			], () => {
				UpdateButtonState();
			}));
		}

		private void UpdatePositions()
		{
			Breakpoint.StartAddress = Breakpoint.MemoryType.GetPosition(StartAddress);
			Breakpoint.EndAddress = Breakpoint.MemoryType.GetPosition(EndAddress);
		}

		private void UpdateButtonState()
		{
			bool enabled = true;
			if(Breakpoint.Type == BreakpointTypeFlags.None || !IsConditionValid) {
				enabled = false;
			} else {
				int maxAddress = DebugApi.GetMemorySize(Breakpoint.MemoryType) - 1;
				if(Breakpoint.StartAddress > maxAddress || Breakpoint.EndAddress > maxAddress || Breakpoint.StartAddress > Breakpoint.EndAddress) {
					enabled = false;
				}
			}
			OkEnabled = enabled;
		}
	}
}
