using Avalonia.Controls;
using CommunityToolkit.Mvvm.ComponentModel;
using Mesen.Config;
using Mesen.Utilities;
using System;

namespace Mesen.ViewModels
{
	public partial class SaturnConfigViewModel : DisposableViewModel
	{
		[ObservableProperty] public partial SaturnConfig Config { get; set; }
		[ObservableProperty] public partial SaturnConfig OriginalConfig { get; set; }
		[ObservableProperty] public partial SaturnConfigTab SelectedTab { get; set; } = 0;

		public Enum[] AvailableControllerTypes => new Enum[] {
			ControllerType.None,
			ControllerType.SaturnController,
			ControllerType.SaturnLightGun,
			ControllerType.SaturnMouse,
		};

		public SaturnConfigViewModel()
		{
			Config = ConfigManager.Config.Saturn;
			OriginalConfig = Config.Clone();

			if(Design.IsDesignMode) {
				return;
			}

			AddDisposable(ReactiveHelper.RegisterRecursiveObserver(Config, (s, e) => {
				Config.ApplyConfig();
				ConfigManager.Config.Video.ApplyConfig();
			}));
		}
	}

	public enum SaturnConfigTab
	{
		General,
		Input,
		Video
	}
}
