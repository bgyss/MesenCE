using Mesen.Debugger.ViewModels;
using Mesen.Interop;
using System.Collections.Generic;
using static Mesen.Debugger.ViewModels.RegEntry;

namespace Mesen.Debugger.RegisterViewer;

//Register names from Epyx's documentation of the console
public class LynxRegisterViewer
{
	private static readonly string[] Clocks = { "1 MHz", "500 KHz", "250 KHz", "125 KHz", "62.5 KHz", "31.25 KHz", "15.6 KHz", "Linked" };

	public static List<RegisterViewerTab> GetTabs(ref LynxState state)
	{
		return new List<RegisterViewerTab>() {
			GetSuzyTab(ref state),
			GetMikeyTab(ref state),
			GetTimerTab(ref state),
			GetAudioTab(ref state),
			GetCartTab(ref state),
		};
	}

	private static RegisterViewerTab GetSuzyTab(ref LynxState state)
	{
		LynxSuzyState suzy = state.Suzy;

		string spriteType = (suzy.SprCtl0 & 0x07) switch {
			0 => "Background, shadow",
			1 => "Background, no collision",
			2 => "Boundary, shadow",
			3 => "Boundary",
			4 => "Normal",
			5 => "No collision",
			6 => "XOR, shadow",
			_ => "Shadow",
		};

		List<RegEntry> entries = new List<RegEntry>() {
			new RegEntry("$FC91", "Sprites"),
			new RegEntry("$FC90.0", "Bus enabled", (suzy.SuzyBusEn & 0x01) != 0),
			new RegEntry("$FC91.0", "Start", (suzy.SprGo & 0x01) != 0),
			new RegEntry("$FC91.2", "Everon detector", (suzy.SprGo & 0x04) != 0),
			new RegEntry("$FC92.0", "Sprites are being drawn", suzy.SpritesBusy),
			new RegEntry("$FC92.1", "Stop at the end of the sprite", suzy.StopSprites),
			new RegEntry("$FC92.2", "Unsafe access", suzy.UnsafeAccess),
			new RegEntry("$FC92.3", "Left-handed", suzy.LeftHand),
			new RegEntry("$FC92.4", "Vertical stretch", suzy.VStretch),
			new RegEntry("$FC92.5", "No collisions (write only)", suzy.DontCollide),

			new RegEntry("", "Current sprite"),
			new RegEntry("$FC80.0-2", "Type", spriteType, suzy.SprCtl0 & 0x07),
			new RegEntry("$FC80.4", "Vertical flip", (suzy.SprCtl0 & 0x10) != 0),
			new RegEntry("$FC80.5", "Horizontal flip", (suzy.SprCtl0 & 0x20) != 0),
			new RegEntry("$FC80.6-7", "Bits per pixel", ((suzy.SprCtl0 >> 6) & 0x03) + 1),
			new RegEntry("$FC81.0", "Draw to the left", (suzy.SprCtl1 & 0x01) != 0),
			new RegEntry("$FC81.1", "Draw to the top", (suzy.SprCtl1 & 0x02) != 0),
			new RegEntry("$FC81.2", "Skip this sprite", (suzy.SprCtl1 & 0x04) != 0),
			new RegEntry("$FC81.3", "Reuse the palette", (suzy.SprCtl1 & 0x08) != 0),
			new RegEntry("$FC81.4-5", "Size values to load", (suzy.SprCtl1 >> 4) & 0x03),
			new RegEntry("$FC81.7", "Uncompressed data", (suzy.SprCtl1 & 0x80) != 0),
			new RegEntry("$FC82.0-3", "Collision number", suzy.SprColl & 0x0F),
			new RegEntry("$FC82.5", "Don't collide", (suzy.SprColl & 0x20) != 0),
			new RegEntry("$FC83", "SPRINIT", suzy.SprInit),

			new RegEntry("", "Addresses"),
			new RegEntry("$FC00", "TMPADR (temporary address)", suzy.TmpAdr, Format.X16),
			new RegEntry("$FC08", "VIDBAS (picture)", suzy.VidBas, Format.X16),
			new RegEntry("$FC0A", "COLLBAS (collision buffer)", suzy.CollBas, Format.X16),
			new RegEntry("$FC0C", "VIDADR (current line of the picture)", suzy.VidAdr, Format.X16),
			new RegEntry("$FC0E", "COLLADR (current line of the collision buffer)", suzy.CollAdr, Format.X16),
			new RegEntry("$FC10", "SCBNEXT (next sprite)", suzy.ScbNext, Format.X16),
			new RegEntry("$FC2C", "SCBADR (current sprite)", suzy.ScbAdr, Format.X16),
			new RegEntry("$FC12", "SPRDLINE (sprite data)", suzy.SprDLine, Format.X16),
			new RegEntry("$FC2E", "PROCADR (current sprite data)", suzy.ProcAdr, Format.X16),
			new RegEntry("$FC20", "SPRDOFF (offset of the next line)", suzy.SprDOff, Format.X16),
			new RegEntry("$FC24", "COLLOFF (offset of the collision result)", suzy.CollOff, Format.X16),

			new RegEntry("", "Position and size"),
			new RegEntry("$FC04", "HOFF (left edge of the screen)", suzy.HOff, Format.X16),
			new RegEntry("$FC06", "VOFF (top edge of the screen)", suzy.VOff, Format.X16),
			new RegEntry("$FC14", "HPOSSTRT (horizontal position)", suzy.HPosStrt, Format.X16),
			new RegEntry("$FC16", "VPOSSTRT (vertical position)", suzy.VPosStrt, Format.X16),
			new RegEntry("$FC22", "SPRVPOS (current vertical position)", suzy.SprVPos, Format.X16),
			new RegEntry("$FC18", "SPRHSIZ (horizontal size)", suzy.SprHSiz, Format.X16),
			new RegEntry("$FC1A", "SPRVSIZ (vertical size)", suzy.SprVSiz, Format.X16),
			new RegEntry("$FC1C", "STRETCH", suzy.Stretch, Format.X16),
			new RegEntry("$FC1E", "TILT", suzy.Tilt, Format.X16),
			new RegEntry("$FC02", "TILTACUM", suzy.TiltAcum, Format.X16),
			new RegEntry("$FC26", "VSIZACUM", suzy.VSizAcum, Format.X16),
			new RegEntry("$FC28", "HSIZOFF", suzy.HSizOff, Format.X16),
			new RegEntry("$FC2A", "VSIZOFF", suzy.VSizOff, Format.X16),

			new RegEntry("", "Colors of the sprite"),
		};
		for(int i = 0; i < 16; i++) {
			entries.Add(new RegEntry("", $"Pen {i:X}", suzy.PenMap[i]));
		}

		//The mathematics use the same registers as the sprites
		entries.AddRange(new List<RegEntry>() {
			new RegEntry("$FC92", "Math"),
			new RegEntry("$FC92.7", "Busy", suzy.MathBusy),
			new RegEntry("$FC92.6", "Overflow", suzy.MathWarning),
			new RegEntry("$FC92.5", "Last carry", suzy.LastCarry),
			new RegEntry("$FC92.7", "Signed (write only)", suzy.SignedMath),
			new RegEntry("$FC92.6", "Accumulate (write only)", suzy.Accumulate),
			new RegEntry("$FC54", "MATHB/A (AB)", suzy.HPosStrt, Format.X16),
			new RegEntry("$FC52", "MATHD/C (CD)", suzy.SprDLine, Format.X16),
			new RegEntry("$FC60", "MATHH/G (GH)", suzy.SprDOff, Format.X16),
			new RegEntry("$FC62", "MATHF/E (EF)", suzy.SprVPos, Format.X16),
			new RegEntry("$FC56", "MATHP/N (NP)", suzy.VPosStrt, Format.X16),
			new RegEntry("$FC6C", "MATHM/L (LM)", suzy.ScbAdr, Format.X16),
			new RegEntry("$FC6E", "MATHK/J (JK)", suzy.ProcAdr, Format.X16),
		});

		return new RegisterViewerTab("Suzy", entries, CpuType.Lynx, MemoryType.LynxMemory);
	}

