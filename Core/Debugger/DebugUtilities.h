#pragma once
#include "pch.h"
#include "Debugger/DebugTypes.h"
#include "Shared/MemoryType.h"
#include "Utilities/HexUtilities.h"

class DebugUtilities
{
public:
	static constexpr MemoryType GetCpuMemoryType(CpuType type)
	{
		switch(type) {
			case CpuType::Snes: return MemoryType::SnesMemory;
			case CpuType::Spc: return MemoryType::SpcMemory;
			case CpuType::NecDsp: return MemoryType::NecDspMemory;
			case CpuType::Sa1: return MemoryType::Sa1Memory;
			case CpuType::Gsu: return MemoryType::GsuMemory;
			case CpuType::Cx4: return MemoryType::Cx4Memory;
			case CpuType::St018: return MemoryType::St018Memory;
			case CpuType::Gameboy: return MemoryType::GameboyMemory;
			case CpuType::Nes: return MemoryType::NesMemory;
			case CpuType::Pce: return MemoryType::PceMemory;
			case CpuType::Sms: return MemoryType::SmsMemory;
			case CpuType::Gba: return MemoryType::GbaMemory;
			case CpuType::Ws: return MemoryType::WsMemory;
			case CpuType::MdM68k: return MemoryType::MdMemory;
			case CpuType::MdZ80: return MemoryType::MdZ80Memory;
			case CpuType::McdM68k: return MemoryType::McdMemory;
			case CpuType::M32xMaster: return MemoryType::M32xMasterMemory;
			case CpuType::M32xSlave: return MemoryType::M32xSlaveMemory;
			case CpuType::Atari: return MemoryType::AtariMemory;
			case CpuType::Lynx: return MemoryType::LynxMemory;
			case CpuType::NdsArm9: return MemoryType::NdsArm9Memory;
			case CpuType::NdsArm7: return MemoryType::NdsArm7Memory;
			case CpuType::SaturnMaster: return MemoryType::SaturnMasterMemory;
			case CpuType::SaturnSlave: return MemoryType::SaturnSlaveMemory;
			case CpuType::SaturnM68k: return MemoryType::SaturnM68kMemory;
		}

		throw std::runtime_error("Invalid CPU type");
	}

	static constexpr int GetProgramCounterSize(CpuType type)
	{
		switch(type) {
			case CpuType::Snes: return 6;
			case CpuType::Spc: return 4;
			case CpuType::NecDsp: return 6;
			case CpuType::Sa1: return 6;
			case CpuType::Gsu: return 6;
			case CpuType::Cx4: return 6;
			case CpuType::St018: return 8;
			case CpuType::Gameboy: return 4;
			case CpuType::Nes: return 4;
			case CpuType::Pce: return 4;
			case CpuType::Sms: return 4;
			case CpuType::Gba: return 8;
			case CpuType::Ws: return 5;
			case CpuType::MdM68k: return 6;
			case CpuType::MdZ80: return 4;
			case CpuType::McdM68k: return 6;
			case CpuType::M32xMaster: return 8;
			case CpuType::M32xSlave: return 8;
			case CpuType::Atari: return 4;
			case CpuType::Lynx: return 4;
			case CpuType::NdsArm9: return 8;
			case CpuType::NdsArm7: return 8;
			case CpuType::SaturnMaster: return 8;
			case CpuType::SaturnSlave: return 8;
			case CpuType::SaturnM68k: return 6;
		}

		throw std::runtime_error("Invalid CPU type");
	}

	static constexpr ByteCodeFormat GetByteCodeFormat(CpuType type)
	{
		switch(type) {
			case CpuType::St018:
			case CpuType::Gba:
			case CpuType::NdsArm9:
			case CpuType::NdsArm7:
				return ByteCodeFormat::HexValue;
		}

		return ByteCodeFormat::Bytes;
	}

