using Avalonia.Controls;
using Avalonia.Rendering;
using Mesen.Config;
using Mesen.Interop;
using Mesen.Localization;
using Mesen.Windows;
using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Threading.Tasks;

namespace Mesen.Utilities
{
	public static class FirmwareHelper
	{
		public static string GetFileHash(string filename)
		{
			byte[]? fileData = FileHelper.ReadAllBytes(filename);
			return fileData != null ? GetHash(fileData) : "";
		}

		private static string GetHash(byte[] data)
		{
			return Convert.ToHexString(SHA256.HashData(data));
		}

		/// <summary>Finds the firmware in a zip file: returns null when no file has the correct size</summary>
		private static byte[]? ReadFromZip(string zipFile, FirmwareFiles knownFirmwares)
		{
			byte[]? result = null;
			try {
				using ZipArchive zip = ZipFile.OpenRead(zipFile);
				foreach(ZipArchiveEntry entry in zip.Entries.Where(entry => knownFirmwares.Any(f => f.Size == entry.Length))) {
					byte[] data = new byte[entry.Length];
					using(Stream stream = entry.Open()) {
						stream.ReadExactly(data);
					}

					string hash = GetHash(data);
					if(knownFirmwares.Any(f => f.Hashes.Contains(hash))) {
						return data;
					}
					result ??= data;
				}
			} catch(Exception) {
				//Not a valid zip file
			}
			return result;
		}

		public static async Task RequestFirmwareFile(MissingFirmwareMessage msg)
		{
			string filename = Marshal.PtrToStringUTF8(msg.Filename) ?? "";
			Window? wnd = ApplicationHelper.GetMainWindow();

			if(await MesenMsgBox.Show(wnd, "FirmwareNotFound", MessageBoxButtons.OKCancel, MessageBoxIcon.Question, ResourceHelper.GetEnumText(msg.Firmware), filename, msg.Size.ToString()) == DialogResult.OK) {
				while(true) {
					string? selectedFile = await FileDialogHelper.OpenFile(null, wnd, FileDialogHelper.FirmwareExt);
					if(selectedFile != null) {
						try {
							if(await SelectFirmwareFile(msg.Firmware, selectedFile, ApplicationHelper.GetMainWindow())) {
								break;
							}
						} catch(Exception ex) {
							await MesenMsgBox.ShowException(ex);
						}
					} else {
						break;
					}
				}
			}
		}

		public static async Task<bool> SelectFirmwareFile(FirmwareType type, string selectedFile, Window? wnd)
		{
			FirmwareFiles knownFirmwares = type.GetFirmwareInfo();

			long fileSize = new FileInfo(selectedFile).Length;
			byte[]? zipData = null;
			if(!knownFirmwares.Any(f => f.Size == fileSize)) {
				string requiredSize = knownFirmwares[0].Size.ToString();
				if(Path.GetExtension(selectedFile).Equals("." + FileDialogHelper.ZipExt, StringComparison.OrdinalIgnoreCase)) {
					zipData = ReadFromZip(selectedFile, knownFirmwares);
					if(zipData == null) {
						await MesenMsgBox.Show(wnd, "FirmwareNotInZip", MessageBoxButtons.OK, MessageBoxIcon.Error, requiredSize);
						return false;
					}
					fileSize = zipData.Length;
				} else {
					await MesenMsgBox.Show(wnd, "FirmwareFileWrongSize", MessageBoxButtons.OK, MessageBoxIcon.Error, requiredSize, fileSize.ToString());
					return false;
				}
			}

			string fileHash = zipData != null ? GetHash(zipData) : GetFileHash(selectedFile);
			bool hashMatches = false;
			foreach(FirmwareFileInfo knownFirmware in knownFirmwares) {
				if(Array.IndexOf(knownFirmware.Hashes, fileHash) >= 0 || (knownFirmware.Hashes.Length == 0 && knownFirmware.Size == fileSize)) {
					hashMatches = true;
					break;
				}
			}

			if(!hashMatches) {
				if(await MesenMsgBox.Show(wnd, "FirmwareMismatch", MessageBoxButtons.OKCancel, MessageBoxIcon.Warning, ResourceHelper.GetEnumText(type), knownFirmwares[0].Hashes[0], fileHash) != DialogResult.OK) {
					//Files don't match and user cancelled the action, retry
					return false;
				}
			}

			string destination = Path.Combine(ConfigManager.FirmwareFolder, knownFirmwares.Names[0]);
			if(selectedFile != destination) {
				if(File.Exists(destination)) {
					if(await MesenMsgBox.Show(wnd, "OverwriteFirmware", MessageBoxButtons.OKCancel, MessageBoxIcon.Warning, destination) != DialogResult.OK) {
						//Don't overwrite the existing file
						return true;
					}
				}
				if(zipData != null) {
					File.WriteAllBytes(destination, zipData);
				} else {
					File.Copy(selectedFile, destination, true);
				}
			}
			return true;
		}
	}
}
