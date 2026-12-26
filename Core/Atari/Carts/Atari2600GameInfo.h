#pragma once
#include "pch.h"
#include "Shared/SettingTypes.h"

//What is known about a game, from its contents or from the list of known games
struct Atari2600GameInfo
{
	ControllerType LeftController = ControllerType::None;
	ControllerType RightController = ControllerType::None;

	//Controllers are normally used in the other port than the one they are plugged in
	bool SwapPorts = false;
	//The game reads the paddle that isn't the first one of its port
	bool SwapPaddles = false;
	//The game shows some of its objects on every other frame only
	bool Flickers = false;
	bool UaSwapped = false;

	enum class VideoFormat : uint8_t
	{
		Unknown,
		Ntsc,
		Pal,
		Secam,
		Pal60, //PAL colors, 60 frames per second
		Ntsc50, //NTSC colors, 50 frames per second
		Secam60
	};
	VideoFormat Format = VideoFormat::Unknown;

	static Atari2600GameInfo Get(vector<uint8_t>& rom);
};