	private static RegisterViewerTab GetMikeyTab(ref LynxState state)
	{
		LynxMikeyState mikey = state.Mikey;
		LynxUartState uart = mikey.Uart;
		byte mapCtl = state.MemoryManager.MapCtl;

		List<RegEntry> entries = new List<RegEntry>() {
			new RegEntry("", "State"),
			new RegEntry("", "Pixel (H)", mikey.Cycle),
			new RegEntry("", "Scanline (V)", mikey.Scanline),
			new RegEntry("", "Frame Number", mikey.FrameCount),
			new RegEntry("", "Vertical blank", mikey.InVblank),
			new RegEntry("", "Lines per frame", mikey.LineCount),
			new RegEntry("", "Length of a line (16 MHz clocks)", mikey.LineLength),

			new RegEntry("$FD92", "Display"),
			new RegEntry("$FD92.0", "Enabled", (mikey.DispCtl & 0x01) != 0),
			new RegEntry("$FD92.1", "Upside down", (mikey.DispCtl & 0x02) != 0),
			new RegEntry("$FD92.2", "4 bits per pixel", (mikey.DispCtl & 0x04) != 0),
			new RegEntry("$FD92.3", "Color", (mikey.DispCtl & 0x08) != 0),
			new RegEntry("$FD93", "PBKUP", mikey.PBackup),
			new RegEntry("$FD94", "Picture address", mikey.DispAdr, Format.X16),
			new RegEntry("", "Picture address of this frame", mikey.DisplayAddress, Format.X16),

			new RegEntry("$FD80", "Interrupts"),
		};
		for(int i = 0; i < 8; i++) {
			string name = i == 4 ? "Serial port" : (i == 0 ? "Timer 0 (line)" : (i == 2 ? "Timer 2 (frame)" : $"Timer {i}"));
			entries.Add(new RegEntry($"$FD81.{i}", name + " requested", (mikey.IrqPending & (1 << i)) != 0));
			entries.Add(new RegEntry(i == 4 ? "$FD8C.6-7" : $"$FD{i * 4 + 1:X2}.7", name + " enabled", (mikey.IrqMask & (1 << i)) != 0));
		}

		entries.AddRange(new List<RegEntry>() {
			new RegEntry("$FD87", "System"),
			new RegEntry("$FD87.0", "Cartridge address strobe", (mikey.SysCtl1 & 0x01) != 0),
			new RegEntry("$FD87.1", "Power", (mikey.SysCtl1 & 0x02) != 0),
			new RegEntry("$FD8A", "IODIR (1 = output)", mikey.IoDir),
			new RegEntry("$FD8B", "IODAT", mikey.IoData),

			new RegEntry("$FFF9", "Memory map"),
			new RegEntry("$FFF9.0", "Suzy", (mapCtl & 0x01) == 0),
			new RegEntry("$FFF9.1", "Mikey", (mapCtl & 0x02) == 0),
			new RegEntry("$FFF9.2", "Boot ROM", (mapCtl & 0x04) == 0),
			new RegEntry("$FFF9.3", "Vectors of the boot ROM", (mapCtl & 0x08) == 0),
			new RegEntry("$FFF9.7", "Fast sequential reads", (mapCtl & 0x80) == 0),

			new RegEntry("$FD8C", "Serial port (ComLynx)"),
			new RegEntry("$FD8C.7", "Ready to send", uart.TxReady),
			new RegEntry("$FD8C.6", "Byte received", uart.RxReady),
			new RegEntry("$FD8C.5", "All the bytes were sent", uart.TxEmpty),
			new RegEntry("$FD8C.4", "Parity error", uart.ParityError),
			new RegEntry("$FD8C.3", "Overrun error", uart.OverrunError),
			new RegEntry("$FD8C.2", "Framing error", uart.FramingError),
			new RegEntry("$FD8C.1", "Break received", uart.RxBreak),
			new RegEntry("$FD8C.0", "Parity bit", uart.ParityBit),
			new RegEntry("$FD8C", "Control (write only)", uart.Control),
			new RegEntry("$FD8D", "Received byte", uart.RxData),

			new RegEntry("$FDA0", "Colors (green, blue, red)"),
		});
		for(int i = 0; i < 16; i++) {
			entries.Add(new RegEntry($"$FD{0xA0 + i:X2}/{0xB0 + i:X2}", $"Color {i:X}", mikey.Palette[i], Format.X16));
		}

		return new RegisterViewerTab("Mikey", entries, CpuType.Lynx, MemoryType.LynxMemory);
	}

