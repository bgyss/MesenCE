using Avalonia;
using Avalonia.Controls;
using Avalonia.VisualTree;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Mesen.Config;
using Mesen.Utilities;
using Mesen.Windows;
using System;

namespace Mesen.ViewModels
{
	public partial class Atari2600ConfigViewModel : DisposableViewModel
	{
		[ObservableProperty] public partial Atari2600Config Config { get; set; }
		[ObservableProperty] public partial Atari2600Config OriginalConfig { get; set; }

		public IRelayCommand SetupSwitches { get; }

		public Enum[] AvailableControllerTypes => new Enum[] {
			ControllerType.None,
			ControllerType.AtariJoystick,
			ControllerType.AtariPaddles,
			ControllerType.AtariDrivingController,
			ControllerType.AtariKeypad,
		};

		public Atari2600ConfigViewModel()
		{
			Config = ConfigManager.Config.Atari2600;
			OriginalConfig = Config.Clone();

			SetupSwitches = new RelayCommand<Button>(btn => this.OpenSwitchesSetup(btn!));

			if(Design.IsDesignMode) {
				return;
			}

			AddDisposable(ReactiveHelper.RegisterRecursiveObserver(Config, (s, e) => {
				Config.ApplyConfig();
				ConfigManager.Config.Video.ApplyConfig();
			}));
		}

		private async void OpenSwitchesSetup(Button btn)
		{
			PixelPoint startPosition = btn.PointToScreen(new Point(-7, btn.Bounds.Height));
			ControllerConfigWindow wnd = new ControllerConfigWindow();
			AtariControllerConfig cfg = (AtariControllerConfig)Config.Switches.Clone();
			wnd.DataContext = new ControllerConfigViewModel(ControllerType.AtariSwitches, cfg, Config.Switches, 0);

			if(await wnd.ShowDialogAtPosition<bool>(btn.GetWindow(), startPosition)) {
				Config.Switches = cfg;
			}
		}
	}
}
