using Avalonia.Controls;
using Avalonia.Markup.Xaml;

namespace Mesen.Views;

public class Atari2600ConfigView : UserControl
{
	public Atari2600ConfigView()
	{
		InitializeComponent();
	}

	private void InitializeComponent()
	{
		AvaloniaXamlLoader.Load(this);
	}
}
