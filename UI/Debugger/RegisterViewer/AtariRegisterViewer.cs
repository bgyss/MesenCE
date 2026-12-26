using Mesen.Debugger.ViewModels;
using Mesen.Interop;
using System;
using System.Collections.Generic;
using System.Text;
using static Mesen.Debugger.ViewModels.RegEntry;

namespace Mesen.Debugger.RegisterViewer;

//Register names and bits from the Stella Programmer's Guide (2600) and the Atari 7800 Software Guide
public class AtariRegisterViewer
{
	public static List<RegisterViewerTab> GetTabs(ref AtariState state)
	{
		if(state.Model == AtariModel.Atari7800) {
			List<RegisterViewerTab> tabs = new List<RegisterViewerTab>() {
				GetMariaTab(ref state),
				new RegisterViewerTab("TIA", GetTiaSoundEntries(ref state), CpuType.Atari, MemoryType.AtariMemory),
				GetRiotTab(ref state),
			};
			if(state.HasPokey) {
				tabs.Add(GetPokeyTab(ref state));
			}
			tabs.Add(GetCartTab(ref state));
			return tabs;
		}

		return new List<RegisterViewerTab>() {
			GetTiaTab(ref state),
			GetRiotTab(ref state),
			GetCartTab(ref state),
		};
	}

	private static string GetMotion(byte value)
	{
		//Positive values move the object to the left
		return ((sbyte)value >> 4).ToString();
	}

	private static string GetPlayerCopies(byte nusiz)
	{
		return (nusiz & 0x07) switch {
			0 => "1 copy",
			1 => "2 copies (close)",
			2 => "2 copies (medium)",
			3 => "3 copies (close)",
			4 => "2 copies (wide)",
			5 => "Double size",
			6 => "3 copies (medium)",
			_ => "Quad size"
		};
	}

