using Avalonia;
using Avalonia.Controls;
using Avalonia.VisualTree;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Mesen.Config;
using Mesen.Interop;
using Mesen.Utilities;
using Mesen.Windows;
using System;

namespace Mesen.ViewModels
{
	public partial class Atari7800ConfigViewModel : DisposableViewModel
	{
		[ObservableProperty] public partial Atari7800Config Config { get; set; }
		[ObservableProperty] public partial Atari7800Config OriginalConfig { get; set; }

		public IRelayCommand SetupSwitches { get; }

		public Enum[] AvailableControllerTypes => new Enum[] {
			ControllerType.None,
			ControllerType.Atari7800Joystick,
			ControllerType.Atari7800LightGun,
			ControllerType.AtariJoystick,
			ControllerType.AtariPaddles,
			ControllerType.AtariDrivingController,
			ControllerType.AtariKeypad,
		};

		public Enum[] AvailableRegions => new Enum[] {
			ConsoleRegion.Auto,
			ConsoleRegion.Ntsc,
			ConsoleRegion.Pal
		};

		public Atari7800ConfigViewModel()
		{
			Config = ConfigManager.Config.Atari7800;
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
			wnd.DataContext = new ControllerConfigViewModel(ControllerType.Atari7800Switches, cfg, Config.Switches, 0);

			if(await wnd.ShowDialogAtPosition<bool>(btn.GetWindow(), startPosition)) {
				Config.Switches = cfg;
			}
		}
	}
}
