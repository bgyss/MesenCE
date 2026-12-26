#pragma once
#include "pch.h"
#include "MelonDS/Interface/NdsCore.h"
#include "Shared/BaseControlDevice.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Shared/InputHud.h"
#include "Shared/KeyManager.h"

//The console's buttons, touch screen, microphone and lid
class NdsController : public BaseControlDevice
{
public:
	enum Buttons
	{
		Up = 0,
		Down,
		Left,
		Right,
		Start,
		Select,
		A,
		B,
		X,
		Y,
		L,
		R,
		Touch,
		Microphone,
		CloseLid
	};

private:
	uint32_t _turboSpeed = 0;
	bool _wasTouched = false;

	//Converts a position in the picture (both screens) to a position on the bottom screen
	bool GetTouchPosition(MousePosition& pos)
	{
		constexpr int32_t width = NdsCore::ScreenWidth;
		constexpr int32_t height = NdsCore::ScreenHeight;

		if(pos.X < 0 || pos.Y < 0) {
			//The mouse isn't on the picture
			return false;
		}

		if(_emu->GetSettings()->GetNdsConfig().ScreenLayout == NdsScreenLayout::Horizontal) {
			pos.X -= width;
		} else {
			pos.Y -= height;
		}

		bool isInside = pos.X >= 0 && pos.X < width && pos.Y >= 0 && pos.Y < height;
		pos.X = (int16_t)std::clamp<int>(pos.X, 0, width - 1);
		pos.Y = (int16_t)std::clamp<int>(pos.Y, 0, height - 1);
		return isInside;
	}

protected:
	bool HasCoordinates() override { return true; }

	string GetKeyNames() override
	{
		return "UDLRSsABXYlrTMC";
	}

	void InternalSetStateFromInput() override
	{
		bool turboOn = IsTurboOn(_turboSpeed);
		bool touchPressed = false;

		for(KeyMapping& keyMapping : _keyMappings) {
			SetPressedState(Buttons::A, keyMapping.A);
			SetPressedState(Buttons::B, keyMapping.B);
			SetPressedState(Buttons::X, keyMapping.X);
			SetPressedState(Buttons::Y, keyMapping.Y);
			SetPressedState(Buttons::L, keyMapping.L);
			SetPressedState(Buttons::R, keyMapping.R);
			SetPressedState(Buttons::Start, keyMapping.Start);
			SetPressedState(Buttons::Select, keyMapping.Select);
			SetPressedState(Buttons::Up, keyMapping.Up);
			SetPressedState(Buttons::Down, keyMapping.Down);
			SetPressedState(Buttons::Left, keyMapping.Left);
			SetPressedState(Buttons::Right, keyMapping.Right);

			if(turboOn) {
				SetPressedState(Buttons::A, keyMapping.TurboA);
				SetPressedState(Buttons::B, keyMapping.TurboB);
				SetPressedState(Buttons::X, keyMapping.TurboX);
				SetPressedState(Buttons::Y, keyMapping.TurboY);
				SetPressedState(Buttons::L, keyMapping.TurboL);
				SetPressedState(Buttons::R, keyMapping.TurboR);
			}

			touchPressed |= KeyManager::IsKeyPressed(keyMapping.U);
			SetPressedState(Buttons::Microphone, keyMapping.GenericKey1);
			SetPressedState(Buttons::CloseLid, keyMapping.D);
		}

		if(!_emu->GetSettings()->GetNdsConfig().AllowInvalidInput) {
			//If both U+D or L+R are pressed at the same time, act as if neither is pressed
			if(IsPressed(Buttons::Up) && IsPressed(Buttons::Down)) {
				ClearBit(Buttons::Down);
				ClearBit(Buttons::Up);
			}
			if(IsPressed(Buttons::Left) && IsPressed(Buttons::Right)) {
				ClearBit(Buttons::Left);
				ClearBit(Buttons::Right);
			}
		}

		//The stylus has to be put on the bottom screen. It can't leave the screen until it's lifted.
		MousePosition pos = KeyManager::GetMousePosition();
		bool isInside = GetTouchPosition(pos);
		_wasTouched = touchPressed && (isInside || (_wasTouched && pos.X >= 0 && pos.Y >= 0));
		SetPressedState(Buttons::Touch, _wasTouched);
		if(!_wasTouched) {
			pos.X = -1;
			pos.Y = -1;
		}
		SetCoordinates(pos);
	}

