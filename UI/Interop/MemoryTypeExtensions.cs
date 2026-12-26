using System;

namespace Mesen.Interop
{
	public static class MemoryTypeExtensions
	{
		public static CpuType ToCpuType(this MemoryType memType)
		{
			switch(memType) {
				case MemoryType.SpcMemory:
				case MemoryType.SpcRam:
				case MemoryType.SpcRom:
				case MemoryType.SpcDspRegisters:
					return CpuType.Spc;

				case MemoryType.GsuMemory:
				case MemoryType.GsuWorkRam:
					return CpuType.Gsu;

				case MemoryType.Sa1InternalRam:
				case MemoryType.Sa1Memory:
					return CpuType.Sa1;

				case MemoryType.Cx4DataRam:
				case MemoryType.Cx4Memory:
					return CpuType.Cx4;

				case MemoryType.St018Memory:
				case MemoryType.St018PrgRom:
				case MemoryType.St018DataRom:
				case MemoryType.St018WorkRam:
					return CpuType.St018;

				case MemoryType.DspDataRam:
				case MemoryType.DspDataRom:
				case MemoryType.DspProgramRom:
				case MemoryType.NecDspMemory:
					return CpuType.NecDsp;

				case MemoryType.GbPrgRom:
				case MemoryType.GbWorkRam:
				case MemoryType.GbCartRam:
				case MemoryType.GbHighRam:
				case MemoryType.GbBootRom:
				case MemoryType.GbVideoRam:
				case MemoryType.GbSpriteRam:
				case MemoryType.GbBgPaletteRam:
				case MemoryType.GbObjPaletteRam:
				case MemoryType.GameboyMemory:
					return CpuType.Gameboy;

				case MemoryType.NesMemory:
				case MemoryType.NesPrgRom:
				case MemoryType.NesWorkRam:
				case MemoryType.NesSaveRam:
				case MemoryType.NesChrRam:
				case MemoryType.NesChrRom:
				case MemoryType.NesInternalRam:
				case MemoryType.NesNametableRam:
				case MemoryType.NesMapperRam:
				case MemoryType.NesPaletteRam:
				case MemoryType.NesSpriteRam:
				case MemoryType.NesPpuMemory:
				case MemoryType.NesSecondarySpriteRam:
					return CpuType.Nes;

				case MemoryType.SnesMemory:
				case MemoryType.SnesPrgRom:
				case MemoryType.SnesWorkRam:
				case MemoryType.SnesSaveRam:
				case MemoryType.SnesVideoRam:
				case MemoryType.SnesSpriteRam:
				case MemoryType.SnesCgRam:
				case MemoryType.BsxPsRam:
				case MemoryType.BsxMemoryPack:
				case MemoryType.SufamiTurboFirmware:
				case MemoryType.SufamiTurboSecondCart:
				case MemoryType.SufamiTurboSecondCartRam:
				case MemoryType.SnesRegister:
					return CpuType.Snes;

				case MemoryType.PceMemory:
				case MemoryType.PcePrgRom:
				case MemoryType.PceWorkRam:
				case MemoryType.PceSaveRam:
				case MemoryType.PceCdromRam:
				case MemoryType.PceCardRam:
				case MemoryType.PceAdpcmRam:
				case MemoryType.PceArcadeCardRam:
				case MemoryType.PceVideoRam:
				case MemoryType.PceVideoRamVdc2:
				case MemoryType.PcePaletteRam:
				case MemoryType.PceSpriteRam:
				case MemoryType.PceSpriteRamVdc2:
					return CpuType.Pce;

				case MemoryType.SmsMemory:
				case MemoryType.SmsPrgRom:
				case MemoryType.SmsWorkRam:
				case MemoryType.SmsCartRam:
				case MemoryType.SmsBootRom:
				case MemoryType.SmsVideoRam:
				case MemoryType.SmsPaletteRam:
				case MemoryType.SmsPort:
					return CpuType.Sms;

				case MemoryType.GbaPrgRom:
				case MemoryType.GbaBootRom:
				case MemoryType.GbaSaveRam:
				case MemoryType.GbaIntWorkRam:
				case MemoryType.GbaExtWorkRam:
				case MemoryType.GbaVideoRam:
				case MemoryType.GbaSpriteRam:
				case MemoryType.GbaPaletteRam:
				case MemoryType.GbaMemory:
					return CpuType.Gba;

				case MemoryType.WsMemory:
				case MemoryType.WsPrgRom:
				case MemoryType.WsWorkRam:
				case MemoryType.WsCartRam:
				case MemoryType.WsCartEeprom:
				case MemoryType.WsBootRom:
				case MemoryType.WsInternalEeprom:
				case MemoryType.WsPort:
					return CpuType.Ws;

				case MemoryType.MdMemory:
				case MemoryType.MdPrgRom:
				case MemoryType.MdWorkRam:
				case MemoryType.MdSaveRam:
				case MemoryType.MdVideoRam:
				case MemoryType.MdPaletteRam:
				case MemoryType.MdVScrollRam:
				case MemoryType.MdTmssRom:
					return CpuType.MdM68k;

				case MemoryType.MdZ80Memory:
				case MemoryType.MdZ80Ram:
					return CpuType.MdZ80;

				case MemoryType.McdMemory:
				case MemoryType.McdPrgRam:
				case MemoryType.McdWordRam:
				case MemoryType.McdBackupRam:
				case MemoryType.McdPcmRam:
				case MemoryType.McdCdcRam:
				case MemoryType.McdBios:
					return CpuType.McdM68k;

				case MemoryType.M32xMasterMemory:
				case MemoryType.M32xSdram:
				case MemoryType.M32xFrameBuffer:
				case MemoryType.M32xPalette:
				case MemoryType.M32xBootRom:
					return CpuType.M32xMaster;

				case MemoryType.M32xSlaveMemory:
					return CpuType.M32xSlave;

				case MemoryType.AtariMemory:
				case MemoryType.AtariPrgRom:
				case MemoryType.AtariWorkRam:
				case MemoryType.AtariCartRam:
				case MemoryType.AtariRiotRam:
					return CpuType.Atari;

				case MemoryType.LynxMemory:
				case MemoryType.LynxPrgRom:
				case MemoryType.LynxWorkRam:
				case MemoryType.LynxSaveRam:
				case MemoryType.LynxBootRom:
					return CpuType.Lynx;

				case MemoryType.NdsArm9Memory:
				case MemoryType.NdsPrgRom:
				case MemoryType.NdsMainRam:
				case MemoryType.NdsSharedWram:
				case MemoryType.NdsItcm:
				case MemoryType.NdsDtcm:
				case MemoryType.NdsVideoRam:
				case MemoryType.NdsPaletteRam:
				case MemoryType.NdsSpriteRam:
				case MemoryType.NdsSaveRam:
				case MemoryType.NdsArm9BootRom:
					return CpuType.NdsArm9;

				case MemoryType.NdsArm7Memory:
				case MemoryType.NdsArm7Wram:
				case MemoryType.NdsArm7BootRom:
					return CpuType.NdsArm7;

				case MemoryType.SaturnMasterMemory:
				case MemoryType.SaturnWorkRamHigh:
				case MemoryType.SaturnWorkRamLow:
				case MemoryType.SaturnVdp1Ram:
				case MemoryType.SaturnVdp1FrameBuffer:
				case MemoryType.SaturnVdp2Ram:
				case MemoryType.SaturnColorRam:
				case MemoryType.SaturnBackupRam:
				case MemoryType.SaturnCartRam:
				case MemoryType.SaturnBootRom:
					return CpuType.SaturnMaster;

				case MemoryType.SaturnSlaveMemory:
					return CpuType.SaturnSlave;

				case MemoryType.SaturnM68kMemory:
				case MemoryType.SaturnSoundRam:
					return CpuType.SaturnM68k;

				default:
					throw new NotImplementedException("Unsupported cpu type");
			}
		}

