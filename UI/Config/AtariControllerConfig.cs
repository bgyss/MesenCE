using Mesen.Interop;
using Mesen.Localization;
using Mesen.ViewModels;
using System;
using System.Collections.Generic;
using System.Linq;

namespace Mesen.Config
{
	public class AtariControllerConfig : ControllerConfig
	{
		public new AtariKeyMapping Mapping1 { get => (AtariKeyMapping)_mapping1; set => _mapping1 = value; }
		public new AtariKeyMapping Mapping2 { get => (AtariKeyMapping)_mapping2; set => _mapping2 = value; }
		public new AtariKeyMapping Mapping3 { get => (AtariKeyMapping)_mapping3; set => _mapping3 = value; }
		public new AtariKeyMapping Mapping4 { get => (AtariKeyMapping)_mapping4; set => _mapping4 = value; }

		public AtariControllerConfig()
		{
			_mapping1 = new AtariKeyMapping();
			_mapping2 = new AtariKeyMapping();
			_mapping3 = new AtariKeyMapping();
			_mapping4 = new AtariKeyMapping();
		}

		private AtariKeyMapping[] GetMappings()
		{
			return new AtariKeyMapping[] { Mapping1, Mapping2, Mapping3, Mapping4 };
		}

		private void ClearPort()
		{
			TurboSpeed = 2;
			foreach(AtariKeyMapping mapping in GetMappings()) {
				mapping.ClearKeys(ControllerType.AtariJoystick);
				mapping.ClearKeys(ControllerType.AtariPaddles);
				mapping.ClearKeys(ControllerType.AtariDrivingController);
				mapping.ClearKeys(ControllerType.AtariKeypad);
				mapping.ClearKeys(ControllerType.Atari7800LightGun);
			}
		}

		//Sets the keys of every controller, because the emulator picks the right one for each game by itself
		public void InitPort1Defaults(DefaultKeyMappingType defaultMappings, ControllerType joystickType)
		{
			ClearPort();

			int count = 0;
			AtariKeyMapping[] mappings = GetMappings();
			foreach(KeyPresetType preset in GetPresets(defaultMappings)) {
				mappings[count].SetDefaultKeys(joystickType, preset);
				mappings[count].SetDefaultKeys(ControllerType.AtariPaddles, preset);
				mappings[count].SetDefaultKeys(ControllerType.AtariDrivingController, preset);
				count++;
			}

			if(count < mappings.Length) {
				//The mouse moves the paddle and the driving controller
				UInt16 leftButton = InputApi.GetKeyCode("Mouse Left");
				mappings[count].PaddlesButtons = new UInt16[6] { 0, 0, leftButton, 0, 0, InputApi.GetKeyCode("Mouse Right") };
				mappings[count].DrivingControllerButtons = new UInt16[3] { 0, 0, leftButton };
			}

			Mapping1.SetDefaultKeys(ControllerType.AtariKeypad, null);
			Mapping1.SetDefaultKeys(ControllerType.Atari7800LightGun, null);
		}

		public void InitPort2Defaults()
		{
			ClearPort();

			//Some programs use a keypad on each port, for a single player
			string[] keys = { "4", "5", "6", "R", "T", "Y", "F", "G", "H", "V", "B", "N" };
			Mapping1.KeypadButtons = keys.Select(x => InputApi.GetKeyCode(x)).ToArray();
		}

		public static List<KeyPresetType> GetPresets(DefaultKeyMappingType defaultMappings)
		{
			List<KeyPresetType> presets = new();
			if(defaultMappings.HasFlag(DefaultKeyMappingType.Xbox)) {
				presets.Add(KeyPresetType.XboxP1);
			}
			if(defaultMappings.HasFlag(DefaultKeyMappingType.Ps4)) {
				presets.Add(KeyPresetType.Ps4P1);
			}
			if(defaultMappings.HasFlag(DefaultKeyMappingType.WasdKeys)) {
				presets.Add(KeyPresetType.WasdKeys);
			}
			if(defaultMappings.HasFlag(DefaultKeyMappingType.ArrowKeys)) {
				presets.Add(KeyPresetType.ArrowKeys);
			}
			return presets;
		}
	}

	public class AtariKeyMapping : KeyMapping
	{
		//Position of the keys in InteropKeyMapping.CustomKeys: must match AtariCustomKeys in Core/Atari/Input/AtariControlDevice.h
		private const int PaddlesOffset = 0;
		private const int DrivingOffset = 6;
		private const int KeypadOffset = 9;
		private const int LightGunOffset = 21;

		public UInt16[]? PaddlesButtons { get; set; } = null;
		public UInt16[]? DrivingControllerButtons { get; set; } = null;
		public UInt16[]? KeypadButtons { get; set; } = null;
		public UInt16[]? LightGunButtons { get; set; } = null;
		public UInt16[]? SwitchesButtons { get; set; } = null;

