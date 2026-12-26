using System;

namespace Mesen.Interop
{
	public static class CpuTypeExtensions
	{
		public static MemoryType ToMemoryType(this CpuType cpuType)
		{
			return cpuType switch {
				CpuType.Snes => MemoryType.SnesMemory,
				CpuType.Spc => MemoryType.SpcMemory,
				CpuType.NecDsp => MemoryType.NecDspMemory,
				CpuType.Sa1 => MemoryType.Sa1Memory,
				CpuType.Gsu => MemoryType.GsuMemory,
				CpuType.Cx4 => MemoryType.Cx4Memory,
				CpuType.St018 => MemoryType.St018Memory,
				CpuType.Gameboy => MemoryType.GameboyMemory,
				CpuType.Nes => MemoryType.NesMemory,
				CpuType.Pce => MemoryType.PceMemory,
				CpuType.Sms => MemoryType.SmsMemory,
				CpuType.Gba => MemoryType.GbaMemory,
				CpuType.Ws => MemoryType.WsMemory,
				CpuType.MdM68k => MemoryType.MdMemory,
				CpuType.MdZ80 => MemoryType.MdZ80Memory,
				CpuType.McdM68k => MemoryType.McdMemory,
				CpuType.M32xMaster => MemoryType.M32xMasterMemory,
				CpuType.M32xSlave => MemoryType.M32xSlaveMemory,
				CpuType.Atari => MemoryType.AtariMemory,
				CpuType.Lynx => MemoryType.LynxMemory,
				CpuType.NdsArm9 => MemoryType.NdsArm9Memory,
				CpuType.NdsArm7 => MemoryType.NdsArm7Memory,
				CpuType.SaturnMaster => MemoryType.SaturnMasterMemory,
				CpuType.SaturnSlave => MemoryType.SaturnSlaveMemory,
				CpuType.SaturnM68k => MemoryType.SaturnM68kMemory,
				_ => throw new Exception("Invalid CPU type"),
			};
		}

		public static MemoryType GetVramMemoryType(this CpuType cpuType, bool getExtendedRam = false)
		{
			return cpuType switch {
				CpuType.Snes => MemoryType.SnesVideoRam,
				CpuType.Gameboy => MemoryType.GbVideoRam,
				CpuType.Nes => MemoryType.NesPpuMemory,
				CpuType.Pce => getExtendedRam ? MemoryType.PceVideoRamVdc2 : MemoryType.PceVideoRam,
				CpuType.Sms => MemoryType.SmsVideoRam,
				CpuType.Gba => MemoryType.GbaVideoRam,
				CpuType.Ws => MemoryType.WsWorkRam,
				CpuType.MdM68k or CpuType.MdZ80 or CpuType.McdM68k or CpuType.M32xMaster or CpuType.M32xSlave => MemoryType.MdVideoRam,
				CpuType.Atari => MemoryType.AtariPrgRom,
				CpuType.Lynx => MemoryType.LynxWorkRam,
				CpuType.NdsArm9 or CpuType.NdsArm7 => MemoryType.NdsVideoRam,
				CpuType.SaturnMaster or CpuType.SaturnSlave or CpuType.SaturnM68k => MemoryType.SaturnVdp2Ram,
				_ => throw new Exception("Invalid CPU type"),
			};
		}

		public static MemoryType GetSpriteRamMemoryType(this CpuType cpuType, bool getExtendedRam = false)
		{
			return cpuType switch {
				CpuType.Snes => MemoryType.SnesSpriteRam,
				CpuType.Gameboy => MemoryType.GbSpriteRam,
				CpuType.Nes => MemoryType.NesSpriteRam,
				CpuType.Pce => getExtendedRam ? MemoryType.PceSpriteRamVdc2 : MemoryType.PceSpriteRam,
				CpuType.Sms => MemoryType.None,
				CpuType.Gba => MemoryType.GbaSpriteRam,
				CpuType.Ws => MemoryType.None,
				CpuType.MdM68k or CpuType.MdZ80 or CpuType.McdM68k or CpuType.M32xMaster or CpuType.M32xSlave => MemoryType.None,
				CpuType.Atari => MemoryType.None,
				CpuType.Lynx => MemoryType.None,
				CpuType.NdsArm9 or CpuType.NdsArm7 => MemoryType.NdsSpriteRam,
				CpuType.SaturnMaster or CpuType.SaturnSlave or CpuType.SaturnM68k => MemoryType.None,
				_ => throw new Exception("Invalid CPU type"),
			};
		}

