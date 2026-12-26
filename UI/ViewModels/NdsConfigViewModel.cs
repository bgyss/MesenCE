using Avalonia;
using Avalonia.Controls;
using Avalonia.VisualTree;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Mesen.Config;
using Mesen.Utilities;
using Mesen.Windows;

namespace Mesen.ViewModels
{
	public partial class NdsConfigViewModel : DisposableViewModel
	{
		[ObservableProperty] public partial NdsConfig Config { get; set; }
		[ObservableProperty] public partial NdsConfig OriginalConfig { get; set; }

		public IRelayCommand SetupPlayer { get; }

		public NdsConfigViewModel()
		{
			Config = ConfigManager.Config.Nds;
			OriginalConfig = Config.Clone();

			SetupPlayer = new RelayCommand<Button>(btn => this.OpenSetup(btn!));

			if(Design.IsDesignMode) {
				return;
			}

			AddDisposable(ReactiveHelper.RegisterRecursiveObserver(Config, (s, e) => {
				Config.ApplyConfig();
				ConfigManager.Config.Video.ApplyConfig();
			}));
		}

		private async void OpenSetup(Button btn)
		{
			PixelPoint startPosition = btn.PointToScreen(new Point(-7, btn.Bounds.Height));
			ControllerConfigWindow wnd = new ControllerConfigWindow();
			ControllerConfig cfg = Config.Controller.Clone();
			wnd.DataContext = new ControllerConfigViewModel(ControllerType.NdsController, cfg, Config.Controller, 0);

			if(await wnd.ShowDialogAtPosition<bool>(btn.GetWindow(), startPosition)) {
				Config.Controller = cfg;
			}
		}
	}
}
