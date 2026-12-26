using CommunityToolkit.Mvvm.ComponentModel;
using Mesen.Interop;
using System;
using System.Runtime.InteropServices;

namespace Mesen.Config;

public partial class NdsConfig : BaseConfig<NdsConfig>
{
	[ObservableProperty] public partial ConsoleOverrideConfig ConfigOverrides { get; set; } = new();

	[ObservableProperty] public partial ControllerConfig Controller { get; set; } = new();

	[ObservableProperty] public partial NdsScreenLayout ScreenLayout { get; set; } = NdsScreenLayout.Vertical;
	[ObservableProperty] public partial bool BlendFrames { get; set; } = false;
	[ObservableProperty] public partial bool EnableThreaded3D { get; set; } = true;
	[ObservableProperty] public partial bool AllowInvalidInput { get; set; } = false;

	[ObservableProperty] public partial NdsLanguage Language { get; set; } = NdsLanguage.English;
	[ObservableProperty] public partial NdsFavoriteColor FavoriteColor { get; set; } = NdsFavoriteColor.Gray;
	[ObservableProperty][MinMax(1, 12)] public partial UInt32 BirthdayMonth { get; set; } = 1;
	[ObservableProperty][MinMax(1, 31)] public partial UInt32 BirthdayDay { get; set; } = 1;

	public void ApplyConfig()
	{
		//The buttons and the touch screen are part of the console
		Controller.Type = ControllerType.NdsController;

		ConfigApi.SetNdsConfig(new InteropNdsConfig() {
			Controller = Controller.ToInterop(),

			ScreenLayout = ScreenLayout,
			BlendFrames = BlendFrames,
			EnableThreaded3D = EnableThreaded3D,
			AllowInvalidInput = AllowInvalidInput,

			Language = Language,
			FavoriteColor = (byte)FavoriteColor,
			BirthdayMonth = (byte)BirthdayMonth,
			BirthdayDay = (byte)BirthdayDay,
		});
	}

	internal void InitializeDefaults(DefaultKeyMappingType defaultMappings)
	{
		Controller.InitDefaults(defaultMappings, ControllerType.NdsController);
	}
}

//Mirrors NdsConfig in Core/Shared/SettingTypes.h
[StructLayout(LayoutKind.Sequential)]
public struct InteropNdsConfig
{
	public InteropControllerConfig Controller;

	public NdsScreenLayout ScreenLayout;
	[MarshalAs(UnmanagedType.I1)] public bool BlendFrames;
	[MarshalAs(UnmanagedType.I1)] public bool EnableThreaded3D;
	[MarshalAs(UnmanagedType.I1)] public bool AllowInvalidInput;

	public NdsLanguage Language;
	public byte FavoriteColor;
	public byte BirthdayMonth;
	public byte BirthdayDay;
}

public enum NdsScreenLayout
{
	Vertical = 0,
	Horizontal = 1
}

public enum NdsLanguage
{
	Japanese = 0,
	English = 1,
	French = 2,
	German = 3,
	Italian = 4,
	Spanish = 5
}

//The 16 colors of the console's menu
public enum NdsFavoriteColor
{
	Gray = 0,
	Brown = 1,
	Red = 2,
	Pink = 3,
	Orange = 4,
	Yellow = 5,
	LimeGreen = 6,
	Green = 7,
	DarkGreen = 8,
	SeaGreen = 9,
	Turquoise = 10,
	Blue = 11,
	DarkBlue = 12,
	Purple = 13,
	Violet = 14,
	Magenta = 15
}