		public override InteropKeyMapping ToInterop(ControllerType type, int mappingIndex)
		{
			InteropKeyMapping mapping = base.ToInterop(type, mappingIndex);
			if(type != ControllerType.AtariSwitches && type != ControllerType.Atari7800Switches) {
				UInt16[] keys = new UInt16[100];
				CopyKeys(PaddlesButtons, ControllerType.AtariPaddles, mappingIndex, keys, PaddlesOffset);
				CopyKeys(DrivingControllerButtons, ControllerType.AtariDrivingController, mappingIndex, keys, DrivingOffset);
				CopyKeys(KeypadButtons, ControllerType.AtariKeypad, mappingIndex, keys, KeypadOffset);
				CopyKeys(LightGunButtons, ControllerType.Atari7800LightGun, mappingIndex, keys, LightGunOffset);
				mapping.CustomKeys = keys;
			}
			return mapping;
		}

		private void CopyKeys(UInt16[]? source, ControllerType type, int mappingIndex, UInt16[] output, int offset)
		{
			if(source == null && mappingIndex == 0) {
				source = GetDefaultCustomKeys(type, null);
			}
			source?.CopyTo(output, offset);
		}

		protected override UInt16[]? GetCustomButtons(ControllerType type)
		{
			return type switch {
				ControllerType.AtariPaddles => PaddlesButtons,
				ControllerType.AtariDrivingController => DrivingControllerButtons,
				ControllerType.AtariKeypad => KeypadButtons,
				ControllerType.AtariSwitches or ControllerType.Atari7800Switches => SwitchesButtons,
				ControllerType.Atari7800LightGun => LightGunButtons,
				_ => null
			};
		}

		public override List<CustomKeyMapping> ToCustomKeys(ControllerType type, int mappingIndex)
		{
			UInt16[]? buttonMappings = GetCustomButtons(type);
			if(buttonMappings == null) {
				if(GetDefaultCustomKeys(type, null) != null) {
					if(mappingIndex == 0) {
						SetDefaultKeys(type, null);
					} else {
						ClearKeys(type);
					}
				}

				buttonMappings = GetCustomButtons(type);
				if(buttonMappings == null) {
					return new List<CustomKeyMapping>();
				}
			}

			return type switch {
				ControllerType.AtariPaddles => Enum.GetValues<AtariPaddlesButtons>().Select(val => new CustomKeyMapping(ResourceHelper.GetEnumText(val), buttonMappings, (int)val)).ToList(),
				ControllerType.AtariDrivingController => Enum.GetValues<AtariDrivingControllerButtons>().Select(val => new CustomKeyMapping(ResourceHelper.GetEnumText(val), buttonMappings, (int)val)).ToList(),
				ControllerType.AtariKeypad => Enum.GetValues<AtariKeypadButtons>().Select(val => new CustomKeyMapping(ResourceHelper.GetEnumText(val), buttonMappings, (int)val)).ToList(),
				ControllerType.AtariSwitches => Enum.GetValues<AtariSwitchesButtons>().Select(val => new CustomKeyMapping(ResourceHelper.GetEnumText(val), buttonMappings, (int)val)).ToList(),
				ControllerType.Atari7800Switches => Enum.GetValues<Atari7800SwitchesButtons>().Select(val => new CustomKeyMapping(ResourceHelper.GetEnumText(val), buttonMappings, (int)val)).ToList(),
				ControllerType.Atari7800LightGun => Enum.GetValues<Atari7800LightGunButtons>().Select(val => new CustomKeyMapping(ResourceHelper.GetEnumText(val), buttonMappings, (int)val)).ToList(),
				_ => new()
			};
		}

		public override void ClearKeys(ControllerType type)
		{
			switch(type) {
				case ControllerType.AtariPaddles: PaddlesButtons = new UInt16[6]; break;
				case ControllerType.AtariDrivingController: DrivingControllerButtons = new UInt16[3]; break;
				case ControllerType.AtariKeypad: KeypadButtons = new UInt16[12]; break;
				case ControllerType.AtariSwitches or ControllerType.Atari7800Switches: SwitchesButtons = new UInt16[5]; break;
				case ControllerType.Atari7800LightGun: LightGunButtons = new UInt16[2]; break;
				default: base.ClearKeys(type); break;
			}
		}

