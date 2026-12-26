using CommunityToolkit.Mvvm.ComponentModel;
using Mesen.Interop;
using System;
using System.Runtime.InteropServices;

namespace Mesen.Config;

public partial class LynxConfig : BaseConfig<LynxConfig>
{
	[ObservableProperty] public partial ConsoleOverrideConfig ConfigOverrides { get; set; } = new();

	[ObservableProperty] public partial ControllerConfig Controller { get; set; } = new();

	[ObservableProperty] public partial bool UseBootRom { get; set; } = false;
	[ObservableProperty] public partial RamState RamPowerOnState { get; set; } = RamState.Random;

	[ObservableProperty] public partial bool AutoRotate { get; set; } = true;
	[ObservableProperty] public partial bool BlendFrames { get; set; } = false;

	[ObservableProperty] public partial bool EnableLowPassFilter { get; set; } = true;
	[ObservableProperty][MinMax(0, 100)] public partial UInt32 Channel1Vol { get; set; } = 100;
	[ObservableProperty][MinMax(0, 100)] public partial UInt32 Channel2Vol { get; set; } = 100;
	[ObservableProperty][MinMax(0, 100)] public partial UInt32 Channel3Vol { get; set; } = 100;
	[ObservableProperty][MinMax(0, 100)] public partial UInt32 Channel4Vol { get; set; } = 100;

	public void ApplyConfig()
	{
		Controller.Type = ControllerType.LynxController;

		ConfigApi.SetLynxConfig(new InteropLynxConfig() {
			Controller = Controller.ToInterop(),

			UseBootRom = UseBootRom,
			RamPowerOnState = RamPowerOnState,

			AutoRotate = AutoRotate,
			BlendFrames = BlendFrames,

			EnableLowPassFilter = EnableLowPassFilter,
			Channel1Vol = Channel1Vol,
			Channel2Vol = Channel2Vol,
			Channel3Vol = Channel3Vol,
			Channel4Vol = Channel4Vol,
		});
	}

	internal void InitializeDefaults(DefaultKeyMappingType defaultMappings)
	{
		Controller.InitDefaults(defaultMappings, ControllerType.LynxController);
	}
}

//Mirrors LynxConfig in Core/Shared/SettingTypes.h
[StructLayout(LayoutKind.Sequential)]
public struct InteropLynxConfig
{
	public InteropControllerConfig Controller;

	[MarshalAs(UnmanagedType.I1)] public bool UseBootRom;
	public RamState RamPowerOnState;

	[MarshalAs(UnmanagedType.I1)] public bool AutoRotate;
	[MarshalAs(UnmanagedType.I1)] public bool BlendFrames;

	[MarshalAs(UnmanagedType.I1)] public bool EnableLowPassFilter;
	public UInt32 Channel1Vol;
	public UInt32 Channel2Vol;
	public UInt32 Channel3Vol;
	public UInt32 Channel4Vol;
}