		public static bool IsPpuMemory(this MemoryType memType)
		{
			switch(memType) {
				case MemoryType.SnesVideoRam:
				case MemoryType.SnesSpriteRam:
				case MemoryType.SnesCgRam:

				case MemoryType.GbVideoRam:
				case MemoryType.GbSpriteRam:
				case MemoryType.GbBgPaletteRam:
				case MemoryType.GbObjPaletteRam:

				case MemoryType.NesPpuMemory:
				case MemoryType.NesSecondarySpriteRam:
				case MemoryType.NesSpriteRam:
				case MemoryType.NesNametableRam:
				case MemoryType.NesChrRam:
				case MemoryType.NesChrRom:
				case MemoryType.NesPaletteRam:

				case MemoryType.PceVideoRam:
				case MemoryType.PceVideoRamVdc2:
				case MemoryType.PcePaletteRam:
				case MemoryType.PceSpriteRam:
				case MemoryType.PceSpriteRamVdc2:

				case MemoryType.SmsVideoRam:
				case MemoryType.SmsPaletteRam:
					return true;

				case MemoryType.MdVideoRam:
				case MemoryType.MdPaletteRam:
				case MemoryType.MdVScrollRam:
					return true;

				case MemoryType.GbaVideoRam:
					return true;

				case MemoryType.NdsVideoRam:
				case MemoryType.NdsPaletteRam:
				case MemoryType.NdsSpriteRam:
					return true;

				case MemoryType.SaturnVdp1Ram:
				case MemoryType.SaturnVdp1FrameBuffer:
				case MemoryType.SaturnVdp2Ram:
				case MemoryType.SaturnColorRam:
					return true;

				default:
					return false;
			}
		}

