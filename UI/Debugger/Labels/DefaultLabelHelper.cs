using Mesen.Config;
using Mesen.Interop;
using System;
using System.Collections.Generic;

namespace Mesen.Debugger.Labels
{
	public class DefaultLabelHelper
	{
		public static void SetDefaultLabels()
		{
			if(ConfigManager.Config.Debug.Debugger.DisableDefaultLabels) {
				return;
			}

			HashSet<CpuType> cpuTypes = EmuApi.GetRomInfo().CpuTypes;
			if(cpuTypes.Contains(CpuType.Gameboy)) {
				SetGameboyDefaultLabels();
			}

			if(cpuTypes.Contains(CpuType.Snes)) {
				SetSnesDefaultLabels();
			} else if(cpuTypes.Contains(CpuType.Nes)) {
				SetDefaultNesLabels();
			} else if(cpuTypes.Contains(CpuType.Pce)) {
				SetPceDefaultLabels();
			} else if(cpuTypes.Contains(CpuType.Sms)) {
				SetSmsDefaultLabels();
			} else if(cpuTypes.Contains(CpuType.Gba)) {
				SetGbaDefaultLabels();
			} else if(cpuTypes.Contains(CpuType.Ws)) {
				SetWsDefaultLabels();
			} else if(cpuTypes.Contains(CpuType.Atari)) {
				if(EmuApi.GetRomInfo().Format == RomFormat.Atari7800) {
					SetAtari7800DefaultLabels();
				} else {
					SetAtari2600DefaultLabels();
				}
			} else if(cpuTypes.Contains(CpuType.Lynx)) {
				SetLynxDefaultLabels();
			} else if(cpuTypes.Contains(CpuType.NdsArm9)) {
				SetNdsDefaultLabels();
			} else if(cpuTypes.Contains(CpuType.SaturnMaster)) {
				SetSaturnDefaultLabels();
			}
		}

		private static void SetSnesDefaultLabels()
		{
			//B-Bus registers
			LabelManager.SetLabel(0x2100, MemoryType.SnesRegister, "INIDISP", "Screen Display Register");
			LabelManager.SetLabel(0x2101, MemoryType.SnesRegister, "OBSEL", "Object Size and Character Size Register");
			LabelManager.SetLabel(0x2102, MemoryType.SnesRegister, "OAMADDL", "OAM Address Registers (Low)");
			LabelManager.SetLabel(0x2103, MemoryType.SnesRegister, "OAMADDH", "OAM Address Registers (High)");
			LabelManager.SetLabel(0x2104, MemoryType.SnesRegister, "OAMDATA", "OAM Data Write Register");
			LabelManager.SetLabel(0x2105, MemoryType.SnesRegister, "BGMODE", "BG Mode and Character Size Register");
			LabelManager.SetLabel(0x2106, MemoryType.SnesRegister, "MOSAIC", "Mosaic Register");
			LabelManager.SetLabel(0x2107, MemoryType.SnesRegister, "BG1SC", "BG Tilemap Address Registers (BG1)");
			LabelManager.SetLabel(0x2108, MemoryType.SnesRegister, "BG2SC", "BG Tilemap Address Registers (BG2)");
			LabelManager.SetLabel(0x2109, MemoryType.SnesRegister, "BG3SC", "BG Tilemap Address Registers (BG3)");
			LabelManager.SetLabel(0x210A, MemoryType.SnesRegister, "BG4SC", "BG Tilemap Address Registers (BG4)");
			LabelManager.SetLabel(0x210B, MemoryType.SnesRegister, "BG12NBA", "BG Character Address Registers (BG1&2)");
			LabelManager.SetLabel(0x210C, MemoryType.SnesRegister, "BG34NBA", "BG Character Address Registers (BG3&4)");
			LabelManager.SetLabel(0x210D, MemoryType.SnesRegister, "BG1HOFS", "BG Scroll Registers (BG1)");
			LabelManager.SetLabel(0x210E, MemoryType.SnesRegister, "BG1VOFS", "BG Scroll Registers (BG1)");
			LabelManager.SetLabel(0x210F, MemoryType.SnesRegister, "BG2HOFS", "BG Scroll Registers (BG2)");
			LabelManager.SetLabel(0x2110, MemoryType.SnesRegister, "BG2VOFS", "BG Scroll Registers (BG2)");
			LabelManager.SetLabel(0x2111, MemoryType.SnesRegister, "BG3HOFS", "BG Scroll Registers (BG3)");
			LabelManager.SetLabel(0x2112, MemoryType.SnesRegister, "BG3VOFS", "BG Scroll Registers (BG3)");
			LabelManager.SetLabel(0x2113, MemoryType.SnesRegister, "BG4HOFS", "BG Scroll Registers (BG4)");
			LabelManager.SetLabel(0x2114, MemoryType.SnesRegister, "BG4VOFS", "BG Scroll Registers (BG4)");
			LabelManager.SetLabel(0x2115, MemoryType.SnesRegister, "VMAIN", "Video Port Control Register");
			LabelManager.SetLabel(0x2116, MemoryType.SnesRegister, "VMADDL", "VRAM Address Registers (Low)");
			LabelManager.SetLabel(0x2117, MemoryType.SnesRegister, "VMADDH", "VRAM Address Registers (High)");
			LabelManager.SetLabel(0x2118, MemoryType.SnesRegister, "VMDATAL", "VRAM Data Write Registers (Low)");
			LabelManager.SetLabel(0x2119, MemoryType.SnesRegister, "VMDATAH", "VRAM Data Write Registers (High)");
			LabelManager.SetLabel(0x211A, MemoryType.SnesRegister, "M7SEL", "Mode 7 Settings Register");
			LabelManager.SetLabel(0x211B, MemoryType.SnesRegister, "M7A", "Mode 7 Matrix Registers");
			LabelManager.SetLabel(0x211C, MemoryType.SnesRegister, "M7B", "Mode 7 Matrix Registers");
			LabelManager.SetLabel(0x211D, MemoryType.SnesRegister, "M7C", "Mode 7 Matrix Registers");
			LabelManager.SetLabel(0x211E, MemoryType.SnesRegister, "M7D", "Mode 7 Matrix Registers");
			LabelManager.SetLabel(0x211F, MemoryType.SnesRegister, "M7X", "Mode 7 Matrix Registers");
			LabelManager.SetLabel(0x2120, MemoryType.SnesRegister, "M7Y", "Mode 7 Matrix Registers");
			LabelManager.SetLabel(0x2121, MemoryType.SnesRegister, "CGADD", "CGRAM Address Register");
			LabelManager.SetLabel(0x2122, MemoryType.SnesRegister, "CGDATA", "CGRAM Data Write Register");
			LabelManager.SetLabel(0x2123, MemoryType.SnesRegister, "W12SEL", "Window Mask Settings Registers");
			LabelManager.SetLabel(0x2124, MemoryType.SnesRegister, "W34SEL", "Window Mask Settings Registers");
			LabelManager.SetLabel(0x2125, MemoryType.SnesRegister, "WOBJSEL", "Window Mask Settings Registers");
			LabelManager.SetLabel(0x2126, MemoryType.SnesRegister, "WH0", "Window Position Registers (WH0)");
			LabelManager.SetLabel(0x2127, MemoryType.SnesRegister, "WH1", "Window Position Registers (WH1)");
			LabelManager.SetLabel(0x2128, MemoryType.SnesRegister, "WH2", "Window Position Registers (WH2)");
			LabelManager.SetLabel(0x2129, MemoryType.SnesRegister, "WH3", "Window Position Registers (WH3)");
			LabelManager.SetLabel(0x212A, MemoryType.SnesRegister, "WBGLOG", "Window Mask Logic registers (BG)");
			LabelManager.SetLabel(0x212B, MemoryType.SnesRegister, "WOBJLOG", "Window Mask Logic registers (OBJ)");
			LabelManager.SetLabel(0x212C, MemoryType.SnesRegister, "TM", "Screen Destination Registers");
			LabelManager.SetLabel(0x212D, MemoryType.SnesRegister, "TS", "Screen Destination Registers");
			LabelManager.SetLabel(0x212E, MemoryType.SnesRegister, "TMW", "Window Mask Destination Registers");
			LabelManager.SetLabel(0x212F, MemoryType.SnesRegister, "TSW", "Window Mask Destination Registers");
			LabelManager.SetLabel(0x2130, MemoryType.SnesRegister, "CGWSEL", "Color Math Registers");
			LabelManager.SetLabel(0x2131, MemoryType.SnesRegister, "CGADSUB", "Color Math Registers");
			LabelManager.SetLabel(0x2132, MemoryType.SnesRegister, "COLDATA", "Color Math Registers");
			LabelManager.SetLabel(0x2133, MemoryType.SnesRegister, "SETINI", "Screen Mode Select Register");
			LabelManager.SetLabel(0x2134, MemoryType.SnesRegister, "MPYL", "Multiplication Result Registers");
			LabelManager.SetLabel(0x2135, MemoryType.SnesRegister, "MPYM", "Multiplication Result Registers");
			LabelManager.SetLabel(0x2136, MemoryType.SnesRegister, "MPYH", "Multiplication Result Registers");
			LabelManager.SetLabel(0x2137, MemoryType.SnesRegister, "SLHV", "Software Latch Register");
			LabelManager.SetLabel(0x2138, MemoryType.SnesRegister, "OAMDATAREAD", "OAM Data Read Register");
			LabelManager.SetLabel(0x2139, MemoryType.SnesRegister, "VMDATALREAD", "VRAM Data Read Register (Low)");
			LabelManager.SetLabel(0x213A, MemoryType.SnesRegister, "VMDATAHREAD", "VRAM Data Read Register (High)");
			LabelManager.SetLabel(0x213B, MemoryType.SnesRegister, "CGDATAREAD", "CGRAM Data Read Register");
			LabelManager.SetLabel(0x213C, MemoryType.SnesRegister, "OPHCT", "Scanline Location Registers (Horizontal)");
			LabelManager.SetLabel(0x213D, MemoryType.SnesRegister, "OPVCT", "Scanline Location Registers (Vertical)");
			LabelManager.SetLabel(0x213E, MemoryType.SnesRegister, "STAT77", "PPU Status Register");
			LabelManager.SetLabel(0x213F, MemoryType.SnesRegister, "STAT78", "PPU Status Register");
			LabelManager.SetLabel(0x2140, MemoryType.SnesRegister, "APUIO0", "APU IO Registers");
			LabelManager.SetLabel(0x2141, MemoryType.SnesRegister, "APUIO1", "APU IO Registers");
			LabelManager.SetLabel(0x2142, MemoryType.SnesRegister, "APUIO2", "APU IO Registers");
			LabelManager.SetLabel(0x2143, MemoryType.SnesRegister, "APUIO3", "APU IO Registers");
			LabelManager.SetLabel(0x2180, MemoryType.SnesRegister, "WMDATA", "WRAM Data Register");
			LabelManager.SetLabel(0x2181, MemoryType.SnesRegister, "WMADDL", "WRAM Address Registers");
			LabelManager.SetLabel(0x2182, MemoryType.SnesRegister, "WMADDM", "WRAM Address Registers");
			LabelManager.SetLabel(0x2183, MemoryType.SnesRegister, "WMADDH", "WRAM Address Registers");

			//A-Bus registers (CPU registers)
			LabelManager.SetLabel(0x4016, MemoryType.SnesRegister, "JOYSER0", "Old Style Joypad Registers");
			LabelManager.SetLabel(0x4017, MemoryType.SnesRegister, "JOYSER1", "Old Style Joypad Registers");

			LabelManager.SetLabel(0x4200, MemoryType.SnesRegister, "NMITIMEN", "Interrupt Enable Register");
			LabelManager.SetLabel(0x4201, MemoryType.SnesRegister, "WRIO", "IO Port Write Register");
			LabelManager.SetLabel(0x4202, MemoryType.SnesRegister, "WRMPYA", "Multiplicand Registers");
			LabelManager.SetLabel(0x4203, MemoryType.SnesRegister, "WRMPYB", "Multiplicand Registers");
			LabelManager.SetLabel(0x4204, MemoryType.SnesRegister, "WRDIVL", "Divisor & Dividend Registers");
			LabelManager.SetLabel(0x4205, MemoryType.SnesRegister, "WRDIVH", "Divisor & Dividend Registers");
			LabelManager.SetLabel(0x4206, MemoryType.SnesRegister, "WRDIVB", "Divisor & Dividend Registers");
			LabelManager.SetLabel(0x4207, MemoryType.SnesRegister, "HTIMEL", "IRQ Timer Registers (Horizontal - Low)");
			LabelManager.SetLabel(0x4208, MemoryType.SnesRegister, "HTIMEH", "IRQ Timer Registers (Horizontal - High)");
			LabelManager.SetLabel(0x4209, MemoryType.SnesRegister, "VTIMEL", "IRQ Timer Registers (Vertical - Low)");
			LabelManager.SetLabel(0x420A, MemoryType.SnesRegister, "VTIMEH", "IRQ Timer Registers (Vertical - High)");
			LabelManager.SetLabel(0x420B, MemoryType.SnesRegister, "MDMAEN", "DMA Enable Register");
			LabelManager.SetLabel(0x420C, MemoryType.SnesRegister, "HDMAEN", "HDMA Enable Register");
			LabelManager.SetLabel(0x420D, MemoryType.SnesRegister, "MEMSEL", "ROM Speed Register");
			LabelManager.SetLabel(0x4210, MemoryType.SnesRegister, "RDNMI", "Interrupt Flag Registers");
			LabelManager.SetLabel(0x4211, MemoryType.SnesRegister, "TIMEUP", "Interrupt Flag Registers");
			LabelManager.SetLabel(0x4212, MemoryType.SnesRegister, "HVBJOY", "PPU Status Register");
			LabelManager.SetLabel(0x4213, MemoryType.SnesRegister, "RDIO", "IO Port Read Register");
			LabelManager.SetLabel(0x4214, MemoryType.SnesRegister, "RDDIVL", "Multiplication Or Divide Result Registers (Low)");
			LabelManager.SetLabel(0x4215, MemoryType.SnesRegister, "RDDIVH", "Multiplication Or Divide Result Registers (High)");
			LabelManager.SetLabel(0x4216, MemoryType.SnesRegister, "RDMPYL", "Multiplication Or Divide Result Registers (Low)");
			LabelManager.SetLabel(0x4217, MemoryType.SnesRegister, "RDMPYH", "Multiplication Or Divide Result Registers (High)");
			LabelManager.SetLabel(0x4218, MemoryType.SnesRegister, "JOY1L", "Controller Port Data Registers (Pad 1 - Low)");
			LabelManager.SetLabel(0x4219, MemoryType.SnesRegister, "JOY1H", "Controller Port Data Registers (Pad 1 - High)");
			LabelManager.SetLabel(0x421A, MemoryType.SnesRegister, "JOY2L", "Controller Port Data Registers (Pad 2 - Low)");
			LabelManager.SetLabel(0x421B, MemoryType.SnesRegister, "JOY2H", "Controller Port Data Registers (Pad 2 - High)");
			LabelManager.SetLabel(0x421C, MemoryType.SnesRegister, "JOY3L", "Controller Port Data Registers (Pad 3 - Low)");
			LabelManager.SetLabel(0x421D, MemoryType.SnesRegister, "JOY3H", "Controller Port Data Registers (Pad 3 - High)");
			LabelManager.SetLabel(0x421E, MemoryType.SnesRegister, "JOY4L", "Controller Port Data Registers (Pad 4 - Low)");
			LabelManager.SetLabel(0x421F, MemoryType.SnesRegister, "JOY4H", "Controller Port Data Registers (Pad 4 - High)");

			//DMA registers
			for(uint i = 0; i < 8; i++) {
				LabelManager.SetLabel(0x4300 + i * 0x10, MemoryType.SnesRegister, "DMAP" + i.ToString(), "(H)DMA Control");
				LabelManager.SetLabel(0x4301 + i * 0x10, MemoryType.SnesRegister, "BBAD" + i.ToString(), "(H)DMA B-Bus Address");
				LabelManager.SetLabel(0x4302 + i * 0x10, MemoryType.SnesRegister, "A1T" + i.ToString() + "L", "DMA A-Bus Address / HDMA Table Address (Low)");
				LabelManager.SetLabel(0x4303 + i * 0x10, MemoryType.SnesRegister, "A1T" + i.ToString() + "H", "DMA A-Bus Address / HDMA Table Address (High)");
				LabelManager.SetLabel(0x4304 + i * 0x10, MemoryType.SnesRegister, "A1B" + i.ToString(), "DMA A-Bus Address / HDMA Table Address (Bank)");
				LabelManager.SetLabel(0x4305 + i * 0x10, MemoryType.SnesRegister, "DAS" + i.ToString() + "L", "DMA Size / HDMA Indirect Address (Low)");
				LabelManager.SetLabel(0x4306 + i * 0x10, MemoryType.SnesRegister, "DAS" + i.ToString() + "H", "DMA Size / HDMA Indirect Address (High)");
				LabelManager.SetLabel(0x4307 + i * 0x10, MemoryType.SnesRegister, "DAS" + i.ToString() + "B", "HDMA Indirect Address (Bank)");
				LabelManager.SetLabel(0x4308 + i * 0x10, MemoryType.SnesRegister, "A2A" + i.ToString() + "L", "HDMA Mid Frame Table Address (Low)");
				LabelManager.SetLabel(0x4309 + i * 0x10, MemoryType.SnesRegister, "A2A" + i.ToString() + "H", "HDMA Mid Frame Table Address (High)");
				LabelManager.SetLabel(0x430A + i * 0x10, MemoryType.SnesRegister, "NTLR" + i.ToString(), "HDMA Line Counter");
			}

			//SPC registers
			LabelManager.SetLabel(0xF0, MemoryType.SpcRam, "TEST", "Testing functions");
			LabelManager.SetLabel(0xF1, MemoryType.SpcRam, "CONTROL", "I/O and Timer Control");
			LabelManager.SetLabel(0xF2, MemoryType.SpcRam, "DSPADDR", "DSP Address");
			LabelManager.SetLabel(0xF3, MemoryType.SpcRam, "DSPDATA", "DSP Data");
			LabelManager.SetLabel(0xF4, MemoryType.SpcRam, "CPUIO0", "CPU I/O 0");
			LabelManager.SetLabel(0xF5, MemoryType.SpcRam, "CPUIO1", "CPU I/O 1");
			LabelManager.SetLabel(0xF6, MemoryType.SpcRam, "CPUIO2", "CPU I/O 2");
			LabelManager.SetLabel(0xF7, MemoryType.SpcRam, "CPUIO3", "CPU I/O 3");
			LabelManager.SetLabel(0xF8, MemoryType.SpcRam, "RAMREG1", "Memory Register 1");
			LabelManager.SetLabel(0xF9, MemoryType.SpcRam, "RAMREG2", "Memory Register 2");
			LabelManager.SetLabel(0xFA, MemoryType.SpcRam, "T0TARGET", "Timer 0 scaling target");
			LabelManager.SetLabel(0xFB, MemoryType.SpcRam, "T1TARGET", "Timer 1 scaling target");
			LabelManager.SetLabel(0xFC, MemoryType.SpcRam, "T2TARGET", "Timer 2 scaling target");
			LabelManager.SetLabel(0xFD, MemoryType.SpcRam, "T0OUT", "Timer 0 output");
			LabelManager.SetLabel(0xFE, MemoryType.SpcRam, "T1OUT", "Timer 1 output");
			LabelManager.SetLabel(0xFF, MemoryType.SpcRam, "T2OUT", "Timer 2 output");
		}

