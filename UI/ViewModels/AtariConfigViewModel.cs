using CommunityToolkit.Mvvm.ComponentModel;
using Mesen.Utilities;

namespace Mesen.ViewModels
{
	public partial class AtariConfigViewModel : DisposableViewModel
	{
		[ObservableProperty] public partial AtariConfigTab SelectedTab { get; set; } = 0;

		public Atari2600ConfigViewModel Atari2600 { get; }
		public Atari7800ConfigViewModel Atari7800 { get; }
		public LynxConfigViewModel Lynx { get; }

		public AtariConfigViewModel()
		{
			Atari2600 = AddDisposable(new Atari2600ConfigViewModel());
			Atari7800 = AddDisposable(new Atari7800ConfigViewModel());
			Lynx = AddDisposable(new LynxConfigViewModel());
		}
	}

	public enum AtariConfigTab
	{
		Atari2600,
		Atari7800,
		Lynx
	}
}