	void RefreshStateBuffer() override
	{
	}

public:
	NdsController(Emulator* emu, uint8_t port, KeyMappingSet keyMappings) : BaseControlDevice(emu, ControllerType::NdsController, port, keyMappings)
	{
		_turboSpeed = keyMappings.TurboSpeed;
	}

	uint8_t ReadRam(uint16_t addr) override
	{
		return 0;
	}

	void WriteRam(uint16_t addr, uint8_t value) override
	{
	}

	void GetInput(NdsInput& input)
	{
		auto setButton = [&](Buttons button, NdsButtons::NdsButtons bit) {
			if(IsPressed(button)) {
				input.Buttons |= bit;
			}
		};

		setButton(Buttons::A, NdsButtons::A);
		setButton(Buttons::B, NdsButtons::B);
		setButton(Buttons::X, NdsButtons::X);
		setButton(Buttons::Y, NdsButtons::Y);
		setButton(Buttons::L, NdsButtons::L);
		setButton(Buttons::R, NdsButtons::R);
		setButton(Buttons::Start, NdsButtons::Start);
		setButton(Buttons::Select, NdsButtons::Select);
		setButton(Buttons::Up, NdsButtons::Up);
		setButton(Buttons::Down, NdsButtons::Down);
		setButton(Buttons::Left, NdsButtons::Left);
		setButton(Buttons::Right, NdsButtons::Right);

		MousePosition pos = GetCoordinates();
		input.Touched = IsPressed(Buttons::Touch) && pos.X >= 0 && pos.Y >= 0;
		input.TouchX = (uint8_t)std::clamp<int32_t>(pos.X, 0, NdsCore::ScreenWidth - 1);
		input.TouchY = (uint8_t)std::clamp<int32_t>(pos.Y, 0, NdsCore::ScreenHeight - 1);
		input.Microphone = IsPressed(Buttons::Microphone);
		input.LidClosed = IsPressed(Buttons::CloseLid);
	}

	void InternalDrawController(InputHud& hud) override
	{
		hud.DrawOutline(35, 14);

		hud.DrawButton(5, 3, 3, 3, IsPressed(Buttons::Up));
		hud.DrawButton(5, 9, 3, 3, IsPressed(Buttons::Down));
		hud.DrawButton(2, 6, 3, 3, IsPressed(Buttons::Left));
		hud.DrawButton(8, 6, 3, 3, IsPressed(Buttons::Right));
		hud.DrawButton(5, 6, 3, 3, false);

		hud.DrawButton(27, 3, 3, 3, IsPressed(Buttons::X));
		hud.DrawButton(27, 9, 3, 3, IsPressed(Buttons::B));
		hud.DrawButton(30, 6, 3, 3, IsPressed(Buttons::A));
		hud.DrawButton(24, 6, 3, 3, IsPressed(Buttons::Y));

		hud.DrawButton(4, 0, 5, 2, IsPressed(Buttons::L));
		hud.DrawButton(26, 0, 5, 2, IsPressed(Buttons::R));

		hud.DrawButton(13, 9, 4, 2, IsPressed(Buttons::Select));
		hud.DrawButton(18, 9, 4, 2, IsPressed(Buttons::Start));

		//Touch screen
		hud.DrawButton(13, 2, 9, 5, IsPressed(Buttons::Touch));
	}

	vector<DeviceButtonName> GetKeyNameAssociations() override
	{
		return {
			{ "a", Buttons::A },
			{ "b", Buttons::B },
			{ "x", Buttons::X },
			{ "y", Buttons::Y },
			{ "l", Buttons::L },
			{ "r", Buttons::R },
			{ "start", Buttons::Start },
			{ "select", Buttons::Select },
			{ "up", Buttons::Up },
			{ "down", Buttons::Down },
			{ "left", Buttons::Left },
			{ "right", Buttons::Right },
			{ "touch", Buttons::Touch },
			{ "touchX", BaseControlDevice::DeviceXCoordButtonId, true },
			{ "touchY", BaseControlDevice::DeviceYCoordButtonId, true },
			{ "microphone", Buttons::Microphone },
			{ "closeLid", Buttons::CloseLid },
		};
	}
};
