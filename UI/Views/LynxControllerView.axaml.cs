using Avalonia.Controls;
using Avalonia.Markup.Xaml;

namespace Mesen.Views;

public class LynxControllerView : UserControl
{
	public LynxControllerView()
	{
		InitializeComponent();
	}

	private void InitializeComponent()
	{
		AvaloniaXamlLoader.Load(this);
	}
}
