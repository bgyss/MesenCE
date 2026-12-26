using CommunityToolkit.Mvvm.ComponentModel;
using Mesen.Interop;
using System;
using System.Runtime.InteropServices;

namespace Mesen.Config;

public partial class Atari2600Config : BaseConfig<Atari2600Config>
{
	[ObservableProperty] public partial ConsoleOverrideConfig ConfigOverrides { get; set; } = new();

	[ObservableProperty] public partial AtariControllerConfig Port1 { get; set; } = new();
	[ObservableProperty] public partial AtariControllerConfig Port2 { get; set; } = new();
	[ObservableProperty] public partial AtariControllerConfig Switches { get; set; } = new();

	[ObservableProperty] public partial bool AutoDetectControllers { get; set; } = true;
	[ObservableProperty] public partial bool AllowInvalidInput { get; set; } = false;

	[ObservableProperty] public partial bool BlackAndWhite { get; set; } = false;
	[ObservableProperty] public partial bool LeftDifficultyA { get; set; } = false;
	[ObservableProperty] public partial bool RightDifficultyA { get; set; } = false;

	[ObservableProperty] public partial Atari2600TvFormat TvFormat { get; set; } = Atari2600TvFormat.Auto;
	[ObservableProperty] public partial RamState RamPowerOnState { get; set; } = RamState.Random;
	[ObservableProperty] public partial Atari2600BlendMode BlendFrames { get; set; } = Atari2600BlendMode.Auto;

	[ObservableProperty][MinMax(0, 100)] public partial UInt32 Channel1Vol { get; set; } = 100;
	[ObservableProperty][MinMax(0, 100)] public partial UInt32 Channel2Vol { get; set; } = 100;

	[ObservableProperty] public partial OverscanConfig NtscOverscan { get; set; } = new();
	[ObservableProperty] public partial OverscanConfig PalOverscan { get; set; } = new();

	public void ApplyConfig()
	{
		ConfigApi.SetAtari2600Config(new InteropAtari2600Config() {
			Port1 = Port1.ToInterop(),
			Port2 = Port2.ToInterop(),
			Switches = Switches.ToInterop(ControllerType.AtariSwitches),

			AutoDetectControllers = AutoDetectControllers,
			AllowInvalidInput = AllowInvalidInput,

			BlackAndWhite = BlackAndWhite,
			LeftDifficultyA = LeftDifficultyA,
			RightDifficultyA = RightDifficultyA,

			TvFormat = TvFormat,
			RamPowerOnState = RamPowerOnState,
			BlendFrames = BlendFrames,

			Channel1Vol = Channel1Vol,
			Channel2Vol = Channel2Vol,

			NtscOverscan = NtscOverscan.ToInterop(),
			PalOverscan = PalOverscan.ToInterop(),
		});
	}

	internal void InitializeDefaults(DefaultKeyMappingType defaultMappings)
	{
		Port1.InitPort1Defaults(defaultMappings, ControllerType.AtariJoystick);
		Port1.Type = ControllerType.AtariJoystick;
		Port2.InitPort2Defaults();
		Port2.Type = ControllerType.AtariJoystick;
		Switches.InitDefaults<AtariKeyMapping>(defaultMappings, ControllerType.AtariSwitches);
	}
}

//Mirrors Atari2600TvFormat in Core/Shared/SettingTypes.h
public enum Atari2600TvFormat
{
	Auto,
	Ntsc,
	Pal,
	Secam,
	Pal60
}

//Mirrors Atari2600BlendMode in Core/Shared/SettingTypes.h
public enum Atari2600BlendMode
{
	Auto,
	Always,
	Never
}

//Mirrors Atari2600Config in Core/Shared/SettingTypes.h
[StructLayout(LayoutKind.Sequential)]
public struct InteropAtari2600Config
{
	public InteropControllerConfig Port1;
	public InteropControllerConfig Port2;
	public InteropControllerConfig Switches;

	[MarshalAs(UnmanagedType.I1)] public bool AutoDetectControllers;
	[MarshalAs(UnmanagedType.I1)] public bool AllowInvalidInput;

	[MarshalAs(UnmanagedType.I1)] public bool BlackAndWhite;
	[MarshalAs(UnmanagedType.I1)] public bool LeftDifficultyA;
	[MarshalAs(UnmanagedType.I1)] public bool RightDifficultyA;

	public Atari2600TvFormat TvFormat;
	public RamState RamPowerOnState;
	public Atari2600BlendMode BlendFrames;

	public UInt32 Channel1Vol;
	public UInt32 Channel2Vol;

	public InteropOverscanDimensions NtscOverscan;
	public InteropOverscanDimensions PalOverscan;
}
