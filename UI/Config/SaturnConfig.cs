using CommunityToolkit.Mvvm.ComponentModel;
using Mesen.Interop;
using System.Runtime.InteropServices;

namespace Mesen.Config;

public partial class SaturnConfig : BaseConfig<SaturnConfig>
{
	[ObservableProperty] public partial ConsoleOverrideConfig ConfigOverrides { get; set; } = new();

	[ObservableProperty] public partial SaturnControllerConfig Port1 { get; set; } = new();
	[ObservableProperty] public partial SaturnControllerConfig Port2 { get; set; } = new();

	[ObservableProperty] public partial SaturnRegion Region { get; set; } = SaturnRegion.Auto;
	[ObservableProperty] public partial SaturnCartridge Cartridge { get; set; } = SaturnCartridge.Auto;
	[ObservableProperty] public partial SaturnCacheMode CacheMode { get; set; } = SaturnCacheMode.Auto;
	[ObservableProperty] public partial SaturnLanguage Language { get; set; } = SaturnLanguage.English;

	[ObservableProperty] public partial SaturnDeinterlaceMode DeinterlaceMode { get; set; } = SaturnDeinterlaceMode.Weave;
	[ObservableProperty] public partial bool TransparentMeshes { get; set; } = false;
	[ObservableProperty] public partial bool BlendPixels { get; set; } = false;
	[ObservableProperty] public partial bool BlendFrames { get; set; } = false;

	public void ApplyConfig()
	{
		ConfigApi.SetSaturnConfig(new InteropSaturnConfig() {
			Port1 = Port1.ToInterop(),
			Port2 = Port2.ToInterop(),

			Region = Region,
			Cartridge = Cartridge,
			CacheMode = CacheMode,
			Language = Language,
			DeinterlaceMode = DeinterlaceMode,

			TransparentMeshes = TransparentMeshes,
			BlendPixels = BlendPixels,
			BlendFrames = BlendFrames,
		});
	}

	internal void InitializeDefaults(DefaultKeyMappingType defaultMappings)
	{
		Port1.InitDefaults<SaturnKeyMapping>(defaultMappings, ControllerType.SaturnController);
		Port2.Type = ControllerType.SaturnController;
	}
}

//Mirrors SaturnConfig in Core/Shared/SettingTypes.h
[StructLayout(LayoutKind.Sequential)]
public struct InteropSaturnConfig
{
	public InteropControllerConfig Port1;
	public InteropControllerConfig Port2;

	public SaturnRegion Region;
	public SaturnCartridge Cartridge;
	public SaturnCacheMode CacheMode;
	public SaturnLanguage Language;
	public SaturnDeinterlaceMode DeinterlaceMode;

	[MarshalAs(UnmanagedType.I1)] public bool TransparentMeshes;
	[MarshalAs(UnmanagedType.I1)] public bool BlendPixels;
	[MarshalAs(UnmanagedType.I1)] public bool BlendFrames;
}

//The console's region codes
public enum SaturnRegion
{
	Auto = 0,
	Japan = 1,
	AsiaNtsc = 2,
	NorthAmerica = 4,
	LatinAmericaNtsc = 5,
	Korea = 6,
	AsiaPal = 10,
	Europe = 12,
	LatinAmericaPal = 13
}

public enum SaturnCartridge
{
	Auto = 0,
	None = 1,
	BackupRam = 2,
	Ram1M = 3,
	Ram4M = 4
}

public enum SaturnCacheMode
{
	Auto = 0,
	Fast = 1,
	Accurate = 2
}

public enum SaturnLanguage
{
	English = 0,
	German = 1,
	French = 2,
	Spanish = 3,
	Italian = 4,
	Japanese = 5
}

public enum SaturnDeinterlaceMode
{
	Weave = 0,
	Bob = 1,
	Blend = 2,
	Progressive = 3
}
