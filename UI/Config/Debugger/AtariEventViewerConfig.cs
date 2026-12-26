using Avalonia.Media;
using CommunityToolkit.Mvvm.ComponentModel;
using Mesen.Interop;
using Mesen.ViewModels;

namespace Mesen.Config
{
	public partial class AtariEventViewerConfig : ViewModelBase
	{
		[ObservableProperty] public partial EventViewerCategoryCfg TiaSyncWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xF4, 0xF4, 0x7A));
		[ObservableProperty] public partial EventViewerCategoryCfg TiaColorWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xC9, 0x29, 0x29));
		[ObservableProperty] public partial EventViewerCategoryCfg TiaPlayfieldWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xB4, 0x7A, 0xDA));
		[ObservableProperty] public partial EventViewerCategoryCfg TiaObjectWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0x4A, 0x7C, 0xD9));
		[ObservableProperty] public partial EventViewerCategoryCfg TiaPositionWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0x53, 0xD7, 0x44));
		[ObservableProperty] public partial EventViewerCategoryCfg TiaAudioWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xFF, 0x5E, 0x5E));
		[ObservableProperty] public partial EventViewerCategoryCfg TiaRead { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xD1, 0xDD, 0x42));

		[ObservableProperty] public partial EventViewerCategoryCfg RiotWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0x00, 0x75, 0x97));
		[ObservableProperty] public partial EventViewerCategoryCfg RiotRead { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0x9F, 0x93, 0xC6));

		[ObservableProperty] public partial EventViewerCategoryCfg MariaSyncWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xF4, 0xF4, 0x7A));
		[ObservableProperty] public partial EventViewerCategoryCfg MariaColorWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xC9, 0x29, 0x29));
		[ObservableProperty] public partial EventViewerCategoryCfg MariaListWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0x4A, 0x7C, 0xD9));
		[ObservableProperty] public partial EventViewerCategoryCfg MariaRead { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0x53, 0xD7, 0x44));

		[ObservableProperty] public partial EventViewerCategoryCfg PokeyWrite { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xB4, 0x7A, 0xDA));
		[ObservableProperty] public partial EventViewerCategoryCfg PokeyRead { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xFF, 0xA0, 0x40));

		[ObservableProperty] public partial EventViewerCategoryCfg Irq { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xC4, 0xF4, 0x7A));
		[ObservableProperty] public partial EventViewerCategoryCfg Nmi { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0xF4, 0xF4, 0x7A));
		[ObservableProperty] public partial EventViewerCategoryCfg MarkedBreakpoints { get; set; } = new EventViewerCategoryCfg(Color.FromRgb(0x18, 0x98, 0xE4));

		[ObservableProperty] public partial bool ShowPreviousFrameEvents { get; set; } = true;

		public InteropAtariEventViewerConfig ToInterop()
		{
			return new InteropAtariEventViewerConfig() {
				Irq = this.Irq,
				Nmi = this.Nmi,
				MarkedBreakpoints = this.MarkedBreakpoints,

				TiaSyncWrite = this.TiaSyncWrite,
				TiaColorWrite = this.TiaColorWrite,
				TiaPlayfieldWrite = this.TiaPlayfieldWrite,
				TiaObjectWrite = this.TiaObjectWrite,
				TiaPositionWrite = this.TiaPositionWrite,
				TiaAudioWrite = this.TiaAudioWrite,
				TiaRead = this.TiaRead,

				RiotWrite = this.RiotWrite,
				RiotRead = this.RiotRead,

				MariaSyncWrite = this.MariaSyncWrite,
				MariaColorWrite = this.MariaColorWrite,
				MariaListWrite = this.MariaListWrite,
				MariaRead = this.MariaRead,

				PokeyWrite = this.PokeyWrite,
				PokeyRead = this.PokeyRead,

				ShowPreviousFrameEvents = this.ShowPreviousFrameEvents
			};
		}
	}
}
