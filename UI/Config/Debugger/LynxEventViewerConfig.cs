using Avalonia.Media;
using CommunityToolkit.Mvvm.ComponentModel;
using Mesen.Interop;
using Mesen.ViewModels;

namespace Mesen.Config
{
	public partial class LynxEventViewerConfig : ViewModelBase
	{
		[ObservableProperty] public partial EventViewerCategoryCfg SuzySpriteWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0x4A, 0x7C, 0xD9));
		[ObservableProperty] public partial EventViewerCategoryCfg SuzyMathWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0x9F, 0x93, 0xC6));
		[ObservableProperty] public partial EventViewerCategoryCfg SuzyRead { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0x53, 0xD7, 0x44));
		[ObservableProperty] public partial EventViewerCategoryCfg CartAccess { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0x00, 0x75, 0x97));

		[ObservableProperty] public partial EventViewerCategoryCfg MikeyTimerWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xF4, 0xF4, 0x7A));
		[ObservableProperty] public partial EventViewerCategoryCfg MikeyAudioWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xFF, 0x5E, 0x5E));
		[ObservableProperty] public partial EventViewerCategoryCfg MikeyDisplayWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xB4, 0x7A, 0xDA));
		[ObservableProperty] public partial EventViewerCategoryCfg MikeyPaletteWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xC9, 0x29, 0x29));
		[ObservableProperty] public partial EventViewerCategoryCfg MikeySystemWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xFF, 0xA0, 0x40));
		[ObservableProperty] public partial EventViewerCategoryCfg MikeyRead { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xD1, 0xDD, 0x42));

		[ObservableProperty] public partial EventViewerCategoryCfg Irq { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xC4, 0xF4, 0x7A));
		[ObservableProperty] public partial EventViewerCategoryCfg MarkedBreakpoints { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0x18, 0x98, 0xE4));

		[ObservableProperty] public partial bool ShowPreviousFrameEvents { get; set; } = true;

		public InteropLynxEventViewerConfig ToInterop()
		{
			return new InteropLynxEventViewerConfig() {
				Irq = this.Irq,
				MarkedBreakpoints = this.MarkedBreakpoints,

				SuzySpriteWrite = this.SuzySpriteWrite,
				SuzyMathWrite = this.SuzyMathWrite,
				SuzyRead = this.SuzyRead,
				CartAccess = this.CartAccess,

				MikeyTimerWrite = this.MikeyTimerWrite,
				MikeyAudioWrite = this.MikeyAudioWrite,
				MikeyDisplayWrite = this.MikeyDisplayWrite,
				MikeyPaletteWrite = this.MikeyPaletteWrite,
				MikeySystemWrite = this.MikeySystemWrite,
				MikeyRead = this.MikeyRead,

				ShowPreviousFrameEvents = this.ShowPreviousFrameEvents
			};
		}
	}
}