	private static RegisterViewerTab GetTiaTab(ref AtariState state)
	{
		AtariTiaState tia = state.Tia;

		List<RegEntry> entries = new List<RegEntry>() {
			new RegEntry("", "State"),
			new RegEntry("", "Color clock (H)", tia.Cycle),
			new RegEntry("", "Scanline (V)", tia.Scanline),
			new RegEntry("", "Frame Number", tia.FrameCount),
			new RegEntry("$00.1", "Vertical sync", tia.Vsync),
			new RegEntry("$01.1", "Vertical blank", tia.Vblank),

			new RegEntry("", "Colors"),
			new RegEntry("$06", "Player 0 / missile 0", tia.ColorP0),
			new RegEntry("$07", "Player 1 / missile 1", tia.ColorP1),
			new RegEntry("$08", "Playfield / ball", tia.ColorPf),
			new RegEntry("$09", "Background", tia.ColorBk),

			new RegEntry("", "Playfield"),
			new RegEntry("$0A.0", "Reflect right half", (tia.Ctrlpf & 0x01) != 0),
			new RegEntry("$0A.1", "Score mode (player colors)", (tia.Ctrlpf & 0x02) != 0),
			new RegEntry("$0A.2", "Playfield in front of players", (tia.Ctrlpf & 0x04) != 0),
			new RegEntry("$0D", "PF0", tia.Pf0),
			new RegEntry("$0E", "PF1", tia.Pf1),
			new RegEntry("$0F", "PF2", tia.Pf2),

			new RegEntry("", "Player 0"),
			new RegEntry("$04.0-2", "Copies / size", GetPlayerCopies(tia.Nusiz0), tia.Nusiz0 & 0x07),
			new RegEntry("$0B.3", "Reflect", tia.Refp0),
			new RegEntry("$1B", "Graphics", tia.Grp0),
			new RegEntry("$1B", "Graphics (delayed)", tia.Grp0Old),
			new RegEntry("$25.0", "Vertical delay", tia.Vdelp0),
			new RegEntry("$20.4-7", "Horizontal motion (left)", GetMotion(tia.Hmp0), tia.Hmp0 >> 4),
			new RegEntry("", "Position", tia.PosP0),

			new RegEntry("", "Player 1"),
			new RegEntry("$05.0-2", "Copies / size", GetPlayerCopies(tia.Nusiz1), tia.Nusiz1 & 0x07),
			new RegEntry("$0C.3", "Reflect", tia.Refp1),
			new RegEntry("$1C", "Graphics", tia.Grp1),
			new RegEntry("$1C", "Graphics (delayed)", tia.Grp1Old),
			new RegEntry("$26.0", "Vertical delay", tia.Vdelp1),
			new RegEntry("$21.4-7", "Horizontal motion (left)", GetMotion(tia.Hmp1), tia.Hmp1 >> 4),
			new RegEntry("", "Position", tia.PosP1),

			new RegEntry("", "Missile 0"),
			new RegEntry("$1D.1", "Enabled", tia.Enam0),
			new RegEntry("$04.4-5", "Width", 1 << ((tia.Nusiz0 >> 4) & 0x03)),
			new RegEntry("$28.1", "Locked to player 0", tia.Resmp0),
			new RegEntry("$22.4-7", "Horizontal motion (left)", GetMotion(tia.Hmm0), tia.Hmm0 >> 4),
			new RegEntry("", "Position", tia.PosM0),

			new RegEntry("", "Missile 1"),
			new RegEntry("$1E.1", "Enabled", tia.Enam1),
			new RegEntry("$05.4-5", "Width", 1 << ((tia.Nusiz1 >> 4) & 0x03)),
			new RegEntry("$29.1", "Locked to player 1", tia.Resmp1),
			new RegEntry("$23.4-7", "Horizontal motion (left)", GetMotion(tia.Hmm1), tia.Hmm1 >> 4),
			new RegEntry("", "Position", tia.PosM1),

			new RegEntry("", "Ball"),
			new RegEntry("$1F.1", "Enabled", tia.Enabl),
			new RegEntry("$1F.1", "Enabled (delayed)", tia.EnablOld),
			new RegEntry("$0A.4-5", "Width", 1 << ((tia.Ctrlpf >> 4) & 0x03)),
			new RegEntry("$27.0", "Vertical delay", tia.Vdelbl),
			new RegEntry("$24.4-7", "Horizontal motion (left)", GetMotion(tia.Hmbl), tia.Hmbl >> 4),
			new RegEntry("", "Position", tia.PosBl),

			new RegEntry("", "Collisions"),
		};

		string[] collisions = {
			"$30.6", "Missile 0 - player 0", "$30.7", "Missile 0 - player 1",
			"$31.6", "Missile 1 - player 1", "$31.7", "Missile 1 - player 0",
			"$32.6", "Player 0 - ball", "$32.7", "Player 0 - playfield",
			"$33.6", "Player 1 - ball", "$33.7", "Player 1 - playfield",
			"$34.6", "Missile 0 - ball", "$34.7", "Missile 0 - playfield",
			"$35.6", "Missile 1 - ball", "$35.7", "Missile 1 - playfield",
			"", "", "$36.7", "Ball - playfield",
			"$37.6", "Missile 0 - missile 1", "$37.7", "Player 0 - player 1",
		};
		for(int i = 0; i < 16; i++) {
			if(collisions[i * 2] != "") {
				entries.Add(new RegEntry(collisions[i * 2], collisions[i * 2 + 1], (tia.Collisions & (1 << i)) != 0));
			}
		}

		entries.AddRange(GetTiaSoundEntries(ref state));

		return new RegisterViewerTab("TIA", entries, CpuType.Atari, MemoryType.AtariMemory);
	}

	private static List<RegEntry> GetTiaSoundEntries(ref AtariState state)
	{
		AtariTiaState tia = state.Tia;

		return new List<RegEntry>() {
			new RegEntry("", "Sound channel 0"),
			new RegEntry("$15.0-3", "Control", tia.Audc0),
			new RegEntry("$17.0-4", "Frequency", tia.Audf0),
			new RegEntry("$19.0-3", "Volume", tia.Audv0),

			new RegEntry("", "Sound channel 1"),
			new RegEntry("$16.0-3", "Control", tia.Audc1),
			new RegEntry("$18.0-4", "Frequency", tia.Audf1),
			new RegEntry("$1A.0-3", "Volume", tia.Audv1),
		};
	}

