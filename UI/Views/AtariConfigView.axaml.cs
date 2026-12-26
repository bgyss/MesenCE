using Avalonia.Controls;
using Avalonia.Markup.Xaml;

namespace Mesen.Views;

public class AtariConfigView : UserControl
{
	public AtariConfigView()
	{
		InitializeComponent();
	}

	private void InitializeComponent()
	{
		AvaloniaXamlLoader.Load(this);
	}
}