		public static bool SupportsMemoryViewer(this MemoryType memType)
		{
			switch(memType) {
				case MemoryType.SnesRegister:
				case MemoryType.SmsPort:
				case MemoryType.WsPort:
					return false;
			}
			return true;
		}

		public static bool SupportsTileViewer(this MemoryType memType)
		{
			//Hide sprite/palette ram/etc. from tile viewer dropdown, these will never contain tiles
			switch(memType) {
				case MemoryType.SnesCgRam:
				case MemoryType.SnesSpriteRam:
				case MemoryType.SpcRom:
				case MemoryType.SpcDspRegisters:
				case MemoryType.SpcMemory:
				case MemoryType.SnesRegister:

				case MemoryType.GbBootRom:
				case MemoryType.GbSpriteRam:
				case MemoryType.GbBgPaletteRam:
				case MemoryType.GbObjPaletteRam:

				case MemoryType.NesSecondarySpriteRam:
				case MemoryType.NesSpriteRam:
				case MemoryType.NesPaletteRam:
				case MemoryType.NesInternalRam:
				case MemoryType.NesNametableRam:

				case MemoryType.PceSpriteRam:
				case MemoryType.PceSpriteRamVdc2:
				case MemoryType.PcePaletteRam:

				case MemoryType.SmsBootRom:
				case MemoryType.SmsPaletteRam:
				case MemoryType.SmsPort:

				case MemoryType.GbaBootRom:
				case MemoryType.GbaPaletteRam:
				case MemoryType.GbaSpriteRam:

				case MemoryType.WsPort:
					return false;
			}

			return true;
		}

		public static bool IsRelativeMemory(this MemoryType memType)
		{
			switch(memType) {
				case MemoryType.SnesMemory:
				case MemoryType.SpcMemory:
				case MemoryType.Sa1Memory:
				case MemoryType.GsuMemory:
				case MemoryType.NecDspMemory:
				case MemoryType.Cx4Memory:
				case MemoryType.St018Memory:
				case MemoryType.GameboyMemory:
				case MemoryType.NesMemory:
				case MemoryType.NesPpuMemory:
				case MemoryType.PceMemory:
				case MemoryType.SmsMemory:
				case MemoryType.GbaMemory:
				case MemoryType.WsMemory:
				case MemoryType.MdMemory:
				case MemoryType.MdZ80Memory:
				case MemoryType.McdMemory:
				case MemoryType.M32xMasterMemory:
				case MemoryType.M32xSlaveMemory:
				case MemoryType.AtariMemory:
				case MemoryType.LynxMemory:
				case MemoryType.NdsArm9Memory:
				case MemoryType.NdsArm7Memory:
				case MemoryType.SaturnMasterMemory:
				case MemoryType.SaturnSlaveMemory:
				case MemoryType.SaturnM68kMemory:
					return true;
			}
			return false;
		}

		public static bool IsRomMemory(this MemoryType memType)
		{
			switch(memType) {
				case MemoryType.SnesPrgRom:
				case MemoryType.GbPrgRom:
				case MemoryType.GbBootRom:
				case MemoryType.NesPrgRom:
				case MemoryType.NesChrRom:
				case MemoryType.PcePrgRom:
				case MemoryType.DspDataRom:
				case MemoryType.DspProgramRom:
				case MemoryType.St018PrgRom:
				case MemoryType.St018DataRom:
				case MemoryType.SufamiTurboFirmware:
				case MemoryType.SufamiTurboSecondCart:
				case MemoryType.SpcRom:
				case MemoryType.SmsPrgRom:
				case MemoryType.SmsBootRom:
				case MemoryType.GbaPrgRom:
				case MemoryType.GbaBootRom:
				case MemoryType.WsPrgRom:
				case MemoryType.MdPrgRom:
				case MemoryType.MdTmssRom:
				case MemoryType.McdBios:
				case MemoryType.M32xBootRom:
				case MemoryType.AtariPrgRom:
				case MemoryType.LynxPrgRom:
				case MemoryType.LynxBootRom:
				case MemoryType.NdsPrgRom:
				case MemoryType.NdsArm9BootRom:
				case MemoryType.NdsArm7BootRom:
				case MemoryType.SaturnBootRom:
					return true;
			}
			return false;
		}