	static constexpr CpuType ToCpuType(MemoryType type)
	{
		switch(type) {
			case MemoryType::SnesMemory:
			case MemoryType::SnesCgRam:
			case MemoryType::SnesPrgRom:
			case MemoryType::SnesSaveRam:
			case MemoryType::SnesSpriteRam:
			case MemoryType::SnesVideoRam:
			case MemoryType::SnesWorkRam:
			case MemoryType::BsxMemoryPack:
			case MemoryType::BsxPsRam:
			case MemoryType::SufamiTurboFirmware:
			case MemoryType::SufamiTurboSecondCart:
			case MemoryType::SufamiTurboSecondCartRam:
			case MemoryType::SnesRegister:
				return CpuType::Snes;

			case MemoryType::SpcMemory:
			case MemoryType::SpcRam:
			case MemoryType::SpcRom:
			case MemoryType::SpcDspRegisters:
				return CpuType::Spc;

			case MemoryType::GsuMemory:
			case MemoryType::GsuWorkRam:
				return CpuType::Gsu;

			case MemoryType::Sa1InternalRam:
			case MemoryType::Sa1Memory:
				return CpuType::Sa1;

			case MemoryType::NecDspMemory:
			case MemoryType::DspDataRam:
			case MemoryType::DspDataRom:
			case MemoryType::DspProgramRom:
				return CpuType::NecDsp;

			case MemoryType::Cx4DataRam:
			case MemoryType::Cx4Memory:
				return CpuType::Cx4;

			case MemoryType::St018Memory:
			case MemoryType::St018PrgRom:
			case MemoryType::St018DataRom:
			case MemoryType::St018WorkRam:
				return CpuType::St018;

			case MemoryType::GbPrgRom:
			case MemoryType::GbWorkRam:
			case MemoryType::GbCartRam:
			case MemoryType::GbHighRam:
			case MemoryType::GbBootRom:
			case MemoryType::GbVideoRam:
			case MemoryType::GbSpriteRam:
			case MemoryType::GbBgPaletteRam:
			case MemoryType::GbObjPaletteRam:
			case MemoryType::GameboyMemory:
				return CpuType::Gameboy;

			case MemoryType::NesChrRam:
			case MemoryType::NesChrRom:
			case MemoryType::NesInternalRam:
			case MemoryType::NesMemory:
			case MemoryType::NesNametableRam:
			case MemoryType::NesMapperRam:
			case MemoryType::NesPaletteRam:
			case MemoryType::NesPpuMemory:
			case MemoryType::NesPrgRom:
			case MemoryType::NesSaveRam:
			case MemoryType::NesSpriteRam:
			case MemoryType::NesSecondarySpriteRam:
			case MemoryType::NesWorkRam:
				return CpuType::Nes;

			case MemoryType::PceMemory:
			case MemoryType::PcePrgRom:
			case MemoryType::PceWorkRam:
			case MemoryType::PceSaveRam:
			case MemoryType::PceCdromRam:
			case MemoryType::PceCardRam:
			case MemoryType::PceAdpcmRam:
			case MemoryType::PceArcadeCardRam:
			case MemoryType::PceVideoRam:
			case MemoryType::PceVideoRamVdc2:
			case MemoryType::PcePaletteRam:
			case MemoryType::PceSpriteRam:
			case MemoryType::PceSpriteRamVdc2:
				return CpuType::Pce;

			case MemoryType::SmsMemory:
			case MemoryType::SmsPrgRom:
			case MemoryType::SmsWorkRam:
			case MemoryType::SmsCartRam:
			case MemoryType::SmsBootRom:
			case MemoryType::SmsVideoRam:
			case MemoryType::SmsPaletteRam:
			case MemoryType::SmsPort:
				return CpuType::Sms;

			case MemoryType::GbaMemory:
			case MemoryType::GbaPrgRom:
			case MemoryType::GbaBootRom:
			case MemoryType::GbaSaveRam:
			case MemoryType::GbaIntWorkRam:
			case MemoryType::GbaExtWorkRam:
			case MemoryType::GbaVideoRam:
			case MemoryType::GbaSpriteRam:
			case MemoryType::GbaPaletteRam:
				return CpuType::Gba;

			case MemoryType::WsMemory:
			case MemoryType::WsPrgRom:
			case MemoryType::WsWorkRam:
			case MemoryType::WsCartRam:
			case MemoryType::WsCartEeprom:
			case MemoryType::WsBootRom:
			case MemoryType::WsInternalEeprom:
			case MemoryType::WsPort:
				return CpuType::Ws;

			case MemoryType::MdMemory:
			case MemoryType::MdPrgRom:
			case MemoryType::MdWorkRam:
			case MemoryType::MdSaveRam:
			case MemoryType::MdVideoRam:
			case MemoryType::MdPaletteRam:
			case MemoryType::MdVScrollRam:
			case MemoryType::MdTmssRom:
				return CpuType::MdM68k;

			case MemoryType::MdZ80Memory:
			case MemoryType::MdZ80Ram:
				return CpuType::MdZ80;

			case MemoryType::McdMemory:
			case MemoryType::McdPrgRam:
			case MemoryType::McdWordRam:
			case MemoryType::McdBackupRam:
			case MemoryType::McdPcmRam:
			case MemoryType::McdCdcRam:
			case MemoryType::McdBios:
				return CpuType::McdM68k;

			case MemoryType::M32xMasterMemory:
			case MemoryType::M32xSdram:
			case MemoryType::M32xFrameBuffer:
			case MemoryType::M32xPalette:
			case MemoryType::M32xBootRom:
				return CpuType::M32xMaster;

			case MemoryType::M32xSlaveMemory:
				return CpuType::M32xSlave;

			case MemoryType::AtariMemory:
			case MemoryType::AtariPrgRom:
			case MemoryType::AtariWorkRam:
			case MemoryType::AtariCartRam:
			case MemoryType::AtariRiotRam:
				return CpuType::Atari;

			case MemoryType::LynxMemory:
			case MemoryType::LynxPrgRom:
			case MemoryType::LynxWorkRam:
			case MemoryType::LynxSaveRam:
			case MemoryType::LynxBootRom:
				return CpuType::Lynx;

			case MemoryType::NdsArm9Memory:
			case MemoryType::NdsPrgRom:
			case MemoryType::NdsMainRam:
			case MemoryType::NdsSharedWram:
			case MemoryType::NdsItcm:
			case MemoryType::NdsDtcm:
			case MemoryType::NdsVideoRam:
			case MemoryType::NdsPaletteRam:
			case MemoryType::NdsSpriteRam:
			case MemoryType::NdsSaveRam:
			case MemoryType::NdsArm9BootRom:
				return CpuType::NdsArm9;

			case MemoryType::NdsArm7Memory:
			case MemoryType::NdsArm7Wram:
			case MemoryType::NdsArm7BootRom:
				return CpuType::NdsArm7;

			case MemoryType::SaturnMasterMemory:
			case MemoryType::SaturnWorkRamHigh:
			case MemoryType::SaturnWorkRamLow:
			case MemoryType::SaturnVdp1Ram:
			case MemoryType::SaturnVdp1FrameBuffer:
			case MemoryType::SaturnVdp2Ram:
			case MemoryType::SaturnColorRam:
			case MemoryType::SaturnBackupRam:
			case MemoryType::SaturnCartRam:
			case MemoryType::SaturnBootRom:
				return CpuType::SaturnMaster;

			case MemoryType::SaturnSlaveMemory:
				return CpuType::SaturnSlave;

			case MemoryType::SaturnM68kMemory:
			case MemoryType::SaturnSoundRam:
				return CpuType::SaturnM68k;

			default:
				throw std::runtime_error("Invalid CPU type");
		}
	}