		public static MemoryType GetPrgRomMemoryType(this CpuType cpuType)
		{
			return cpuType switch {
				CpuType.Snes => MemoryType.SnesPrgRom,
				CpuType.NecDsp => MemoryType.DspProgramRom,
				CpuType.Sa1 => MemoryType.SnesPrgRom,
				CpuType.Gsu => MemoryType.SnesPrgRom,
				CpuType.Cx4 => MemoryType.SnesPrgRom,
				CpuType.St018 => MemoryType.St018PrgRom,

				CpuType.Gameboy => MemoryType.GbPrgRom,
				CpuType.Nes => MemoryType.NesPrgRom,
				CpuType.Pce => MemoryType.PcePrgRom,
				CpuType.Sms => MemoryType.SmsPrgRom,
				CpuType.Gba => MemoryType.GbaPrgRom,
				CpuType.Ws => MemoryType.WsPrgRom,
				CpuType.MdM68k or CpuType.MdZ80 => MemoryType.MdPrgRom,
				CpuType.McdM68k => MemoryType.McdPrgRam,
				CpuType.M32xMaster or CpuType.M32xSlave => MemoryType.M32xSdram,
				CpuType.Atari => MemoryType.AtariPrgRom,
				CpuType.Lynx => MemoryType.LynxPrgRom,
				CpuType.NdsArm9 or CpuType.NdsArm7 => MemoryType.NdsMainRam, //The programs are copied there
				CpuType.SaturnMaster or CpuType.SaturnSlave => MemoryType.SaturnWorkRamHigh,
				CpuType.SaturnM68k => MemoryType.SaturnSoundRam,
				_ => throw new Exception("Invalid CPU type"),
			};
		}

		public static MemoryType GetSystemRamType(this CpuType cpuType)
		{
			return cpuType switch {
				CpuType.Snes => MemoryType.SnesWorkRam,
				CpuType.NecDsp => MemoryType.DspDataRam,
				CpuType.Sa1 => MemoryType.Sa1InternalRam,
				CpuType.Gsu => MemoryType.GsuWorkRam,
				CpuType.Cx4 => MemoryType.Cx4DataRam,
				CpuType.St018 => MemoryType.St018WorkRam,

				CpuType.Gameboy => MemoryType.GbWorkRam,
				CpuType.Nes => MemoryType.NesInternalRam,
				CpuType.Pce => MemoryType.PceWorkRam,
				CpuType.Sms => MemoryType.SmsWorkRam,
				CpuType.Gba => MemoryType.GbaIntWorkRam,
				CpuType.Ws => MemoryType.WsWorkRam,
				CpuType.MdM68k => MemoryType.MdWorkRam,
				CpuType.MdZ80 => MemoryType.MdZ80Ram,
				CpuType.McdM68k => MemoryType.McdPrgRam,
				CpuType.M32xMaster or CpuType.M32xSlave => MemoryType.M32xSdram,
				CpuType.Atari => MemoryType.AtariWorkRam,
				CpuType.Lynx => MemoryType.LynxWorkRam,
				CpuType.NdsArm9 or CpuType.NdsArm7 => MemoryType.NdsMainRam,
				CpuType.SaturnMaster or CpuType.SaturnSlave => MemoryType.SaturnWorkRamHigh,
				CpuType.SaturnM68k => MemoryType.SaturnSoundRam,
				_ => throw new Exception("Invalid CPU type"),
			};
		}