	private static RegisterViewerTab GetMariaTab(ref AtariState state)
	{
		AtariMariaState maria = state.Maria;

		string readMode = (maria.Ctrl & 0x03) switch {
			2 => "320 pixels (320B, 320D)",
			3 => "320 pixels (320A, 320C)",
			_ => "160 pixels (160A, 160B)"
		};

		List<RegEntry> entries = new List<RegEntry>() {
			new RegEntry("", "State"),
			new RegEntry("", "Clock (H)", maria.Cycle),
			new RegEntry("", "Scanline (V)", maria.Scanline),
			new RegEntry("", "Frame Number", maria.FrameCount),
			new RegEntry("$28.7", "Vertical blank", maria.Vblank),
			new RegEntry("$24", "CPU waits for the end of the line", maria.WaitSync),

			new RegEntry("$3C", "Control"),
			new RegEntry("$3C.0-1", "Read mode", readMode, maria.Ctrl & 0x03),
			new RegEntry("$3C.2", "No transparent color", (maria.Ctrl & 0x04) != 0),
			new RegEntry("$3C.3", "Border uses the background color", (maria.Ctrl & 0x08) != 0),
			new RegEntry("$3C.4", "2 bytes per character", (maria.Ctrl & 0x10) != 0),
			new RegEntry("$3C.5-6", "DMA", (maria.Ctrl & 0x60) == 0x40 ? "Enabled" : "Disabled", (maria.Ctrl >> 5) & 0x03),
			new RegEntry("$3C.7", "Black and white", (maria.Ctrl & 0x80) != 0),

			new RegEntry("", "Display lists"),
			new RegEntry("$2C/$30", "Address of the display list list", maria.ZoneListAddr, Format.X16),
			new RegEntry("$34", "Character base", maria.CharBase),
			new RegEntry("", "Next entry of the display list list", maria.NextZoneAddr, Format.X16),
			new RegEntry("", "Current display list", maria.DisplayListAddr, Format.X16),
			new RegEntry("", "Lines left in the zone", maria.Offset),
			new RegEntry("", "8-line holes", maria.Holey8),
			new RegEntry("", "16-line holes", maria.Holey16),
			new RegEntry("", "Interrupt requested", maria.DliEnabled),
			new RegEntry("", "Write mode (160B, 320B, 320C)", maria.WriteMode),

			new RegEntry("", "Colors"),
			new RegEntry("$20", "Background", maria.Background),
		};
		for(int i = 0; i < 24; i++) {
			entries.Add(new RegEntry($"${0x21 + i / 3 * 4 + i % 3:X2}", $"Palette {i / 3} - color {i % 3 + 1}", maria.Colors[i]));
		}

		return new RegisterViewerTab("MARIA", entries, CpuType.Atari, MemoryType.AtariMemory);
	}