		public static bool SupportsLabels(this MemoryType memType)
		{
			switch(memType) {
				//SNES
				case MemoryType.SnesPrgRom:
				case MemoryType.SnesWorkRam:
				case MemoryType.SnesSaveRam:
				case MemoryType.SnesRegister:
				case MemoryType.SpcRam:
				case MemoryType.SpcRom:
				case MemoryType.Sa1InternalRam:
				case MemoryType.GsuWorkRam:
				case MemoryType.St018Memory:
				case MemoryType.St018PrgRom:
				case MemoryType.St018DataRom:
				case MemoryType.St018WorkRam:
				case MemoryType.SufamiTurboFirmware:
				case MemoryType.SufamiTurboSecondCart:
				case MemoryType.SufamiTurboSecondCartRam:

				//Gameboy
				case MemoryType.GbPrgRom:
				case MemoryType.GbWorkRam:
				case MemoryType.GbCartRam:
				case MemoryType.GbHighRam:
				case MemoryType.GbBootRom:
				case MemoryType.GameboyMemory:

				//NES
				case MemoryType.NesPrgRom:
				case MemoryType.NesWorkRam:
				case MemoryType.NesSaveRam:
				case MemoryType.NesInternalRam:
				case MemoryType.NesMapperRam:
				case MemoryType.NesMemory:

				//PC Engine
				case MemoryType.PceMemory:
				case MemoryType.PcePrgRom:
				case MemoryType.PceWorkRam:
				case MemoryType.PceSaveRam:
				case MemoryType.PceCdromRam:
				case MemoryType.PceCardRam:

				//SMS
				case MemoryType.SmsPrgRom:
				case MemoryType.SmsWorkRam:
				case MemoryType.SmsCartRam:
				case MemoryType.SmsBootRom:
				case MemoryType.SmsPort:
					return true;

				//GBA
				case MemoryType.GbaMemory:
				case MemoryType.GbaPrgRom:
				case MemoryType.GbaBootRom:
				case MemoryType.GbaSaveRam:
				case MemoryType.GbaIntWorkRam:
				case MemoryType.GbaExtWorkRam:
				case MemoryType.GbaVideoRam:
				case MemoryType.GbaSpriteRam:
				case MemoryType.GbaPaletteRam:
					return true;

				//WS
				case MemoryType.WsMemory:
				case MemoryType.WsPrgRom:
				case MemoryType.WsWorkRam:
				case MemoryType.WsCartRam:
				case MemoryType.WsBootRom:
				case MemoryType.WsPort:
				case MemoryType.MdMemory:
				case MemoryType.MdZ80Memory:
				case MemoryType.MdPrgRom:
				case MemoryType.MdWorkRam:
				case MemoryType.MdZ80Ram:
				case MemoryType.MdSaveRam:
				case MemoryType.McdMemory:
				case MemoryType.McdPrgRam:
				case MemoryType.McdWordRam:
				case MemoryType.McdBackupRam:
				case MemoryType.M32xMasterMemory:
				case MemoryType.M32xSlaveMemory:
				case MemoryType.M32xSdram:
					return true;

				//Atari
				case MemoryType.AtariMemory:
				case MemoryType.AtariPrgRom:
				case MemoryType.AtariWorkRam:
				case MemoryType.AtariCartRam:
				case MemoryType.AtariRiotRam:
					return true;

				//Lynx
				case MemoryType.LynxMemory:
				case MemoryType.LynxWorkRam:
				case MemoryType.LynxBootRom:
					return true;

				//Nintendo DS
				case MemoryType.NdsArm9Memory:
				case MemoryType.NdsArm7Memory:
				case MemoryType.NdsMainRam:
				case MemoryType.NdsSharedWram:
				case MemoryType.NdsArm7Wram:
				case MemoryType.NdsItcm:
				case MemoryType.NdsDtcm:
				case MemoryType.NdsVideoRam:
				case MemoryType.NdsPaletteRam:
				case MemoryType.NdsSpriteRam:
				case MemoryType.NdsArm9BootRom:
				case MemoryType.NdsArm7BootRom:
					return true;

				//Saturn
				case MemoryType.SaturnMasterMemory:
				case MemoryType.SaturnSlaveMemory:
				case MemoryType.SaturnM68kMemory:
				case MemoryType.SaturnWorkRamHigh:
				case MemoryType.SaturnWorkRamLow:
				case MemoryType.SaturnVdp1Ram:
				case MemoryType.SaturnVdp2Ram:
				case MemoryType.SaturnColorRam:
				case MemoryType.SaturnSoundRam:
				case MemoryType.SaturnBackupRam:
				case MemoryType.SaturnCartRam:
				case MemoryType.SaturnBootRom:
					return true;
			}

			return false;
		}