	private static RegisterViewerTab GetTimerTab(ref LynxState state)
	{
		List<RegEntry> entries = new List<RegEntry>();
		for(int i = 0; i < 8; i++) {
			LynxTimerState timer = state.Mikey.Timers[i];
			string use = i switch { 0 => " (length of a line)", 2 => " (lines per frame)", 4 => " (serial port speed)", _ => "" };
			int addr = 0xFD00 + i * 4;
			entries.AddRange(new List<RegEntry>() {
				new RegEntry("", $"Timer {i}{use}"),
				new RegEntry($"${addr:X4}", "Backup value", timer.Backup),
				new RegEntry($"${addr + 1:X4}.0-2", "Clock", Clocks[timer.ControlA & 0x07], timer.ControlA & 0x07),
				new RegEntry($"${addr + 1:X4}.3", "Enabled", (timer.ControlA & 0x08) != 0),
				new RegEntry($"${addr + 1:X4}.4", "Reload", (timer.ControlA & 0x10) != 0),
				new RegEntry($"${addr + 1:X4}.6", "Reset timer done", (timer.ControlA & 0x40) != 0),
				new RegEntry($"${addr + 1:X4}.7", "Interrupt enabled", (timer.ControlA & 0x80) != 0),
				new RegEntry($"${addr + 2:X4}", "Counter", timer.Counter),
				new RegEntry($"${addr + 3:X4}.0", "Borrow out", (timer.ControlB & 0x01) != 0),
				new RegEntry($"${addr + 3:X4}.1", "Borrow in", (timer.ControlB & 0x02) != 0),
				new RegEntry($"${addr + 3:X4}.2", "Last clock", (timer.ControlB & 0x04) != 0),
				new RegEntry($"${addr + 3:X4}.3", "Timer done", (timer.ControlB & 0x08) != 0),
			});
		}
		return new RegisterViewerTab("Timers", entries, CpuType.Lynx, MemoryType.LynxMemory);
	}

