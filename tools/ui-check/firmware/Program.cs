//Checks how the application takes a console's BIOS: from the file itself or from a zip file (FirmwareHelper)
using Mesen.Config;
using Mesen.Interop;
using Mesen.Utilities;
using System;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Security.Cryptography;

int checks = 0;
int errors = 0;

void Check(string name, object? value, object? expected)
{
	checks++;
	if(!Equals(value, expected)) {
		errors++;
		Console.WriteLine($"ERROR {name}: {value ?? "null"}, expected {expected ?? "null"}");
	}
}

string folder = Path.Combine(Path.GetTempPath(), "mesen-firmware-" + Guid.NewGuid().ToString("N"));
ConfigManager.FirmwareFolder = Path.Combine(folder, "Firmware");
Directory.CreateDirectory(ConfigManager.FirmwareFolder);
string destination = Path.Combine(ConfigManager.FirmwareFolder, "bios.bin");

byte[] CreateData(int size, int seed)
{
	byte[] data = new byte[size];
	new Random(seed).NextBytes(data);
	return data;
}

string CreateFile(string name, byte[] data)
{
	string path = Path.Combine(folder, name);
	File.WriteAllBytes(path, data);
	return path;
}

string CreateZip(string name, params (string Name, byte[] Data)[] files)
{
	string path = Path.Combine(folder, name);
	using ZipArchive zip = ZipFile.Open(path, ZipArchiveMode.Create);
	foreach((string entryName, byte[] data) in files) {
		using Stream stream = zip.CreateEntry(entryName).Open();
		stream.Write(data);
	}
	return path;
}

//The result is the content of the BIOS in the application's folder
void Select(string name, string file, byte[]? expected, string expectedMessages, DialogResult answer = DialogResult.OK, bool? expectedResult = null)
{
	MesenMsgBox.Messages.Clear();
	MesenMsgBox.Answer = answer;
	bool result = FirmwareHelper.SelectFirmwareFile(FirmwareType.Test, file, null).Result;
	byte[]? data = File.Exists(destination) ? File.ReadAllBytes(destination) : null;
	Check(name + ": selected", result, expectedResult ?? expected != null);
	Check(name + ": content", data != null ? Convert.ToHexString(SHA256.HashData(data)) : null, expected != null ? Convert.ToHexString(SHA256.HashData(expected)) : null);
	Check(name + ": messages", string.Join(", ", MesenMsgBox.Messages), expectedMessages);
}

void Delete() => File.Delete(destination);

byte[] known = CreateData(0x80000, 1);
byte[] unknown = CreateData(0x80000, 2);
byte[] small = CreateData(1000, 3);
FirmwareTypeExtensions.Known = new("bios.bin", "other.bin") { new(0x80000, Convert.ToHexString(SHA256.HashData(known))) };

Select("file", CreateFile("a.bin", known), known, "");
Delete();
Select("other file", CreateFile("b.bin", unknown), unknown, "FirmwareMismatch");
Delete();
Select("other file, refused", Path.Combine(folder, "b.bin"), null, "FirmwareMismatch", DialogResult.Cancel);
Select("wrong size", CreateFile("c.bin", small), null, "FirmwareFileWrongSize 524288 1000");

Select("zip", CreateZip("a.zip", ("readme.txt", small), ("bios/a.bin", known)), known, "");
Delete();
Select("zip with two files of this size", CreateZip("b.zip", ("b.bin", unknown), ("a.bin", known)), known, "");
Delete();
Select("zip with another file", CreateZip("c.ZIP", ("b.bin", unknown), ("d.bin", CreateData(0x80000, 4))), unknown, "FirmwareMismatch");
Select("existing file, kept", Path.Combine(folder, "a.zip"), unknown, "OverwriteFirmware", DialogResult.Cancel, true);
Select("existing file, replaced", Path.Combine(folder, "a.zip"), known, "OverwriteFirmware");
Delete();
Select("zip without the file", CreateZip("d.zip", ("c.bin", small)), null, "FirmwareNotInZip 524288");
Select("empty zip", CreateZip("e.zip"), null, "FirmwareNotInZip 524288");
Select("not a zip", CreateFile("f.zip", small), null, "FirmwareNotInZip 524288");
byte[] damaged = File.ReadAllBytes(Path.Combine(folder, "a.zip"));
Array.Clear(damaged, 2000, 1000);
Select("damaged zip", CreateFile("g.zip", damaged.Take(damaged.Length - 200000).ToArray()), null, "FirmwareNotInZip 524288");

//(A zip file can have the size of the BIOS: it's used as it is)
byte[] zipOfThisSize = new byte[0x80000];
File.ReadAllBytes(Path.Combine(folder, "d.zip")).CopyTo(zipOfThisSize, 0);
Select("zip with the size of the BIOS", CreateFile("h.zip", zipOfThisSize), zipOfThisSize, "FirmwareMismatch");

Directory.Delete(folder, true);
Console.WriteLine($"{checks} checks, {errors} errors");
return errors == 0 ? 0 : 1;