		public static bool SupportsWatch(this MemoryType memType)
		{
			switch(memType) {
				case MemoryType.SnesMemory:
				case MemoryType.SpcMemory:
				case MemoryType.Sa1Memory:
				case MemoryType.GsuMemory:
				case MemoryType.NecDspMemory:
				case MemoryType.Cx4Memory:
				case MemoryType.St018Memory:
				case MemoryType.GameboyMemory:
				case MemoryType.NesMemory:
				case MemoryType.PceMemory:
				case MemoryType.SmsMemory:
				case MemoryType.GbaMemory:
				case MemoryType.WsMemory:
				case MemoryType.MdMemory:
				case MemoryType.MdZ80Memory:
				case MemoryType.McdMemory:
				case MemoryType.M32xMasterMemory:
				case MemoryType.M32xSlaveMemory:
				case MemoryType.AtariMemory:
				case MemoryType.LynxMemory:
				case MemoryType.NdsArm9Memory:
				case MemoryType.NdsArm7Memory:
				case MemoryType.SaturnMasterMemory:
				case MemoryType.SaturnSlaveMemory:
				case MemoryType.SaturnM68kMemory:
					return true;
			}

			return false;
		}

		public static bool SupportsCdl(this MemoryType memType)
		{
			switch(memType) {
				case MemoryType.SnesMemory:
				case MemoryType.Sa1Memory:
				case MemoryType.Cx4Memory:
				case MemoryType.GsuMemory:
				case MemoryType.SnesPrgRom:

				case MemoryType.GameboyMemory:
				case MemoryType.GbPrgRom:

				case MemoryType.NesMemory:
				case MemoryType.NesPrgRom:
				case MemoryType.NesChrRom:

				case MemoryType.PceMemory:
				case MemoryType.PcePrgRom:

				case MemoryType.SmsMemory:
				case MemoryType.SmsPrgRom:

				case MemoryType.GbaMemory:
				case MemoryType.GbaPrgRom:

				case MemoryType.WsMemory:
				case MemoryType.WsPrgRom:
				case MemoryType.MdMemory:
				case MemoryType.MdPrgRom:
				case MemoryType.AtariMemory:
				case MemoryType.AtariPrgRom:
				case MemoryType.LynxPrgRom:
					return true;

				case MemoryType.NesPpuMemory:
					//NES PPU memory contains no logged data unless game uses CHR ROM
					return DebugApi.GetMemorySize(MemoryType.NesChrRom) > 0;
			}

			return false;
		}

		/// <summary>Order of the bytes of the 16 and 32-bit values (same as DebugUtilities::IsBigEndian in the core)</summary>
		public static bool IsBigEndian(this MemoryType memType)
		{
			switch(memType) {
				case MemoryType.MdPaletteRam:
				case MemoryType.MdVScrollRam:
				case MemoryType.M32xPalette:
					//Arrays of 16-bit values in the emulator's own order
					return false;
			}

			return memType.ToCpuType() is (
				CpuType.MdM68k or CpuType.McdM68k or CpuType.M32xMaster or CpuType.M32xSlave or
				CpuType.SaturnMaster or CpuType.SaturnSlave or CpuType.SaturnM68k
			);
		}

		/// <summary>The Saturn's memories are shown with their addresses in the console's memory map, like the other Saturn emulators do</summary>
		public static bool HasMemoryMapAddresses(this MemoryType memType)
		{
			return memType.ToCpuType().GetConsoleType() == ConsoleType.Saturn;
		}

		/// <summary>
		/// Returns the address of the first byte (see HasMemoryMapAddresses), or 0 when the addresses are the positions in the memory:
		/// the other consoles, and the memories whose bytes don't follow each other in the memory map
		/// </summary>
		public static int GetBaseAddress(this MemoryType memType)
		{
			return memType switch {
				MemoryType.SaturnWorkRamHigh => 0x06000000,
				MemoryType.SaturnWorkRamLow => 0x00200000,
				MemoryType.SaturnVdp1Ram => 0x05C00000,
				MemoryType.SaturnVdp2Ram => 0x05E00000,
				MemoryType.SaturnSoundRam => 0x05A00000,

				//Not for the cartridges that contain saved games: they only use one byte of each pair of addresses
				MemoryType.SaturnCartRam => DebugApi.GetMemorySize(memType) > 0x100000 ? 0x02400000 : 0,
				_ => 0
			};
		}

		/// <summary>Returns the address shown to the user for this position in the memory (see GetBaseAddress)</summary>
		public static string GetAddressText(this MemoryType memType, int position, string format = "X2")
		{
			int baseAddress = memType.GetBaseAddress();
			bool isFullAddress = baseAddress > 0 || memType is MemoryType.SaturnMasterMemory or MemoryType.SaturnSlaveMemory;
			return (baseAddress + position).ToString(isFullAddress ? "X8" : format);
		}

