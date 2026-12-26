//The small part of Avalonia that MesenNumericTextBox and HexConverter need, so that they can be checked without a window
//and without downloading packages. Properties and the dispatcher work like Avalonia's for what is used here.
using System;
using System.Collections.Generic;

namespace Avalonia
{
	public class AvaloniaPropertyChangedEventArgs : EventArgs { }

	public class PropertyChanges
	{
		private readonly List<Action<AvaloniaObject, AvaloniaPropertyChangedEventArgs>> _handlers = new();

		public void AddClassHandler<T>(Action<T, AvaloniaPropertyChangedEventArgs> handler) where T : AvaloniaObject
		{
			_handlers.Add((sender, e) => { if(sender is T target) { handler(target, e); } });
		}

		public void Raise(AvaloniaObject sender)
		{
			foreach(var handler in _handlers) {
				handler(sender, new());
			}
		}
	}

	public class AvaloniaProperty
	{
		public PropertyChanges Changed { get; } = new();

		public static StyledProperty<TValue> Register<TOwner, TValue>(string name, TValue defaultValue = default!, bool inherits = false, Data.BindingMode defaultBindingMode = Data.BindingMode.OneWay)
		{
			return new StyledProperty<TValue>(defaultValue);
		}
	}

	public class StyledProperty<T>(T defaultValue) : AvaloniaProperty
	{
		public T DefaultValue { get; } = defaultValue;
	}

	public class AvaloniaObject
	{
		private readonly Dictionary<AvaloniaProperty, object?> _values = new();

		//For the test's bindings, which are updated after the handlers of the class
		public event Action<AvaloniaProperty>? PropertyChanged;

		public T GetValue<T>(StyledProperty<T> property)
		{
			return _values.TryGetValue(property, out object? value) ? (T)value! : property.DefaultValue;
		}

		public void SetValue<T>(StyledProperty<T> property, T value)
		{
			if(!EqualityComparer<T>.Default.Equals(GetValue(property), value)) {
				_values[property] = value;
				property.Changed.Raise(this);
				PropertyChanged?.Invoke(property);
			}
		}
	}
}

namespace Avalonia.Data
{
	public enum BindingMode { OneWay, TwoWay }
}

namespace Avalonia.Data.Converters
{
	public interface IValueConverter
	{
		object Convert(object? value, Type targetType, object? parameter, System.Globalization.CultureInfo culture);
		object ConvertBack(object? value, Type targetType, object? parameter, System.Globalization.CultureInfo culture);
	}
}

namespace Avalonia.Interactivity
{
	public class RoutedEventArgs : EventArgs
	{
		public bool Handled { get; set; }
	}
}

namespace Avalonia.Input
{
	public class TextInputEventArgs : Interactivity.RoutedEventArgs
	{
		public string? Text { get; set; }
	}

	public class FocusChangedEventArgs : Interactivity.RoutedEventArgs { }
}

namespace Avalonia.Styling { }

namespace Avalonia.Threading
{
	public class Dispatcher
	{
		public static Dispatcher UIThread { get; } = new();
		private readonly Queue<Action> _actions = new();

		public void Post(Action action) => _actions.Enqueue(action);

		public void Run()
		{
			for(int i = 0; _actions.Count > 0; i++) {
				if(i > 1000) {
					throw new Exception("the updates never end");
				}
				_actions.Dequeue()();
			}
		}
	}
}

namespace Avalonia.Controls
{
	using Avalonia.Input;

	public class TextBox : AvaloniaObject
	{
		public static readonly StyledProperty<string?> TextProperty = AvaloniaProperty.Register<TextBox, string?>(nameof(Text));

		private bool _allSelected;

		protected virtual Type StyleKeyOverride => GetType();

		public bool IsInitialized { get; private set; }
		public int MaxLength { get; set; }
		public string? Text { get => GetValue(TextProperty); set => SetValue(TextProperty, value); }

		public void Initialize()
		{
			IsInitialized = true;
			OnInitialized();
		}

		public void Focus() => OnGotFocus(new());
		public void LeaveFocus() => OnLostFocus(new());

		//Like the user, one key at a time
		public void Type(string text)
		{
			foreach(char c in text) {
				OnTextInput(new() { Text = c.ToString() });
				Threading.Dispatcher.UIThread.Run();
			}
		}

		protected void SelectAll() => _allSelected = true;

		protected virtual void OnInitialized() { }
		protected virtual void OnGotFocus(FocusChangedEventArgs e) { }
		protected virtual void OnLostFocus(FocusChangedEventArgs e) { }

		protected virtual void OnTextInput(TextInputEventArgs e)
		{
			string text = _allSelected ? "" : (Text ?? "");
			_allSelected = false;
			if(MaxLength == 0 || text.Length < MaxLength) {
				Text = text + e.Text;
			}
		}
	}
}
