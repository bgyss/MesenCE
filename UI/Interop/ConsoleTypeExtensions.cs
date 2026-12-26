using System;

namespace Mesen.Interop
{
	public static class ConsoleTypeExtensions
	{
		public static CpuType GetMainCpuType(this ConsoleType type)
		{
			return type switch {
				ConsoleType.Snes => CpuType.Snes,
				ConsoleType.Nes => CpuType.Nes,
				ConsoleType.Gameboy => CpuType.Gameboy,
				ConsoleType.PcEngine => CpuType.Pce,
				ConsoleType.Sms => CpuType.Sms,
				ConsoleType.Gba => CpuType.Gba,
				ConsoleType.Ws => CpuType.Ws,
				ConsoleType.Md => CpuType.MdM68k,
				ConsoleType.Atari => CpuType.Atari,
				ConsoleType.Lynx => CpuType.Lynx,
				ConsoleType.Nds => CpuType.NdsArm9,
				ConsoleType.Saturn => CpuType.SaturnMaster,
				_ => throw new Exception("Invalid type")
			};
		}

		public static bool SupportsCheats(this ConsoleType type)
		{
			return type switch {
				ConsoleType.Gba => false,
				ConsoleType.Ws => false,
				_ => true
			};
		}

		public static bool HasTilemapViewer(this ConsoleType type)
		{
			//These consoles have no tile maps: games draw the objects line by line
			return type != ConsoleType.Atari && type.HasPictureViewers();
		}

		public static bool HasSpriteViewer(this ConsoleType type)
		{
			//These consoles have no sprite tables
			return type != ConsoleType.Atari && type != ConsoleType.Lynx && type.HasPictureViewers();
		}

		public static bool HasPictureViewers(this ConsoleType type)
		{
			//The windows that show the tiles, the colors, the registers and the events don't know these consoles yet
			return type != ConsoleType.Nds && type != ConsoleType.Saturn;
		}
	}
}