		public static int GetAddressSize(this CpuType cpuType)
		{
			return cpuType switch {
				CpuType.Snes => 6,
				CpuType.Spc => 4,
				CpuType.NecDsp => 4,
				CpuType.Sa1 => 6,
				CpuType.Gsu => 6,
				CpuType.Cx4 => 6,
				CpuType.St018 => 8,
				CpuType.Gameboy => 4,
				CpuType.Nes => 4,
				CpuType.Pce => 4,
				CpuType.Sms => 4,
				CpuType.Gba => 7,
				CpuType.Ws => 5,
				CpuType.MdM68k => 6,
				CpuType.MdZ80 => 4,
				CpuType.McdM68k => 6,
				CpuType.M32xMaster or CpuType.M32xSlave => 8,
				CpuType.Atari => 4,
				CpuType.Lynx => 4,
				CpuType.NdsArm9 or CpuType.NdsArm7 => 8,
				CpuType.SaturnMaster or CpuType.SaturnSlave => 8,
				CpuType.SaturnM68k => 6,
				_ => throw new Exception("Invalid CPU type"),
			};
		}

		public static int GetByteCodeSize(this CpuType cpuType)
		{
			return cpuType switch {
				CpuType.Snes => 4,
				CpuType.Spc => 3,
				CpuType.NecDsp => 3,
				CpuType.Sa1 => 4,
				CpuType.Gsu => 3,
				CpuType.Cx4 => 4,
				CpuType.St018 => 4,
				CpuType.Gameboy => 3,
				CpuType.Nes => 3,
				CpuType.Pce => 4,
				CpuType.Sms => 4,
				CpuType.Gba => 4,
				CpuType.Ws => 4,
				CpuType.MdM68k => 6,
				CpuType.MdZ80 => 4,
				CpuType.McdM68k => 6,
				CpuType.M32xMaster or CpuType.M32xSlave => 2,
				CpuType.Atari => 3,
				CpuType.Lynx => 3,
				CpuType.NdsArm9 or CpuType.NdsArm7 => 4,
				CpuType.SaturnMaster or CpuType.SaturnSlave => 2,
				CpuType.SaturnM68k => 10,
				_ => throw new Exception("Invalid CPU type"),
			};
		}

		public static int GetByteCodeStringLength(this CpuType cpuType)
		{
			int size = cpuType.GetByteCodeSize();

			//Return the number of characters used:
			//Bytes is shown as 00 11 22 33 (3 chars per byte, minus 1)
			//HexValue is shown as 33221100 (2 chars per byte)
			return cpuType.GetByteCodeFormat() switch {
				ByteCodeFormat.Bytes => size * 3 - 1,
				ByteCodeFormat.HexValue => size * 2,
				_ => throw new Exception("Invalid byte code format"),
			};
		}

		public static ByteCodeFormat GetByteCodeFormat(this CpuType type)
		{
			return type switch {
				CpuType.St018 or CpuType.Gba or CpuType.NdsArm9 or CpuType.NdsArm7 => ByteCodeFormat.HexValue,
				_ => ByteCodeFormat.Bytes
			};
		}

