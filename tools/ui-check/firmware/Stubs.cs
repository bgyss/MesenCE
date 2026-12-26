//What FirmwareHelper needs from the rest of the application, so that it can be checked without a window
using Mesen.Interop;
using System;
using System.Collections.Generic;
using System.IO;
using System.Threading.Tasks;

namespace Avalonia.Controls
{
	public class Window { }
}

namespace Avalonia.Rendering { }
namespace Mesen.Windows { }

namespace Mesen.Config
{
	public static class ConfigManager
	{
		public static string FirmwareFolder = "";
	}
}

namespace Mesen.Localization
{
	public static class ResourceHelper
	{
		public static string GetEnumText(Enum value) => value.ToString();
	}
}

namespace Mesen.Interop
{
	public enum FirmwareType { Test }

	public struct MissingFirmwareMessage
	{
		public IntPtr Filename;
		public FirmwareType Firmware;
		public uint Size;
		public uint AltSize;
	}

	public class FirmwareFiles : List<FirmwareFileInfo>
	{
		public string[] Names;
		public FirmwareFiles(params string[] names) { Names = names; }
	}

	public record FirmwareFileInfo
	{
		public int Size;
		public string[] Hashes;

		public FirmwareFileInfo(int size, params string[] hashes)
		{
			Size = size;
			Hashes = hashes;
		}
	}

	public static class FirmwareTypeExtensions
	{
		public static FirmwareFiles Known = new();
		public static FirmwareFiles GetFirmwareInfo(this FirmwareType type) => Known;
	}
}

namespace Mesen.Utilities
{
	public enum MessageBoxButtons { OK, OKCancel }
	public enum MessageBoxIcon { Error, Warning, Question }
	public enum DialogResult { OK, Cancel }

	public static class MesenMsgBox
	{
		//The messages, and what the user answers
		public static List<string> Messages = new();
		public static DialogResult Answer = DialogResult.OK;

		public static Task<DialogResult> Show(Avalonia.Controls.Window? wnd, string message, MessageBoxButtons buttons, MessageBoxIcon icon, params string[] args)
		{
			Messages.Add(message + (message == "FirmwareMismatch" || message == "OverwriteFirmware" ? "" : " " + string.Join(" ", args)));
			return Task.FromResult(buttons == MessageBoxButtons.OK ? DialogResult.OK : Answer);
		}

		public static Task ShowException(Exception ex) => throw ex;
	}

	public static class ApplicationHelper
	{
		public static Avalonia.Controls.Window? GetMainWindow() => null;
	}

	public static class FileHelper
	{
		public static byte[]? ReadAllBytes(string filename) => File.ReadAllBytes(filename);
	}

	public static class FileDialogHelper
	{
		public const string FirmwareExt = "[[FIRMWAREFILES]]";
		public const string ZipExt = "zip";
		public static Task<string?> OpenFile(string? folder, Avalonia.Controls.Window? wnd, params string[] extensions) => Task.FromResult<string?>(null);
	}
}