		private static void SetGameboyDefaultLabels()
		{
			//LCD
			LabelManager.SetLabel(0xFF40, MemoryType.GameboyMemory, "LCDC_FF40", "LCD Control");
			LabelManager.SetLabel(0xFF41, MemoryType.GameboyMemory, "STAT_FF41", "LCD Status");
			LabelManager.SetLabel(0xFF42, MemoryType.GameboyMemory, "SCY_FF42", "Scroll Y");
			LabelManager.SetLabel(0xFF43, MemoryType.GameboyMemory, "SCX_FF43", "Scroll X");
			LabelManager.SetLabel(0xFF44, MemoryType.GameboyMemory, "LY_FF44", "LCD Y-Coordinate");
			LabelManager.SetLabel(0xFF45, MemoryType.GameboyMemory, "LYC_FF45", "LY Compare");

			LabelManager.SetLabel(0xFF47, MemoryType.GameboyMemory, "BGP_FF47", "BG Palette Data");
			LabelManager.SetLabel(0xFF48, MemoryType.GameboyMemory, "OBP0_FF48", "Object Palette 0 Data");
			LabelManager.SetLabel(0xFF49, MemoryType.GameboyMemory, "OBP1_FF49", "Object Palette 1 Data");

			LabelManager.SetLabel(0xFF4A, MemoryType.GameboyMemory, "WY_FF4A", "Window Y Position");
			LabelManager.SetLabel(0xFF4B, MemoryType.GameboyMemory, "WX_FF4B", "Window X Position");

			//APU
			LabelManager.SetLabel(0xFF10, MemoryType.GameboyMemory, "NR10_FF10", "Channel 1 Sweep");
			LabelManager.SetLabel(0xFF11, MemoryType.GameboyMemory, "NR11_FF11", "Channel 1 Length/Wave Pattern Duty");
			LabelManager.SetLabel(0xFF12, MemoryType.GameboyMemory, "NR12_FF12", "Channel 1 Volume Envelope");
			LabelManager.SetLabel(0xFF13, MemoryType.GameboyMemory, "NR13_FF13", "Channel 1 Frequency Low");
			LabelManager.SetLabel(0xFF14, MemoryType.GameboyMemory, "NR14_FF14", "Channel 1 Frequency High");

			LabelManager.SetLabel(0xFF16, MemoryType.GameboyMemory, "NR21_FF16", "Channel 2 Length/Wave Pattern Duty");
			LabelManager.SetLabel(0xFF17, MemoryType.GameboyMemory, "NR22_FF17", "Channel 2 Volume Envelope");
			LabelManager.SetLabel(0xFF18, MemoryType.GameboyMemory, "NR23_FF18", "Channel 2 Frequency Low");
			LabelManager.SetLabel(0xFF19, MemoryType.GameboyMemory, "NR24_FF19", "Channel 2 Frequency High");

			LabelManager.SetLabel(0xFF1A, MemoryType.GameboyMemory, "NR30_FF1A", "Channel 3 On/Off ");
			LabelManager.SetLabel(0xFF1B, MemoryType.GameboyMemory, "NR31_FF1B", "Channel 3 Length");
			LabelManager.SetLabel(0xFF1C, MemoryType.GameboyMemory, "NR32_FF1C", "Channel 3 Output Level");
			LabelManager.SetLabel(0xFF1D, MemoryType.GameboyMemory, "NR33_FF1D", "Channel 3 Frequency Low");
			LabelManager.SetLabel(0xFF1E, MemoryType.GameboyMemory, "NR34_FF1E", "Channel 3 Frequency High");

			LabelManager.SetLabel(0xFF20, MemoryType.GameboyMemory, "NR41_FF20", "Channel 4 Length");
			LabelManager.SetLabel(0xFF21, MemoryType.GameboyMemory, "NR42_FF21", "Channel 4 Volume Envelope");
			LabelManager.SetLabel(0xFF22, MemoryType.GameboyMemory, "NR43_FF22", "Channel 4 Polynomial Counter");
			LabelManager.SetLabel(0xFF23, MemoryType.GameboyMemory, "NR44_FF23", "Channel 4 Loop");

			LabelManager.SetLabel(0xFF24, MemoryType.GameboyMemory, "NR50_FF24", "Channel Volume");
			LabelManager.SetLabel(0xFF25, MemoryType.GameboyMemory, "NR51_FF25", "Channel Left/Right");
			LabelManager.SetLabel(0xFF26, MemoryType.GameboyMemory, "NR52_FF26", "Channel On/Off");

			//Others
			LabelManager.SetLabel(0xFF00, MemoryType.GameboyMemory, "JOYP_FF00", "Joypad");
			LabelManager.SetLabel(0xFF01, MemoryType.GameboyMemory, "SB_FF01", "Serial Data");
			LabelManager.SetLabel(0xFF02, MemoryType.GameboyMemory, "SC_FF02", "Serial Control");

			LabelManager.SetLabel(0xFF04, MemoryType.GameboyMemory, "DIV_FF04", "Divider");
			LabelManager.SetLabel(0xFF05, MemoryType.GameboyMemory, "TIMA_FF05", "Timer Counter");
			LabelManager.SetLabel(0xFF06, MemoryType.GameboyMemory, "TMA_FF06", "Timer Modulo");
			LabelManager.SetLabel(0xFF07, MemoryType.GameboyMemory, "TAC_FF07", "Timer Control");

			LabelManager.SetLabel(0xFF0F, MemoryType.GameboyMemory, "IF_FF0F", "Interrupt Flag");
			LabelManager.SetLabel(0xFFFF, MemoryType.GameboyMemory, "IE_FFFF", "Interrupt Enable");

			LabelManager.SetLabel(0xFF46, MemoryType.GameboyMemory, "DMA_FF46", "OAM DMA Start");
		}