		public static DebuggerFlags GetDebuggerFlag(this CpuType cpuType)
		{
			return cpuType switch {
				CpuType.Snes => DebuggerFlags.SnesDebuggerEnabled,
				CpuType.Spc => DebuggerFlags.SpcDebuggerEnabled,
				CpuType.NecDsp => DebuggerFlags.NecDspDebuggerEnabled,
				CpuType.Sa1 => DebuggerFlags.Sa1DebuggerEnabled,
				CpuType.Gsu => DebuggerFlags.GsuDebuggerEnabled,
				CpuType.Cx4 => DebuggerFlags.Cx4DebuggerEnabled,
				CpuType.St018 => DebuggerFlags.St018DebuggerEnabled,
				CpuType.Gameboy => DebuggerFlags.GbDebuggerEnabled,
				CpuType.Nes => DebuggerFlags.NesDebuggerEnabled,
				CpuType.Pce => DebuggerFlags.PceDebuggerEnabled,
				CpuType.Sms => DebuggerFlags.SmsDebuggerEnabled,
				CpuType.Gba => DebuggerFlags.GbaDebuggerEnabled,
				CpuType.Ws => DebuggerFlags.WsDebuggerEnabled,
				CpuType.MdM68k => DebuggerFlags.MdM68kDebuggerEnabled,
				CpuType.MdZ80 => DebuggerFlags.MdZ80DebuggerEnabled,
				CpuType.McdM68k => DebuggerFlags.McdM68kDebuggerEnabled,
				CpuType.M32xMaster => DebuggerFlags.M32xMasterDebuggerEnabled,
				CpuType.M32xSlave => DebuggerFlags.M32xSlaveDebuggerEnabled,
				CpuType.Atari => DebuggerFlags.AtariDebuggerEnabled,
				CpuType.Lynx => DebuggerFlags.LynxDebuggerEnabled,
				CpuType.NdsArm9 => DebuggerFlags.NdsArm9DebuggerEnabled,
				CpuType.NdsArm7 => DebuggerFlags.NdsArm7DebuggerEnabled,
				CpuType.SaturnMaster => DebuggerFlags.SaturnMasterDebuggerEnabled,
				CpuType.SaturnSlave => DebuggerFlags.SaturnSlaveDebuggerEnabled,
				CpuType.SaturnM68k => DebuggerFlags.SaturnM68kDebuggerEnabled,
				_ => throw new Exception("Invalid CPU type"),
			};
		}

		public static ConsoleType GetConsoleType(this CpuType cpuType)
		{
			return cpuType switch {
				CpuType.Snes => ConsoleType.Snes,
				CpuType.Spc => ConsoleType.Snes,
				CpuType.NecDsp => ConsoleType.Snes,
				CpuType.Sa1 => ConsoleType.Snes,
				CpuType.Gsu => ConsoleType.Snes,
				CpuType.Cx4 => ConsoleType.Snes,
				CpuType.St018 => ConsoleType.Snes,
				CpuType.Gameboy => ConsoleType.Gameboy,
				CpuType.Nes => ConsoleType.Nes,
				CpuType.Pce => ConsoleType.PcEngine,
				CpuType.Sms => ConsoleType.Sms,
				CpuType.Gba => ConsoleType.Gba,
				CpuType.Ws => ConsoleType.Ws,
				CpuType.MdM68k or CpuType.MdZ80 or CpuType.McdM68k or CpuType.M32xMaster or CpuType.M32xSlave => ConsoleType.Md,
				CpuType.Atari => ConsoleType.Atari,
				CpuType.Lynx => ConsoleType.Lynx,
				CpuType.NdsArm9 or CpuType.NdsArm7 => ConsoleType.Nds,
				CpuType.SaturnMaster or CpuType.SaturnSlave or CpuType.SaturnM68k => ConsoleType.Saturn,
				_ => throw new Exception("Invalid CPU type"),
			};
		}

		public static bool SupportsAssembler(this CpuType cpuType)
		{
			switch(cpuType) {
				case CpuType.Snes:
				case CpuType.Sa1:
				case CpuType.Gameboy:
				case CpuType.Nes:
				case CpuType.Pce:
				case CpuType.Sms:
				case CpuType.Atari:
				case CpuType.Lynx:
					return true;

				default:
					return false;
			}
		}

		public static bool SupportsFunctionList(this CpuType cpuType)
		{
			switch(cpuType) {
				case CpuType.Snes:
				case CpuType.Sa1:
				case CpuType.Gameboy:
				case CpuType.Nes:
				case CpuType.Pce:
				case CpuType.Sms:
				case CpuType.Gba:
				case CpuType.Ws:
				case CpuType.MdM68k:
				case CpuType.MdZ80:
				case CpuType.McdM68k:
				case CpuType.M32xMaster:
				case CpuType.M32xSlave:
				case CpuType.Atari:
				case CpuType.Lynx:
					return true;

				default:
					return false;
			}
		}