	private static RegisterViewerTab GetPokeyTab(ref AtariState state)
	{
		AtariPokeyState pokey = state.Pokey;

		List<RegEntry> entries = new List<RegEntry>();
		for(int i = 0; i < 4; i++) {
			byte control = pokey.Audc[i];
			entries.AddRange(new List<RegEntry>() {
				new RegEntry("", $"Sound channel {i + 1}"),
				new RegEntry($"+${i * 2:X}", "Frequency", pokey.Audf[i]),
				new RegEntry($"+${i * 2 + 1:X}.0-3", "Volume", control & 0x0F),
				new RegEntry($"+${i * 2 + 1:X}.4", "Volume only", (control & 0x10) != 0),
				new RegEntry($"+${i * 2 + 1:X}.5-7", "Distortion", control >> 5),
			});
		}

		entries.AddRange(new List<RegEntry>() {
			new RegEntry("+$8", "Audio control"),
			new RegEntry("+$8.0", "Base clock: 15 KHz (instead of 64 KHz)", (pokey.Audctl & 0x01) != 0),
			new RegEntry("+$8.1", "High-pass filter: channel 2 (clock: 4)", (pokey.Audctl & 0x02) != 0),
			new RegEntry("+$8.2", "High-pass filter: channel 1 (clock: 3)", (pokey.Audctl & 0x04) != 0),
			new RegEntry("+$8.3", "Join channels 3 and 4 (16 bits)", (pokey.Audctl & 0x08) != 0),
			new RegEntry("+$8.4", "Join channels 1 and 2 (16 bits)", (pokey.Audctl & 0x10) != 0),
			new RegEntry("+$8.5", "Channel 3 clock: 1.79 MHz", (pokey.Audctl & 0x20) != 0),
			new RegEntry("+$8.6", "Channel 1 clock: 1.79 MHz", (pokey.Audctl & 0x40) != 0),
			new RegEntry("+$8.7", "9-bit noise (instead of 17-bit)", (pokey.Audctl & 0x80) != 0),

			new RegEntry("", "Other registers"),
			new RegEntry("+$9", "Keyboard code", pokey.Kbcode, Format.X8),
			new RegEntry("+$E", "Enabled interrupts", pokey.Irqen, Format.X8),
			new RegEntry("+$E", "Pending interrupts", pokey.Irqst, Format.X8),
			new RegEntry("+$F", "Serial port control", pokey.Skctl, Format.X8),
		});

		return new RegisterViewerTab("POKEY", entries, CpuType.Atari);
	}

	private static RegisterViewerTab GetRiotTab(ref AtariState state)
	{
		AtariRiotState riot = state.Riot;

		List<RegEntry> entries = new List<RegEntry>() {
			new RegEntry("", "Port A (controllers)"),
			new RegEntry("$280", "Output", riot.OutA),
			new RegEntry("$281", "Direction (1 = output)", riot.DdrA),

			new RegEntry("", "Port B (console switches)"),
			new RegEntry("$282", "Output", riot.OutB),
			new RegEntry("$283", "Direction (1 = output)", riot.DdrB),

			new RegEntry("", "Timer"),
			new RegEntry("$284", "Value", riot.Timer),
			new RegEntry("$294-297", "Interval (cycles)", 1 << riot.TimerShift, Format.X16),
			new RegEntry("", "Cycles left in interval", riot.SubTimer, Format.X16),
			new RegEntry("$285.7", "Timer elapsed", (riot.InterruptFlags & 0x80) != 0),

			new RegEntry("", "PA7 edge detection"),
			new RegEntry("$285.6", "Edge detected", (riot.InterruptFlags & 0x40) != 0),
			new RegEntry("", "Rising edge", riot.EdgeDetectPositive),
		};

		return new RegisterViewerTab("RIOT", entries, CpuType.Atari, MemoryType.AtariMemory);
	}

	private static RegisterViewerTab GetCartTab(ref AtariState state)
	{
		AtariCartState cart = state.Cart;

		int length = Array.IndexOf(cart.Type, (byte)0);
		string type = Encoding.ASCII.GetString(cart.Type, 0, length < 0 ? cart.Type.Length : length);

		List<RegEntry> entries = new List<RegEntry>() {
			new RegEntry("", "Cartridge"),
			new RegEntry("", "Type", type, null),
			new RegEntry("", "Memory mappings"),
		};
		string[] ranges7800 = { "$4000-$7FFF", "$8000-$9FFF", "$A000-$DFFF", "$E000-$FFFF" };
		for(int i = 0; i < 4; i++) {
			string range = state.Model == AtariModel.Atari7800 ? ranges7800[i] : $"${0x1000 + i * 0x400:X4}-${0x13FF + i * 0x400:X4}";
			if(cart.Offset[i] < 0) {
				entries.Add(new RegEntry(range, "Mapped to", "Not mapped", null));
			} else {
				entries.Add(new RegEntry(range, "Mapped to", (cart.IsRam[i] != 0 ? "Cartridge RAM $" : "ROM $") + cart.Offset[i].ToString("X4"), null));
			}
		}

		return new RegisterViewerTab("Cart", entries, CpuType.Atari);
	}
}