		private static void SetDefaultNesLabels()
		{
			LabelManager.SetLabel(0x2000, MemoryType.NesMemory, "PpuControl_2000", $"7  bit  0{Environment.NewLine}---- ----{Environment.NewLine}VPHB SINN{Environment.NewLine}|||| ||||{Environment.NewLine}|||| ||++- Base nametable address{Environment.NewLine}|||| ||    (0 = $2000; 1 = $2400; 2 = $2800; 3 = $2C00){Environment.NewLine}|||| |+--- VRAM address increment per CPU read/write of PPUDATA{Environment.NewLine}|||| |     (0: add 1, going across; 1: add 32, going down){Environment.NewLine}|||| +---- Sprite pattern table address for 8x8 sprites{Environment.NewLine}||||       (0: $0000; 1: $1000; ignored in 8x16 mode){Environment.NewLine}|||+------ Background pattern table address (0: $0000; 1: $1000){Environment.NewLine}||+------- Sprite size (0: 8x8; 1: 8x16){Environment.NewLine}|+-------- PPU master/slave select{Environment.NewLine}|          (0: read backdrop from EXT pins; 1: output color on EXT pins){Environment.NewLine}+--------- Generate an NMI at the start of the{Environment.NewLine}           vertical blanking interval (0: off; 1: on)");
			LabelManager.SetLabel(0x2001, MemoryType.NesMemory, "PpuMask_2001", $"7  bit  0{Environment.NewLine}---- ----{Environment.NewLine}BGRs bMmG{Environment.NewLine}|||| ||||{Environment.NewLine}|||| |||+- Display type: (0: color, 1: grayscale){Environment.NewLine}|||| ||+-- 1: Show background in leftmost 8 pixels of screen, 0: Hide{Environment.NewLine}|||| |+--- 1: Show sprites in leftmost 8 pixels of screen, 0: Hide{Environment.NewLine}|||| +---- 1: Show background{Environment.NewLine}|||+------ 1: Show sprites{Environment.NewLine}||+------- Emphasize red{Environment.NewLine}|+-------- Emphasize green{Environment.NewLine}+--------- Emphasize blue");
			LabelManager.SetLabel(0x2002, MemoryType.NesMemory, "PpuStatus_2002", $"7  bit  0{Environment.NewLine}---- ----{Environment.NewLine}VSO. ....{Environment.NewLine}|||| ||||{Environment.NewLine}|||+-++++- Least significant bits previously written into a PPU register{Environment.NewLine}|||        (due to register not being updated for this address){Environment.NewLine}||+------- Sprite overflow. The intent was for this flag to be set{Environment.NewLine}||         whenever more than eight sprites appear on a scanline, but a{Environment.NewLine}||         hardware bug causes the actual behavior to be more complicated{Environment.NewLine}||         and generate false positives as well as false negatives; see{Environment.NewLine}||         PPU sprite evaluation. This flag is set during sprite{Environment.NewLine}||         evaluation and cleared at dot 1 (the second dot) of the{Environment.NewLine}||         pre-render line.{Environment.NewLine}|+-------- Sprite 0 Hit.  Set when a nonzero pixel of sprite 0 overlaps{Environment.NewLine}|          a nonzero background pixel; cleared at dot 1 of the pre-render{Environment.NewLine}|          line.  Used for raster timing.{Environment.NewLine}+--------- Vertical blank has started (0: not in vblank; 1: in vblank).{Environment.NewLine}           Set at dot 1 of line 241 (the line *after* the post-render{Environment.NewLine}           line); cleared after reading $2002 and at dot 1 of the{Environment.NewLine}           pre-render line.");
			LabelManager.SetLabel(0x2003, MemoryType.NesMemory, "OamAddr_2003", "Set OAM address - Write only");
			LabelManager.SetLabel(0x2004, MemoryType.NesMemory, "OamData_2004", "Read/Write OAM data");
			LabelManager.SetLabel(0x2005, MemoryType.NesMemory, "PpuScroll_2005", "Set PPU scroll, write twice - Write only");
			LabelManager.SetLabel(0x2006, MemoryType.NesMemory, "PpuAddr_2006", "Set PPU address, write twice - Write only");
			LabelManager.SetLabel(0x2007, MemoryType.NesMemory, "PpuData_2007", "Read/Write VRAM");

			LabelManager.SetLabel(0x4000, MemoryType.NesMemory, "Sq0Duty_4000", $"DDLC VVVV{Environment.NewLine}Duty (D), envelope loop / length counter halt (L), constant volume (C), volume/envelope (V)");
			LabelManager.SetLabel(0x4001, MemoryType.NesMemory, "Sq0Sweep_4001", $"EPPP NSSS{Environment.NewLine}Sweep unit: enabled (E), period (P), negate (N), shift (S)");
			LabelManager.SetLabel(0x4002, MemoryType.NesMemory, "Sq0Timer_4002", $"TTTT TTTT{Environment.NewLine}Timer low (T)");
			LabelManager.SetLabel(0x4003, MemoryType.NesMemory, "Sq0Length_4003", $"LLLL LTTT{Environment.NewLine}Length counter load (L), timer high (T)");

			LabelManager.SetLabel(0x4004, MemoryType.NesMemory, "Sq1Duty_4004", $"DDLC VVVV{Environment.NewLine}Duty (D), envelope loop / length counter halt (L), constant volume (C), volume/envelope (V)");
			LabelManager.SetLabel(0x4005, MemoryType.NesMemory, "Sq1Sweep_4005", $"EPPP NSSS{Environment.NewLine}Sweep unit: enabled (E), period (P), negate (N), shift (S)");
			LabelManager.SetLabel(0x4006, MemoryType.NesMemory, "Sq1Timer_4006", $"TTTT TTTT{Environment.NewLine}Timer low (T)");
			LabelManager.SetLabel(0x4007, MemoryType.NesMemory, "Sq1Length_4007", $"LLLL LTTT{Environment.NewLine}Length counter load (L), timer high (T)");

			LabelManager.SetLabel(0x4008, MemoryType.NesMemory, "TrgLinear_4008", $"CRRR RRRR{Environment.NewLine}Length counter halt / linear counter control (C), linear counter load (R)");
			LabelManager.SetLabel(0x400A, MemoryType.NesMemory, "TrgTimer_400A", $"TTTT TTTT{Environment.NewLine}Timer low (T)");
			LabelManager.SetLabel(0x400B, MemoryType.NesMemory, "TrgLength_400B", $"LLLL LTTT{Environment.NewLine}Length counter load (L), timer high (T)");

			LabelManager.SetLabel(0x400C, MemoryType.NesMemory, "NoiseVolume_400C", $"--LC VVVV{Environment.NewLine}Envelope loop / length counter halt (L), constant volume (C), volume/envelope (V)");
			LabelManager.SetLabel(0x400E, MemoryType.NesMemory, "NoisePeriod_400E", $"L--- PPPP{Environment.NewLine}Loop noise (L), noise period (P)");
			LabelManager.SetLabel(0x400F, MemoryType.NesMemory, "NoiseLength_400F", $"LLLL L---{Environment.NewLine}Length counter load (L)");

			LabelManager.SetLabel(0x4010, MemoryType.NesMemory, "DmcFreq_4010", $"IL-- RRRR{Environment.NewLine}IRQ enable (I), loop (L), frequency (R)");
			LabelManager.SetLabel(0x4011, MemoryType.NesMemory, "DmcCounter_4011", $"-DDD DDDD{Environment.NewLine}Load counter (D)");
			LabelManager.SetLabel(0x4012, MemoryType.NesMemory, "DmcAddress_4012", $"AAAA AAAA{Environment.NewLine}Sample address (A)");
			LabelManager.SetLabel(0x4013, MemoryType.NesMemory, "DmcLength_4013", $"LLLL LLLL{Environment.NewLine}Sample length (L)");

			LabelManager.SetLabel(0x4014, MemoryType.NesMemory, "SpriteDma_4014", "Writing $XX will upload 256 bytes of data from CPU page $XX00-$XXFF to the internal PPU OAM.");

			LabelManager.SetLabel(0x4015, MemoryType.NesMemory, "ApuStatus_4015", $"Read:{Environment.NewLine}IF-D NT21{Environment.NewLine}DMC interrupt (I), frame interrupt (F), DMC active (D), length counter > 0 (N/T/2/1){Environment.NewLine + Environment.NewLine}Write:{Environment.NewLine}---D NT21{Environment.NewLine}Enable DMC (D), noise (N), triangle (T), and pulse channels (2/1)");

			LabelManager.SetLabel(0x4016, MemoryType.NesMemory, "Ctrl1_4016", $"Read (NES - input):{Environment.NewLine}---4 3210{Environment.NewLine}Read data from controller port #1.{Environment.NewLine}{Environment.NewLine}Write:{Environment.NewLine}---- ---A{Environment.NewLine}Output data (strobe) to both controllers.");
			LabelManager.SetLabel(0x4017, MemoryType.NesMemory, "Ctrl2_FrameCtr_4017", $"Read (NES - input):{Environment.NewLine}---4 3210{Environment.NewLine}Read data from controller port #2.{Environment.NewLine}{Environment.NewLine}Write (Frame counter): MI-- ----{Environment.NewLine}Mode (M, 0 = 4-step, 1 = 5-step), IRQ inhibit flag (I)");

			if(EmuApi.GetRomInfo().Format == RomFormat.Fds) {
				LabelManager.SetLabel(0x01F8, MemoryType.NesPrgRom, "LoadFiles", "Input: Direct pointer = Disk ID, Direct pointer = File List" + Environment.NewLine + "Output: A = error #, Y = # of files loaded" + Environment.NewLine + "Desc: Loads files specified by DiskID into memory from disk, attempting twice before returning any errors. Load addresses are decided by the file's header.");
				LabelManager.SetLabel(0x0237, MemoryType.NesPrgRom, "AppendFile", "Input: Direct pointer = Disk ID, Direct pointer = File Header" + Environment.NewLine + "Output: A = error #" + Environment.NewLine + "Desc: Appends the file data given by Disk ID to the disk, attempting twice before returning any errors. This means that the file is tacked onto the end of the disk, and the disk file count is incremented. The file is then read back to verify the write. If an error occurs during verification, the disk's file count is decremented (logically hiding the written file).");
				LabelManager.SetLabel(0x0239, MemoryType.NesPrgRom, "WriteFile", "Input: Direct pointer = Disk ID, Direct pointer = File Header, A = file #" + Environment.NewLine + "Output: A = error #" + Environment.NewLine + "Desc: Same as \"AppendFile\", but instead of writing the file to the end of the disk, A specifies the sequential position on the disk to write the file (0 is the first). This also has the effect of setting the disk's file count to the A value, therefore logically hiding any other files that may reside after the written one.");
				LabelManager.SetLabel(0x02B7, MemoryType.NesPrgRom, "CheckFileCount", "Input: Direct pointer = Disk ID, A = # to set file count to" + Environment.NewLine + "Output: A = error #" + Environment.NewLine + "Desc: Reads in disk's file count, compares it to A, then sets the disk's file count to A.");
				LabelManager.SetLabel(0x02BB, MemoryType.NesPrgRom, "AdjustFileCount", "Input: Direct pointer = Disk ID, A = number to reduce current file count by" + Environment.NewLine + "Output: A = error #" + Environment.NewLine + "Desc: Reads in disk's file count, decrements it by A, then writes the new value back.");
				LabelManager.SetLabel(0x0301, MemoryType.NesPrgRom, "SetFileCount1", "Input: Direct pointer = Disk ID, A = file count minus one = # of the last file" + Environment.NewLine + "Output: A = error #" + Environment.NewLine + "Desc: Set the file count to A + 1");
				LabelManager.SetLabel(0x0305, MemoryType.NesPrgRom, "SetFileCount", "Input: Direct pointer = Disk ID, A = file count" + Environment.NewLine + "Output: A = error #" + Environment.NewLine + "Desc: Set the file count to A");
				LabelManager.SetLabel(0x032A, MemoryType.NesPrgRom, "GetDiskInfo", "Input: Direct pointer = Disk Info" + Environment.NewLine + "Output: A = error #" + Environment.NewLine + "Desc: Fills DiskInfo up with data read off the current disk.");

				LabelManager.SetLabel(0x0445, MemoryType.NesPrgRom, "CheckDiskHeader", "Input: $00-$01 = Pointer to 10 byte string " + Environment.NewLine + "Output: " + Environment.NewLine + "Desc: Checks that the '*NINTENDO-HVC*' string is present on the current disk, then compares the Disk ID structure to data pointed to by Ptr($00). To bypass the checking of any byte, a -1 can be placed in the equivalent place in the compare string. If the comparison fails, an appropriate error will be generated.");
				LabelManager.SetLabel(0x0484, MemoryType.NesPrgRom, "GetNumFiles", "Input: " + Environment.NewLine + "Output: $06 = # of files " + Environment.NewLine + "Desc: Reads the number of files from the file amount block.");
				LabelManager.SetLabel(0x0492, MemoryType.NesPrgRom, "SetNumFiles", "Input: A = # of files " + Environment.NewLine + "Output: " + Environment.NewLine + "Desc: Writes the new number of files to the file amount block.");
				LabelManager.SetLabel(0x04A0, MemoryType.NesPrgRom, "FileMatchTest", "Input: $02-$03 = Pointer to File ID list " + Environment.NewLine + "Output: " + Environment.NewLine + "Desc: Uses a byte string pointed at by Ptr($02) to tell the disk system which files to load. The file ID's number is searched for in the string. If an exact match is found, [$09] is 0'd, and [$0e] is incremented. If no matches are found after 20 bytes, or a -1 entry is encountered, [$09] is set to -1. If the first byte in the string is -1, the BootID number is used for matching files (any FileID that is not greater than the BootID qualifies as a match).");
				LabelManager.SetLabel(0x04DA, MemoryType.NesPrgRom, "SkipFiles", "Input: $06 = # of files to skip " + Environment.NewLine + "Output: " + Environment.NewLine + "Desc: Skips over a specified number of files.");

				LabelManager.SetLabel(0x0149, MemoryType.NesPrgRom, "Delay131", "Input: " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: " + Environment.NewLine + "Desc: 131 clock cycle delay (including the JSR instruction to call it) used by the \"BIOS acknowledge and delay\" IRQ handler.");
				LabelManager.SetLabel(0x0153, MemoryType.NesPrgRom, "Delayms", "Input: Y = Delay in ms (approximate) " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: X, Y " + Environment.NewLine + "Desc: Delay routine, where the time in CPU cycles is 1790*Y+5. Y = 0 is treated as 256.");
				LabelManager.SetLabel(0x0161, MemoryType.NesPrgRom, "DisPFObj", "Input: $fe = PPUMASK value " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A, $fe " + Environment.NewLine + "Desc: Disable rendering for both sprites and background.");
				LabelManager.SetLabel(0x016B, MemoryType.NesPrgRom, "EnPFObj", "Input: $fe = PPUMASK value " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A, $fe " + Environment.NewLine + "Desc: Enable rendering for both sprites and background.");
				LabelManager.SetLabel(0x0171, MemoryType.NesPrgRom, "DisObj", "Input: $fe = PPUMASK value " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A, $fe " + Environment.NewLine + "Desc: Disable sprite rendering.");
				LabelManager.SetLabel(0x0178, MemoryType.NesPrgRom, "EnObj", "Input: $fe = PPUMASK value " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A, $fe " + Environment.NewLine + "Desc: Enable sprite rendering.");
				LabelManager.SetLabel(0x017E, MemoryType.NesPrgRom, "DisPF", "Input: $fe = PPUMASK value " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A, $fe " + Environment.NewLine + "Desc: Disable background rendering.");
				LabelManager.SetLabel(0x0185, MemoryType.NesPrgRom, "EnPF", "Input: $fe = PPUMASK value " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A, $fe " + Environment.NewLine + "Desc: Enable background rendering.");
				LabelManager.SetLabel(0x01B2, MemoryType.NesPrgRom, "VINTWait", "Input: $ff = PPUCTRL value " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: $ff " + Environment.NewLine + "Desc: Wait until next vblank NMI fires, disable NMIs, read PPUSTATUS to clear the vblank flag, then return (for programs which do \"everything in main\"). NMI vector selection at $100 is preserved, but further NMIs are disabled. It is recommended to clear the vblank flag before calling this if its state is unknown. The Interrupt Disable Flag is not restored, instead remaining set from NMI entry.");
				LabelManager.SetLabel(0x07BB, MemoryType.NesPrgRom, "VRAMStructWrite", "Input: Direct pointer = VRAM struct to be written, $ff = PPUCTRL value " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A, X, Y, $00, $01, $ff " + Environment.NewLine + "Desc: Set VRAM increment to 1 (clear PPUCTRL/$ff bit 2), and write a VRAM struct to VRAM. Refer to NESdev Wiki for information on the structure.");
				LabelManager.SetLabel(0x0844, MemoryType.NesPrgRom, "FetchDirectPtr", "Input: " + Environment.NewLine + "Output: $00, $01 = pointer fetched " + Environment.NewLine + "Affects: A, X, Y, $05, $06 " + Environment.NewLine + "Desc: Fetch a direct pointer from the stack (the pointer should be placed after the return address of the routine that calls this one), save the pointer at ($00), and fix the return address.");
				LabelManager.SetLabel(0x086A, MemoryType.NesPrgRom, "WriteVRAMBuffer", "Input: $ff = PPUCTRL value, $0302-$03ff = VRAM write buffer " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A, X, Y, $0301, $0302 " + Environment.NewLine + "Desc: Write the VRAM Buffer at $0302 to VRAM. Refer to NESdev Wiki for information on the structure.");
				LabelManager.SetLabel(0x08B3, MemoryType.NesPrgRom, "ReadVRAMBuffer", "Input: X = Starting address of VRAM read buffer, Y = # of bytes to read from VRAM, $0300-$03ff = VRAM read buffer " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A, X, Y, $0300-$03ff " + Environment.NewLine + "Desc: Read individual bytes from VRAM to the VRAM read buffer at $0300+X. (see notes on NESdev Wiki)");
				LabelManager.SetLabel(0x08D2, MemoryType.NesPrgRom, "PrepareVRAMString", "Input: A = High VRAM address, X = Low VRAM address, Y = string length, Direct Pointer = data to be written to VRAM " + Environment.NewLine + "Output: A = $ff : success, A = $01 : string didn't fit in buffer " + Environment.NewLine + "Affects: A, X, Y, $00-$06, $0301, $0302-$03ff " + Environment.NewLine + "Desc: Copy pointed data into the VRAM write buffer at $0302. Data which does not fit in the buffer (according to the max index variable defined in $0300) is rejected. (see notes on NESdev Wiki)");
				LabelManager.SetLabel(0x08E1, MemoryType.NesPrgRom, "PrepareVRAMStrings", "Input: A = High VRAM address, X = Low VRAM address, Direct pointer = data to be written to VRAM " + Environment.NewLine + "Output: A = $ff : success, A = $01 : data didn't fit in buffer " + Environment.NewLine + "Affects: A, X, Y, $00-$06, $0301, $0302-$03ff " + Environment.NewLine + "Desc: Copy a 2D string into the VRAM write buffer at $0302 as multiple 1D strings. The first byte of the data determines the width and height of the 2D string (in tiles): Upper nybble = height, lower nybble = width. Data which does not fit in the buffer (according to the max index variable defined in $0300) is rejected. (see notes on NESdev Wiki)");
				LabelManager.SetLabel(0x094F, MemoryType.NesPrgRom, "GetVRAMBufferByte", "Input: X = Starting address of read buffer, Y = VRAM read structure to check (starting at 1), $00 = High VRAM address, $01 = Low VRAM address, $0300-$03ff = VRAM read buffer " + Environment.NewLine + "Output: carry clear : a previously read byte was returned in A, carry set : no byte was read, program must call ReadVRAMBuffer " + Environment.NewLine + "Affects: A, X, Y, $0300-$03ff " + Environment.NewLine + "Desc: This routine was likely intended for avoiding repeated VRAM reads (see notes on NESdev Wiki). It compares the target VRAM address in ($00) with the Yth structure in the VRAM read buffer ($0300+X+(Y-1)*3). If the addresses match, the carry is cleared and the corresponding data byte is returned in A. Otherwise, the target VRAM address is overwritten with the contents of ($00) and the routine exits with the carry set to indicate that the program must call ReadVRAMBuffer to obtain the desired data. ");
				LabelManager.SetLabel(0x097D, MemoryType.NesPrgRom, "Pixel2NamConv", "Input: $02 = Pixel X cord, $03 = Pixel Y cord " + Environment.NewLine + "Output: $00 = High nametable address, $01 = Low nametable address " + Environment.NewLine + "Affects: A " + Environment.NewLine + "Desc: Convert pixel screen coordinates to corresponding nametable address (assumes no scrolling, and points to first nametable at $2000-$23ff).");
				LabelManager.SetLabel(0x0997, MemoryType.NesPrgRom, "Nam2PixelConv", "Input: $00 = High nametable address, $01 = Low nametable address " + Environment.NewLine + "Output: $02 = Pixel X cord, $03 = Pixel Y cord " + Environment.NewLine + "Affects: A " + Environment.NewLine + "Desc: Convert a nametable address to corresponding pixel coordinates (assume no scrolling).");
				LabelManager.SetLabel(0x09B1, MemoryType.NesPrgRom, "Random", "Input: X = Starting zero-page address of shift register bytes, Y = # of shift register bytes (normally $02) " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A, X, Y, $00 " + Environment.NewLine + "Desc: This is a shift register-based pseudo-random number generator which normally takes 2 bytes. Programs should seed the bytes with nonzero values before use. Each call of this routine will shift the bytes right by one bit.");
				LabelManager.SetLabel(0x09C8, MemoryType.NesPrgRom, "SpriteDMA", "Input: " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A " + Environment.NewLine + "Desc: Perform OAM DMA from RAM $0200-$02ff.");
				LabelManager.SetLabel(0x09D3, MemoryType.NesPrgRom, "CounterLogic", "Input: A, Y = Ending zero-page address of counters, X = Starting zero-page address of counters " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A, X, $00 " + Environment.NewLine + "Desc: This decrements several counters in zero-page. The first counter, at X, is a decimal counter 9 -> 8 -> 7 -> ... -> 1 -> 0 -> 9 -> ... Counters X+1...A are simply decremented and stay at 0. Counters A+1...Y are decremented when the first counter does a 0 -> 9 transition, and stay at 0.");
				LabelManager.SetLabel(0x09EB, MemoryType.NesPrgRom, "ReadPads", "Input: $fb = Controller latch bits " + Environment.NewLine + "Output: $f5 = Joypad #1 data, $f6 = Joypad #2 data, $00 = Expansion #1 data, $01 = Expansion #2 data " + Environment.NewLine + "Affects: A, X " + Environment.NewLine + "Desc: Read hardwired/expansion port joypads. Expansion port reads should be placed/used elsewhere if needed after calling this routine, otherwise they will be clobbered by other BIOS calls.");
				LabelManager.SetLabel(0x0A0D, MemoryType.NesPrgRom, "OrPads", "Input: $f5 = Joypad #1 data, $f6 = Joypad #2 data, $00 = Expansion #1 data, $01 = Expansion #2 data" + Environment.NewLine + "Output: $f5 = Joypad #1 OR Expansion #1, $f6 = Joypad #2 OR Expansion #2 " + Environment.NewLine + "Affects: A " + Environment.NewLine + "Desc: Combine inputs from hardwired/expansion port joypads. Intended to be called after ReadPads.");
				LabelManager.SetLabel(0x0A1A, MemoryType.NesPrgRom, "ReadDownPads", "Input: $fb = Controller latch bits " + Environment.NewLine + "Output: $f5 = Joypad #1 up->down transitions, $f6 = Joypad #2 up->down transitions $f7 = Joypad #1 data, $f8 = Joypad #2 data " + Environment.NewLine + "Affects: A, X, $00, $01 " + Environment.NewLine + "Desc: Read hardwired joypads and detect up->down button transitions.");
				LabelManager.SetLabel(0x0A1F, MemoryType.NesPrgRom, "ReadOrDownPads", "Input: $fb = Controller latch bits " + Environment.NewLine + "Output: $f5 = Joypad #1 up->down transitions, $f6 = Joypad #2 up->down transitions $f7 = Joypad #1 data, $f8 = Joypad #2 data " + Environment.NewLine + "Affects: A, X, $00, $01 " + Environment.NewLine + "Desc: Read both hardwired/expansion port joypads and detect up->down button transitions.");
				LabelManager.SetLabel(0x0A36, MemoryType.NesPrgRom, "ReadDownVerifyPads", "Input: $fb = Controller latch bits " + Environment.NewLine + "Output: $f5 = Joypad #1 up->down transitions, $f6 = Joypad #2 up->down transitions $f7 = Joypad #1 data, $f8 = Joypad #2 data " + Environment.NewLine + "Affects: A, X, $00, $01 " + Environment.NewLine + "Desc: Read hardwired joypads and detect up->down button transitions. Data is read until two consecutive reads match to work around DMC conflicts.");
				LabelManager.SetLabel(0x0A4C, MemoryType.NesPrgRom, "ReadOrDownVerifyPads", "Input: $fb = Controller latch bits " + Environment.NewLine + "Output: $f5 = Joypad #1 up->down transitions, $f6 = Joypad #2 up->down transitions $f7 = Joypad #1 data, $f8 = Joypad #2 data " + Environment.NewLine + "Affects: A, X, $00, $01 " + Environment.NewLine + "Desc: Read both hardwired/expansion port joypads and detect up->down button transitions. Data is read until two consecutive reads match to work around DMC conflicts.");
				LabelManager.SetLabel(0x0A68, MemoryType.NesPrgRom, "ReadDownExpPads", "Input: $fb = Controller latch bits " + Environment.NewLine + "Output: $f1-$f4 = up->down transitions, $f5-$f8 = Joypad data in the order : Pad1, Pad2, Expansion1, Expansion2 " + Environment.NewLine + "Affects: A, X, $00, $01 " + Environment.NewLine + "Desc: Read both hardwired/expansion port joypads and process up->down button transitions, but store their data separately instead of ORing them together like the other routines do. This routine is not DMC-safe.");
				LabelManager.SetLabel(0x0A84, MemoryType.NesPrgRom, "VRAMFill", "Input: A = High VRAM Address (aka tile row #), X = Fill value, Y = # of tile rows OR attribute fill data, $ff = PPUCTRL value " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A, X, Y, $00-$02, $ff " + Environment.NewLine + "Desc: This routine does 2 things: If A < $20, it fills pattern table data with the value in X for 16 * Y tiles. If A >= $20, it fills the corresponding nametable with the value in X and attribute table with the value in Y.");
				LabelManager.SetLabel(0x0Ad2, MemoryType.NesPrgRom, "MemFill", "Input: A = fill value, X = first page #, Y = last page # " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A, X, Y, $00, $01 " + Environment.NewLine + "Desc: Fill RAM pages with the value in A.");
				LabelManager.SetLabel(0x0AEA, MemoryType.NesPrgRom, "SetScroll", "Input: $fc = Y scroll position, $fd = X scroll position, $ff = PPUCTRL value" + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A " + Environment.NewLine + "Desc: Read PPUSTATUS to clear the internal w register and the vblank flag, then set the PPU scroll registers as follows: PPUSCROLL = [$fd], PPUSCROLL = [$fc], PPUCTRL = [$ff]. Should typically be called in vblank after VRAM updates.");
				LabelManager.SetLabel(0x0AFD, MemoryType.NesPrgRom, "JumpEngine", "Input: A = Jump table entry " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A, X, Y, $00, $01 " + Environment.NewLine + "Desc: The instruction calling this is supposed to be followed by a jump table (16-bit pointers little endian, up to 128 pointers). A is the entry # to jump to, return address on stack is used to get jump table entries.");
				LabelManager.SetLabel(0x0B13, MemoryType.NesPrgRom, "ReadKeyboard", "Input: $fb = Controller latch bits " + Environment.NewLine + "Output: A = $ff : success, A = $00 : no keyboard connected, $00-$08 = keyboard data" + Environment.NewLine + "Affects: A, X, Y, $00-$08, $fb " + Environment.NewLine + "Desc: This attempts to read the Family BASIC Keyboard, returning with A=0 if nothing is connected. Keyboard data is stored at $00-$08 starting from row 8 in descending order ($00 = row 8, $01 = row 7, and so on), with each byte containing column 0's data in the lower nybble and column 1's data in the upper nybble. A set bit means that a key was pressed.");
				LabelManager.SetLabel(0x0B66, MemoryType.NesPrgRom, "LoadTileset", "Input: A = Low VRAM Address & Flags, Y = Hi VRAM Address, X = # of tiles to transfer to/from VRAM, $ff = PPUCTRL value " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A, X, Y, $00-$04, $ff " + Environment.NewLine + "Desc: Read/write 2BP and 1BP tilesets to/from VRAM. See appendix on NESdev Wiki regarding the flags.");
				LabelManager.SetLabel(0x0C22, MemoryType.NesPrgRom, "UploadObject", "Input: $00-$01 = Pointer to object structure " + Environment.NewLine + "Output: " + Environment.NewLine + "Affects: A, X, Y, $02-$0c " + Environment.NewLine + "Upload an object to RAM $0200-$02ff. (see object structure on NESdev Wiki)");
			}
		}

		private static void SetPceDefaultLabels()
		{
			bool isSuperGrafx = DebugApi.GetConsoleState<PceState>(ConsoleType.PcEngine).IsSuperGrafx;

			LabelManager.SetLabel(0x000, MemoryType.PceMemory, "VDC_AR_0000", "Address Register (W) / Status Register (R)");
			LabelManager.SetLabel(0x002, MemoryType.PceMemory, "VDC_DATA_LO_0002", "Data (low byte)");
			LabelManager.SetLabel(0x003, MemoryType.PceMemory, "VDC_DATA_HI_0003", "Data (high byte) + Latch");

			if(isSuperGrafx) {
				LabelManager.SetLabel(0x008, MemoryType.PceMemory, "VPC_PRIO_LO_0008", "Priority Control (LSB)");
				LabelManager.SetLabel(0x009, MemoryType.PceMemory, "VPC_PRIO_HI_0009", "Priority Control (MSB)");
				LabelManager.SetLabel(0x00A, MemoryType.PceMemory, "VPC_WND1_LO_000A", "Window 1 (LSB)");
				LabelManager.SetLabel(0x00B, MemoryType.PceMemory, "VPC_WND1_HI_000B", "Window 1 (MSB)");
				LabelManager.SetLabel(0x00C, MemoryType.PceMemory, "VPC_WND2_LO_000C", "Window 2 (LSB)");
				LabelManager.SetLabel(0x00D, MemoryType.PceMemory, "VPC_WND2_HI_000D", "Window 2 (MSB)");
				LabelManager.SetLabel(0x00E, MemoryType.PceMemory, "VPC_STCTRL_000E", "Store Immediate Control");
				LabelManager.SetLabel(0x010, MemoryType.PceMemory, "VDC2_AR_0010", "Address Register (W) / Status Register (R)");
				LabelManager.SetLabel(0x012, MemoryType.PceMemory, "VDC2_DATA_LO_0012", "Data (low byte)");
				LabelManager.SetLabel(0x013, MemoryType.PceMemory, "VDC2_DATA_HI_0013", "Data (high byte) + Latch");
			}

			LabelManager.SetLabel(0x400, MemoryType.PceMemory, "VCE_CONTROL_0400", "VCE Control Register");
			LabelManager.SetLabel(0x402, MemoryType.PceMemory, "VCE_ADDR_LO_0402", "Color Table Address Register (LSB)");
			LabelManager.SetLabel(0x403, MemoryType.PceMemory, "VCE_ADDR_HI_0403", "Color Table Address Register (MSB)");
			LabelManager.SetLabel(0x404, MemoryType.PceMemory, "VCE_DATA_LO_0404", "Color Table Data Register (LSB)");
			LabelManager.SetLabel(0x405, MemoryType.PceMemory, "VCE_DATA_HI_0405", "Color Table Data Register (MSB)");

			LabelManager.SetLabel(0x800, MemoryType.PceMemory, "PSG_CHANSELECT_0800", "PSG channel select ($00-$05)");
			LabelManager.SetLabel(0x801, MemoryType.PceMemory, "PSG_GLOBALVOL_0801", "Global Sound Volume (top 4 bits: Left; bottom 4 bits: Right)");
			LabelManager.SetLabel(0x802, MemoryType.PceMemory, "PSG_FREQLO_0802", "Frequency (LSB)");
			LabelManager.SetLabel(0x803, MemoryType.PceMemory, "PSG_FREQHI_0803", "Frequency (MSB - 4 bits)");
			LabelManager.SetLabel(0x804, MemoryType.PceMemory, "PSG_CHANCTRL_0804", "Channel on/off, DDA on/off, Channel volume");
			LabelManager.SetLabel(0x805, MemoryType.PceMemory, "PSG_CHANPAN_0805", "Channel sound balance/panning (Left/Right)");
			LabelManager.SetLabel(0x806, MemoryType.PceMemory, "PSG_CHANDATA_0806", "Channel sound data (5 bits)");
			LabelManager.SetLabel(0x807, MemoryType.PceMemory, "PSG_NOISE_0807", "Noise enable, Noise frequency");
			LabelManager.SetLabel(0x808, MemoryType.PceMemory, "PSG_LFOFREQ_0808", "LFO frequency");
			LabelManager.SetLabel(0x809, MemoryType.PceMemory, "PSG_LFOCONTROL_0809", "LFO trigger, LFO control");

			LabelManager.SetLabel(0xC00, MemoryType.PceMemory, "TIMER_COUNTER_0C00", "Timer Counter (read)/latch (write)");
			LabelManager.SetLabel(0xC01, MemoryType.PceMemory, "TIMER_CONTROL_0C01", "Timer Control");

			LabelManager.SetLabel(0x1000, MemoryType.PceMemory, "JOYPAD_1000", "Joypad I/O");

			LabelManager.SetLabel(0x1402, MemoryType.PceMemory, "IRQ_DISABLE_1402", "IRQ Disable toggle");
			LabelManager.SetLabel(0x1403, MemoryType.PceMemory, "IRQ_STATUS_1403", "IRQ Status (Read); Acknowledge Timer interrupt (write)");
		}

		private static void SetSmsDefaultLabels()
		{
			LabelManager.SetLabel(0x3E, MemoryType.SmsPort, "MEMORY_ENABLE_3E", "");
			LabelManager.SetLabel(0x3F, MemoryType.SmsPort, "IO_3F", "");
			LabelManager.SetLabel(0x7E, MemoryType.SmsPort, "VDP_V_COUNTER_7E", "");
			LabelManager.SetLabel(0x7F, MemoryType.SmsPort, "PSG_7F", "");
			LabelManager.SetLabel(0xBE, MemoryType.SmsPort, "VDP_DATA_BE", "");
			LabelManager.SetLabel(0xBF, MemoryType.SmsPort, "VDP_CMD_STATUS_BF", "");
			LabelManager.SetLabel(0xDC, MemoryType.SmsPort, "JOY1_DC", "");
			LabelManager.SetLabel(0xDD, MemoryType.SmsPort, "JOY2_DD", "");
		}

		private static void SetGbaDefaultLabels()
		{
			Action<uint, uint, string, string> addLabel = (addr, length, label, desc) => {
				LabelManager.SetLabel(new CodeLabel() {
					Address = 0x4000000 | addr,
					Length = length,
					MemoryType = MemoryType.GbaMemory,
					Label = label,
					Comment = desc
				}, false);
			};

			addLabel(0x000, 2, "DISPCNT", "Display Control");
			addLabel(0x002, 1, "GREENSWAP", "");
			addLabel(0x004, 1, "DISPSTAT", "Display Status");
			addLabel(0x005, 1, "LYC", "");
			addLabel(0x006, 1, "VCOUNT", "");

			addLabel(0x008, 2, "BG0CNT", "BG0 Control");
			addLabel(0x00A, 2, "BG1CNT", "BG1 Control");
			addLabel(0x00C, 2, "BG2CNT", "BG2 Control");
			addLabel(0x00E, 2, "BG3CNT", "BG3 Control");

			addLabel(0x010, 2, "BG0HOFS", "BG0 X Scroll Offset");
			addLabel(0x012, 2, "BG0VOFS", "BG0 Y Scroll Offset");
			addLabel(0x014, 2, "BG1HOFS", "BG1 X Scroll Offset");
			addLabel(0x016, 2, "BG1VOFS", "BG1 Y Scroll Offset");
			addLabel(0x018, 2, "BG2HOFS", "BG2 X Scroll Offset");
			addLabel(0x01A, 2, "BG2VOFS", "BG2 Y Scroll Offset");
			addLabel(0x01C, 2, "BG3HOFS", "BG3 X Scroll Offset");
			addLabel(0x01E, 2, "BG3VOFS", "BG3 Y Scroll Offset");

			addLabel(0x020, 2, "BG2PA", "BG2 Transform Param A");
			addLabel(0x022, 2, "BG2PB", "BG2 Transform Param B");
			addLabel(0x024, 2, "BG2PC", "BG2 Transform Param C");
			addLabel(0x026, 2, "BG2PD", "BG2 Transform Param D");
			addLabel(0x028, 4, "BG2X", "BG2 Origin X");
			addLabel(0x02C, 4, "BG2Y", "BG2 Origin Y");

			addLabel(0x030, 2, "BG3PA", "BG3 Transform Param A");
			addLabel(0x032, 2, "BG3PB", "BG3 Transform Param B");
			addLabel(0x034, 2, "BG3PC", "BG3 Transform Param C");
			addLabel(0x036, 2, "BG3PD", "BG3 Transform Param D");
			addLabel(0x038, 4, "BG3X", "BG3 Origin X");
			addLabel(0x03C, 4, "BG3Y", "BG3 Origin Y");

			addLabel(0x040, 2, "WIN0H", "Window 0 Start/End X");
			addLabel(0x042, 2, "WIN1H", "Window 1 Start/End X");

			addLabel(0x044, 2, "WIN0V", "Window 0 Start/End Y");
			addLabel(0x046, 2, "WIN1V", "Window 1 Start/End Y");

			addLabel(0x048, 2, "WININ", "Window 0/1 Config");
			addLabel(0x04A, 2, "WINOUT", "OBJ Window/Outside Window Config");

			addLabel(0x04C, 2, "MOSAIC", "Mosaic Size");
			addLabel(0x050, 2, "BLDCNT", "Blend Control");
			addLabel(0x052, 2, "BLDALPHA", "Blend Coefficients");
			addLabel(0x054, 1, "BLDY", "Brightness Coefficient");

			addLabel(0x060, 1, "NR10", "Channel 1 Sweep");
			addLabel(0x062, 1, "NR11", "Channel 1 Length/Wave Pattern Duty");
			addLabel(0x063, 1, "NR12", "Channel 1 Volume Envelope");
			addLabel(0x064, 1, "NR13", "Channel 1 Frequency Low");
			addLabel(0x065, 1, "NR14", "Channel 1 Frequency High");

			addLabel(0x068, 1, "NR21", "Channel 2 Length/Wave Pattern Duty");
			addLabel(0x069, 1, "NR22", "Channel 2 Volume Envelope");
			addLabel(0x06C, 1, "NR23", "Channel 2 Frequency Low");
			addLabel(0x06D, 1, "NR24", "Channel 2 Frequency High");

			addLabel(0x070, 1, "NR30", "Channel 3 On/Off ");
			addLabel(0x072, 1, "NR31", "Channel 3 Length");
			addLabel(0x073, 1, "NR32", "Channel 3 Output Level");
			addLabel(0x074, 1, "NR33", "Channel 3 Frequency Low");
			addLabel(0x075, 1, "NR34", "Channel 3 Frequency High");

			addLabel(0x078, 1, "NR41", "Channel 4 Length");
			addLabel(0x079, 1, "NR42", "Channel 4 Volume Envelope");
			addLabel(0x07C, 1, "NR43", "Channel 4 Polynomial Counter");
			addLabel(0x07D, 1, "NR44", "Channel 4 Loop");

			addLabel(0x080, 1, "NR50", "Channel Volume");
			addLabel(0x081, 1, "NR51", "Channel Left/Right");
			addLabel(0x082, 2, "SOUNDCNT_H", "Mixing Control");
			addLabel(0x084, 1, "NR52", "Channel On/Off");
			addLabel(0x088, 2, "SOUNDBIAS", "");

			addLabel(0x090, 0x10, "WAVERAM", "Channel 3 Wave RAM");

			addLabel(0x0A0, 4, "FIFO_A", "Channel A FIFO");
			addLabel(0x0A4, 4, "FIFO_B", "Channel B FIFO");

			addLabel(0x0B0, 4, "DMA0SAD", "DMA 0 Source Address");
			addLabel(0x0B4, 4, "DMA0DAD", "DMA 0 Destination Address");
			addLabel(0x0B8, 2, "DMA0CNT_L", "DMA 0 Length");
			addLabel(0x0BA, 2, "DMA0CNT_H", "DMA 0 Control");
			addLabel(0x0BC, 4, "DMA1SAD", "DMA 1 Source Address");
			addLabel(0x0C0, 4, "DMA1DAD", "DMA 1 Destination Address");
			addLabel(0x0C4, 2, "DMA1CNT_L", "DMA 1 Length");
			addLabel(0x0C6, 2, "DMA1CNT_H", "DMA 1 Control");
			addLabel(0x0C8, 4, "DMA2SAD", "DMA 2 Source Address");
			addLabel(0x0CC, 4, "DMA2DAD", "DMA 2 Destination Address");
			addLabel(0x0D0, 2, "DMA2CNT_L", "DMA 2 Length");
			addLabel(0x0D2, 2, "DMA2CNT_H", "DMA 2 Control");
			addLabel(0x0D4, 4, "DMA3SAD", "DMA 3 Source Address");
			addLabel(0x0D8, 4, "DMA3DAD", "DMA 3 Destination Address");
			addLabel(0x0DC, 2, "DMA3CNT_L", "DMA 3 Length");
			addLabel(0x0DE, 2, "DMA3CNT_H", "DMA 3 Control");

			addLabel(0x100, 2, "TM0CNT_L", "Timer 0 Counter/Reload");
			addLabel(0x102, 1, "TM0CNT_H", "Timer 0 Control");
			addLabel(0x104, 2, "TM1CNT_L", "Timer 1 Counter/Reload");
			addLabel(0x106, 1, "TM1CNT_H", "Timer 1 Control");
			addLabel(0x108, 2, "TM2CNT_L", "Timer 2 Counter/Reload");
			addLabel(0x10A, 1, "TM2CNT_H", "Timer 2 Control");
			addLabel(0x10C, 2, "TM3CNT_L", "Timer 3 Counter/Reload");
			addLabel(0x10E, 1, "TM3CNT_H", "Timer 3 Control");

			addLabel(0x120, 4, "SIODATA32", "Serial I/O Data (32-bit)");
			addLabel(0x124, 2, "SIOMULTI2", "Serial I/O Multiplayer Data 2");
			addLabel(0x126, 2, "SIOMULTI3", "Serial I/O Multiplayer Data 3");
			addLabel(0x128, 2, "SIOCNT", "Serial I/O Control");
			addLabel(0x12A, 2, "SIODATA8", "Serial I/O Data (8-bit)");

			addLabel(0x130, 2, "KEYINPUT", "Key Status");
			addLabel(0x132, 2, "KEYCNT", "Key IRQ Control");

			addLabel(0x134, 2, "RNT", "Serial I/O Mode Select");
			addLabel(0x140, 2, "JOYCNT", "Serial I/O JOY Bus Control");
			addLabel(0x150, 4, "JOYRECV", "Serial I/O JOY Bus Receive Data");
			addLabel(0x154, 4, "JOYSEND", "Serial I/O JOY Bus Send Data");
			addLabel(0x158, 2, "JOYSTAT", "Serial I/O JOY Bus Status");

			addLabel(0x200, 2, "IE", "IRQ Enable");
			addLabel(0x202, 2, "IF", "IRQ Flags");
			addLabel(0x204, 2, "WAITCNT", "Waitstate Control");
			addLabel(0x208, 2, "IME", "IRQ Master Enable");
			addLabel(0x300, 1, "POSTFLG", "Post Boot Flag");
			addLabel(0x301, 1, "HALTCNT", "Halt Control");
		}

		private static void SetWsDefaultLabels()
		{
			Action<uint, uint, string, string> addLabel = (addr, length, label, desc) => {
				LabelManager.SetLabel(new CodeLabel() {
					Address = addr,
					Length = length,
					MemoryType = MemoryType.WsPort,
					Label = label,
					Comment = desc
				}, false);
			};

			/* Begin auto-generated labels from https://codeberg.org/WonderfulToolchain/hardware-definitions */
			addLabel(0xC0, 1, "WS_CART_BANK_ROML_PORT", "Linear ROM (0x40000 - 0xFFFFF) bank address.");
			addLabel(0xC1, 1, "WS_CART_BANK_RAM_PORT", "RAM (0x10000 - 0x1FFFF) bank address (up to 16 MiB).");
			addLabel(0xC2, 1, "WS_CART_BANK_ROM0_PORT", "ROM0 (0x20000 - 0x2FFFF) bank address (up to 16 MiB).");
			addLabel(0xC3, 1, "WS_CART_BANK_ROM1_PORT", "ROM1 (0x30000 - 0x3FFFF) bank address (up to 16 MiB).");
			addLabel(0xCE, 1, "WS_CART_BANK_FLASH_PORT", "Control ROM/Flash access in RAM bank area.");
			addLabel(0xCF, 1, "WS_CART_EXTBANK_ROML_PORT", "Linear ROM (0x40000 - 0xFFFFF) bank address.");
			addLabel(0xD0, 2, "WS_CART_EXTBANK_RAM_PORT", "RAM (0x10000 - 0x1FFFF) bank address (up to 4 GiB).");
			addLabel(0xD2, 2, "WS_CART_EXTBANK_ROM0_PORT", "ROM0 (0x20000 - 0x2FFFF) bank address (up to 4 GiB).");
			addLabel(0xD4, 2, "WS_CART_EXTBANK_ROM1_PORT", "ROM1 (0x30000 - 0x3FFFF) bank address (up to 4 GiB).");
			addLabel(0xC4, 2, "WS_CART_EEP_DATA_PORT", "Cartridge EEPROM data.");
			addLabel(0xC6, 2, "WS_CART_EEP_COMMAND_PORT", "Cartridge EEPROM command.");
			addLabel(0xC8, 1, "WS_CART_EEP_CTRL_PORT", "");
			addLabel(0xCC, 1, "WS_CART_GPIO_DIR_PORT", "");
			addLabel(0xCD, 1, "WS_CART_GPIO_DATA_PORT", "");
			addLabel(0xD6, 1, "WS_CART_KARNAK_CTRL_PORT", "");
			addLabel(0xD8, 1, "WS_CART_KARNAK_ADPCM_IN_PORT", "");
			addLabel(0xD9, 1, "WS_CART_KARNAK_ADPCM_OUT_PORT", "");
			addLabel(0xCA, 1, "WS_CART_RTC_CTRL_PORT", "");
			addLabel(0xCB, 1, "WS_CART_RTC_DATA_PORT", "");
			addLabel(0x00, 1, "WS_DISPLAY_CTRL_PORT", "");
			addLabel(0x01, 1, "WS_DISPLAY_BACK_PORT", "The display's background shade/color.");
			addLabel(0x02, 1, "WS_DISPLAY_LINE_PORT", "The current line being drawn by the display.  Note that final color translation is applied with a one-line delay; for changing LCD shade or color palette values, subtract 1 from this value.");
			addLabel(0x03, 1, "WS_DISPLAY_LINE_IRQ_PORT", "The line on the start of which the line interurpt should be requested.");
			addLabel(0x04, 1, "WS_SPR_BASE_PORT", "Base address of sprite table data.");
			addLabel(0x05, 1, "WS_SPR_FIRST_PORT", "First sprite to draw from the sprite table (0 - 127).");
			addLabel(0x06, 1, "WS_SPR_COUNT_PORT", "Number of consecutive sprites to draw from the sprite table (1 - 128).");
			addLabel(0x07, 1, "WS_SCR_BASE_PORT", "Base address of screen layer data.");
			addLabel(0x08, 1, "WS_SCR2_WIN_X1_PORT", "Left-most pixel of the Screen 2 window.");
			addLabel(0x09, 1, "WS_SCR2_WIN_Y1_PORT", "Top-most pixel of the Screen 2 window.");
			addLabel(0x0A, 1, "WS_SCR2_WIN_X2_PORT", "Right-most pixel of the Screen 2 window.");
			addLabel(0x0B, 1, "WS_SCR2_WIN_Y2_PORT", "Bottom-most pixel of the Screen 2 window.");
			addLabel(0x0C, 1, "WS_SPR_WIN_X1_PORT", "Left-most pixel of the sprite window.");
			addLabel(0x0D, 1, "WS_SPR_WIN_Y1_PORT", "Top-most pixel of the sprite window.");
			addLabel(0x0E, 1, "WS_SPR_WIN_X2_PORT", "Right-most pixel of the sprite window.");
			addLabel(0x0F, 1, "WS_SPR_WIN_Y2_PORT", "Bottom-most pixel of the sprite window.");
			addLabel(0x10, 1, "WS_SCR1_SCRL_X_PORT", "X drawing offset of the Screen 1 layer.");
			addLabel(0x11, 1, "WS_SCR1_SCRL_Y_PORT", "Y drawing offset of the Screen 1 layer.");
			addLabel(0x12, 1, "WS_SCR2_SCRL_X_PORT", "X drawing offset of the Screen 2 layer.");
			addLabel(0x13, 1, "WS_SCR2_SCRL_Y_PORT", "Y drawing offset of the Screen 2 layer.");
			addLabel(0x14, 1, "WS_LCD_CTRL_PORT", "Controls LCD driver functionality.");
			addLabel(0x15, 1, "WS_LCD_ICON_PORT", "Controls the visibility of LCD sidebar icons.");
			addLabel(0x16, 1, "WS_LCD_VTOTAL_PORT", "The final line preceding line counter restart and the beginning of active display. By default, this is set to 158, which equals 159 total lines per frame.  For safety reasons, this should only be set to even values.");
			addLabel(0x17, 1, "WS_LCD_STN_VSYNC_PORT", "On STN models (WS/WSC), this controls the start of the vertical back porch. For compatibility, this should always be set to 3 less than LCD_VTOTAL.");
			addLabel(0x18, 1, "WS_LCD_NEXT_LINE_PORT", "The next line to start drawing on. Write-only. Not recommended for use.");
			addLabel(0x1A, 1, "WS_LCD_ICON_LATCH_PORT", "Latched (SoC-controlled) icon status/control.");
			addLabel(0x1C, 1, "WS_LCD_SHADE_01_PORT", "");
			addLabel(0x1D, 1, "WS_LCD_SHADE_23_PORT", "");
			addLabel(0x1E, 1, "WS_LCD_SHADE_45_PORT", "");
			addLabel(0x1F, 1, "WS_LCD_SHADE_67_PORT", "");

			addLabel(0x40, 2, "WS_GDMA_SOURCE_L_PORT", "Low 16 bits of the linear GDMA source address.");
			addLabel(0x42, 1, "WS_GDMA_SOURCE_H_PORT", "High 4 bits of the linear GDMA source address.");
			addLabel(0x44, 2, "WS_GDMA_DEST_PORT", "Linear GDMA destination address in IRAM.");
			addLabel(0x46, 2, "WS_GDMA_LENGTH_PORT", "GDMA length, in bytes; must be a multiple of two.");
			addLabel(0x48, 1, "WS_GDMA_CTRL_PORT", "Control GDMA functionality.");
			addLabel(0x4A, 2, "WS_SDMA_SOURCE_L_PORT", "Low 16 bits of the linear sound DMA source address.");
			addLabel(0x4C, 1, "WS_SDMA_SOURCE_H_PORT", "High 4 bits of the linear sound DMA source address.");
			addLabel(0x4E, 2, "WS_SDMA_LENGTH_L_PORT", "Low 16 bits of the sound DMA transfer length.");
			addLabel(0x50, 1, "WS_SDMA_LENGTH_H_PORT", "High 4 bits of the sound DMA transfer length.");
			addLabel(0x52, 1, "WS_SDMA_CTRL_PORT", "");
			addLabel(0xBA, 2, "WS_IEEP_DATA_PORT", "Internal EEPROM data.");
			addLabel(0xBC, 2, "WS_IEEP_COMMAND_PORT", "Internal EEPROM command.");
			addLabel(0xBE, 1, "WS_IEEP_CTRL_PORT", "");
			addLabel(0x64, 2, "WS_HYPERV_OUT_L_PORT", "");
			addLabel(0x66, 2, "WS_HYPERV_OUT_R_PORT", "");
			addLabel(0x6A, 2, "WS_HYPERV_CTRL_PORT", "");
			addLabel(0xB0, 1, "WS_INT_VECTOR_PORT", "Currently requested interrupt vector, if any. Bits 3-7 are writable and serve as the vector's offset.");
			addLabel(0xB2, 1, "WS_INT_ENABLE_PORT", "");
			addLabel(0xB4, 1, "WS_INT_STATUS_PORT", "");
			addLabel(0xB6, 1, "WS_INT_ACK_PORT", "");
			addLabel(0xB7, 1, "WS_INT_NMI_CTRL_PORT", "Controls NMI (non-maskable interrupt) functionality.");
			addLabel(0xB5, 1, "WS_KEY_SCAN_PORT", "Controls keypad scanning.");
			addLabel(0x60, 1, "WS_SYSTEM_CTRL_COLOR_PORT", "");
			addLabel(0x62, 1, "WS_SYSTEM_CTRL_COLOR2_PORT", "");
			addLabel(0xA0, 1, "WS_SYSTEM_CTRL_PORT", "");
			addLabel(0xA3, 1, "WS_SYSTEM_TEST_PORT", "");
			addLabel(0x80, 2, "WS_SOUND_FREQ_CH1_PORT", "Sound channel 1 frequency, stored as a divisor. Every `2048 - divisor` cycles, the index of the sample to be fetched from the wavetable is incremented.  The resulting frequency is calculated as follows: `sample rate = 3072000 Hz / (2048 - divisor)`.  Note that this refers to the sample rate of each sample in the wavetable, and needs to be scaled accordingly for a given waveform. For example, a 50% duty square wave (16 samples of 0 followed by 16 samples of 15) will have an effective sample rate of `(3072000 / 32) Hz / (2048 - divisor)`, or `96000 Hz / (2048 - divisor)`.");
			addLabel(0x82, 2, "WS_SOUND_FREQ_CH2_PORT", "Sound channel 2 frequency, stored as a divisor. Ignored in voice mode.");
			addLabel(0x84, 2, "WS_SOUND_FREQ_CH3_PORT", "Sound channel 3 frequency, stored as a divisor.");
			addLabel(0x86, 2, "WS_SOUND_FREQ_CH4_PORT", "Sound channel 4 frequency, stored as a divisor.");
			addLabel(0x88, 1, "WS_SOUND_VOL_CH1_PORT", "Sound channel 1 volume.");
			// addLabel(0x89, 1, "WS_SOUND_VOL_CH2_PORT", "Sound channel 2 volume.");
			// addLabel(0x89, 1, "WS_SOUND_VOICE_SAMPLE_PORT", "Sound channel 2 unsigned PCM sample; used in voice mode.");
			addLabel(0x8A, 1, "WS_SOUND_VOL_CH3_PORT", "Sound channel 3 volume.");
			addLabel(0x8B, 1, "WS_SOUND_VOL_CH4_PORT", "Sound channel 4 volume.");
			addLabel(0x8C, 1, "WS_SOUND_SWEEP_PORT", "Signed 8-bit value to be added to or subtracted from the channel 3 frequency port every sweep tick.");
			addLabel(0x8D, 1, "WS_SOUND_SWEEP_TIME_PORT", "Number of 375 Hz ticks between frequency sweep changes, minus one.");
			addLabel(0x8E, 1, "WS_SOUND_NOISE_CTRL_PORT", "");
			addLabel(0x8F, 1, "WS_SOUND_WAVE_BASE_PORT", "Sound wavetable base address.");
			addLabel(0x90, 1, "WS_SOUND_CH_CTRL_PORT", "Controls sound channels.");
			addLabel(0x91, 1, "WS_SOUND_OUT_CTRL_PORT", "Controls sound output circuitry.");
			addLabel(0x92, 2, "WS_SOUND_NOISE_LFSR_PORT", "Current state of the noise channel LFSR.");
			addLabel(0x94, 1, "WS_SOUND_VOICE_VOL_PORT", "");
			addLabel(0x95, 1, "WS_SOUND_TEST_PORT", "Sound test port.");
			addLabel(0x96, 2, "WS_SOUND_TEST_CHOUT_R_PORT", "Sound test port: synthesizer (channel 1-4) right channel output sample in bits 0-9.");
			addLabel(0x98, 2, "WS_SOUND_TEST_CHOUT_L_PORT", "Sound test port: synthesizer (channel 1-4) left channel output sample in bits 0-9.");
			addLabel(0x9A, 2, "WS_SOUND_TEST_CHOUT_M_PORT", "Sound test port: synthesizer (channel 1-4) sum of output samples in bits 0-10.");
			addLabel(0x9E, 1, "WS_SOUND_SPEAKER_VOL_PORT", "Controls the internal speaker volume.");
			addLabel(0xA2, 1, "WS_TIMER_CTRL_PORT", "");
			addLabel(0xA4, 2, "WS_TIMER_HBL_RELOAD_PORT", "Reload value for horizontal blank timer.");
			addLabel(0xA6, 2, "WS_TIMER_VBL_RELOAD_PORT", "Reload value for vertical blank timer.");
			addLabel(0xA8, 2, "WS_TIMER_HBL_COUNTER_PORT", "Current counter value for horizontal blank timer.");
			addLabel(0xAA, 2, "WS_TIMER_VBL_COUNTER_PORT", "Current counter value for vertical blank timer.");
			addLabel(0xB1, 1, "WS_UART_DATA_PORT", "");
			addLabel(0xB3, 1, "WS_UART_CTRL_PORT", "");
			/* End auto-generated labels */

			addLabel(0x68, 1, "WS_HYPERV_IN_L_PORT", "");
			addLabel(0x69, 1, "WS_HYPERV_IN_R_PORT", "");
			addLabel(0x89, 1, "WS_SOUND_VOL_CH2_PORT", "Sound channel 2 volume, or unsigned PCM sample in voice mode.");

			addLabel(0x20, 2, "WS_SCR_PAL_0_PORT", "Palette 0.");
			addLabel(0x22, 2, "WS_SCR_PAL_1_PORT", "Palette 1.");
			addLabel(0x24, 2, "WS_SCR_PAL_2_PORT", "Palette 2.");
			addLabel(0x26, 2, "WS_SCR_PAL_3_PORT", "Palette 3.");
			addLabel(0x28, 2, "WS_SCR_PAL_4_PORT", "Palette 4.");
			addLabel(0x2A, 2, "WS_SCR_PAL_5_PORT", "Palette 5.");
			addLabel(0x2C, 2, "WS_SCR_PAL_6_PORT", "Palette 6.");
			addLabel(0x2E, 2, "WS_SCR_PAL_7_PORT", "Palette 7.");
			addLabel(0x30, 2, "WS_SCR_PAL_8_PORT", "Palette 8 (sprite palette 0).");
			addLabel(0x32, 2, "WS_SCR_PAL_9_PORT", "Palette 9 (sprite palette 1).");
			addLabel(0x34, 2, "WS_SCR_PAL_10_PORT", "Palette 10 (sprite palette 2).");
			addLabel(0x36, 2, "WS_SCR_PAL_11_PORT", "Palette 11 (sprite palette 3).");
			addLabel(0x38, 2, "WS_SCR_PAL_12_PORT", "Palette 12 (sprite palette 4).");
			addLabel(0x3A, 2, "WS_SCR_PAL_13_PORT", "Palette 13 (sprite palette 5).");
			addLabel(0x3C, 2, "WS_SCR_PAL_14_PORT", "Palette 14 (sprite palette 6).");
			addLabel(0x3E, 2, "WS_SCR_PAL_15_PORT", "Palette 15 (sprite palette 7).");
		}

		private static void SetNdsDefaultLabels()
		{
			Action<MemoryType, uint, uint, string, string> addLabel = (memType, addr, length, label, desc) => {
				LabelManager.SetLabel(new CodeLabel() {
					Address = 0x4000000 | addr,
					Length = length,
					MemoryType = memType,
					Label = label,
					Comment = desc
				}, false);
			};
			Action<uint, uint, string, string> addArm9Label = (addr, length, label, desc) => addLabel(MemoryType.NdsArm9Memory, addr, length, label, desc);

			//The names must be different for each processor
			Action<uint, uint, string, string> addArm7Label = (addr, length, label, desc) => addLabel(MemoryType.NdsArm7Memory, addr, length, label, desc);

			//Both 2D engines
			foreach((uint start, string suffix, string engine) in new[] { (0x0000u, "", "Engine A"), (0x1000u, "_SUB", "Engine B") }) {
				addArm9Label(start | 0x000, 4, "DISPCNT" + suffix, $"{engine}: Display Control");
				for(uint i = 0; i < 4; i++) {
					addArm9Label(start | (0x008 + i * 2), 2, $"BG{i}CNT{suffix}", $"{engine}: BG{i} Control");
					addArm9Label(start | (0x010 + i * 4), 2, $"BG{i}HOFS{suffix}", $"{engine}: BG{i} X Scroll Offset");
					addArm9Label(start | (0x012 + i * 4), 2, $"BG{i}VOFS{suffix}", $"{engine}: BG{i} Y Scroll Offset");
				}
				for(uint i = 2; i < 4; i++) {
					uint bg = start | (i * 0x10);
					addArm9Label(bg | 0x00, 2, $"BG{i}PA{suffix}", $"{engine}: BG{i} Rotation/Scaling A");
					addArm9Label(bg | 0x02, 2, $"BG{i}PB{suffix}", $"{engine}: BG{i} Rotation/Scaling B");
					addArm9Label(bg | 0x04, 2, $"BG{i}PC{suffix}", $"{engine}: BG{i} Rotation/Scaling C");
					addArm9Label(bg | 0x06, 2, $"BG{i}PD{suffix}", $"{engine}: BG{i} Rotation/Scaling D");
					addArm9Label(bg | 0x08, 4, $"BG{i}X{suffix}", $"{engine}: BG{i} Rotation/Scaling X Reference");
					addArm9Label(bg | 0x0C, 4, $"BG{i}Y{suffix}", $"{engine}: BG{i} Rotation/Scaling Y Reference");
				}
				addArm9Label(start | 0x040, 2, "WIN0H" + suffix, $"{engine}: Window 0 X Range");
				addArm9Label(start | 0x042, 2, "WIN1H" + suffix, $"{engine}: Window 1 X Range");
				addArm9Label(start | 0x044, 2, "WIN0V" + suffix, $"{engine}: Window 0 Y Range");
				addArm9Label(start | 0x046, 2, "WIN1V" + suffix, $"{engine}: Window 1 Y Range");
				addArm9Label(start | 0x048, 2, "WININ" + suffix, $"{engine}: Inside of Windows 0 and 1");
				addArm9Label(start | 0x04A, 2, "WINOUT" + suffix, $"{engine}: Outside of Windows and Object Window");
				addArm9Label(start | 0x04C, 2, "MOSAIC" + suffix, $"{engine}: Mosaic Size");
				addArm9Label(start | 0x050, 2, "BLDCNT" + suffix, $"{engine}: Color Special Effects");
				addArm9Label(start | 0x052, 2, "BLDALPHA" + suffix, $"{engine}: Alpha Blending Coefficients");
				addArm9Label(start | 0x054, 2, "BLDY" + suffix, $"{engine}: Brightness Coefficient");
				addArm9Label(start | 0x06C, 2, "MASTER_BRIGHT" + suffix, $"{engine}: Master Brightness");
			}

			addArm9Label(0x060, 2, "DISP3DCNT", "3D Display Control");
			addArm9Label(0x064, 4, "DISPCAPCNT", "Display Capture Control");
			addArm9Label(0x068, 4, "DISP_MMEM_FIFO", "Main Memory Display FIFO");

			//Registers of both processors
			foreach((Action<uint, uint, string, string> add, string suffix) in new[] { (addArm9Label, ""), (addArm7Label, "_ARM7") }) {
				add(0x004, 2, "DISPSTAT" + suffix, "Display Status and Interrupts");
				add(0x006, 2, "VCOUNT" + suffix, "Current Line");
				for(uint i = 0; i < 4; i++) {
					add(0x0B0 + i * 12, 4, $"DMA{i}SAD{suffix}", $"DMA {i} Source Address");
					add(0x0B4 + i * 12, 4, $"DMA{i}DAD{suffix}", $"DMA {i} Destination Address");
					add(0x0B8 + i * 12, 4, $"DMA{i}CNT{suffix}", $"DMA {i} Word Count and Control");
					add(0x100 + i * 4, 2, $"TM{i}CNT_L{suffix}", $"Timer {i} Counter/Reload");
					add(0x102 + i * 4, 2, $"TM{i}CNT_H{suffix}", $"Timer {i} Control");
				}
				add(0x130, 2, "KEYINPUT" + suffix, "Key Status (0 = pressed)");
				add(0x132, 2, "KEYCNT" + suffix, "Key Interrupt Control");
				add(0x180, 2, "IPCSYNC" + suffix, "Communication Between the Processors: Synchronization");
				add(0x184, 2, "IPCFIFOCNT" + suffix, "Communication Between the Processors: FIFO Control");
				add(0x188, 4, "IPCFIFOSEND" + suffix, "Communication Between the Processors: Send");
				add(0x1A0, 2, "AUXSPICNT" + suffix, "Save Memory (SPI) Control");
				add(0x1A2, 2, "AUXSPIDATA" + suffix, "Save Memory (SPI) Data");
				add(0x1A4, 4, "ROMCTRL" + suffix, "Game Card Control");
				add(0x1A8, 8, "CARD_COMMAND" + suffix, "Game Card Command");
				add(0x208, 4, "IME" + suffix, "Interrupt Master Enable");
				add(0x210, 4, "IE" + suffix, "Interrupt Enable");
				add(0x214, 4, "IF" + suffix, "Interrupt Flags (write 1 to clear)");
				add(0x300, 1, "POSTFLG" + suffix, "Start Flag");
				add(0x100000, 4, "IPCFIFORECV" + suffix, "Communication Between the Processors: Receive");
				add(0x100010, 4, "CARD_DATA" + suffix, "Game Card Data");
			}

			//ARM9: memory control, division and square root
			for(uint i = 0; i < 4; i++) {
				addArm9Label(0x0E0 + i * 4, 4, $"DMA{i}FILL", $"DMA {i} Filling Data");
			}
			addArm9Label(0x204, 2, "EXMEMCNT", "External Memory Control");
			addArm9Label(0x240, 1, "VRAMCNT_A", "VRAM Bank A Control");
			addArm9Label(0x241, 1, "VRAMCNT_B", "VRAM Bank B Control");
			addArm9Label(0x242, 1, "VRAMCNT_C", "VRAM Bank C Control");
			addArm9Label(0x243, 1, "VRAMCNT_D", "VRAM Bank D Control");
			addArm9Label(0x244, 1, "VRAMCNT_E", "VRAM Bank E Control");
			addArm9Label(0x245, 1, "VRAMCNT_F", "VRAM Bank F Control");
			addArm9Label(0x246, 1, "VRAMCNT_G", "VRAM Bank G Control");
			addArm9Label(0x247, 1, "WRAMCNT", "Shared Work RAM Control");
			addArm9Label(0x248, 1, "VRAMCNT_H", "VRAM Bank H Control");
			addArm9Label(0x249, 1, "VRAMCNT_I", "VRAM Bank I Control");
			addArm9Label(0x280, 2, "DIVCNT", "Division Control");
			addArm9Label(0x290, 8, "DIV_NUMER", "Division Numerator");
			addArm9Label(0x298, 8, "DIV_DENOM", "Division Denominator");
			addArm9Label(0x2A0, 8, "DIV_RESULT", "Division Quotient");
			addArm9Label(0x2A8, 8, "DIVREM_RESULT", "Division Remainder");
			addArm9Label(0x2B0, 2, "SQRTCNT", "Square Root Control");
			addArm9Label(0x2B4, 4, "SQRT_RESULT", "Square Root Result");
			addArm9Label(0x2B8, 8, "SQRT_PARAM", "Square Root Parameter");
			addArm9Label(0x304, 2, "POWCNT1", "Graphics Power Control");

			//ARM9: 3D engine
			addArm9Label(0x320, 1, "RDLINES_COUNT", "Rendered Line Count");
			addArm9Label(0x330, 16, "EDGE_COLOR", "Edge Colors");
			addArm9Label(0x340, 1, "ALPHA_TEST_REF", "Alpha Test Reference");
			addArm9Label(0x350, 4, "CLEAR_COLOR", "Clear Color and Attributes");
			addArm9Label(0x354, 2, "CLEAR_DEPTH", "Clear Depth");
			addArm9Label(0x356, 2, "CLRIMAGE_OFFSET", "Rear Plane Bitmap Scroll Offsets");
			addArm9Label(0x358, 4, "FOG_COLOR", "Fog Color");
			addArm9Label(0x35C, 2, "FOG_OFFSET", "Fog Depth Offset");
			addArm9Label(0x360, 32, "FOG_TABLE", "Fog Density Table");
			addArm9Label(0x380, 64, "TOON_TABLE", "Toon Color Table");
			addArm9Label(0x400, 64, "GXFIFO", "3D Commands (FIFO)");
			addArm9Label(0x440, 4, "MTX_MODE", "3D Command: Set Matrix Mode");
			addArm9Label(0x444, 4, "MTX_PUSH", "3D Command: Push Matrix");
			addArm9Label(0x448, 4, "MTX_POP", "3D Command: Pop Matrix");
			addArm9Label(0x44C, 4, "MTX_STORE", "3D Command: Store Matrix");
			addArm9Label(0x450, 4, "MTX_RESTORE", "3D Command: Restore Matrix");
			addArm9Label(0x454, 4, "MTX_IDENTITY", "3D Command: Load Unit Matrix");
			addArm9Label(0x458, 4, "MTX_LOAD_4X4", "3D Command: Load 4x4 Matrix");
			addArm9Label(0x45C, 4, "MTX_LOAD_4X3", "3D Command: Load 4x3 Matrix");
			addArm9Label(0x460, 4, "MTX_MULT_4X4", "3D Command: Multiply by 4x4 Matrix");
			addArm9Label(0x464, 4, "MTX_MULT_4X3", "3D Command: Multiply by 4x3 Matrix");
			addArm9Label(0x468, 4, "MTX_MULT_3X3", "3D Command: Multiply by 3x3 Matrix");
			addArm9Label(0x46C, 4, "MTX_SCALE", "3D Command: Multiply by Scale Matrix");
			addArm9Label(0x470, 4, "MTX_TRANS", "3D Command: Multiply by Translation Matrix");
			addArm9Label(0x480, 4, "COLOR", "3D Command: Vertex Color");
			addArm9Label(0x484, 4, "NORMAL", "3D Command: Normal Vector");
			addArm9Label(0x488, 4, "TEXCOORD", "3D Command: Texture Coordinates");
			addArm9Label(0x48C, 4, "VTX_16", "3D Command: Vertex (16-bit)");
			addArm9Label(0x490, 4, "VTX_10", "3D Command: Vertex (10-bit)");
			addArm9Label(0x494, 4, "VTX_XY", "3D Command: Vertex X, Y");
			addArm9Label(0x498, 4, "VTX_XZ", "3D Command: Vertex X, Z");
			addArm9Label(0x49C, 4, "VTX_YZ", "3D Command: Vertex Y, Z");
			addArm9Label(0x4A0, 4, "VTX_DIFF", "3D Command: Vertex (difference)");
			addArm9Label(0x4A4, 4, "POLYGON_ATTR", "3D Command: Polygon Attributes");
			addArm9Label(0x4A8, 4, "TEXIMAGE_PARAM", "3D Command: Texture Parameters");
			addArm9Label(0x4AC, 4, "PLTT_BASE", "3D Command: Texture Palette Address");
			addArm9Label(0x4C0, 4, "DIF_AMB", "3D Command: Diffuse/Ambient Reflection");
			addArm9Label(0x4C4, 4, "SPE_EMI", "3D Command: Specular Reflection and Emission");
			addArm9Label(0x4C8, 4, "LIGHT_VECTOR", "3D Command: Light Direction");
			addArm9Label(0x4CC, 4, "LIGHT_COLOR", "3D Command: Light Color");
			addArm9Label(0x4D0, 4, "SHININESS", "3D Command: Specular Reflection Table");
			addArm9Label(0x500, 4, "BEGIN_VTXS", "3D Command: Start of Vertex List");
			addArm9Label(0x504, 4, "END_VTXS", "3D Command: End of Vertex List");
			addArm9Label(0x540, 4, "SWAP_BUFFERS", "3D Command: Swap the Rendering Engine's Buffers");
			addArm9Label(0x580, 4, "VIEWPORT", "3D Command: Viewport");
			addArm9Label(0x5C0, 4, "BOX_TEST", "3D Command: Box Culling Test");
			addArm9Label(0x5C4, 4, "POS_TEST", "3D Command: Position Test");
			addArm9Label(0x5C8, 4, "VEC_TEST", "3D Command: Vector Test");
			addArm9Label(0x600, 4, "GXSTAT", "3D Engine Status");
			addArm9Label(0x604, 4, "RAM_COUNT", "Polygon and Vertex Counts");
			addArm9Label(0x610, 2, "DISP_1DOT_DEPTH", "1-Dot Polygon Display Depth");
			addArm9Label(0x620, 16, "POS_RESULT", "Position Test Result");
			addArm9Label(0x630, 6, "VEC_RESULT", "Vector Test Result");
			addArm9Label(0x640, 64, "CLIPMTX_RESULT", "Clip Matrix");
			addArm9Label(0x680, 36, "VECMTX_RESULT", "Directional Vector Matrix");

			//ARM7
			addArm7Label(0x134, 2, "RCNT", "Debug Port Control");
			addArm7Label(0x136, 1, "EXTKEYIN", "Keys X, Y, Pen and Lid (0 = pressed)");
			addArm7Label(0x138, 1, "RTC", "Clock");
			addArm7Label(0x1C0, 2, "SPICNT", "Power Management, Firmware and Touch Screen (SPI) Control");
			addArm7Label(0x1C2, 2, "SPIDATA", "Power Management, Firmware and Touch Screen (SPI) Data");
			addArm7Label(0x204, 2, "EXMEMSTAT", "External Memory Status");
			addArm7Label(0x206, 2, "WIFIWAITCNT", "Wi-Fi Wait Control");
			addArm7Label(0x240, 1, "VRAMSTAT", "VRAM Banks of the ARM7");
			addArm7Label(0x241, 1, "WRAMSTAT", "Shared Work RAM Status");
			addArm7Label(0x301, 1, "HALTCNT", "Halt Control");
			addArm7Label(0x304, 2, "POWCNT2", "Sound and Wi-Fi Power Control");
			addArm7Label(0x308, 4, "BIOSPROT", "BIOS Protection Address");
			for(uint i = 0; i < 16; i++) {
				addArm7Label(0x400 + i * 16, 4, $"SOUND{i}CNT", $"Sound Channel {i} Control");
				addArm7Label(0x404 + i * 16, 4, $"SOUND{i}SAD", $"Sound Channel {i} Source Address");
				addArm7Label(0x408 + i * 16, 2, $"SOUND{i}TMR", $"Sound Channel {i} Timer");
				addArm7Label(0x40A + i * 16, 2, $"SOUND{i}PNT", $"Sound Channel {i} Loop Start");
				addArm7Label(0x40C + i * 16, 4, $"SOUND{i}LEN", $"Sound Channel {i} Length");
			}
			addArm7Label(0x500, 2, "SOUNDCNT", "Sound Control");
			addArm7Label(0x504, 2, "SOUNDBIAS", "Sound Bias");
			addArm7Label(0x508, 1, "SNDCAP0CNT", "Sound Capture 0 Control");
			addArm7Label(0x509, 1, "SNDCAP1CNT", "Sound Capture 1 Control");
			addArm7Label(0x510, 4, "SNDCAP0DAD", "Sound Capture 0 Destination Address");
			addArm7Label(0x514, 2, "SNDCAP0LEN", "Sound Capture 0 Length");
			addArm7Label(0x518, 4, "SNDCAP1DAD", "Sound Capture 1 Destination Address");
			addArm7Label(0x51C, 2, "SNDCAP1LEN", "Sound Capture 1 Length");
		}

		private static void SetSaturnDefaultLabels()
		{
			//The names must be different for each processor
			SetSaturnSh2Labels(MemoryType.SaturnMasterMemory, "");
			SetSaturnSh2Labels(MemoryType.SaturnSlaveMemory, "_SLAVE");
			SetSaturnSoundLabels(MemoryType.SaturnM68kMemory, 0x100000, "_68K");
		}

		private static void AddSaturnLabel(MemoryType memType, uint addr, uint length, string label, string desc)
		{
			LabelManager.SetLabel(new CodeLabel() {
				Address = addr,
				Length = length,
				MemoryType = memType,
				Label = label,
				Comment = desc
			}, false);
		}

		private static void SetSaturnSh2Labels(MemoryType memType, string suffix)
		{
			Action<uint, uint, string, string> addLabel = (addr, length, label, desc) => AddSaturnLabel(memType, addr, length, label + suffix, desc);

			//SMPC: 8-bit registers at odd addresses
			for(uint i = 0; i < 7; i++) {
				addLabel(0x00100001 + i * 2, 1, $"SMPC_IREG{i}", $"System Manager: Input Register {i}");
			}
			addLabel(0x0010001F, 1, "SMPC_COMREG", "System Manager: Command");
			for(uint i = 0; i < 32; i++) {
				addLabel(0x00100021 + i * 2, 1, $"SMPC_OREG{i}", $"System Manager: Output Register {i}");
			}
			addLabel(0x00100061, 1, "SMPC_SR", "System Manager: Status");
			addLabel(0x00100063, 1, "SMPC_SF", "System Manager: Status Flag (1 = busy)");
			addLabel(0x00100075, 1, "SMPC_PDR1", "Port Data (port 1)");
			addLabel(0x00100077, 1, "SMPC_PDR2", "Port Data (port 2)");
			addLabel(0x00100079, 1, "SMPC_DDR1", "Port Direction (port 1)");
			addLabel(0x0010007B, 1, "SMPC_DDR2", "Port Direction (port 2)");
			addLabel(0x0010007D, 1, "SMPC_IOSEL", "Ports: Direct or System Manager Mode");
			addLabel(0x0010007F, 1, "SMPC_EXLE", "Ports: External Latch Enable (light gun)");

			//A write starts the input capture of a processor's timer
			addLabel(0x01000000, 2, "SLAVE_FTI", "Input Capture of the Slave SH-2's Timer");
			addLabel(0x01800000, 2, "MASTER_FTI", "Input Capture of the Master SH-2's Timer");

			//CD block
			addLabel(0x05890000, 4, "CD_DATA", "CD Block: Data Transfer");
			addLabel(0x05890008, 2, "CD_HIRQ", "CD Block: Interrupt Request");
			addLabel(0x0589000C, 2, "CD_HIRQMASK", "CD Block: Interrupt Mask");
			for(uint i = 0; i < 4; i++) {
				addLabel(0x05890018 + i * 4, 2, $"CD_CR{i + 1}", $"CD Block: Command/Response {i + 1}");
			}

			SetSaturnSoundLabels(memType, 0x05B00000, suffix);

			//VDP1
			(uint offset, string label, string desc)[] vdp1 = [
				(0x00, "TVMR", "TV Mode"),
				(0x02, "FBCR", "Frame Buffer Switch Mode"),
				(0x04, "PTMR", "Drawing Start"),
				(0x06, "EWDR", "Erase/Write Data"),
				(0x08, "EWLR", "Erase/Write Upper Left Corner"),
				(0x0A, "EWRR", "Erase/Write Lower Right Corner"),
				(0x0C, "ENDR", "Drawing Stop"),
				(0x10, "EDSR", "Drawing End Status"),
				(0x12, "LOPR", "Last Command Address"),
				(0x14, "COPR", "Current Command Address"),
				(0x16, "MODR", "Mode Status")
			];
			foreach((uint offset, string label, string desc) in vdp1) {
				addLabel(0x05D00000 + offset, 2, "VDP1_" + label, "VDP1: " + desc);
			}

			//VDP2
			(uint offset, string label, string desc)[] vdp2 = [
				(0x000, "TVMD", "TV Screen Mode"),
				(0x002, "EXTEN", "External Signal Enable"),
				(0x004, "TVSTAT", "Screen Status"),
				(0x006, "VRSIZE", "VRAM Size"),
				(0x008, "HCNT", "H Counter"),
				(0x00A, "VCNT", "V Counter"),
				(0x00E, "RAMCTL", "RAM Control"),
				(0x010, "CYCA0L", "VRAM Cycle Pattern (bank A0, T0-T3)"),
				(0x012, "CYCA0U", "VRAM Cycle Pattern (bank A0, T4-T7)"),
				(0x014, "CYCA1L", "VRAM Cycle Pattern (bank A1, T0-T3)"),
				(0x016, "CYCA1U", "VRAM Cycle Pattern (bank A1, T4-T7)"),
				(0x018, "CYCB0L", "VRAM Cycle Pattern (bank B0, T0-T3)"),
				(0x01A, "CYCB0U", "VRAM Cycle Pattern (bank B0, T4-T7)"),
				(0x01C, "CYCB1L", "VRAM Cycle Pattern (bank B1, T0-T3)"),
				(0x01E, "CYCB1U", "VRAM Cycle Pattern (bank B1, T4-T7)"),
				(0x020, "BGON", "Screen Display Enable"),
				(0x022, "MZCTL", "Mosaic Control"),
				(0x024, "SFSEL", "Special Function Code Select"),
				(0x026, "SFCODE", "Special Function Code"),
				(0x028, "CHCTLA", "Character Control (NBG0, NBG1)"),
				(0x02A, "CHCTLB", "Character Control (NBG2, NBG3, RBG0)"),
				(0x02C, "BMPNA", "Bitmap Palette Number (NBG0, NBG1)"),
				(0x02E, "BMPNB", "Bitmap Palette Number (RBG0)"),
				(0x030, "PNCN0", "Pattern Name Control (NBG0)"),
				(0x032, "PNCN1", "Pattern Name Control (NBG1)"),
				(0x034, "PNCN2", "Pattern Name Control (NBG2)"),
				(0x036, "PNCN3", "Pattern Name Control (NBG3)"),
				(0x038, "PNCR", "Pattern Name Control (RBG0)"),
				(0x03A, "PLSZ", "Plane Size"),
				(0x03C, "MPOFN", "Map Offset (NBG0-NBG3)"),
				(0x03E, "MPOFR", "Map Offset (rotation parameters A and B)"),
				(0x040, "MPABN0", "Map (NBG0, planes A and B)"),
				(0x042, "MPCDN0", "Map (NBG0, planes C and D)"),
				(0x044, "MPABN1", "Map (NBG1, planes A and B)"),
				(0x046, "MPCDN1", "Map (NBG1, planes C and D)"),
				(0x048, "MPABN2", "Map (NBG2, planes A and B)"),
				(0x04A, "MPCDN2", "Map (NBG2, planes C and D)"),
				(0x04C, "MPABN3", "Map (NBG3, planes A and B)"),
				(0x04E, "MPCDN3", "Map (NBG3, planes C and D)"),
				(0x090, "SCXN2", "Scroll X (NBG2)"),
				(0x092, "SCYN2", "Scroll Y (NBG2)"),
				(0x094, "SCXN3", "Scroll X (NBG3)"),
				(0x096, "SCYN3", "Scroll Y (NBG3)"),
				(0x098, "ZMCTL", "Reduction Enable"),
				(0x09A, "SCRCTL", "Line and Vertical Cell Scroll Control"),
				(0x09C, "VCSTAU", "Vertical Cell Scroll Table Address (upper)"),
				(0x09E, "VCSTAL", "Vertical Cell Scroll Table Address (lower)"),
				(0x0A0, "LSTA0U", "Line Scroll Table Address (NBG0, upper)"),
				(0x0A2, "LSTA0L", "Line Scroll Table Address (NBG0, lower)"),
				(0x0A4, "LSTA1U", "Line Scroll Table Address (NBG1, upper)"),
				(0x0A6, "LSTA1L", "Line Scroll Table Address (NBG1, lower)"),
				(0x0A8, "LCTAU", "Line Color Screen Table Address (upper)"),
				(0x0AA, "LCTAL", "Line Color Screen Table Address (lower)"),
				(0x0AC, "BKTAU", "Back Screen Table Address (upper)"),
				(0x0AE, "BKTAL", "Back Screen Table Address (lower)"),
				(0x0B0, "RPMD", "Rotation Parameter Mode"),
				(0x0B2, "RPRCTL", "Rotation Parameter Read Control"),
				(0x0B4, "KTCTL", "Coefficient Table Control"),
				(0x0B6, "KTAOF", "Coefficient Table Address Offset"),
				(0x0B8, "OVPNRA", "Screen-Over Pattern Name (rotation parameter A)"),
				(0x0BA, "OVPNRB", "Screen-Over Pattern Name (rotation parameter B)"),
				(0x0BC, "RPTAU", "Rotation Parameter Table Address (upper)"),
				(0x0BE, "RPTAL", "Rotation Parameter Table Address (lower)"),
				(0x0C0, "WPSX0", "Window 0 Start X"),
				(0x0C2, "WPSY0", "Window 0 Start Y"),
				(0x0C4, "WPEX0", "Window 0 End X"),
				(0x0C6, "WPEY0", "Window 0 End Y"),
				(0x0C8, "WPSX1", "Window 1 Start X"),
				(0x0CA, "WPSY1", "Window 1 Start Y"),
				(0x0CC, "WPEX1", "Window 1 End X"),
				(0x0CE, "WPEY1", "Window 1 End Y"),
				(0x0D0, "WCTLA", "Window Control (NBG0, NBG1)"),
				(0x0D2, "WCTLB", "Window Control (NBG2, NBG3)"),
				(0x0D4, "WCTLC", "Window Control (RBG0, sprites)"),
				(0x0D6, "WCTLD", "Window Control (rotation parameters, color calculation)"),
				(0x0D8, "LWTA0U", "Line Window Table Address (window 0, upper)"),
				(0x0DA, "LWTA0L", "Line Window Table Address (window 0, lower)"),
				(0x0DC, "LWTA1U", "Line Window Table Address (window 1, upper)"),
				(0x0DE, "LWTA1L", "Line Window Table Address (window 1, lower)"),
				(0x0E0, "SPCTL", "Sprite Control"),
				(0x0E2, "SDCTL", "Shadow Control"),
				(0x0E4, "CRAOFA", "Color RAM Address Offset (NBG0-NBG3)"),
				(0x0E6, "CRAOFB", "Color RAM Address Offset (RBG0, sprites)"),
				(0x0E8, "LNCLEN", "Line Color Screen Enable"),
				(0x0EA, "SFPRMD", "Special Priority Mode"),
				(0x0EC, "CCCTL", "Color Calculation Control"),
				(0x0EE, "SFCCMD", "Special Color Calculation Mode"),
				(0x0F0, "PRISA", "Priority (sprites 0 and 1)"),
				(0x0F2, "PRISB", "Priority (sprites 2 and 3)"),
				(0x0F4, "PRISC", "Priority (sprites 4 and 5)"),
				(0x0F6, "PRISD", "Priority (sprites 6 and 7)"),
				(0x0F8, "PRINA", "Priority (NBG0, NBG1)"),
				(0x0FA, "PRINB", "Priority (NBG2, NBG3)"),
				(0x0FC, "PRIR", "Priority (RBG0)"),
				(0x100, "CCRSA", "Color Calculation Ratio (sprites 0 and 1)"),
				(0x102, "CCRSB", "Color Calculation Ratio (sprites 2 and 3)"),
				(0x104, "CCRSC", "Color Calculation Ratio (sprites 4 and 5)"),
				(0x106, "CCRSD", "Color Calculation Ratio (sprites 6 and 7)"),
				(0x108, "CCRNA", "Color Calculation Ratio (NBG0, NBG1)"),
				(0x10A, "CCRNB", "Color Calculation Ratio (NBG2, NBG3)"),
				(0x10C, "CCRR", "Color Calculation Ratio (RBG0)"),
				(0x10E, "CCRLB", "Color Calculation Ratio (line color screen, back screen)"),
				(0x110, "CLOFEN", "Color Offset Enable"),
				(0x112, "CLOFSL", "Color Offset Select"),
				(0x114, "COAR", "Color Offset A (red)"),
				(0x116, "COAG", "Color Offset A (green)"),
				(0x118, "COAB", "Color Offset A (blue)"),
				(0x11A, "COBR", "Color Offset B (red)"),
				(0x11C, "COBG", "Color Offset B (green)"),
				(0x11E, "COBB", "Color Offset B (blue)")
			];
			foreach((uint offset, string label, string desc) in vdp2) {
				addLabel(0x05F80000 + offset, 2, "VDP2_" + label, "VDP2: " + desc);
			}
			foreach((uint start, string name) in new[] { (0x050u, "A"), (0x060u, "B") }) {
				string planes = "ABCDEFGHIJKLMNOP";
				for(int i = 0; i < 8; i++) {
					string plane = planes.Substring(i * 2, 2);
					addLabel(0x05F80000 + start + (uint)i * 2, 2, $"VDP2_MP{plane}R{name}", $"VDP2: Map (rotation parameter {name}, planes {plane[0]} and {plane[1]})");
				}
			}
			for(uint i = 0; i < 2; i++) {
				uint start = 0x05F80070 + i * 0x10;
				addLabel(start | 0x00, 2, $"VDP2_SCXIN{i}", $"VDP2: Scroll X (NBG{i}, integer part)");
				addLabel(start | 0x02, 2, $"VDP2_SCXDN{i}", $"VDP2: Scroll X (NBG{i}, fraction)");
				addLabel(start | 0x04, 2, $"VDP2_SCYIN{i}", $"VDP2: Scroll Y (NBG{i}, integer part)");
				addLabel(start | 0x06, 2, $"VDP2_SCYDN{i}", $"VDP2: Scroll Y (NBG{i}, fraction)");
				addLabel(start | 0x08, 2, $"VDP2_ZMXIN{i}", $"VDP2: Coordinate Increment X (NBG{i}, integer part)");
				addLabel(start | 0x0A, 2, $"VDP2_ZMXDN{i}", $"VDP2: Coordinate Increment X (NBG{i}, fraction)");
				addLabel(start | 0x0C, 2, $"VDP2_ZMYIN{i}", $"VDP2: Coordinate Increment Y (NBG{i}, integer part)");
				addLabel(start | 0x0E, 2, $"VDP2_ZMYDN{i}", $"VDP2: Coordinate Increment Y (NBG{i}, fraction)");
			}

			//SCU
			for(uint i = 0; i < 3; i++) {
				uint start = 0x05FE0000 + i * 0x20;
				addLabel(start | 0x00, 4, $"SCU_D{i}R", $"SCU: DMA {i} Read Address");
				addLabel(start | 0x04, 4, $"SCU_D{i}W", $"SCU: DMA {i} Write Address");
				addLabel(start | 0x08, 4, $"SCU_D{i}C", $"SCU: DMA {i} Number of Bytes");
				addLabel(start | 0x0C, 4, $"SCU_D{i}AD", $"SCU: DMA {i} Address Increments");
				addLabel(start | 0x10, 4, $"SCU_D{i}EN", $"SCU: DMA {i} Enable");
				addLabel(start | 0x14, 4, $"SCU_D{i}MD", $"SCU: DMA {i} Mode");
			}
			addLabel(0x05FE0060, 4, "SCU_DSTP", "SCU: DMA Stop");
			addLabel(0x05FE007C, 4, "SCU_DSTA", "SCU: DMA Status");
			addLabel(0x05FE0080, 4, "SCU_PPAF", "SCU: DSP Control");
			addLabel(0x05FE0084, 4, "SCU_PPD", "SCU: DSP Program Data");
			addLabel(0x05FE0088, 4, "SCU_PDA", "SCU: DSP Data Address");
			addLabel(0x05FE008C, 4, "SCU_PDD", "SCU: DSP Data");
			addLabel(0x05FE0090, 4, "SCU_T0C", "SCU: Timer 0 Compare");
			addLabel(0x05FE0094, 4, "SCU_T1S", "SCU: Timer 1 Set Data");
			addLabel(0x05FE0098, 4, "SCU_T1MD", "SCU: Timer 1 Mode");
			addLabel(0x05FE00A0, 4, "SCU_IMS", "SCU: Interrupt Mask");
			addLabel(0x05FE00A4, 4, "SCU_IST", "SCU: Interrupt Status");
			addLabel(0x05FE00A8, 4, "SCU_AIACK", "SCU: A-Bus Interrupt Acknowledge");
			addLabel(0x05FE00B0, 4, "SCU_ASR0", "SCU: A-Bus Settings (CS0, CS1)");
			addLabel(0x05FE00B4, 4, "SCU_ASR1", "SCU: A-Bus Settings (CS2, spare area)");
			addLabel(0x05FE00B8, 4, "SCU_AREF", "SCU: A-Bus Refresh");
			addLabel(0x05FE00C4, 4, "SCU_RSEL", "SCU: SDRAM Size");
			addLabel(0x05FE00C8, 4, "SCU_VER", "SCU: Version");
		}

		private static void SetSaturnSoundLabels(MemoryType memType, uint start, string suffix)
		{
			Action<uint, uint, string, string> addLabel = (offset, length, label, desc) => AddSaturnLabel(memType, start + offset, length, "SCSP_" + label + suffix, "Sound: " + desc);

			for(uint i = 0; i < 32; i++) {
				addLabel(i * 0x20, 0x18, $"SLOT{i}", $"Slot {i}");
			}
			addLabel(0x400, 2, "MVOL", "Master Volume, Memory Size");
			addLabel(0x402, 2, "RBP", "Ring Buffer Address and Length");
			addLabel(0x404, 2, "MIBUF", "MIDI Status and Input");
			addLabel(0x406, 2, "MOBUF", "MIDI Output");
			addLabel(0x408, 2, "MSLC", "Slot Monitor");
			addLabel(0x412, 2, "DMEA", "DMA Memory Address");
			addLabel(0x414, 2, "DRGA", "DMA Register Address");
			addLabel(0x416, 2, "DTLG", "DMA Length and Control");
			addLabel(0x418, 2, "TIMA", "Timer A");
			addLabel(0x41A, 2, "TIMB", "Timer B");
			addLabel(0x41C, 2, "TIMC", "Timer C");
			addLabel(0x41E, 2, "SCIEB", "68000 Interrupt Enable");
			addLabel(0x420, 2, "SCIPD", "68000 Interrupt Request");
			addLabel(0x422, 2, "SCIRE", "68000 Interrupt Reset");
			addLabel(0x424, 2, "SCILV0", "68000 Interrupt Level (bit 0)");
			addLabel(0x426, 2, "SCILV1", "68000 Interrupt Level (bit 1)");
			addLabel(0x428, 2, "SCILV2", "68000 Interrupt Level (bit 2)");
			addLabel(0x42A, 2, "MCIEB", "SH-2 Interrupt Enable");
			addLabel(0x42C, 2, "MCIPD", "SH-2 Interrupt Request");
			addLabel(0x42E, 2, "MCIRE", "SH-2 Interrupt Reset");
		}

		private static void SetAtari2600DefaultLabels()
		{
			//TIA registers. Reads and writes use different registers: the core looks up the ones that are read at $30-$3D.
			LabelManager.SetLabel(0x00, MemoryType.AtariMemory, "VSYNC", "Vertical sync set-clear");
			LabelManager.SetLabel(0x01, MemoryType.AtariMemory, "VBLANK", "Vertical blank set-clear");
			LabelManager.SetLabel(0x02, MemoryType.AtariMemory, "WSYNC", "Wait for leading edge of horizontal blank");
			LabelManager.SetLabel(0x03, MemoryType.AtariMemory, "RSYNC", "Reset horizontal sync counter");
			LabelManager.SetLabel(0x04, MemoryType.AtariMemory, "NUSIZ0", "Number-size player-missile 0");
			LabelManager.SetLabel(0x05, MemoryType.AtariMemory, "NUSIZ1", "Number-size player-missile 1");
			LabelManager.SetLabel(0x06, MemoryType.AtariMemory, "COLUP0", "Color-lum player 0 and missile 0");
			LabelManager.SetLabel(0x07, MemoryType.AtariMemory, "COLUP1", "Color-lum player 1 and missile 1");
			LabelManager.SetLabel(0x08, MemoryType.AtariMemory, "COLUPF", "Color-lum playfield and ball");
			LabelManager.SetLabel(0x09, MemoryType.AtariMemory, "COLUBK", "Color-lum background");
			LabelManager.SetLabel(0x0A, MemoryType.AtariMemory, "CTRLPF", "Control playfield, ball size and collisions");
			LabelManager.SetLabel(0x0B, MemoryType.AtariMemory, "REFP0", "Reflect player 0");
			LabelManager.SetLabel(0x0C, MemoryType.AtariMemory, "REFP1", "Reflect player 1");
			LabelManager.SetLabel(0x0D, MemoryType.AtariMemory, "PF0", "Playfield register byte 0");
			LabelManager.SetLabel(0x0E, MemoryType.AtariMemory, "PF1", "Playfield register byte 1");
			LabelManager.SetLabel(0x0F, MemoryType.AtariMemory, "PF2", "Playfield register byte 2");
			LabelManager.SetLabel(0x10, MemoryType.AtariMemory, "RESP0", "Reset player 0");
			LabelManager.SetLabel(0x11, MemoryType.AtariMemory, "RESP1", "Reset player 1");
			LabelManager.SetLabel(0x12, MemoryType.AtariMemory, "RESM0", "Reset missile 0");
			LabelManager.SetLabel(0x13, MemoryType.AtariMemory, "RESM1", "Reset missile 1");
			LabelManager.SetLabel(0x14, MemoryType.AtariMemory, "RESBL", "Reset ball");
			LabelManager.SetLabel(0x15, MemoryType.AtariMemory, "AUDC0", "Audio control 0");
			LabelManager.SetLabel(0x16, MemoryType.AtariMemory, "AUDC1", "Audio control 1");
			LabelManager.SetLabel(0x17, MemoryType.AtariMemory, "AUDF0", "Audio frequency 0");
			LabelManager.SetLabel(0x18, MemoryType.AtariMemory, "AUDF1", "Audio frequency 1");
			LabelManager.SetLabel(0x19, MemoryType.AtariMemory, "AUDV0", "Audio volume 0");
			LabelManager.SetLabel(0x1A, MemoryType.AtariMemory, "AUDV1", "Audio volume 1");
			LabelManager.SetLabel(0x1B, MemoryType.AtariMemory, "GRP0", "Graphics player 0");
			LabelManager.SetLabel(0x1C, MemoryType.AtariMemory, "GRP1", "Graphics player 1");
			LabelManager.SetLabel(0x1D, MemoryType.AtariMemory, "ENAM0", "Graphics (enable) missile 0");
			LabelManager.SetLabel(0x1E, MemoryType.AtariMemory, "ENAM1", "Graphics (enable) missile 1");
			LabelManager.SetLabel(0x1F, MemoryType.AtariMemory, "ENABL", "Graphics (enable) ball");
			LabelManager.SetLabel(0x20, MemoryType.AtariMemory, "HMP0", "Horizontal motion player 0");
			LabelManager.SetLabel(0x21, MemoryType.AtariMemory, "HMP1", "Horizontal motion player 1");
			LabelManager.SetLabel(0x22, MemoryType.AtariMemory, "HMM0", "Horizontal motion missile 0");
			LabelManager.SetLabel(0x23, MemoryType.AtariMemory, "HMM1", "Horizontal motion missile 1");
			LabelManager.SetLabel(0x24, MemoryType.AtariMemory, "HMBL", "Horizontal motion ball");
			LabelManager.SetLabel(0x25, MemoryType.AtariMemory, "VDELP0", "Vertical delay player 0");
			LabelManager.SetLabel(0x26, MemoryType.AtariMemory, "VDELP1", "Vertical delay player 1");
			LabelManager.SetLabel(0x27, MemoryType.AtariMemory, "VDELBL", "Vertical delay ball");
			LabelManager.SetLabel(0x28, MemoryType.AtariMemory, "RESMP0", "Reset missile 0 to player 0");
			LabelManager.SetLabel(0x29, MemoryType.AtariMemory, "RESMP1", "Reset missile 1 to player 1");
			LabelManager.SetLabel(0x2A, MemoryType.AtariMemory, "HMOVE", "Apply horizontal motion");
			LabelManager.SetLabel(0x2B, MemoryType.AtariMemory, "HMCLR", "Clear horizontal motion registers");
			LabelManager.SetLabel(0x2C, MemoryType.AtariMemory, "CXCLR", "Clear collision latches");

			LabelManager.SetLabel(0x30, MemoryType.AtariMemory, "CXM0P", "Read collision: M0-P1 (bit 7), M0-P0 (bit 6)");
			LabelManager.SetLabel(0x31, MemoryType.AtariMemory, "CXM1P", "Read collision: M1-P0 (bit 7), M1-P1 (bit 6)");
			LabelManager.SetLabel(0x32, MemoryType.AtariMemory, "CXP0FB", "Read collision: P0-PF (bit 7), P0-BL (bit 6)");
			LabelManager.SetLabel(0x33, MemoryType.AtariMemory, "CXP1FB", "Read collision: P1-PF (bit 7), P1-BL (bit 6)");
			LabelManager.SetLabel(0x34, MemoryType.AtariMemory, "CXM0FB", "Read collision: M0-PF (bit 7), M0-BL (bit 6)");
			LabelManager.SetLabel(0x35, MemoryType.AtariMemory, "CXM1FB", "Read collision: M1-PF (bit 7), M1-BL (bit 6)");
			LabelManager.SetLabel(0x36, MemoryType.AtariMemory, "CXBLPF", "Read collision: BL-PF (bit 7)");
			LabelManager.SetLabel(0x37, MemoryType.AtariMemory, "CXPPMM", "Read collision: P0-P1 (bit 7), M0-M1 (bit 6)");
			LabelManager.SetLabel(0x38, MemoryType.AtariMemory, "INPT0", "Read pot port (paddle 0)");
			LabelManager.SetLabel(0x39, MemoryType.AtariMemory, "INPT1", "Read pot port (paddle 1)");
			LabelManager.SetLabel(0x3A, MemoryType.AtariMemory, "INPT2", "Read pot port (paddle 2)");
			LabelManager.SetLabel(0x3B, MemoryType.AtariMemory, "INPT3", "Read pot port (paddle 3)");
			LabelManager.SetLabel(0x3C, MemoryType.AtariMemory, "INPT4", "Read input (trigger 0)");
			LabelManager.SetLabel(0x3D, MemoryType.AtariMemory, "INPT5", "Read input (trigger 1)");

			SetAtariRiotLabels();
		}

		private static void SetAtari7800DefaultLabels()
		{
			//TIA registers: sound and buttons
			LabelManager.SetLabel(0x01, MemoryType.AtariMemory, "INPTCTRL", "Input port control (selects the 2600 or 7800 mode)");
			LabelManager.SetLabel(0x08, MemoryType.AtariMemory, "INPT0", "Left player: right button (bit 7)");
			LabelManager.SetLabel(0x09, MemoryType.AtariMemory, "INPT1", "Left player: left button (bit 7)");
			LabelManager.SetLabel(0x0A, MemoryType.AtariMemory, "INPT2", "Right player: right button (bit 7)");
			LabelManager.SetLabel(0x0B, MemoryType.AtariMemory, "INPT3", "Right player: left button (bit 7)");
			LabelManager.SetLabel(0x0C, MemoryType.AtariMemory, "INPT4", "Left player: fire button of a 2600 joystick (bit 7, 0 = pressed)");
			LabelManager.SetLabel(0x0D, MemoryType.AtariMemory, "INPT5", "Right player: fire button of a 2600 joystick (bit 7, 0 = pressed)");
			LabelManager.SetLabel(0x15, MemoryType.AtariMemory, "AUDC0", "Audio control 0");
			LabelManager.SetLabel(0x16, MemoryType.AtariMemory, "AUDC1", "Audio control 1");
			LabelManager.SetLabel(0x17, MemoryType.AtariMemory, "AUDF0", "Audio frequency 0");
			LabelManager.SetLabel(0x18, MemoryType.AtariMemory, "AUDF1", "Audio frequency 1");
			LabelManager.SetLabel(0x19, MemoryType.AtariMemory, "AUDV0", "Audio volume 0");
			LabelManager.SetLabel(0x1A, MemoryType.AtariMemory, "AUDV1", "Audio volume 1");

			//MARIA registers
			LabelManager.SetLabel(0x20, MemoryType.AtariMemory, "BACKGRND", "Background color");
			for(uint i = 0; i < 8; i++) {
				for(uint j = 1; j < 4; j++) {
					LabelManager.SetLabel(0x20 + i * 4 + j, MemoryType.AtariMemory, $"P{i}C{j}", $"Palette {i} - color {j}");
				}
			}
			LabelManager.SetLabel(0x24, MemoryType.AtariMemory, "WSYNC", "Wait for the end of the line");
			LabelManager.SetLabel(0x28, MemoryType.AtariMemory, "MSTAT", "Status: vertical blank (bit 7)");
			LabelManager.SetLabel(0x2C, MemoryType.AtariMemory, "DPPH", "Address of the display list list (high byte)");
			LabelManager.SetLabel(0x30, MemoryType.AtariMemory, "DPPL", "Address of the display list list (low byte)");
			LabelManager.SetLabel(0x34, MemoryType.AtariMemory, "CHBASE", "Character base address (high byte)");
			LabelManager.SetLabel(0x38, MemoryType.AtariMemory, "OFFSET", "Unused: should be 0");
			LabelManager.SetLabel(0x3C, MemoryType.AtariMemory, "CTRL", "Control");

			SetAtariRiotLabels();
		}

		//Register names from Epyx's documentation of the console
		private static void SetLynxDefaultLabels()
		{
			//Suzy: sprites
			LabelManager.SetLabel(0xFC00, MemoryType.LynxMemory, "TMPADRL", "Temporary address (low byte)");
			LabelManager.SetLabel(0xFC01, MemoryType.LynxMemory, "TMPADRH", "Temporary address (high byte)");
			LabelManager.SetLabel(0xFC02, MemoryType.LynxMemory, "TILTACUML", "Tilt accumulator (low byte)");
			LabelManager.SetLabel(0xFC03, MemoryType.LynxMemory, "TILTACUMH", "Tilt accumulator (high byte)");
			LabelManager.SetLabel(0xFC04, MemoryType.LynxMemory, "HOFFL", "Left edge of the screen (low byte)");
			LabelManager.SetLabel(0xFC05, MemoryType.LynxMemory, "HOFFH", "Left edge of the screen (high byte)");
			LabelManager.SetLabel(0xFC06, MemoryType.LynxMemory, "VOFFL", "Top edge of the screen (low byte)");
			LabelManager.SetLabel(0xFC07, MemoryType.LynxMemory, "VOFFH", "Top edge of the screen (high byte)");
			LabelManager.SetLabel(0xFC08, MemoryType.LynxMemory, "VIDBASL", "Address of the picture to draw (low byte)");
			LabelManager.SetLabel(0xFC09, MemoryType.LynxMemory, "VIDBASH", "Address of the picture to draw (high byte)");
			LabelManager.SetLabel(0xFC0A, MemoryType.LynxMemory, "COLLBASL", "Address of the collision buffer (low byte)");
			LabelManager.SetLabel(0xFC0B, MemoryType.LynxMemory, "COLLBASH", "Address of the collision buffer (high byte)");
			LabelManager.SetLabel(0xFC0C, MemoryType.LynxMemory, "VIDADRL", "Current address in the picture (low byte)");
			LabelManager.SetLabel(0xFC0D, MemoryType.LynxMemory, "VIDADRH", "Current address in the picture (high byte)");
			LabelManager.SetLabel(0xFC0E, MemoryType.LynxMemory, "COLLADRL", "Current address in the collision buffer (low byte)");
			LabelManager.SetLabel(0xFC0F, MemoryType.LynxMemory, "COLLADRH", "Current address in the collision buffer (high byte)");
			LabelManager.SetLabel(0xFC10, MemoryType.LynxMemory, "SCBNEXTL", "Address of the next sprite control block (low byte)");
			LabelManager.SetLabel(0xFC11, MemoryType.LynxMemory, "SCBNEXTH", "Address of the next sprite control block (high byte)");
			LabelManager.SetLabel(0xFC12, MemoryType.LynxMemory, "SPRDLINEL", "Address of the sprite data (low byte)");
			LabelManager.SetLabel(0xFC13, MemoryType.LynxMemory, "SPRDLINEH", "Address of the sprite data (high byte)");
			LabelManager.SetLabel(0xFC14, MemoryType.LynxMemory, "HPOSSTRTL", "Horizontal position (low byte)");
			LabelManager.SetLabel(0xFC15, MemoryType.LynxMemory, "HPOSSTRTH", "Horizontal position (high byte)");
			LabelManager.SetLabel(0xFC16, MemoryType.LynxMemory, "VPOSSTRTL", "Vertical position (low byte)");
			LabelManager.SetLabel(0xFC17, MemoryType.LynxMemory, "VPOSSTRTH", "Vertical position (high byte)");
			LabelManager.SetLabel(0xFC18, MemoryType.LynxMemory, "SPRHSIZL", "Horizontal size (low byte)");
			LabelManager.SetLabel(0xFC19, MemoryType.LynxMemory, "SPRHSIZH", "Horizontal size (high byte)");
			LabelManager.SetLabel(0xFC1A, MemoryType.LynxMemory, "SPRVSIZL", "Vertical size (low byte)");
			LabelManager.SetLabel(0xFC1B, MemoryType.LynxMemory, "SPRVSIZH", "Vertical size (high byte)");
			LabelManager.SetLabel(0xFC1C, MemoryType.LynxMemory, "STRETCHL", "Horizontal size increment (low byte)");
			LabelManager.SetLabel(0xFC1D, MemoryType.LynxMemory, "STRETCHH", "Horizontal size increment (high byte)");
			LabelManager.SetLabel(0xFC1E, MemoryType.LynxMemory, "TILTL", "Horizontal position increment (low byte)");
			LabelManager.SetLabel(0xFC1F, MemoryType.LynxMemory, "TILTH", "Horizontal position increment (high byte)");
			LabelManager.SetLabel(0xFC20, MemoryType.LynxMemory, "SPRDOFFL", "Offset of the next line of data (low byte)");
			LabelManager.SetLabel(0xFC21, MemoryType.LynxMemory, "SPRDOFFH", "Offset of the next line of data (high byte)");
			LabelManager.SetLabel(0xFC22, MemoryType.LynxMemory, "SPRVPOSL", "Current vertical position (low byte)");
			LabelManager.SetLabel(0xFC23, MemoryType.LynxMemory, "SPRVPOSH", "Current vertical position (high byte)");
			LabelManager.SetLabel(0xFC24, MemoryType.LynxMemory, "COLLOFFL", "Offset of the collision result (low byte)");
			LabelManager.SetLabel(0xFC25, MemoryType.LynxMemory, "COLLOFFH", "Offset of the collision result (high byte)");
			LabelManager.SetLabel(0xFC26, MemoryType.LynxMemory, "VSIZACUML", "Vertical size accumulator (low byte)");
			LabelManager.SetLabel(0xFC27, MemoryType.LynxMemory, "VSIZACUMH", "Vertical size accumulator (high byte)");
			LabelManager.SetLabel(0xFC28, MemoryType.LynxMemory, "HSIZOFFL", "Horizontal size offset (low byte)");
			LabelManager.SetLabel(0xFC29, MemoryType.LynxMemory, "HSIZOFFH", "Horizontal size offset (high byte)");
			LabelManager.SetLabel(0xFC2A, MemoryType.LynxMemory, "VSIZOFFL", "Vertical size offset (low byte)");
			LabelManager.SetLabel(0xFC2B, MemoryType.LynxMemory, "VSIZOFFH", "Vertical size offset (high byte)");
			LabelManager.SetLabel(0xFC2C, MemoryType.LynxMemory, "SCBADRL", "Address of the current sprite control block (low byte)");
			LabelManager.SetLabel(0xFC2D, MemoryType.LynxMemory, "SCBADRH", "Address of the current sprite control block (high byte)");
			LabelManager.SetLabel(0xFC2E, MemoryType.LynxMemory, "PROCADRL", "Current address in the sprite data (low byte)");
			LabelManager.SetLabel(0xFC2F, MemoryType.LynxMemory, "PROCADRH", "Current address in the sprite data (high byte)");

			//Suzy: math
			LabelManager.SetLabel(0xFC52, MemoryType.LynxMemory, "MATHD", "CD, low byte");
			LabelManager.SetLabel(0xFC53, MemoryType.LynxMemory, "MATHC", "CD, high byte");
			LabelManager.SetLabel(0xFC54, MemoryType.LynxMemory, "MATHB", "AB, low byte");
			LabelManager.SetLabel(0xFC55, MemoryType.LynxMemory, "MATHA", "AB, high byte: starts AB * CD = EFGH");
			LabelManager.SetLabel(0xFC56, MemoryType.LynxMemory, "MATHP", "NP, low byte");
			LabelManager.SetLabel(0xFC57, MemoryType.LynxMemory, "MATHN", "NP, high byte");
			LabelManager.SetLabel(0xFC60, MemoryType.LynxMemory, "MATHH", "EFGH, byte 0");
			LabelManager.SetLabel(0xFC61, MemoryType.LynxMemory, "MATHG", "EFGH, byte 1");
			LabelManager.SetLabel(0xFC62, MemoryType.LynxMemory, "MATHF", "EFGH, byte 2");
			LabelManager.SetLabel(0xFC63, MemoryType.LynxMemory, "MATHE", "EFGH, byte 3: starts EFGH / NP = ABCD");
			LabelManager.SetLabel(0xFC6C, MemoryType.LynxMemory, "MATHM", "JKLM, byte 0");
			LabelManager.SetLabel(0xFC6D, MemoryType.LynxMemory, "MATHL", "JKLM, byte 1");
			LabelManager.SetLabel(0xFC6E, MemoryType.LynxMemory, "MATHK", "JKLM, byte 2");
			LabelManager.SetLabel(0xFC6F, MemoryType.LynxMemory, "MATHJ", "JKLM, byte 3");

			//Suzy: control, buttons and cartridge
			LabelManager.SetLabel(0xFC80, MemoryType.LynxMemory, "SPRCTL0", "Sprite control 0");
			LabelManager.SetLabel(0xFC81, MemoryType.LynxMemory, "SPRCTL1", "Sprite control 1");
			LabelManager.SetLabel(0xFC82, MemoryType.LynxMemory, "SPRCOLL", "Sprite collision number");
			LabelManager.SetLabel(0xFC83, MemoryType.LynxMemory, "SPRINIT", "Sprite initialization");
			LabelManager.SetLabel(0xFC88, MemoryType.LynxMemory, "SUZYHREV", "Suzy hardware revision");
			LabelManager.SetLabel(0xFC89, MemoryType.LynxMemory, "SUZYSREV", "Suzy software revision");
			LabelManager.SetLabel(0xFC90, MemoryType.LynxMemory, "SUZYBUSEN", "Suzy bus enable");
			LabelManager.SetLabel(0xFC91, MemoryType.LynxMemory, "SPRGO", "Start of the sprites");
			LabelManager.SetLabel(0xFC92, MemoryType.LynxMemory, "SPRSYS", "System control and status");
			LabelManager.SetLabel(0xFCB0, MemoryType.LynxMemory, "JOYSTICK", "Directions and buttons");
			LabelManager.SetLabel(0xFCB1, MemoryType.LynxMemory, "SWITCHES", "Pause button");
			LabelManager.SetLabel(0xFCB2, MemoryType.LynxMemory, "RCART0", "Cartridge data (bank 0)");
			LabelManager.SetLabel(0xFCB3, MemoryType.LynxMemory, "RCART1", "Cartridge data (bank 1)");
			LabelManager.SetLabel(0xFCC0, MemoryType.LynxMemory, "LEDS", "LEDs");
			LabelManager.SetLabel(0xFCC2, MemoryType.LynxMemory, "PPORTSTAT", "Parallel port status");
			LabelManager.SetLabel(0xFCC3, MemoryType.LynxMemory, "PPORTDATA", "Parallel port data");
			LabelManager.SetLabel(0xFCC4, MemoryType.LynxMemory, "HOWIE", "Howie");

			//Mikey: timers
			LabelManager.SetLabel(0xFD00, MemoryType.LynxMemory, "TIM0BKUP", "Timer 0 (line): backup value");
			LabelManager.SetLabel(0xFD01, MemoryType.LynxMemory, "TIM0CTLA", "Timer 0 (line): control");
			LabelManager.SetLabel(0xFD02, MemoryType.LynxMemory, "TIM0CNT", "Timer 0 (line): counter");
			LabelManager.SetLabel(0xFD03, MemoryType.LynxMemory, "TIM0CTLB", "Timer 0 (line): status");
			LabelManager.SetLabel(0xFD04, MemoryType.LynxMemory, "TIM1BKUP", "Timer 1: backup value");
			LabelManager.SetLabel(0xFD05, MemoryType.LynxMemory, "TIM1CTLA", "Timer 1: control");
			LabelManager.SetLabel(0xFD06, MemoryType.LynxMemory, "TIM1CNT", "Timer 1: counter");
			LabelManager.SetLabel(0xFD07, MemoryType.LynxMemory, "TIM1CTLB", "Timer 1: status");
			LabelManager.SetLabel(0xFD08, MemoryType.LynxMemory, "TIM2BKUP", "Timer 2 (frame): backup value");
			LabelManager.SetLabel(0xFD09, MemoryType.LynxMemory, "TIM2CTLA", "Timer 2 (frame): control");
			LabelManager.SetLabel(0xFD0A, MemoryType.LynxMemory, "TIM2CNT", "Timer 2 (frame): counter");
			LabelManager.SetLabel(0xFD0B, MemoryType.LynxMemory, "TIM2CTLB", "Timer 2 (frame): status");
			LabelManager.SetLabel(0xFD0C, MemoryType.LynxMemory, "TIM3BKUP", "Timer 3: backup value");
			LabelManager.SetLabel(0xFD0D, MemoryType.LynxMemory, "TIM3CTLA", "Timer 3: control");
			LabelManager.SetLabel(0xFD0E, MemoryType.LynxMemory, "TIM3CNT", "Timer 3: counter");
			LabelManager.SetLabel(0xFD0F, MemoryType.LynxMemory, "TIM3CTLB", "Timer 3: status");
			LabelManager.SetLabel(0xFD10, MemoryType.LynxMemory, "TIM4BKUP", "Timer 4 (serial port): backup value");
			LabelManager.SetLabel(0xFD11, MemoryType.LynxMemory, "TIM4CTLA", "Timer 4 (serial port): control");
			LabelManager.SetLabel(0xFD12, MemoryType.LynxMemory, "TIM4CNT", "Timer 4 (serial port): counter");
			LabelManager.SetLabel(0xFD13, MemoryType.LynxMemory, "TIM4CTLB", "Timer 4 (serial port): status");
			LabelManager.SetLabel(0xFD14, MemoryType.LynxMemory, "TIM5BKUP", "Timer 5: backup value");
			LabelManager.SetLabel(0xFD15, MemoryType.LynxMemory, "TIM5CTLA", "Timer 5: control");
			LabelManager.SetLabel(0xFD16, MemoryType.LynxMemory, "TIM5CNT", "Timer 5: counter");
			LabelManager.SetLabel(0xFD17, MemoryType.LynxMemory, "TIM5CTLB", "Timer 5: status");
			LabelManager.SetLabel(0xFD18, MemoryType.LynxMemory, "TIM6BKUP", "Timer 6: backup value");
			LabelManager.SetLabel(0xFD19, MemoryType.LynxMemory, "TIM6CTLA", "Timer 6: control");
			LabelManager.SetLabel(0xFD1A, MemoryType.LynxMemory, "TIM6CNT", "Timer 6: counter");
			LabelManager.SetLabel(0xFD1B, MemoryType.LynxMemory, "TIM6CTLB", "Timer 6: status");
			LabelManager.SetLabel(0xFD1C, MemoryType.LynxMemory, "TIM7BKUP", "Timer 7: backup value");
			LabelManager.SetLabel(0xFD1D, MemoryType.LynxMemory, "TIM7CTLA", "Timer 7: control");
			LabelManager.SetLabel(0xFD1E, MemoryType.LynxMemory, "TIM7CNT", "Timer 7: counter");
			LabelManager.SetLabel(0xFD1F, MemoryType.LynxMemory, "TIM7CTLB", "Timer 7: status");

			//Mikey: sound
			LabelManager.SetLabel(0xFD20, MemoryType.LynxMemory, "AUD0VOL", "Channel 1: volume");
			LabelManager.SetLabel(0xFD21, MemoryType.LynxMemory, "AUD0SHFTFB", "Channel 1: feedback");
			LabelManager.SetLabel(0xFD22, MemoryType.LynxMemory, "AUD0OUTVAL", "Channel 1: output");
			LabelManager.SetLabel(0xFD23, MemoryType.LynxMemory, "AUD0L8SHFT", "Channel 1: shift register, low byte");
			LabelManager.SetLabel(0xFD24, MemoryType.LynxMemory, "AUD0TBACK", "Channel 1: backup value");
			LabelManager.SetLabel(0xFD25, MemoryType.LynxMemory, "AUD0CTL", "Channel 1: control");
			LabelManager.SetLabel(0xFD26, MemoryType.LynxMemory, "AUD0COUNT", "Channel 1: counter");
			LabelManager.SetLabel(0xFD27, MemoryType.LynxMemory, "AUD0MISC", "Channel 1: shift register, high bits, and status");
			LabelManager.SetLabel(0xFD28, MemoryType.LynxMemory, "AUD1VOL", "Channel 2: volume");
			LabelManager.SetLabel(0xFD29, MemoryType.LynxMemory, "AUD1SHFTFB", "Channel 2: feedback");
			LabelManager.SetLabel(0xFD2A, MemoryType.LynxMemory, "AUD1OUTVAL", "Channel 2: output");
			LabelManager.SetLabel(0xFD2B, MemoryType.LynxMemory, "AUD1L8SHFT", "Channel 2: shift register, low byte");
			LabelManager.SetLabel(0xFD2C, MemoryType.LynxMemory, "AUD1TBACK", "Channel 2: backup value");
			LabelManager.SetLabel(0xFD2D, MemoryType.LynxMemory, "AUD1CTL", "Channel 2: control");
			LabelManager.SetLabel(0xFD2E, MemoryType.LynxMemory, "AUD1COUNT", "Channel 2: counter");
			LabelManager.SetLabel(0xFD2F, MemoryType.LynxMemory, "AUD1MISC", "Channel 2: shift register, high bits, and status");
			LabelManager.SetLabel(0xFD30, MemoryType.LynxMemory, "AUD2VOL", "Channel 3: volume");
			LabelManager.SetLabel(0xFD31, MemoryType.LynxMemory, "AUD2SHFTFB", "Channel 3: feedback");
			LabelManager.SetLabel(0xFD32, MemoryType.LynxMemory, "AUD2OUTVAL", "Channel 3: output");
			LabelManager.SetLabel(0xFD33, MemoryType.LynxMemory, "AUD2L8SHFT", "Channel 3: shift register, low byte");
			LabelManager.SetLabel(0xFD34, MemoryType.LynxMemory, "AUD2TBACK", "Channel 3: backup value");
			LabelManager.SetLabel(0xFD35, MemoryType.LynxMemory, "AUD2CTL", "Channel 3: control");
			LabelManager.SetLabel(0xFD36, MemoryType.LynxMemory, "AUD2COUNT", "Channel 3: counter");
			LabelManager.SetLabel(0xFD37, MemoryType.LynxMemory, "AUD2MISC", "Channel 3: shift register, high bits, and status");
			LabelManager.SetLabel(0xFD38, MemoryType.LynxMemory, "AUD3VOL", "Channel 4: volume");
			LabelManager.SetLabel(0xFD39, MemoryType.LynxMemory, "AUD3SHFTFB", "Channel 4: feedback");
			LabelManager.SetLabel(0xFD3A, MemoryType.LynxMemory, "AUD3OUTVAL", "Channel 4: output");
			LabelManager.SetLabel(0xFD3B, MemoryType.LynxMemory, "AUD3L8SHFT", "Channel 4: shift register, low byte");
			LabelManager.SetLabel(0xFD3C, MemoryType.LynxMemory, "AUD3TBACK", "Channel 4: backup value");
			LabelManager.SetLabel(0xFD3D, MemoryType.LynxMemory, "AUD3CTL", "Channel 4: control");
			LabelManager.SetLabel(0xFD3E, MemoryType.LynxMemory, "AUD3COUNT", "Channel 4: counter");
			LabelManager.SetLabel(0xFD3F, MemoryType.LynxMemory, "AUD3MISC", "Channel 4: shift register, high bits, and status");
			LabelManager.SetLabel(0xFD40, MemoryType.LynxMemory, "ATTEN_A", "Channel 1: left and right volume");
			LabelManager.SetLabel(0xFD41, MemoryType.LynxMemory, "ATTEN_B", "Channel 2: left and right volume");
			LabelManager.SetLabel(0xFD42, MemoryType.LynxMemory, "ATTEN_C", "Channel 3: left and right volume");
			LabelManager.SetLabel(0xFD43, MemoryType.LynxMemory, "ATTEN_D", "Channel 4: left and right volume");
			LabelManager.SetLabel(0xFD44, MemoryType.LynxMemory, "MPAN", "Enables ATTEN_A-D");
			LabelManager.SetLabel(0xFD50, MemoryType.LynxMemory, "MSTEREO", "Disables channels on the left or on the right");

			//Mikey: system
			LabelManager.SetLabel(0xFD80, MemoryType.LynxMemory, "INTRST", "Interrupt reset");
			LabelManager.SetLabel(0xFD81, MemoryType.LynxMemory, "INTSET", "Interrupt set, requested interrupts");
			LabelManager.SetLabel(0xFD84, MemoryType.LynxMemory, "MAGRDY0", "Magnetic tape channel 0");
			LabelManager.SetLabel(0xFD85, MemoryType.LynxMemory, "MAGRDY1", "Magnetic tape channel 1");
			LabelManager.SetLabel(0xFD86, MemoryType.LynxMemory, "AUDIN", "Audio input");
			LabelManager.SetLabel(0xFD87, MemoryType.LynxMemory, "SYSCTL1", "Power and cartridge address strobe");
			LabelManager.SetLabel(0xFD88, MemoryType.LynxMemory, "MIKEYHREV", "Mikey hardware revision");
			LabelManager.SetLabel(0xFD89, MemoryType.LynxMemory, "MIKEYSREV", "Mikey software revision");
			LabelManager.SetLabel(0xFD8A, MemoryType.LynxMemory, "IODIR", "Parallel port direction");
			LabelManager.SetLabel(0xFD8B, MemoryType.LynxMemory, "IODAT", "Parallel port data");
			LabelManager.SetLabel(0xFD8C, MemoryType.LynxMemory, "SERCTL", "Serial port control and status");
			LabelManager.SetLabel(0xFD8D, MemoryType.LynxMemory, "SERDAT", "Serial port data");
			LabelManager.SetLabel(0xFD90, MemoryType.LynxMemory, "SDONEACK", "Suzy done acknowledge");
			LabelManager.SetLabel(0xFD91, MemoryType.LynxMemory, "CPUSLEEP", "Puts the CPU to sleep while Suzy draws");
			LabelManager.SetLabel(0xFD92, MemoryType.LynxMemory, "DISPCTL", "Display control");
			LabelManager.SetLabel(0xFD93, MemoryType.LynxMemory, "PBKUP", "Magic P count");
			LabelManager.SetLabel(0xFD94, MemoryType.LynxMemory, "DISPADRL", "Address of the displayed picture (low byte)");
			LabelManager.SetLabel(0xFD95, MemoryType.LynxMemory, "DISPADRH", "Address of the displayed picture (high byte)");
			LabelManager.SetLabel(0xFD9C, MemoryType.LynxMemory, "MTEST0", "Test bits");
			LabelManager.SetLabel(0xFD9D, MemoryType.LynxMemory, "MTEST1", "Test bits");
			LabelManager.SetLabel(0xFD9E, MemoryType.LynxMemory, "MTEST2", "Test bits");

			for(uint i = 0; i < 16; i++) {
				LabelManager.SetLabel(0xFDA0 + i, MemoryType.LynxMemory, $"GREEN{i:X}", $"Color {i:X}: green");
				LabelManager.SetLabel(0xFDB0 + i, MemoryType.LynxMemory, $"BLUERED{i:X}", $"Color {i:X}: blue and red");
			}

			LabelManager.SetLabel(0xFFF9, MemoryType.LynxMemory, "MAPCTL", "Memory map control");
		}

		private static void SetAtariRiotLabels()
		{
			LabelManager.SetLabel(0x280, MemoryType.AtariMemory, "SWCHA", "Port A (controllers)");
			LabelManager.SetLabel(0x281, MemoryType.AtariMemory, "SWACNT", "Port A data direction");
			LabelManager.SetLabel(0x282, MemoryType.AtariMemory, "SWCHB", "Port B (console switches)");
			LabelManager.SetLabel(0x283, MemoryType.AtariMemory, "SWBCNT", "Port B data direction");
			LabelManager.SetLabel(0x284, MemoryType.AtariMemory, "INTIM", "Timer output");
			LabelManager.SetLabel(0x285, MemoryType.AtariMemory, "TIMINT", "Interrupt flags");
			LabelManager.SetLabel(0x294, MemoryType.AtariMemory, "TIM1T", "Set 1 clock interval");
			LabelManager.SetLabel(0x295, MemoryType.AtariMemory, "TIM8T", "Set 8 clock interval");
			LabelManager.SetLabel(0x296, MemoryType.AtariMemory, "TIM64T", "Set 64 clock interval");
			LabelManager.SetLabel(0x297, MemoryType.AtariMemory, "T1024T", "Set 1024 clock interval");
		}
	}
}