		public static bool SupportsMemoryMappings(this CpuType cpuType)
		{
			switch(cpuType) {
				case CpuType.Gameboy:
				case CpuType.Nes:
				case CpuType.Pce:
				case CpuType.Sms:
				case CpuType.Ws:
					return true;

				default:
					return false;
			}
		}

		public static bool HasDummyOperations(this CpuType cpuType)
		{
			switch(cpuType) {
				case CpuType.Spc:
				case CpuType.Nes:
				case CpuType.Pce:
				case CpuType.Atari:
				case CpuType.Lynx:
					return true;

				default:
					return false;
			}
		}

		public static byte GetNopOpCode(this CpuType cpuType)
		{
			return cpuType switch {
				CpuType.Snes => 0xEA,
				CpuType.Sa1 => 0xEA,
				CpuType.Gameboy => 0x00,
				CpuType.Nes => 0xEA,
				CpuType.Pce => 0xEA,
				CpuType.Sms => 0x00,
				//TODOGBA - assembler support
				CpuType.Ws => 0x90,
				CpuType.MdZ80 => 0x00,
				CpuType.Atari => 0xEA,
				CpuType.Lynx => 0xEA,
				_ => throw new Exception("Invalid CPU type"),
			};
		}

		public static bool CanAccessMemoryType(this CpuType cpuType, MemoryType memType)
		{
			switch(memType) {
				case MemoryType.None:
					return false;

				case MemoryType.SnesPrgRom:
					return cpuType == CpuType.Snes || cpuType == CpuType.Sa1 || cpuType == CpuType.Gsu || cpuType == CpuType.Cx4;

				case MemoryType.SnesSaveRam:
					return cpuType == CpuType.Snes || cpuType == CpuType.Sa1 || cpuType == CpuType.Cx4;

				case MemoryType.GsuWorkRam:
					return cpuType == CpuType.Snes || cpuType == CpuType.Gsu;

				case MemoryType.MdPrgRom:
				case MemoryType.MdWorkRam:
				case MemoryType.MdZ80Ram:
				case MemoryType.MdSaveRam:
					//Both Mega Drive CPUs reach these (the Z80 through its bank window); the 32X SH-2s see
					//the cartridge ROM
					return cpuType == CpuType.MdM68k || cpuType == CpuType.MdZ80 || (memType == MemoryType.MdPrgRom && (cpuType == CpuType.M32xMaster || cpuType == CpuType.M32xSlave));

				case MemoryType.M32xSdram:
				case MemoryType.M32xFrameBuffer:
				case MemoryType.M32xPalette:
					return cpuType == CpuType.M32xMaster || cpuType == CpuType.M32xSlave;

				case MemoryType.NdsMainRam:
				case MemoryType.NdsSharedWram:
				case MemoryType.NdsVideoRam:
					return cpuType == CpuType.NdsArm9 || cpuType == CpuType.NdsArm7;

				case MemoryType.SaturnWorkRamHigh:
				case MemoryType.SaturnWorkRamLow:
				case MemoryType.SaturnVdp1Ram:
				case MemoryType.SaturnVdp1FrameBuffer:
				case MemoryType.SaturnVdp2Ram:
				case MemoryType.SaturnColorRam:
				case MemoryType.SaturnBackupRam:
				case MemoryType.SaturnCartRam:
				case MemoryType.SaturnBootRom:
					return cpuType == CpuType.SaturnMaster || cpuType == CpuType.SaturnSlave;

				case MemoryType.SaturnSoundRam:
					return cpuType == CpuType.SaturnMaster || cpuType == CpuType.SaturnSlave || cpuType == CpuType.SaturnM68k;

				default:
					//All other types are specific to a single CPU type
					return memType.ToCpuType() == cpuType;
			}
		}
	}
}
