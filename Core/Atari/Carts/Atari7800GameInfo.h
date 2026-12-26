#pragma once
#include "pch.h"
#include "Shared/SettingTypes.h"

//What the emulator has to know about a game: from the header of .a78 files, or from the list of known games
struct Atari7800GameInfo
{
	enum class Mapper : uint8_t
	{
		Linear, //Up to 52 KB, at the end of the address space
		SuperGame, //16 KB banks at $8000, the last one at $C000
		Activision, //Double Dragon, Rampage
		Absolute, //F-18 Hornet
		Unsupported
	};

	//What is at $4000-$7FFF
	enum class LowArea : uint8_t
	{
		Default, //Nothing, or the second to last bank (SuperGame)
		Ram, //16 KB
		RamBanks, //8 x 16 KB
		MirroredRam, //A8 isn't connected (Rescue on Fractalus)
		BankSetRam, //2 x 16 KB: one for the CPU and one for the video chip
		FirstBank, //The first bank isn't one of the switchable ones (144 KB games)
		Bank6
	};

	Mapper Type = Mapper::Linear;
	LowArea Low = LowArea::Default;
	bool HasBankSets = false; //The CPU and the video chip see different halves of the ROM
	bool HasYm2151 = false;
	uint16_t PokeyAddress[2] = {}; //0: none
	bool IsPal = false;
	ControllerType LeftController = ControllerType::None; //None: unknown
	ControllerType RightController = ControllerType::None;

	//Identifies the game, and removes the file's header if it has one
	static Atari7800GameInfo Load(vector<uint8_t>& romData);

	//Whether the file has the header of .a78 files, or is a known game without header
	static bool IsAtari7800Rom(vector<uint8_t>& romData);
	static uint32_t GetHeaderSize(vector<uint8_t>& romData);
};