	static constexpr bool IsRelativeMemory(MemoryType memType)
	{
		return memType <= GetLastCpuMemoryType();
	}

	static constexpr MemoryType GetLastCpuMemoryType()
	{
		return MemoryType::SaturnM68kMemory;
	}

	static constexpr bool IsPpuMemory(MemoryType memType)
	{
		switch(memType) {
			case MemoryType::SnesVideoRam:
			case MemoryType::SnesSpriteRam:
			case MemoryType::SnesCgRam:
			case MemoryType::GbVideoRam:
			case MemoryType::GbSpriteRam:

			case MemoryType::NesChrRam:
			case MemoryType::NesChrRom:
			case MemoryType::NesSpriteRam:
			case MemoryType::NesPaletteRam:
			case MemoryType::NesNametableRam:
			case MemoryType::NesSecondarySpriteRam:
			case MemoryType::NesPpuMemory:
				return true;

			case MemoryType::PceVideoRam:
			case MemoryType::PceVideoRamVdc2:
			case MemoryType::PcePaletteRam:
			case MemoryType::PceSpriteRam:
			case MemoryType::PceSpriteRamVdc2:
				return true;

			case MemoryType::SmsVideoRam:
			case MemoryType::SmsPaletteRam:
				return true;

			case MemoryType::GbaVideoRam:
			case MemoryType::GbaSpriteRam:
			case MemoryType::GbaPaletteRam:
				return true;

			case MemoryType::MdVideoRam:
			case MemoryType::MdPaletteRam:
			case MemoryType::MdVScrollRam:
				return true;

			case MemoryType::NdsVideoRam:
			case MemoryType::NdsPaletteRam:
			case MemoryType::NdsSpriteRam:
				return true;

			case MemoryType::SaturnVdp1Ram:
			case MemoryType::SaturnVdp1FrameBuffer:
			case MemoryType::SaturnVdp2Ram:
			case MemoryType::SaturnColorRam:
				return true;

			default:
				return false;
		}
	}

