using System;

namespace Mesen.Debugger.Utilities;

public enum MemorySearchFormat
{
	Hex,
	Signed,
	Unsigned,
}

public enum MemorySearchValueSize
{
	Byte = 1,
	Word = 2,
	Dword = 4,
}

/// <summary>
/// How the memory search window reads and displays values. The values are 64-bit: an int can't contain all the unsigned 32-bit values.
/// </summary>
public readonly record struct MemorySearchValueType(MemorySearchValueSize Size, MemorySearchFormat Format, bool IsBigEndian = false)
{
	private int Bits => (int)Size * 8;

	public long MinValue => Format == MemorySearchFormat.Signed ? -(1L << (Bits - 1)) : 0;
	public long MaxValue => Format == MemorySearchFormat.Signed ? (1L << (Bits - 1)) - 1 : (1L << Bits) - 1;

	/// <summary>Reads a value - what is past the end of the memory counts as 0</summary>
	public long Read(byte[] memory, int address)
	{
		uint value = 0;
		for(int i = 0; i < (int)Size && address + i < memory.Length; i++) {
			value |= (uint)memory[address + i] << ((IsBigEndian ? (int)Size - 1 - i : i) * 8);
		}
		return Convert(value);
	}

	/// <summary>Returns the value that has the same bits in this size and format, e.g. 255 for -1 (unsigned, 8-bit)</summary>
	public long Convert(long value)
	{
		if(Format == MemorySearchFormat.Signed) {
			return Size switch {
				MemorySearchValueSize.Byte => (sbyte)value,
				MemorySearchValueSize.Word => (short)value,
				_ => (int)value
			};
		} else {
			return value & MaxValue;
		}
	}

	public string ToText(long value)
	{
		return Format == MemorySearchFormat.Hex ? value.ToString("X" + (int)Size * 2) : value.ToString();
	}
}
