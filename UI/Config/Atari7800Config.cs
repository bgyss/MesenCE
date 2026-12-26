using CommunityToolkit.Mvvm.ComponentModel;
using Mesen.Interop;
using System;
using System.Runtime.InteropServices;

namespace Mesen.Config;

public partial class Atari7800Config : BaseConfig<Atari7800Config>
{
	[ObservableProperty] public partial ConsoleOverrideConfig ConfigOverrides { get; set; } = new();

	[ObservableProperty] public partial AtariControllerConfig Port1 { get; set; } = new();
	[ObservableProperty] public partial AtariControllerConfig Port2 { get; set; } = new();
	[ObservableProperty] public partial AtariControllerConfig Switches { get; set; } = new();

	[ObservableProperty] public partial bool AutoDetectControllers { get; set; } = true;
	[ObservableProperty] public partial bool AllowInvalidInput { get; set; } = false;

	[ObservableProperty] public partial bool LeftDifficultyA { get; set; } = false;
	[ObservableProperty] public partial bool RightDifficultyA { get; set; } = false;

	[ValidValues(ConsoleRegion.Auto, ConsoleRegion.Ntsc, ConsoleRegion.Pal)]
	[ObservableProperty] public partial ConsoleRegion Region { get; set; } = ConsoleRegion.Auto;
	[ObservableProperty] public partial RamState RamPowerOnState { get; set; } = RamState.AllZeros;

	[ObservableProperty][MinMax(0, 100)] public partial UInt32 Channel1Vol { get; set; } = 100;
	[ObservableProperty][MinMax(0, 100)] public partial UInt32 Channel2Vol { get; set; } = 100;
	[ObservableProperty][MinMax(0, 100)] public partial UInt32 PokeyVol { get; set; } = 100;

	//Televisions don't show the first and the last lines: some games leave garbage there
	[ObservableProperty] public partial OverscanConfig NtscOverscan { get; set; } = new() { Top = 8, Bottom = 10 };
	[ObservableProperty] public partial OverscanConfig PalOverscan { get; set; } = new() { Top = 8, Bottom = 10 };

	public void ApplyConfig()
	{
		ConfigApi.SetAtari7800Config(new InteropAtari7800Config() {
			Port1 = Port1.ToInterop(),
			Port2 = Port2.ToInterop(),
			Switches = Switches.ToInterop(ControllerType.Atari7800Switches),

			AutoDetectControllers = AutoDetectControllers,
			AllowInvalidInput = AllowInvalidInput,

			LeftDifficultyA = LeftDifficultyA,
			RightDifficultyA = RightDifficultyA,

			Region = Region,
			RamPowerOnState = RamPowerOnState,

			Channel1Vol = Channel1Vol,
			Channel2Vol = Channel2Vol,
			PokeyVol = PokeyVol,

			NtscOverscan = NtscOverscan.ToInterop(),
			PalOverscan = PalOverscan.ToInterop(),
		});
	}

	internal void InitializeDefaults(DefaultKeyMappingType defaultMappings)
	{
		Port1.InitPort1Defaults(defaultMappings, ControllerType.Atari7800Joystick);
		Port1.Type = ControllerType.Atari7800Joystick;
		Port2.InitPort2Defaults();
		Port2.Type = ControllerType.Atari7800Joystick;
		Switches.InitDefaults<AtariKeyMapping>(defaultMappings, ControllerType.Atari7800Switches);
	}
}

//Mirrors Atari7800Config in Core/Shared/SettingTypes.h
[StructLayout(LayoutKind.Sequential)]
public struct InteropAtari7800Config
{
	public InteropControllerConfig Port1;
	public InteropControllerConfig Port2;
	public InteropControllerConfig Switches;

	[MarshalAs(UnmanagedType.I1)] public bool AutoDetectControllers;
	[MarshalAs(UnmanagedType.I1)] public bool AllowInvalidInput;

	[MarshalAs(UnmanagedType.I1)] public bool LeftDifficultyA;
	[MarshalAs(UnmanagedType.I1)] public bool RightDifficultyA;

	public ConsoleRegion Region;
	public RamState RamPowerOnState;

	public UInt32 Channel1Vol;
	public UInt32 Channel2Vol;
	public UInt32 PokeyVol;

	public InteropOverscanDimensions NtscOverscan;
	public InteropOverscanDimensions PalOverscan;
}