	//Order of the bytes of the 16 and 32-bit values. The 68000 and the SH-2 store the upper byte first.
	static constexpr bool IsBigEndian(MemoryType memType)
	{
		switch(memType) {
			case MemoryType::MdMemory:
			case MemoryType::MdPrgRom:
			case MemoryType::MdWorkRam:
			case MemoryType::MdSaveRam:
			case MemoryType::MdVideoRam:
			case MemoryType::MdTmssRom:
				//Not the palette and the vertical scroll RAM: they are arrays of 16-bit values in the emulator's own order
				return true;

			case MemoryType::McdMemory:
			case MemoryType::McdPrgRam:
			case MemoryType::McdWordRam:
			case MemoryType::McdBackupRam:
			case MemoryType::McdPcmRam:
			case MemoryType::McdCdcRam:
			case MemoryType::McdBios:
				return true;

			case MemoryType::M32xMasterMemory:
			case MemoryType::M32xSlaveMemory:
			case MemoryType::M32xSdram:
			case MemoryType::M32xFrameBuffer:
			case MemoryType::M32xBootRom:
				return true;

			case MemoryType::SaturnMasterMemory:
			case MemoryType::SaturnSlaveMemory:
			case MemoryType::SaturnM68kMemory:
			case MemoryType::SaturnWorkRamHigh:
			case MemoryType::SaturnWorkRamLow:
			case MemoryType::SaturnVdp1Ram:
			case MemoryType::SaturnVdp1FrameBuffer:
			case MemoryType::SaturnVdp2Ram:
			case MemoryType::SaturnColorRam:
			case MemoryType::SaturnSoundRam:
			case MemoryType::SaturnBackupRam:
			case MemoryType::SaturnCartRam:
			case MemoryType::SaturnBootRom:
				return true;

			default:
				return false;
		}
	}

	static constexpr bool IsCartRom(MemoryType memType)
	{
		switch(memType) {
			case MemoryType::SnesPrgRom:
			case MemoryType::GbPrgRom:
			case MemoryType::NesPrgRom:
			case MemoryType::NesChrRom:
			case MemoryType::PcePrgRom:
			case MemoryType::DspDataRom:
			case MemoryType::DspProgramRom:
			case MemoryType::St018PrgRom:
			case MemoryType::St018DataRom:
			case MemoryType::SufamiTurboSecondCart:
			case MemoryType::SmsPrgRom:
			case MemoryType::GbaPrgRom:
			case MemoryType::WsPrgRom:
			case MemoryType::MdPrgRom:
			case MemoryType::AtariPrgRom:
			case MemoryType::LynxPrgRom:
			case MemoryType::NdsPrgRom:
				return true;

			default:
				return false;
		}
	}

	static constexpr bool IsRom(MemoryType memType)
	{
		if(IsCartRom(memType)) {
			return true;
		}

		switch(memType) {
			case MemoryType::GbBootRom:
			case MemoryType::SufamiTurboFirmware:
			case MemoryType::SpcRom:
			case MemoryType::SmsBootRom:
			case MemoryType::GbaBootRom:
			case MemoryType::WsBootRom:
			case MemoryType::MdTmssRom:
			case MemoryType::McdBios:
			case MemoryType::M32xBootRom:
			case MemoryType::NdsArm9BootRom:
			case MemoryType::NdsArm7BootRom:
			case MemoryType::SaturnBootRom:
				return true;

			default:
				return false;
		}
	}

	static constexpr bool IsVolatileRam(MemoryType memType)
	{
		if(IsRom(memType)) {
			return false;
		}

		switch(memType) {
			case MemoryType::NesSaveRam:
			case MemoryType::GbCartRam:
			case MemoryType::SnesSaveRam:
			case MemoryType::SufamiTurboSecondCartRam:
			case MemoryType::PceSaveRam:
			case MemoryType::SnesRegister:
			case MemoryType::SmsCartRam:
			case MemoryType::GbaSaveRam:
			case MemoryType::WsCartRam:
			case MemoryType::MdSaveRam:
			case MemoryType::McdBackupRam:
			case MemoryType::NdsSaveRam:
			case MemoryType::SaturnBackupRam:
			case MemoryType::SaturnCartRam:
				return false;

			default:
				return true;
		}
	}

	static constexpr CpuType GetLastCpuType()
	{
		return CpuType::SaturnM68k;
	}

	//False for memory that can't contain code, and that is too big (the DS's cartridges have up to 512 MB) to store
	//the disassembly and the number of accesses of each byte
	static constexpr bool SupportsAccessInfo(MemoryType memType)
	{
		return memType != MemoryType::NdsPrgRom && memType != MemoryType::NdsSaveRam && memType != MemoryType::SaturnVdp1FrameBuffer && memType != MemoryType::SaturnBackupRam;
	}

	static string AddressToHex(CpuType cpuType, int32_t address)
	{
		int size = GetProgramCounterSize(cpuType);
		if(size == 4) {
			return HexUtilities::ToHex((uint16_t)address);
		} else if(size == 5) {
			return HexUtilities::ToHex20(address);
		} else if(size == 6) {
			return HexUtilities::ToHex24(address);
		} else if(size == 8) {
			return HexUtilities::ToHex32(address);
		} else {
			return HexUtilities::ToHex(address);
		}
	}

	static constexpr int GetMemoryTypeCount()
	{
		return (int)MemoryType::None + 1;
	}
};