		public override UInt16[]? GetDefaultCustomKeys(ControllerType type, KeyPresetType? preset)
		{
			string[]? keys = type switch {
				//Paddle A: left, right, fire - paddle B: left, right, fire
				ControllerType.AtariPaddles => preset switch {
					KeyPresetType.WasdKeys => new string[] { "A", "D", "K", "", "", "" },
					KeyPresetType.XboxP1 => new string[] { "Pad1 Left", "Pad1 Right", "Pad1 A", "Pad2 Left", "Pad2 Right", "Pad2 A" },
					KeyPresetType.XboxP2 => new string[] { "Pad3 Left", "Pad3 Right", "Pad3 A", "Pad4 Left", "Pad4 Right", "Pad4 A" },
					KeyPresetType.Ps4P1 => new string[] { "Joy1 DPad Left", "Joy1 DPad Right", "Joy1 But2", "Joy2 DPad Left", "Joy2 DPad Right", "Joy2 But2" },
					KeyPresetType.Ps4P2 => new string[] { "Joy3 DPad Left", "Joy3 DPad Right", "Joy3 But2", "Joy4 DPad Left", "Joy4 DPad Right", "Joy4 But2" },
					_ => new string[] { "Left Arrow", "Right Arrow", "S", "J", "L", "I" },
				},

				//Left, right, fire
				ControllerType.AtariDrivingController => preset switch {
					KeyPresetType.WasdKeys => new string[] { "A", "D", "K" },
					KeyPresetType.XboxP1 => new string[] { "Pad1 Left", "Pad1 Right", "Pad1 A" },
					KeyPresetType.XboxP2 => new string[] { "Pad2 Left", "Pad2 Right", "Pad2 A" },
					KeyPresetType.Ps4P1 => new string[] { "Joy1 DPad Left", "Joy1 DPad Right", "Joy1 But2" },
					KeyPresetType.Ps4P2 => new string[] { "Joy2 DPad Left", "Joy2 DPad Right", "Joy2 But2" },
					_ => new string[] { "Left Arrow", "Right Arrow", "S" },
				},

				//1-9, *, 0, #
				ControllerType.AtariKeypad => new string[] {
					"Numpad 1", "Numpad 2", "Numpad 3", "Numpad 4", "Numpad 5", "Numpad 6", "Numpad 7", "Numpad 8", "Numpad 9",
					"Numpad *", "Numpad 0", "Numpad ."
				},

				//Select, Reset, Color/B&W, left difficulty, right difficulty
				ControllerType.AtariSwitches => preset switch {
					KeyPresetType.WasdKeys => new string[] { "U", "I", "1", "2", "3" },
					KeyPresetType.XboxP1 => new string[] { "Pad1 Back", "Pad1 Start", "", "", "" },
					KeyPresetType.XboxP2 => new string[] { "Pad2 Back", "Pad2 Start", "", "", "" },
					KeyPresetType.Ps4P1 => new string[] { "Joy1 But9", "Joy1 But10", "", "", "" },
					KeyPresetType.Ps4P2 => new string[] { "Joy2 But9", "Joy2 But10", "", "", "" },
					_ => new string[] { "Q", "W", "1", "2", "3" },
				},

				//Select, Reset, Pause, left difficulty, right difficulty
				ControllerType.Atari7800Switches => preset switch {
					KeyPresetType.WasdKeys => new string[] { "U", "I", "O", "2", "3" },
					KeyPresetType.XboxP1 => new string[] { "Pad1 Back", "Pad1 Start", "Pad1 L1", "", "" },
					KeyPresetType.XboxP2 => new string[] { "Pad2 Back", "Pad2 Start", "Pad2 L1", "", "" },
					KeyPresetType.Ps4P1 => new string[] { "Joy1 But9", "Joy1 But10", "Joy1 But5", "", "" },
					KeyPresetType.Ps4P2 => new string[] { "Joy2 But9", "Joy2 But10", "Joy2 But5", "", "" },
					_ => new string[] { "Q", "W", "E", "2", "3" },
				},

				//Trigger, shoot outside of the screen
				ControllerType.Atari7800LightGun => new string[] { "Mouse Left", "Mouse Right" },

				_ => null
			};

			return keys?.Select(x => x == "" ? (UInt16)0 : InputApi.GetKeyCode(x)).ToArray();
		}

		public override void SetDefaultKeys(ControllerType type, KeyPresetType? preset = null)
		{
			switch(type) {
				case ControllerType.AtariPaddles: PaddlesButtons = GetDefaultCustomKeys(type, preset); break;
				case ControllerType.AtariDrivingController: DrivingControllerButtons = GetDefaultCustomKeys(type, preset); break;
				case ControllerType.AtariKeypad: KeypadButtons = GetDefaultCustomKeys(type, preset); break;
				case ControllerType.AtariSwitches or ControllerType.Atari7800Switches: SwitchesButtons = GetDefaultCustomKeys(type, preset); break;
				case ControllerType.Atari7800LightGun: LightGunButtons = GetDefaultCustomKeys(type, preset); break;
				default: base.SetDefaultKeys(type, preset); break;
			}
		}
	}

	public enum AtariPaddlesButtons { PaddleALeft, PaddleARight, PaddleAFire, PaddleBLeft, PaddleBRight, PaddleBFire }
	public enum AtariDrivingControllerButtons { Left, Right, Fire }
	public enum AtariKeypadButtons { Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9, Star, Num0, Pound }
	public enum AtariSwitchesButtons { Select, Reset, BlackAndWhite, LeftDifficulty, RightDifficulty }
	public enum Atari7800SwitchesButtons { Select, Reset, Pause, LeftDifficulty, RightDifficulty }
	public enum Atari7800LightGunButtons { Trigger, FireOffscreen }
}