		/// <summary>Returns the position in the memory of an address typed by the user, which can also be the position (see GetBaseAddress)</summary>
		public static UInt32 GetPosition(this MemoryType memType, UInt32 address)
		{
			UInt32 baseAddress = (UInt32)memType.GetBaseAddress();
			return address >= baseAddress ? address - baseAddress : address;
		}

		/// <summary>
		/// Returns the address to show after the user selects this type of memory: the same address if the memory contains it,
		/// or the same position as in the previous memory
		/// </summary>
		public static UInt32 ConvertAddress(this MemoryType memType, UInt32 address, UInt32 position)
		{
			int size = DebugApi.GetMemorySize(memType);
			UInt32 newPosition = memType.GetPosition(address);
			if(newPosition >= size && position < size) {
				newPosition = position;
			}
			return (UInt32)memType.GetBaseAddress() + newPosition;
		}

		/// <summary>Number of digits of the addresses that the user types, or 0 to only show the necessary ones</summary>
		public static int GetAddressDigits(this MemoryType memType)
		{
			return memType.HasMemoryMapAddresses() ? memType.GetAddressText(0, memType.GetFormatString()).Length : 0;
		}

		public static bool SupportsBreakpoints(this MemoryType memType)
		{
			switch(memType) {
				case MemoryType.NesSecondarySpriteRam:
				case MemoryType.SpcDspRegisters:
				case MemoryType.NdsPrgRom:
				case MemoryType.NdsSaveRam:
				case MemoryType.SaturnVdp1FrameBuffer:
					return false;
			}

			return true;
		}

		public static bool SupportsExecBreakpoints(this MemoryType memType)
		{
			switch(memType) {
				case MemoryType.PceAdpcmRam:
				case MemoryType.SmsPort:
				case MemoryType.WsPort:
					return false;

				case MemoryType.GbaVideoRam:
				case MemoryType.GbaSpriteRam:
				case MemoryType.GbaPaletteRam:
				case MemoryType.NdsVideoRam:
					return true;

				default:
					return !memType.IsPpuMemory();
			}
		}


		public static bool SupportsFreezeAddress(this MemoryType memType)
		{
			return memType == MemoryType.MdWorkRam || memType == MemoryType.AtariWorkRam || memType == MemoryType.AtariRiotRam || memType == MemoryType.LynxWorkRam || (memType.GetFreezeId() != 0) || (memType.IsRelativeMemory() && !memType.IsPpuMemory());
		}

		//Addresses are frozen by CPU address: returns the CPU address of the memory type's first byte
		public static uint GetFreezeAddressOffset(this MemoryType memType)
		{
			return memType switch {
				MemoryType.MdWorkRam => 0xFF0000u,
				MemoryType.AtariWorkRam => EmuApi.GetRomInfo().Format == RomFormat.Atari7800 ? 0x1800u : 0x80,
				MemoryType.AtariRiotRam => 0x480,
				_ => memType.GetFreezeId()
			};
		}

		//The processors of the DS and of the Saturn can use the same memory at other addresses: these values, which aren't
		//addresses, say which memory is frozen (see GetFrozenRange in NdsDebugger and SaturnDebugger, in the core)
		private static uint GetFreezeId(this MemoryType memType)
		{
			return memType switch {
				MemoryType.NdsMainRam => 0xC0000000,
				MemoryType.NdsSharedWram => 0xC1000000,
				MemoryType.NdsArm7Wram => 0xC2000000,
				MemoryType.NdsItcm => 0xC3000000,
				MemoryType.NdsDtcm => 0xC4000000,
				MemoryType.SaturnWorkRamHigh => 0xD0000000,
				MemoryType.SaturnWorkRamLow => 0xD1000000,
				MemoryType.SaturnVdp1Ram => 0xD2000000,
				MemoryType.SaturnVdp2Ram => 0xD3000000,
				MemoryType.SaturnColorRam => 0xD4000000,
				MemoryType.SaturnSoundRam => 0xD5000000,
				MemoryType.SaturnBackupRam => 0xD6000000,
				MemoryType.SaturnCartRam => 0xD7000000,
				_ => 0
			};
		}