	private static RegisterViewerTab GetAudioTab(ref LynxState state)
	{
		LynxMikeyState mikey = state.Mikey;

		List<RegEntry> entries = new List<RegEntry>();
		for(int i = 0; i < 4; i++) {
			LynxAudioChannelState channel = mikey.Channels[i];
			int addr = 0xFD20 + i * 8;
			entries.AddRange(new List<RegEntry>() {
				new RegEntry("", $"Channel {i + 1}"),
				new RegEntry($"${addr:X4}", "Volume", (sbyte)channel.Volume),
				new RegEntry($"${addr + 1:X4}", "Feedback", channel.Feedback),
				new RegEntry($"${addr + 2:X4}", "Output", (sbyte)channel.Output),
				new RegEntry($"${addr + 3:X4}", "Shift register", channel.Lfsr, Format.X16),
				new RegEntry($"${addr + 4:X4}", "Backup value", channel.Backup),
				new RegEntry($"${addr + 5:X4}.0-2", "Clock", Clocks[channel.Control & 0x07], channel.Control & 0x07),
				new RegEntry($"${addr + 5:X4}.3", "Enabled", (channel.Control & 0x08) != 0),
				new RegEntry($"${addr + 5:X4}.4", "Reload", (channel.Control & 0x10) != 0),
				new RegEntry($"${addr + 5:X4}.5", "Integrate", (channel.Control & 0x20) != 0),
				new RegEntry($"${addr + 6:X4}", "Counter", channel.Counter),
				new RegEntry($"$FD50.{i}", "Muted (right)", (mikey.Stereo & (0x01 << i)) != 0),
				new RegEntry($"$FD50.{i + 4}", "Muted (left)", (mikey.Stereo & (0x10 << i)) != 0),
				new RegEntry($"$FD44.{i}", "Volume control enabled (right)", (mikey.Panning & (0x01 << i)) != 0),
				new RegEntry($"$FD44.{i + 4}", "Volume control enabled (left)", (mikey.Panning & (0x10 << i)) != 0),
				new RegEntry($"$FD{0x40 + i:X2}.0-3", "Volume (right)", mikey.Attenuation[i] & 0x0F),
				new RegEntry($"$FD{0x40 + i:X2}.4-7", "Volume (left)", mikey.Attenuation[i] >> 4),
			});
		}
		return new RegisterViewerTab("Sound", entries, CpuType.Lynx, MemoryType.LynxMemory);
	}

	private static RegisterViewerTab GetCartTab(ref LynxState state)
	{
		LynxCartState cart = state.Cart;
		LynxEepromState eeprom = state.Eeprom;

		List<RegEntry> entries = new List<RegEntry>() {
			new RegEntry("", "Cartridge"),
			new RegEntry("", "Block (upper 8 bits of the address)", cart.Block),
			new RegEntry("", "Counter (lower 11 bits of the address)", cart.Counter, Format.X16),
			new RegEntry("$FCB2", "Block size", cart.BlockSize[0], Format.X16),
			new RegEntry("$FCB3", "Block size", cart.BlockSize[1], Format.X16),
			new RegEntry("$FD87.0", "Strobe", cart.Strobe),
			new RegEntry("$FD8B.1", "Next bit of the block number", cart.AddressData),
			new RegEntry("$FD8B.4", "AUDIN output", cart.AudioOutput),
		};

		if(eeprom.Type != LynxEepromType.None) {
			entries.AddRange(new List<RegEntry>() {
				new RegEntry("", "EEPROM"),
				new RegEntry("", "Type", eeprom.Type.ToString().Substring(6).ToUpperInvariant(), null),
				new RegEntry("", "Selected", eeprom.Selected),
				new RegEntry("", "Clock", eeprom.Clock),
				new RegEntry("", "Writes enabled", eeprom.WriteEnabled),
				new RegEntry("", "Output", eeprom.Output),
				new RegEntry("", "Bits received", eeprom.BitCount),
				new RegEntry("", "Command", eeprom.Command, Format.X16),
				new RegEntry("", "Data", eeprom.ReadData, Format.X16),
			});
		}
		return new RegisterViewerTab("Cart", entries, CpuType.Lynx);
	}
}
