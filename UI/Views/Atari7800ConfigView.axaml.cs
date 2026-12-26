using Avalonia.Controls;
using Avalonia.Markup.Xaml;

namespace Mesen.Views;

public class Atari7800ConfigView : UserControl
{
	public Atari7800ConfigView()
	{
		InitializeComponent();
	}

	private void InitializeComponent()
	{
		AvaloniaXamlLoader.Load(this);
	}
}