		public static string GetShortName(this MemoryType memType)
		{
			return memType switch {
				MemoryType.SnesMemory => "CPU",
				MemoryType.SpcMemory => "SPC",
				MemoryType.Sa1Memory => "SA1",
				MemoryType.GsuMemory => "GSU",
				MemoryType.NecDspMemory => "DSP",
				MemoryType.Cx4Memory => "CX4",
				MemoryType.St018Memory => "ARM",

				MemoryType.SnesPrgRom => "PRG",
				MemoryType.SnesWorkRam => "WRAM",
				MemoryType.SnesSaveRam => "SRAM",
				MemoryType.SnesVideoRam => "VRAM",
				MemoryType.SnesSpriteRam => "OAM",
				MemoryType.SnesCgRam => "CGRAM",
				MemoryType.SnesRegister => "REG",

				MemoryType.SpcRam => "RAM",
				MemoryType.SpcRom => "ROM",
				MemoryType.SpcDspRegisters => "DSP",

				MemoryType.DspProgramRom => "PRG",
				MemoryType.DspDataRam => "RAM",
				MemoryType.DspDataRom => "ROM",

				MemoryType.St018PrgRom => "PRG",
				MemoryType.St018DataRom => "ROM",
				MemoryType.St018WorkRam => "RAM",

				MemoryType.Sa1InternalRam => "IRAM",
				MemoryType.Cx4DataRam => "DATA",
				MemoryType.GsuWorkRam => "GWRAM",

				MemoryType.BsxPsRam => "PSRAM",
				MemoryType.BsxMemoryPack => "MPACK",

				MemoryType.SufamiTurboFirmware => "BOOT",
				MemoryType.SufamiTurboSecondCart => "BPRG",
				MemoryType.SufamiTurboSecondCartRam => "BRAM",

				MemoryType.GameboyMemory => "CPU",
				MemoryType.GbPrgRom => "PRG",
				MemoryType.GbWorkRam => "WRAM",
				MemoryType.GbCartRam => "SRAM",
				MemoryType.GbHighRam => "HRAM",
				MemoryType.GbBootRom => "BOOT",
				MemoryType.GbVideoRam => "VRAM",
				MemoryType.GbSpriteRam => "OAM",
				MemoryType.GbBgPaletteRam => "BG PAL",
				MemoryType.GbObjPaletteRam => "OBJ PAL",

				MemoryType.NesMemory => "CPU",
				MemoryType.NesPpuMemory => "PPU",
				MemoryType.NesPrgRom => "PRG",
				MemoryType.NesWorkRam => "WRAM",
				MemoryType.NesSaveRam => "SRAM",
				MemoryType.NesMapperRam => "EXRAM",
				MemoryType.NesInternalRam => "RAM",

				MemoryType.NesSpriteRam => "SPR",
				MemoryType.NesSecondarySpriteRam => "SPR2",
				MemoryType.NesPaletteRam => "PAL",
				MemoryType.NesNametableRam => "NTRAM",
				MemoryType.NesChrRom => "CHR",
				MemoryType.NesChrRam => "CHR",

				MemoryType.PceMemory => "CPU",
				MemoryType.PcePrgRom => "PRG",
				MemoryType.PceWorkRam => "WRAM",
				MemoryType.PceSaveRam => "SRAM",
				MemoryType.PceCdromRam => "CDRAM",
				MemoryType.PceCardRam => "Card RAM",
				MemoryType.PceAdpcmRam => "ADPCM",
				MemoryType.PceArcadeCardRam => "ARC",
				MemoryType.PceVideoRam => "VRAM",
				MemoryType.PceVideoRamVdc2 => "VRAM2",
				MemoryType.PcePaletteRam => "PAL",
				MemoryType.PceSpriteRam => "SPR",
				MemoryType.PceSpriteRamVdc2 => "SPR2",

				MemoryType.SmsMemory => "CPU",
				MemoryType.SmsPrgRom => "ROM",
				MemoryType.SmsWorkRam => "WRAM",
				MemoryType.SmsCartRam => "SRAM",
				MemoryType.SmsBootRom => "BIOS",
				MemoryType.SmsVideoRam => "VRAM",
				MemoryType.SmsPaletteRam => "PAL",
				MemoryType.SmsPort => "PORT",

				MemoryType.GbaMemory => "CPU",
				MemoryType.GbaPrgRom => "ROM",
				MemoryType.GbaBootRom => "BIOS",
				MemoryType.GbaSaveRam => "SRAM",
				MemoryType.GbaIntWorkRam => "IWRAM",
				MemoryType.GbaExtWorkRam => "EWRAM",
				MemoryType.GbaVideoRam => "VRAM",
				MemoryType.GbaSpriteRam => "OAM",
				MemoryType.GbaPaletteRam => "PAL",

				MemoryType.WsMemory => "CPU",
				MemoryType.WsPrgRom => "ROM",
				MemoryType.WsWorkRam => "WRAM",
				MemoryType.WsCartRam => "SRAM",
				MemoryType.WsCartEeprom => "EEPROM",
				MemoryType.WsBootRom => "BOOT",
				MemoryType.WsInternalEeprom => "IEEPROM",
				MemoryType.WsPort => "PORT",

				MemoryType.MdMemory => "CPU",
				MemoryType.MdZ80Memory => "Z80",
				MemoryType.MdPrgRom => "ROM",
				MemoryType.MdWorkRam => "WRAM",
				MemoryType.MdZ80Ram => "ZRAM",
				MemoryType.MdSaveRam => "SRAM",
				MemoryType.MdVideoRam => "VRAM",
				MemoryType.MdPaletteRam => "CRAM",
				MemoryType.MdVScrollRam => "VSRAM",
				MemoryType.MdTmssRom => "TMSS",

				MemoryType.McdMemory => "SUB",
				MemoryType.McdPrgRam => "PRAM",
				MemoryType.McdWordRam => "WORD",
				MemoryType.McdBackupRam => "BRAM",
				MemoryType.McdPcmRam => "PCM",
				MemoryType.McdCdcRam => "CDC",
				MemoryType.McdBios => "BIOS",

				MemoryType.M32xMasterMemory => "SH2M",
				MemoryType.M32xSlaveMemory => "SH2S",
				MemoryType.M32xSdram => "SDRAM",
				MemoryType.M32xFrameBuffer => "FB",
				MemoryType.M32xPalette => "PAL",
				MemoryType.M32xBootRom => "BOOT",

				MemoryType.AtariMemory => "CPU",
				MemoryType.AtariPrgRom => "ROM",
				MemoryType.AtariWorkRam => "RAM",
				MemoryType.AtariCartRam => "CRAM",
				MemoryType.AtariRiotRam => "RIOT",

				MemoryType.LynxMemory => "CPU",
				MemoryType.LynxPrgRom => "ROM",
				MemoryType.LynxWorkRam => "RAM",
				MemoryType.LynxSaveRam => "SRAM",
				MemoryType.LynxBootRom => "BOOT",

				MemoryType.NdsArm9Memory => "ARM9",
				MemoryType.NdsArm7Memory => "ARM7",
				MemoryType.NdsPrgRom => "ROM",
				MemoryType.NdsMainRam => "RAM",
				MemoryType.NdsSharedWram => "WRAM",
				MemoryType.NdsArm7Wram => "WRAM7",
				MemoryType.NdsItcm => "ITCM",
				MemoryType.NdsDtcm => "DTCM",
				MemoryType.NdsVideoRam => "VRAM",
				MemoryType.NdsPaletteRam => "PAL",
				MemoryType.NdsSpriteRam => "OAM",
				MemoryType.NdsSaveRam => "SRAM",
				MemoryType.NdsArm9BootRom => "BIOS9",
				MemoryType.NdsArm7BootRom => "BIOS7",

				MemoryType.SaturnMasterMemory => "SH2M",
				MemoryType.SaturnSlaveMemory => "SH2S",
				MemoryType.SaturnM68kMemory => "68K",
				MemoryType.SaturnWorkRamHigh => "WRAMH",
				MemoryType.SaturnWorkRamLow => "WRAML",
				MemoryType.SaturnVdp1Ram => "VRAM1",
				MemoryType.SaturnVdp1FrameBuffer => "FB",
				MemoryType.SaturnVdp2Ram => "VRAM2",
				MemoryType.SaturnColorRam => "CRAM",
				MemoryType.SaturnSoundRam => "SRAM",
				MemoryType.SaturnBackupRam => "BKUP",
				MemoryType.SaturnCartRam => "CART",
				MemoryType.SaturnBootRom => "BIOS",

				MemoryType.None => "n/a",

				_ => throw new Exception("invalid type"),
			};
		}

