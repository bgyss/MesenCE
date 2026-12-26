using Mesen.Interop;
using Mesen.Localization;
using Mesen.ViewModels;
using System;
using System.Collections.Generic;
using System.Linq;

namespace Mesen.Config
{
	public class SaturnControllerConfig : ControllerConfig
	{
		public new SaturnKeyMapping Mapping1 { get => (SaturnKeyMapping)_mapping1; set => _mapping1 = value; }
		public new SaturnKeyMapping Mapping2 { get => (SaturnKeyMapping)_mapping2; set => _mapping2 = value; }
		public new SaturnKeyMapping Mapping3 { get => (SaturnKeyMapping)_mapping3; set => _mapping3 = value; }
		public new SaturnKeyMapping Mapping4 { get => (SaturnKeyMapping)_mapping4; set => _mapping4 = value; }

		public SaturnControllerConfig()
		{
			_mapping1 = new SaturnKeyMapping();
			_mapping2 = new SaturnKeyMapping();
			_mapping3 = new SaturnKeyMapping();
			_mapping4 = new SaturnKeyMapping();
		}
	}

	//Custom buttons of the mouse and the light gun (Core/Saturn/Input/SaturnMouse.h, SaturnLightGun.h)
	public class SaturnKeyMapping : KeyMapping
	{
		public UInt16[]? MouseButtons { get; set; } = null;
		public UInt16[]? LightGunButtons { get; set; } = null;

		protected override UInt16[]? GetCustomButtons(ControllerType type)
		{
			return type switch {
				ControllerType.SaturnMouse => MouseButtons,
				ControllerType.SaturnLightGun => LightGunButtons,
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
				ControllerType.SaturnMouse => Enum.GetValues<SaturnMouseButtons>().Select(val => new CustomKeyMapping(ResourceHelper.GetEnumText(val), buttonMappings, (int)val)).ToList(),
				ControllerType.SaturnLightGun => Enum.GetValues<SaturnLightGunButtons>().Select(val => new CustomKeyMapping(ResourceHelper.GetEnumText(val), buttonMappings, (int)val)).ToList(),
				_ => new()
			};
		}

		public override void ClearKeys(ControllerType type)
		{
			switch(type) {
				case ControllerType.SaturnMouse: MouseButtons = new UInt16[4]; break;
				case ControllerType.SaturnLightGun: LightGunButtons = new UInt16[3]; break;
				default: base.ClearKeys(type); break;
			}
		}

		public override UInt16[]? GetDefaultCustomKeys(ControllerType type, KeyPresetType? preset)
		{
			switch(type) {
				case ControllerType.SaturnMouse:
					return new UInt16[4] {
						InputApi.GetKeyCode("Mouse Left"),
						InputApi.GetKeyCode("Mouse Right"),
						InputApi.GetKeyCode("Mouse Middle"),
						InputApi.GetKeyCode("Enter"),
					};

				case ControllerType.SaturnLightGun:
					return new UInt16[3] {
						InputApi.GetKeyCode("Mouse Left"),
						InputApi.GetKeyCode("Mouse Right"),
						InputApi.GetKeyCode("Enter"),
					};

				default:
					return null;
			}
		}

		public override void SetDefaultKeys(ControllerType type, KeyPresetType? preset)
		{
			switch(type) {
				case ControllerType.SaturnMouse: MouseButtons = GetDefaultCustomKeys(type, preset); break;
				case ControllerType.SaturnLightGun: LightGunButtons = GetDefaultCustomKeys(type, preset); break;
				default: base.SetDefaultKeys(type, preset); break;
			}
		}
	}

	//Indexes match the CustomKeys order read by the core devices
	public enum SaturnMouseButtons { Left, Right, Middle, Start };
	public enum SaturnLightGunButtons { Trigger, Reload, Start };
}