		public static bool IsUnmapped(this MemoryType memoryType)
		{
			switch(memoryType) {
				case MemoryType.SmsPort:
				case MemoryType.WsPort:
				case MemoryType.WsCartEeprom:
				case MemoryType.WsInternalEeprom:
				case MemoryType.NdsPrgRom:
				case MemoryType.NdsSaveRam:
				case MemoryType.SaturnVdp1FrameBuffer:
				case MemoryType.SaturnBackupRam:
					return true;
			}

			return false;
		}

		public static string GetFormatString(this MemoryType memType)
		{
			//TODO performance
			CpuType cpuType = memType.ToCpuType();
			if(memType == cpuType.ToMemoryType()) {
				return "X" + cpuType.GetAddressSize();
			}

			return memType switch {
				MemoryType.NesPpuMemory => "X4",
				MemoryType.NesSpriteRam => "X2",
				_ => "X" + (DebugApi.GetMemorySize(memType) - 1).ToString("X").Length
			};
		}

		public static bool IsWordAddressing(this MemoryType memType)
		{
			return memType switch {
				MemoryType.SnesVideoRam => true,
				MemoryType.SnesSpriteRam => true,
				MemoryType.SnesCgRam => true,
				MemoryType.PceVideoRam => true,
				MemoryType.PceSpriteRam => true,
				MemoryType.PceVideoRamVdc2 => true,
				MemoryType.PceSpriteRamVdc2 => true,
				_ => false
			};
		}
	}
}
