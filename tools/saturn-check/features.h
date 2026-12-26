//Included by check.cpp

class FeatureChecks final
{
private:
	int _failures = 0;
	fs::path _folder;
	fs::path _home;
	TestKeyManager _keys;

	void Check(string name, bool passed)
	{
		std::cout << (passed ? "ok   " : "FAIL ") << name << std::endl;
		_failures += passed ? 0 : 1;
	}

	bool LoadProgram(TestConsole& test, string program, bool startThread = false, string disc = "disc.cue")
	{
		bool loaded = test.LoadProgram(_folder / (program + ".bin"), _folder / disc, startThread);
		if(!loaded) {
			Check(program + " with " + disc + ": not loaded", false);
		}
		return loaded;
	}

	void CheckButtons()
	{
		//Bits of the 2 bytes that the console's I/O chip gives for each pad. 0: pressed
		static constexpr std::pair<SaturnController::Buttons, uint16_t> buttons[13] = {
			{ SaturnController::Right, 0x8000 },
			{ SaturnController::Left, 0x4000 },
			{ SaturnController::Down, 0x2000 },
			{ SaturnController::Up, 0x1000 },
			{ SaturnController::Start, 0x0800 },
			{ SaturnController::A, 0x0400 },
			{ SaturnController::C, 0x0200 },
			{ SaturnController::B, 0x0100 },
			{ SaturnController::R, 0x0080 },
			{ SaturnController::X, 0x0040 },
			{ SaturnController::Y, 0x0020 },
			{ SaturnController::Z, 0x0010 },
			{ SaturnController::L, 0x0008 },
		};

		TestConsole test;
		if(!LoadProgram(test, "input")) {
			return;
		}

		TestInput input;
		test.Emu.RegisterInputProvider(&input);
		test.Run(30);

		auto getPad = [&](int port) { return (uint16_t)((test.GetResult(3 + port * 4) << 8) | test.GetResult(4 + port * 4)); };
		bool ok = true;
		for(int port = 0; port < 2; port++) {
			ok &= test.GetResult(1 + port * 4) == 0xF1 && test.GetResult(2 + port * 4) == 0x02 && getPad(port) == 0xFFFF;
			for(auto [button, bit] : buttons) {
				input.Buttons[port] = 1 << button;
				test.Run();
				if(getPad(port) != (uint16_t)~bit || getPad(1 - port) != 0xFFFF) {
					std::cout << "  port " << (port + 1) << ", button " << button << ": " << HexUtilities::ToHex(getPad(port)) << ", other port: " << HexUtilities::ToHex(getPad(1 - port)) << "\n";
					ok = false;
				}
			}
			//All, without the opposite directions
			input.Buttons[port] = 0x1FFF & ~((1 << SaturnController::Down) | (1 << SaturnController::Right));
			test.Run();
			ok &= getPad(port) == 0xA007 && getPad(1 - port) == 0xFFFF;
			input.Buttons[port] = 0;
			test.Run();
		}
		Check("buttons of both control pads", ok);

		//Nothing connected
		test.GetConfig().Port2.Type = ControllerType::None;
		test.Run();
		ok = test.GetResult(1) == 0xF1 && test.GetResult(5) == 0xF0;
		test.GetConfig().Port2.Type = ControllerType::SaturnController;
		test.Run();
		ok &= test.GetResult(5) == 0xF1 && getPad(1) == 0xFFFF;
		Check("control pad connected and disconnected", ok);
		test.Emu.UnregisterInputProvider(&input);
	}

	void CheckKeys()
	{
		TestConsole test;
		KeyMapping& mapping = test.GetConfig().Port1.Keys.Mapping1;
		mapping.Up = 1;
		mapping.Down = 2;
		mapping.Left = 3;
		mapping.Right = 4;
		mapping.Start = 5;
		mapping.A = 6;
		mapping.B = 7;
		mapping.X = 8;
		mapping.Y = 9;
		mapping.L = 10;
		mapping.R = 11;
		mapping.U = 12;
		mapping.D = 13;
		mapping.TurboA = 14;
		test.GetConfig().Port1.Keys.TurboSpeed = 2;
		if(!LoadProgram(test, "input")) {
			return;
		}
		test.Run(30);

		auto getPad = [&](std::set<uint16_t> keys) {
			_keys.PressedKeys = keys;
			test.Run();
			return (uint16_t)~((test.GetResult(3) << 8) | test.GetResult(4));
		};
		static constexpr uint16_t expected[13] = { 0x1000, 0x2000, 0x4000, 0x8000, 0x0800, 0x0400, 0x0100, 0x0200, 0x0040, 0x0020, 0x0010, 0x0008, 0x0080 };
		bool ok = getPad({}) == 0;
		for(uint16_t key = 1; key <= 13; key++) {
			ok &= getPad({ key }) == expected[key - 1];
		}

		//Opposite directions are ignored
		ok &= getPad({ 1, 2, 6 }) == 0x0400 && getPad({ 3, 4, 6 }) == 0x0400 && getPad({ 1, 2, 3 }) == 0x4000;

		//Turbo: pressed and released, again and again
		std::set<bool> states;
		_keys.PressedKeys = { 14 };
		for(int i = 0; i < 20; i++) {
			test.Run(1);
			states.insert((test.GetResult(3) & 0x04) != 0);
		}
		ok &= states.size() == 2;
		_keys.PressedKeys.clear();
		Check("keyboard", ok);
	}

	void CheckMouse()
	{
		TestConsole test;
		test.GetConfig().Port1.Type = ControllerType::SaturnMouse;
		if(!LoadProgram(test, "input")) {
			return;
		}

		TestInput input;
		test.Emu.RegisterInputProvider(&input);
		test.Run(30);
		bool ok = test.GetResult(1) == 0xF1 && test.GetResult(2) == 0xE3;

		//The movement that the console reads is the sum of all of those since the last time. Up is positive.
		auto move = [&](int16_t dx, int16_t dy) {
			input.Movement = { dx, dy };
			int x = 0;
			int y = 0;
			for(int i = 0; i < 6; i++) {
				test.Run(1);
				input.Movement = {};
				x += test.GetResult(4) - (test.GetResult(3) & 0x10 ? 256 : 0);
				y += test.GetResult(5) - (test.GetResult(3) & 0x20 ? 256 : 0);
			}
			return x == dx && y == -dy;
		};
		ok &= move(10, 0) && move(0, 20) && move(-100, -50) && move(200, 100) && move(0, 0);

		static constexpr std::pair<SaturnMouse::Buttons, uint8_t> buttons[4] = { { SaturnMouse::Left, 0x01 }, { SaturnMouse::Right, 0x02 }, { SaturnMouse::Middle, 0x04 }, { SaturnMouse::Start, 0x08 } };
		for(auto [button, bit] : buttons) {
			input.Buttons[0] = 1 << button;
			test.Run();
			ok &= (test.GetResult(3) & 0x0F) == bit;
		}
		Check("mouse", ok);
		test.Emu.UnregisterInputProvider(&input);
	}

	void CheckLightGun()
	{
		for(int port = 0; port < 2; port++) {
			TestConsole test;
			(port == 0 ? test.GetConfig().Port1 : test.GetConfig().Port2).Type = ControllerType::SaturnLightGun;
			(port == 0 ? test.GetConfig().Port2 : test.GetConfig().Port1).Type = ControllerType::None;
			if(!LoadProgram(test, "input")) {
				return;
			}

			TestInput input;
			test.Emu.RegisterInputProvider(&input);
			input.Position = { 160, 112 };
			test.Run(30);

			//The gun's signal makes the video chip keep the position of the beam (2 units for each pixel)
			bool ok = true;
			int firstX = 0;
			int firstY = 0;
			for(int y : { 5, 50, 100, 150, 220 }) {
				for(int x : { 5, 80, 160, 240, 315 }) {
					input.Position = { (int16_t)x, (int16_t)y };
					test.Run(4);
					bool isDetected = (test.GetResult(17) & 0x0200) != 0;
					int posX = (test.GetResult(18) & 0x3FF) / 2;
					int posY = test.GetResult(19) & 0x3FF;
					if(firstX == 0) {
						firstX = posX - x;
						firstY = posY - y;
					}
					if(!isDetected || std::abs(posX - x - firstX) > 1 || std::abs(posY - y - firstY) > 1) {
						std::cout << "  gun at " << x << "," << y << ": " << posX << "," << posY << (isDetected ? "" : " (not detected)") << "\n";
						ok = false;
					}
				}
			}
			ok &= std::abs(firstX) < 40 && std::abs(firstY) < 4;

			//Trigger and start buttons. 0: pressed
			auto getButtons = [&]() { return ~test.GetResult(20 + port) & 0x30; };
			ok &= getButtons() == 0;
			input.Buttons[port] = 1 << SaturnLightGun::Trigger;
			test.Run();
			ok &= getButtons() == 0x10;
			input.Buttons[port] = 1 << SaturnLightGun::Start;
			test.Run();
			ok &= getButtons() == 0x20;
			input.Buttons[port] = 0;
			test.Run();
			ok &= getButtons() == 0;

			//A shot outside of the picture, with the mouse or with the key for this: the trigger is seen, but not the light
			auto isReloaded = [&]() {
				bool hasShot = false;
				bool hasNoLight = false;
				for(int i = 0; i < 20; i++) {
					test.Run(1);
					hasShot |= getButtons() == 0x10;
					hasNoLight |= (test.GetResult(17) & 0x0200) == 0;
				}
				return hasShot && hasNoLight;
			};
			input.Buttons[port] = 1 << SaturnLightGun::Reload;
			ok &= isReloaded();
			input.Buttons[port] = 0;
			test.Run(30);
			ok &= (test.GetResult(17) & 0x0200) != 0;
			input.Position = { -1, -1 };
			input.Buttons[port] = 1 << SaturnLightGun::Trigger;
			ok &= isReloaded();
			Check(string("light gun, port ") + (port == 0 ? "1" : "2"), ok);
			test.Emu.UnregisterInputProvider(&input);
		}
	}

	static bool SetCheats(TestConsole& test, vector<string> lines)
	{
		vector<CheatCode> codes;
		for(string line : lines) {
			line.erase(std::remove(line.begin(), line.end(), ' '), line.end());
			CheatCode code = {};
			code.Type = CheatType::SaturnActionReplay;
			memcpy(code.Code, line.c_str(), std::min(line.size(), sizeof(code.Code) - 1));
			InternalCheatCode converted = {};
			if(!test.Emu.GetCheatManager()->GetConvertedCheat(code, converted)) {
				return false;
			}
			codes.push_back(code);
		}
		test.Emu.GetCheatManager()->SetCheats(codes);
		test.Console->ProcessNotification(ConsoleNotificationType::CheatsChanged, nullptr);
		return true;
	}

	void CheckCheats()
	{
		TestConsole test;
		if(!LoadProgram(test, "memory")) {
			return;
		}
		test.Run(30);

		//The program copies what the processor reads at $06040000, which is in its cache, to results 1 and 2
		bool ok = test.GetResult(1) == 0x11223344 && test.GetResult(2) == 0x55667788;
		ok &= SetCheats(test, { "16040000 ABCD", "36040003 00EF", "F6000914 C305", "B6002800 0000" });
		test.Run();
		ok &= test.GetResult(1) == 0xABCD33EF && test.GetResult(2) == 0x55667788;

		//A condition: the next code is only used when the memory has this value
		ok &= SetCheats(test, { "D6040000 ABCD", "16040004 0001", "D6040000 ABCE", "16040006 0002", "10200000 1234" });
		test.Run();
		ok &= test.GetResult(1) == 0xABCD33EF && test.GetResult(2) == 0x00017788 && test.Read32(MemoryType::SaturnWorkRamLow, 0) >> 16 == 0x1234;

		//Several conditions
		ok &= SetCheats(test, { "D6040000 ABCD", "D6040004 0001", "16040006 0003", "D6040000 0000", "D6040004 0001", "16040002 0004" });
		test.Run();
		ok &= test.GetResult(2) == 0x00010003;

		//Turned off
		ok &= SetCheats(test, {});
		test.Console->GetCore()->WriteMemory(SaturnMemoryId::WorkRamLow, 0, 0x99);
		test.Run();
		ok &= test.Read32(MemoryType::SaturnWorkRamLow, 0) >> 16 == 0x9934;

		//Not a code
		for(string line : { "16040000", "16040000 ABC", "1604000G ABCD", "16040000 ABCDE", "" }) {
			ok &= !SetCheats(test, { line });
		}
		Check("cheats (Action Replay)", ok);
	}

	//See GetFreezeId in UI/Interop/MemoryTypeExtensions.cs
	static uint32_t GetUiAddress(MemoryType type, uint32_t offset)
	{
		switch(type) {
			case MemoryType::SaturnWorkRamHigh: return 0xD0000000 | offset;
			case MemoryType::SaturnWorkRamLow: return 0xD1000000 | offset;
			case MemoryType::SaturnVdp1Ram: return 0xD2000000 | offset;
			case MemoryType::SaturnVdp2Ram: return 0xD3000000 | offset;
			case MemoryType::SaturnColorRam: return 0xD4000000 | offset;
			case MemoryType::SaturnSoundRam: return 0xD5000000 | offset;
			case MemoryType::SaturnBackupRam: return 0xD6000000 | offset;
			default: return 0xD7000000 | offset;
		}
	}

	void CheckFrozenMemory(SaturnConfigCacheMode cacheMode)
	{
		struct Block
		{
			const char* Name;
			MemoryType Type;
			uint32_t Offset;
			vector<uint32_t> Starts; //Parts that the program changes, 32 bytes each

			//The same memory at the address of a processor
			CpuType Cpu;
			uint32_t Address;
			int Result; //Result with the first 4 bytes, as the processor reads them, or -1
		};

		//The program always writes to these places, with all the types of writes: 32, 16, 8 bits, DMA of the SCU and of the SH-2
		const Block blocks[] = {
			{ "work RAM high, with the cache", MemoryType::SaturnWorkRamHigh, 0x40000, { 0x00, 0x20, 0x40, 0x80 }, CpuType::SaturnMaster, 0x06040000, 16 },
			{ "work RAM high, without the cache", MemoryType::SaturnWorkRamHigh, 0x41000, { 0x00, 0x20, 0x40, 0x80 }, CpuType::SaturnSlave, 0x26041000, 17 },
			{ "work RAM high, DMA from a video chip", MemoryType::SaturnWorkRamHigh, 0x42000, { 0x00, 0x20 }, CpuType::SaturnMaster, 0x06042000, -1 },
			{ "work RAM low, with the cache", MemoryType::SaturnWorkRamLow, 0x40000, { 0x00, 0x20, 0x40, 0x80 }, CpuType::SaturnMaster, 0x00240000, 18 },
			{ "work RAM low, without the cache", MemoryType::SaturnWorkRamLow, 0x41000, { 0x00, 0x20, 0x40, 0x80 }, CpuType::SaturnMaster, 0x20241000, 19 },
			{ "VDP1 RAM", MemoryType::SaturnVdp1Ram, 0x20000, { 0x00, 0x20, 0x40, 0x60, 0x80 }, CpuType::SaturnMaster, 0x25C20000, 20 },
			{ "VDP2 RAM", MemoryType::SaturnVdp2Ram, 0x20000, { 0x00, 0x20, 0x40, 0x60, 0x80 }, CpuType::SaturnMaster, 0x25E20000, 21 },
			{ "color RAM", MemoryType::SaturnColorRam, 0x400, { 0x00, 0x20, 0x60, 0x80 }, CpuType::SaturnMaster, 0x25F00400, 22 },
			{ "sound RAM", MemoryType::SaturnSoundRam, 0x20000, { 0x00, 0x20, 0x40, 0x60, 0x80 }, CpuType::SaturnM68k, 0x20000, 23 },
			{ "backup RAM", MemoryType::SaturnBackupRam, 0x2000, { 0x00 }, CpuType::SaturnMaster, 0x20184001, -1 },
			{ "work RAM high, second processor, with the cache", MemoryType::SaturnWorkRamHigh, 0x44000, { 0x00, 0x20, 0x40 }, CpuType::SaturnSlave, 0x06044000, 24 },
			{ "work RAM low, second processor, without the cache", MemoryType::SaturnWorkRamLow, 0x45000, { 0x00, 0x20, 0x40 }, CpuType::SaturnMaster, 0x00245000, 25 },
		};

		//The engine has other code for the processors when it emulates the cache completely
		TestConsole test;
		test.GetConfig().CacheMode = cacheMode;
		if(!LoadProgram(test, "writes")) {
			return;
		}
		string mode = cacheMode == SaturnConfigCacheMode::Accurate ? " (accurate cache)" : "";
		Debugger* debugger = test.InitDebugger();
		MemoryDumper* memory = debugger->GetMemoryDumper();
		test.Run(20);

		for(const Block& block : blocks) {
			bool ok = true;
			auto read = [&](uint32_t offset) { return test.Read8(block.Type, block.Offset + offset); };
			auto isFrozen = [&](CpuType cpu, uint32_t address) {
				bool frozen = false;
				debugger->GetCpuDebugger(cpu)->GetFrozenState(address, address, &frozen);
				return frozen;
			};
			bool usesOddAddresses = block.Type == MemoryType::SaturnBackupRam;

			//Every byte of the first block. For the others, less bytes, but still all the positions in a value of 32 bits.
			uint32_t step = cacheMode == SaturnConfigCacheMode::Accurate ? 5 : (&block == blocks ? 1 : 3);
			for(uint32_t start : block.Starts) {
				for(uint32_t i = start; i < start + 32; i += step) {
					bool useCpuAddress = i & 1;
					CpuType cpu = useCpuAddress ? block.Cpu : CpuType::SaturnMaster;
					uint32_t address = useCpuAddress ? block.Address + (usesOddAddresses ? i * 2 : i) : GetUiAddress(block.Type, block.Offset + i);

					uint8_t value = 0x80 + i;
					memory->SetMemoryValue(block.Type, block.Offset + i, value);
					debugger->GetCpuDebugger(cpu)->UpdateFrozenAddresses(address, address, true);
					bool isOk = isFrozen(cpu, address) && isFrozen(CpuType::SaturnMaster, GetUiAddress(block.Type, block.Offset + i));

					//The other bytes still change
					std::set<uint8_t> values[32];
					for(int frame = 0; frame < 4; frame++) {
						test.Run(1);
						isOk &= read(i) == value;
						if(block.Result >= 0 && i < 4) {
							isOk &= (uint8_t)(test.GetResult(block.Result) >> ((3 - i) * 8)) == value;
						}
						for(uint32_t j = 0; j < 32; j++) {
							values[j].insert(read(start + j));
						}
					}
					for(uint32_t j = 0; j < 32; j++) {
						isOk &= (values[j].size() > 1) == (start + j != i);
					}

					//A frozen value can still be changed in the memory viewer
					memory->SetMemoryValue(block.Type, block.Offset + i, value ^ 0x55);
					test.Run(2);
					isOk &= read(i) == (value ^ 0x55);

					debugger->GetCpuDebugger(cpu)->UpdateFrozenAddresses(address, address, false);
					isOk &= !isFrozen(cpu, address);
					bool hasChanged = false;
					for(int frame = 0; frame < 4; frame++) {
						test.Run(1);
						hasChanged |= read(i) != (value ^ 0x55);
					}
					isOk &= hasChanged;
					if(!isOk) {
						std::cout << "  " << block.Name << ": byte " << HexUtilities::ToHex((uint8_t)i) << "\n";
					}
					ok &= isOk;
				}
			}

			//A whole block
			uint32_t firstAddress = GetUiAddress(block.Type, block.Offset);
			uint32_t lastAddress = firstAddress + block.Starts.back() + 31;
			vector<uint8_t> expected;
			for(uint32_t i = 0; i < block.Starts.back() + 32; i++) {
				expected.push_back(read(i));
			}
			debugger->GetCpuDebugger(CpuType::SaturnMaster)->UpdateFrozenAddresses(firstAddress, lastAddress, true);
			test.Run(4);
			for(uint32_t i = 0; i < expected.size(); i++) {
				ok &= read(i) == expected[i];
			}

			//A state has other values: they are frozen, then
			std::stringstream state;
			test.Emu.Serialize(state, false, 0);
			memory->SetMemoryValue(block.Type, block.Offset, expected[0] ^ 0xFF);
			test.Run(1);
			ok &= read(0) == (expected[0] ^ 0xFF);
			test.Emu.Deserialize(state, SaveStateManager::FileFormatVersion, false);
			test.Run(2);
			ok &= read(0) == expected[0];

			debugger->GetCpuDebugger(CpuType::SaturnMaster)->UpdateFrozenAddresses(firstAddress, lastAddress, false);
			test.Run(4);
			int changes = 0;
			for(uint32_t i = 0; i < 32; i++) {
				changes += read(i) != expected[i] ? 1 : 0;
			}
			ok &= changes > 16;
			Check(string("frozen memory: ") + block.Name + mode, ok);
		}

		//Nothing stays frozen when the debugger is closed
		debugger->GetCpuDebugger(CpuType::SaturnMaster)->UpdateFrozenAddresses(0xD0040000, 0xD004000F, true);
		test.Run();
		uint32_t before = test.Read32(MemoryType::SaturnWorkRamHigh, 0x40000);
		test.Emu.StopDebugger();
		test.Run();
		Check("frozen memory: released with the debugger" + mode, test.Read32(MemoryType::SaturnWorkRamHigh, 0x40000) != before);
	}

	void CheckFrozenMemoryModes()
	{
		CheckFrozenMemory(SaturnConfigCacheMode::Auto);
		CheckFrozenMemory(SaturnConfigCacheMode::Accurate);
	}

	void CheckMemoryViewer()
	{
		TestConsole test;
		if(!LoadProgram(test, "memory")) {
			return;
		}
		Debugger* debugger = test.InitDebugger();
		MemoryDumper* memory = debugger->GetMemoryDumper();
		test.Run(20);

		//Sizes, and the same values in the memories of the processors
		bool ok = memory->GetMemorySize(MemoryType::SaturnWorkRamHigh) == 0x100000 && memory->GetMemorySize(MemoryType::SaturnWorkRamLow) == 0x100000;
		ok &= memory->GetMemorySize(MemoryType::SaturnVdp1Ram) == 0x80000 && memory->GetMemorySize(MemoryType::SaturnVdp1FrameBuffer) == 0x80000;
		ok &= memory->GetMemorySize(MemoryType::SaturnVdp2Ram) == 0x80000 && memory->GetMemorySize(MemoryType::SaturnColorRam) == 0x1000;
		ok &= memory->GetMemorySize(MemoryType::SaturnSoundRam) == 0x80000 && memory->GetMemorySize(MemoryType::SaturnBackupRam) == 0x8000;
		ok &= memory->GetMemorySize(MemoryType::SaturnBootRom) == 0x80000 && memory->GetMemorySize(MemoryType::SaturnCartRam) == 0x80000;

		vector<char> program = ReadFile(_folder / "memory.bin");
		for(uint32_t i = 0; i < 0x1000; i++) {
			ok &= memory->GetMemoryValue(MemoryType::SaturnBootRom, i) == (uint8_t)program[i];
			ok &= memory->GetMemoryValue(MemoryType::SaturnMasterMemory, i) == (uint8_t)program[i];
			ok &= memory->GetMemoryValue(MemoryType::SaturnSlaveMemory, i) == (uint8_t)program[i];
			uint8_t value = memory->GetMemoryValue(MemoryType::SaturnVdp2Ram, i);
			ok &= memory->GetMemoryValue(MemoryType::SaturnMasterMemory, 0x05E00000 + i) == value;
			ok &= memory->GetMemoryValue(MemoryType::SaturnSlaveMemory, 0x05E00000 + i) == value;
		}
		vector<uint8_t> values(0x100);
		memory->GetMemoryValues(MemoryType::SaturnVdp2Ram, 0x200, 0x2FF, values.data());
		for(uint32_t i = 0; i < 0x100; i++) {
			ok &= values[i] == (uint8_t)(i + 1); //See init_video in the program: bitmap, line 1
		}
		Check("memory viewer: values", ok);

		//Addresses
		auto isSame = [&](uint32_t address, MemoryType cpuMemory, MemoryType type, int32_t offset, bool checkReverse) {
			AddressInfo result = debugger->GetAbsoluteAddress({ (int32_t)address, cpuMemory });
			bool isOk = result.Type == type && result.Address == offset;
			if(checkReverse) {
				CpuType cpu = cpuMemory == MemoryType::SaturnM68kMemory ? CpuType::SaturnM68k : (cpuMemory == MemoryType::SaturnSlaveMemory ? CpuType::SaturnSlave : CpuType::SaturnMaster);
				AddressInfo reverse = debugger->GetRelativeAddress({ offset, type }, cpu);
				isOk &= reverse.Type == cpuMemory && (uint32_t)reverse.Address == address;
			}
			return isOk;
		};
		ok = isSame(0x06012345, MemoryType::SaturnMasterMemory, MemoryType::SaturnWorkRamHigh, 0x12345, true);
		ok &= isSame(0x26112345, MemoryType::SaturnSlaveMemory, MemoryType::SaturnWorkRamHigh, 0x12345, false);
		ok &= isSame(0x00212345, MemoryType::SaturnSlaveMemory, MemoryType::SaturnWorkRamLow, 0x12345, true);
		ok &= isSame(0x25A12345, MemoryType::SaturnMasterMemory, MemoryType::SaturnSoundRam, 0x12345, false);
		ok &= isSame(0x05A12345, MemoryType::SaturnMasterMemory, MemoryType::SaturnSoundRam, 0x12345, true);
		ok &= isSame(0x05C12345, MemoryType::SaturnMasterMemory, MemoryType::SaturnVdp1Ram, 0x12345, true);
		ok &= isSame(0x05E12345, MemoryType::SaturnMasterMemory, MemoryType::SaturnVdp2Ram, 0x12345, true);
		ok &= isSame(0x05F00345, MemoryType::SaturnMasterMemory, MemoryType::SaturnColorRam, 0x345, true);
		ok &= isSame(0x02412345, MemoryType::SaturnMasterMemory, MemoryType::None, -1, false); //The cartridge has a backup memory, not RAM
		ok &= isSame(0x04000003, MemoryType::SaturnMasterMemory, MemoryType::SaturnCartRam, 1, true);
		ok &= isSame(0x00180003, MemoryType::SaturnMasterMemory, MemoryType::SaturnBackupRam, 1, true);
		ok &= isSame(0x00012345, MemoryType::SaturnMasterMemory, MemoryType::SaturnBootRom, 0x12345, true);
		ok &= isSame(0x00012345, MemoryType::SaturnM68kMemory, MemoryType::SaturnSoundRam, 0x12345, true);
		ok &= isSame(0x25FE0000, MemoryType::SaturnMasterMemory, MemoryType::None, -1, false);
		Check("memory viewer: addresses", ok);

		//The program sees the changes at once, also in the processor's cache
		ok = test.GetResult(1) == 0x11223344 && test.GetResult(2) == 0x55667788;
		memory->SetMemoryValue(MemoryType::SaturnWorkRamHigh, 0x40001, 0xAA);
		memory->SetMemoryValue(MemoryType::SaturnMasterMemory, 0x06040002, 0xBB);
		memory->SetMemoryValue(MemoryType::SaturnSlaveMemory, 0x06040007, 0xCC);
		test.Run();
		ok &= test.GetResult(1) == 0x11AABB44 && test.GetResult(2) == 0x556677CC;
		uint8_t newValues[4] = { 1, 2, 3, 4 };
		memory->SetMemoryValues(MemoryType::SaturnWorkRamHigh, 0x40002, newValues, 4);
		test.Run();
		ok &= test.GetResult(1) == 0x11AA0102 && test.GetResult(2) == 0x030477CC;
		Check("memory viewer: changes seen by the program", ok);

		//Changes to the colors and the tiles can be seen, at once
		auto isChanged = [&](MemoryType type, uint32_t offset, uint8_t value) {
			uint8_t previousValue = test.Read8(type, offset);
			test.Run(2);
			vector<uint32_t> before = test.GetPicture();
			memory->SetMemoryValue(type, offset, value);
			test.Run(2);
			vector<uint32_t> after = test.GetPicture();
			int changes = 0;
			for(size_t i = 0; i < before.size(); i++) {
				changes += before[i] != after[i] ? 1 : 0;
			}
			bool isOk = changes > 0 && test.Read8(type, offset) == value;
			memory->SetMemoryValue(type, offset, previousValue);
			test.Run(2);
			return isOk && test.GetPicture() == before;
		};
		Check("memory viewer: color RAM", isChanged(MemoryType::SaturnColorRam, 0x0020, 0x7F));
		Check("memory viewer: VDP2 RAM", isChanged(MemoryType::SaturnVdp2Ram, 0x0DC13, 0x33));
		Check("memory viewer: VDP1 RAM", isChanged(MemoryType::SaturnVdp1Ram, 0x10101, 0x1F));
		test.Emu.StopDebugger();
	}

	//Files of saved data in the test's folder
	static fs::path GetSaveFile(string name) { return fs::path(FolderUtilities::GetSaveFolder()) / name; }

	void CheckSavedData()
	{
		fs::remove_all(FolderUtilities::GetSaveFolder());
		bool ok = true;
		for(uint32_t start = 0; start < 3; start++) {
			TestConsole test;
			if(!LoadProgram(test, "backup")) {
				return;
			}
			ok &= test.RunUntilResult(0, 1, 60);
			//Number of times that the program was started before, in the console's memory and in the cartridge
			ok &= test.GetResult(1) == start && test.GetResult(2) == start;
			ok &= (test.GetResult(4) & 0xFF) == 0x21; //Type of the cartridge: 512 KB
			if(start == 0) {
				//The files are written soon after the game has saved
				ok &= !fs::exists(GetSaveFile("disc.bkr"));
				test.Run(70);
				ok &= fs::exists(GetSaveFile("disc.bkr")) && fs::exists(GetSaveFile("disc.bcr"));
			}
		}

		//Same files as other emulators: 32 KB, 512 KB, and the console's own header
		vector<char> console = ReadFile(GetSaveFile("disc.bkr"));
		vector<char> cartridge = ReadFile(GetSaveFile("disc.bcr"));
		ok &= console.size() == 0x8000 && cartridge.size() == 0x80000;
		if(ok) {
			ok &= memcmp(console.data(), "BackUpRam Format", 16) == 0 && memcmp(cartridge.data(), "BackUpRam Format", 16) == 0;
			ok &= strcmp(console.data() + 0x1010, "SAVED BY A TEST") == 0 && strcmp(cartridge.data() + 0x1010, "SAVED BY A TEST") == 0;
			ok &= console[0x1000] == 3 && cartridge[0x1000] == 3;
		}
		Check("saved data: console and cartridge", ok);

		//Without a cartridge, and with other cartridges
		fs::remove_all(FolderUtilities::GetSaveFolder());
		static constexpr std::pair<SaturnConfigCartridge, uint32_t> cartridges[] = { { SaturnConfigCartridge::None, 0xFF }, { SaturnConfigCartridge::BackupRam, 0x21 }, { SaturnConfigCartridge::Ram1M, 0x5A }, { SaturnConfigCartridge::Ram4M, 0x5C } };
		ok = true;
		for(auto [type, id] : cartridges) {
			TestConsole test;
			test.GetConfig().Cartridge = type;
			if(!LoadProgram(test, "backup")) {
				return;
			}
			ok &= test.RunUntilResult(0, 1, 60) && (test.GetResult(4) & 0xFF) == id;
			uint32_t size = test.Emu.GetMemory(MemoryType::SaturnCartRam).Size;
			//The 1 MB cartridge has 2x 512 KB, with a hole between both parts
			ok &= size == (id == 0x21 ? 0x80000 : (id == 0x5A ? 0x280000 : (id == 0x5C ? 0x400000 : 0)));
		}
		Check("cartridges", ok);

		//A game that doesn't save anything: no files
		fs::remove_all(FolderUtilities::GetSaveFolder());
		{
			TestConsole test;
			if(!LoadProgram(test, "memory")) {
				return;
			}
			test.Run(100);
		}
		Check("saved data: no files for the other games", !fs::exists(GetSaveFile("disc.bkr")) && !fs::exists(GetSaveFile("disc.bcr")));
	}

	void CheckFiles()
	{
		//The same disc in all the formats
		bool ok = true;
		{
			std::ofstream list(_home / "list.m3u");
			list << "#EXTM3U\r\n"
				  << (_folder / "disc.cue").string() << "\r\n";
		}
		for(fs::path disc : { _folder / "disc.cue", _folder / "clone.ccd", _folder / "compressed.chd", _home / "list.m3u" }) {
			TestConsole test;
			if(!test.LoadProgram(_folder / "disc.bin", disc)) {
				Check("file format: " + disc.extension().string(), false);
				continue;
			}
			SoundRecorder sound;
			test.RunUntilResult(20, 1, 400);
			test.Run(60);
			test.Emu.GetSoundMixer()->RegisterAudioProvider(&sound);
			test.Run(60);
			test.Emu.GetSoundMixer()->UnregisterAudioProvider(&sound);

			//8 sectors with the expected data, 2 tracks, and the music (441 Hz: the signal goes above 0 441 times per second)
			uint32_t sum = 0;
			for(uint32_t sector = 16; sector < 24; sector++) {
				for(uint32_t i = 0; i < 1024; i++) {
					sum += ((sector * 0x101 + i * 7) & 0xFFFF) * (i + 1);
				}
			}
			int crossings[2] = {};
			for(size_t i = 2; i < sound.Samples.size(); i++) {
				crossings[i & 1] += sound.Samples[i - 2] <= 0 && sound.Samples[i] > 0 ? 1 : 0;
			}
			double seconds = (double)sound.Samples.size() / 2 / sound.SampleRate;
			double left = crossings[0] / seconds;
			double right = crossings[1] / seconds;
			ok = test.GetResult(4) == 8 && test.GetResult(5) == sum && std::abs(left - 441) < 5 && std::abs(right - 882) < 5;
			ok &= test.Emu.GetRomInfo().Format == RomFormat::SaturnCdRom;
			if(!ok) {
				std::cout << "  " << test.GetResult(4) << " sectors, sum " << HexUtilities::ToHex32(test.GetResult(5)) << " (expected " << HexUtilities::ToHex32(sum) << "), " << left << " Hz, " << right << " Hz\n";
			}
			Check("file format: " + disc.extension().string(), ok);
		}

		//Other discs and damaged files: not Saturn games
		ok = true;
		WriteFile(_home / "other.iso", vector<char>(2048 * 300, 0x20));
		WriteFile(_home / "empty.chd", {});
		WriteFile(_home / "text.ccd", vector<char>(100, 'A'));
		WriteFile(_home / "nothing.m3u", vector<char>(1, '\n'));
		for(string name : { "other.cue", "missing.cue" }) {
			std::ofstream cue(_home / name);
			cue << "FILE \"" << (name == "other.cue" ? "other.iso" : "nofile.iso") << "\" BINARY\r\n  TRACK 01 MODE1/2048\r\n    INDEX 01 00:00:00\r\n";
		}
		for(string name : { "other.cue", "missing.cue", "empty.chd", "text.ccd", "nothing.m3u" }) {
			TestConsole test;
			ok &= !test.Load(_home / name);
		}
		Check("other files", ok);

		//Without the BIOS
		TestConsole test;
		fs::remove(GetFirmwarePath());
		ok = !test.Load(_folder / "disc.cue");
		WriteFile(GetFirmwarePath(), vector<char>(1000, 0));
		ok &= !test.Load(_folder / "disc.cue");
		fs::remove(GetFirmwarePath());
		ok &= LoadProgram(test, "memory");
		Check("missing BIOS", ok);
	}

	void CheckDiscs()
	{
		//A game with 2 discs, which have other data after the header
		vector<char> data = ReadFile(_folder / "disc.iso");
		fs::path discs[2];
		for(int i = 0; i < 2; i++) {
			string name = "Game (Disc " + std::to_string(i + 1) + ")";
			discs[i] = _home / (name + ".cue");
			for(size_t j = 2048; j < data.size(); j++) {
				data[j] += (char)(i * (j / 2048 + 1));
			}
			WriteFile(_home / (name + ".iso"), data);
			std::ofstream cue(discs[i]);
			cue << "FILE \"" << name << ".iso\" BINARY\r\n  TRACK 01 MODE1/2048\r\n    INDEX 01 00:00:00\r\nFILE \"" << (_folder / "music.raw").string() << "\" BINARY\r\n  TRACK 02 AUDIO\r\n    PREGAP 00:02:00\r\n    INDEX 01 00:00:00\r\n";
		}

		TestConsole test;
		if(!test.LoadProgram(_folder / "disc.bin", discs[0])) {
			Check("game with 2 discs", false);
			return;
		}
		vector<string> list = test.Console->GetDiscList();
		bool ok = list.size() == 2 && fs::path(list[0]) == discs[0] && fs::path(list[1]) == discs[1];
		ok &= fs::path(test.Console->GetCurrentDisc()) == discs[0];
		ok &= test.RunUntilResult(20, 1, 400);
		uint32_t firstSum = test.GetResult(5);

		//The game sees that the drive is open, and then the new disc
		auto changeDisc = [&](int number, uint32_t reads) {
			test.Console->ChangeDisc(discs[number].string());
			ok &= fs::path(test.Console->GetCurrentDisc()) == discs[number];
			bool isOpen = false;
			for(int i = 0; i < 900 && test.GetResult(20) != reads; i++) {
				test.Run(1);
				isOpen |= ((test.GetResult(6) >> 24) & 0x0F) == 6;
			}
			ok &= isOpen && test.GetResult(20) == reads && test.GetResult(4) == 8;
			ok &= fs::path(test.Console->GetCurrentDisc()) == discs[number];
			return test.GetResult(5);
		};
		uint32_t secondSum = changeDisc(1, 2);
		ok &= secondSum != firstSum;
		Check("disc 2 in the drive", ok);

		//States know which disc is in the drive, and if it's open
		ok = true;
		std::stringstream state;
		test.Emu.Serialize(state, false, 0);
		ok &= changeDisc(0, 3) == firstSum;
		std::stringstream openState;
		test.Console->ChangeDisc(discs[1].string());
		test.Run(30);
		test.Emu.Serialize(openState, false, 0);
		ok &= test.Emu.Deserialize(state, SaveStateManager::FileFormatVersion, false) == DeserializeResult::Success;
		ok &= fs::path(test.Console->GetCurrentDisc()) == discs[1] && test.GetResult(20) == 2;
		ok &= changeDisc(0, 3) == firstSum;
		ok &= test.Emu.Deserialize(openState, SaveStateManager::FileFormatVersion, false) == DeserializeResult::Success;
		ok &= fs::path(test.Console->GetCurrentDisc()) == discs[1];
		ok &= test.RunUntilResult(20, 4, 900) && test.GetResult(5) == secondSum;
		Check("discs in save states", ok);

		//Both discs use the same saved data
		fs::remove_all(FolderUtilities::GetSaveFolder());
		ok = true;
		for(uint32_t start = 0; start < 4; start++) {
			TestConsole other;
			ok &= other.LoadProgram(_folder / "backup.bin", discs[start % 2]);
			ok &= ok && other.RunUntilResult(0, 1, 60) && other.GetResult(1) == start && other.GetResult(2) == start;
		}
		ok &= fs::exists(GetSaveFile("Game (Disc 1).bkr")) && fs::exists(GetSaveFile("Game (Disc 1).bcr"));
		ok &= !fs::exists(GetSaveFile("Game (Disc 2).bkr")) && !fs::exists(GetSaveFile("Game (Disc 2).bcr"));
		Check("both discs: same saved data", ok);

		//A file that isn't there: the drive is empty, the game goes on. (The first console needs its BIOS again after the others.)
		fs::copy_file(_folder / "disc.bin", GetFirmwarePath(), fs::copy_options::overwrite_existing);
		test.Console->ChangeDisc((_home / "no such file.cue").string());
		test.Run(200);
		uint32_t frame = test.GetResult(0);
		test.Run(10);
		Check("missing disc", test.GetResult(0) > frame);
	}

	struct Recording
	{
		vector<uint32_t> Pictures;
		vector<uint32_t> Ram;
		vector<int16_t> Sound;

		bool operator==(const Recording& other) const { return Pictures == other.Pictures && Ram == other.Ram && Sound == other.Sound; }
	};

	//skipFirstPicture: an interlaced picture needs the lines of the one before
	static Recording Record(TestConsole& test, int frames, bool skipFirstPicture = false)
	{
		Recording result;
		SoundRecorder sound;
		test.Emu.GetSoundMixer()->RegisterAudioProvider(&sound);
		for(int i = 0; i < frames; i++) {
			test.Run(1);
			result.Pictures.push_back(i == 0 && skipFirstPicture ? 0 : GetChecksum(test.GetPicture()));
			result.Ram.push_back(GetRamChecksum(test));
		}
		test.Emu.GetSoundMixer()->UnregisterAudioProvider(&sound);
		result.Sound = sound.Samples;
		return result;
	}

	void CheckSaveStates()
	{
		for(string program : { "picture320", "picture704", "input", "disc", "sound", "processors", "writes" }) {
			fs::remove_all(FolderUtilities::GetSaveFolder());
			bool ok = true;
			bool isInterlaced = program == "picture704";
			std::stringstream state;
			Recording expected;
			{
				TestConsole test;
				if(!LoadProgram(test, program)) {
					return;
				}
				test.Run(program == "disc" ? 180 : 47);
				test.Emu.Serialize(state, false, 0);
				expected = Record(test, 40, isInterlaced);

				//The same console, later
				state.seekg(0);
				ok &= test.Emu.Deserialize(state, SaveStateManager::FileFormatVersion, false) == DeserializeResult::Success;
				ok &= Record(test, 40, isInterlaced) == expected;
			}

			//Another console
			TestConsole test;
			if(!LoadProgram(test, program)) {
				return;
			}
			state.clear();
			state.seekg(0);
			ok &= test.Emu.Deserialize(state, SaveStateManager::FileFormatVersion, false) == DeserializeResult::Success;
			ok &= Record(test, 40, isInterlaced) == expected;
			Check("save states: " + program, ok);
		}

		//2 consoles, each one runs a few frames, then the other: they must not change each other
		TestConsole first;
		TestConsole second;
		bool ok = LoadProgram(first, "processors");
		Recording expected = Record(first, 60);
		ok &= LoadProgram(first, "processors") && LoadProgram(second, "processors");
		Recording results[2];
		int counts[2] = {};
		for(int i = 0; counts[0] < 60 || counts[1] < 60; i++) {
			TestConsole& test = i % 2 ? second : first;
			int frames = std::min(60 - counts[i % 2], 1 + i % 7);
			Recording result = Record(test, frames);
			Recording& target = results[i % 2];
			target.Pictures.insert(target.Pictures.end(), result.Pictures.begin(), result.Pictures.end());
			target.Ram.insert(target.Ram.end(), result.Ram.begin(), result.Ram.end());
			target.Sound.insert(target.Sound.end(), result.Sound.begin(), result.Sound.end());
			counts[i % 2] += frames;
		}
		ok &= results[0] == expected && results[1] == expected;
		Check("2 consoles in turns", ok);

		//A state of a game that isn't this one, or a damaged one
		std::stringstream state;
		first.Emu.Serialize(state, false, 0);
		string data = state.str();
		data.resize(data.size() / 2);
		std::stringstream damaged(data);
		first.Emu.Deserialize(damaged, SaveStateManager::FileFormatVersion, false);
		first.Run(5);
		state.seekg(0);
		ok = first.Emu.Deserialize(state, SaveStateManager::FileFormatVersion, false) == DeserializeResult::Success;
		first.Run(5);
		Check("damaged save state", ok);
	}

	void CheckReset()
	{
		TestConsole test;
		if(!LoadProgram(test, "memory")) {
			return;
		}
		test.Run(60);
		bool ok = test.GetResult(0) > 40;
		test.Console->Reset();
		test.Run(5);
		ok &= test.GetResult(0) < 20;
		test.Run(60);
		ok &= test.GetResult(0) > 40 && test.GetResult(1) == 0x11223344;
		Check("reset", ok);
	}

	void CheckPictures()
	{
		struct Mode
		{
			const char* Program;
			uint32_t Width;
			uint32_t Height;
		};
		static constexpr Mode modes[] = { { "picture320", 320, 224 }, { "picture352", 352, 240 }, { "picture640", 640, 448 }, { "picture704", 704, 448 } };
		for(const Mode& mode : modes) {
			TestConsole test;
			if(!LoadProgram(test, mode.Program)) {
				return;
			}
			test.Run(60);
			PpuFrameInfo frame = test.Console->GetPpuFrame();
			bool ok = frame.Width == mode.Width && frame.Height == mode.Height;
			vector<uint32_t> picture = test.GetPicture();
			std::set<uint32_t> colors(picture.begin(), picture.end());
			ok &= colors.size() > 100;

			//All the video settings give a picture of the same size, or 2x larger when the pixels are blended
			for(int i = 0; i < 4; i++) {
				test.GetConfig().DeinterlaceMode = (SaturnConfigDeinterlaceMode)i;
				test.GetConfig().TransparentMeshes = i & 1;
				test.GetConfig().BlendPixels = i & 2;
				test.Run(4);
				frame = test.Console->GetPpuFrame();
				uint32_t scale = (i & 2) && mode.Width <= 352 ? 2 : 1;
				if(frame.Width != mode.Width * scale || frame.Height != mode.Height * scale) {
					std::cout << "  " << mode.Program << ", setting " << i << ": " << frame.Width << "x" << frame.Height << "\n";
					ok = false;
				}
			}
			Check(string("picture: ") + mode.Program, ok);
		}
	}

	template<typename T>
	static bool WaitFor(T condition, int seconds = 20)
	{
		for(int i = 0; i < seconds * 200; i++) {
			if(condition()) {
				return true;
			}
			std::this_thread::sleep_for(std::chrono::duration<int, std::milli>(5));
		}
		return false;
	}

	void CheckRunningGame()
	{
		TestConsole test;
		test.Emu._isRunAheadFrame = false;
		if(!LoadProgram(test, "writes", true)) {
			return;
		}

		auto isRunning = [&]() {
			uint32_t frame = test.Emu.GetFrameCount();
			return WaitFor([&]() { return test.Emu.GetFrameCount() > frame + 5; });
		};
		bool ok = isRunning();

		//The memory viewer's windows, while the game runs
		Debugger* debugger = test.InitDebugger();
		MemoryDumper* memory = debugger->GetMemoryDumper();
		ok &= isRunning();
		for(int i = 0; i < 50; i++) {
			debugger->GetCpuDebugger(CpuType::SaturnMaster)->UpdateFrozenAddresses(0xD0040000, 0xD0040000, true);
			memory->SetMemoryValue(MemoryType::SaturnWorkRamHigh, 0x40000, i);
			ok &= isRunning() && memory->GetMemoryValue(MemoryType::SaturnWorkRamHigh, 0x40000) == i;
			debugger->GetCpuDebugger(CpuType::SaturnMaster)->UpdateFrozenAddresses(0xD0040000, 0xD0040000, false);
		}
		Check("running game: memory viewer", ok);

		//Pause, one frame, and go on
		ok = true;
		test.Emu.Pause();
		ok &= WaitFor([&]() { return debugger->IsPaused(); });
		uint32_t frame = test.Emu.GetFrameCount();
		std::this_thread::sleep_for(std::chrono::duration<int, std::milli>(100));
		ok &= test.Emu.GetFrameCount() == frame;
		debugger->Step(CpuType::SaturnMaster, 1, StepType::PpuFrame);
		ok &= WaitFor([&]() { return test.Emu.GetFrameCount() == frame + 1; });
		std::this_thread::sleep_for(std::chrono::duration<int, std::milli>(100));
		ok &= test.Emu.GetFrameCount() == frame + 1;
		test.Emu.Resume();
		ok &= isRunning();
		Check("running game: pause", ok);

		//Save states
		string stateFile = (fs::path(FolderUtilities::GetHomeFolder()) / "test.mss").string();
		ok = test.Emu.GetSaveStateManager()->SaveState(stateFile);
		frame = test.Emu.GetFrameCount();
		ok &= isRunning() && isRunning() && isRunning();
		uint32_t later = test.Emu.GetFrameCount();
		ok &= test.Emu.GetSaveStateManager()->LoadState(stateFile);
		ok &= later > frame + 10 && test.Emu.GetFrameCount() < frame + 10;
		ok &= isRunning();
		Check("running game: save states", ok);
		test.Emu.StopDebugger();
		ok = isRunning();
		Check("running game: debugger closed", ok);

		//Rewind
		test.Emu.GetSettings()->GetPreferences().RewindBufferSize = 100;
		uint32_t startFrame = test.Emu.GetFrameCount();
		ok = WaitFor([&]() { return test.Emu.GetFrameCount() > startFrame + 300; }, 60);
		uint32_t lastFrame = test.Emu.GetFrameCount();
		test.Emu.GetRewindManager()->StartRewinding();
		ok &= WaitFor([&]() { return test.Emu.GetFrameCount() < lastFrame - 200; }, 60);
		test.Emu.GetRewindManager()->StopRewinding();
		ok &= WaitFor([&]() { return !test.Emu.GetRewindManager()->IsRewinding(); });
		ok &= test.Emu.GetFrameCount() < lastFrame - 50 && isRunning();
		test.Emu.GetSettings()->GetPreferences().RewindBufferSize = 0;
		Check("running game: rewind", ok);

		//Reset, power cycle, then another game
		ok = isRunning();
		frame = test.Emu.GetFrameCount();
		test.InitDebugger();
		test.Emu.ReloadRom(true);
		ok &= isRunning() && test.Emu.GetFrameCount() < frame;
		ok &= LoadProgram(test, "picture320", true) && isRunning();
		test.Emu.StopDebugger();
		ok &= isRunning();

		//A second console while the first one runs, like the history viewer
		{
			TestConsole second;
			ok &= second.Load(_folder / "disc.cue");
			for(int i = 0; i < 20; i++) {
				second.Run(1);
			}
			ok &= second.GetResult(0) > 0;
			ok &= isRunning();
		}
		ok &= isRunning();
		test.Emu.Stop(false);
		Check("running game: power cycle, other game, second console", ok);
	}

	void CheckDebugger()
	{
		for(bool accurateCache : { false, true }) {
			DebuggerChecker checker([&](string name, bool ok) { Check(name, ok); });
			checker.Run(_folder, accurateCache);
		}
	}

	void CheckInstructionAddresses()
	{
		EffectiveAddressChecker checker;
		bool ok = true;
		for(string program : { "debug", "processors", "writes", "picture320", "memory", "input" }) {
			ok &= checker.Run(_folder / (program + ".bin"), _folder / "disc.cue", FolderUtilities::GetFirmwareFolder(), 30);
		}
		string missing = checker.GetMissingInstructions();
		if(!missing.empty()) {
			std::cout << "  instructions that weren't checked:\n"
						 << missing;
		}
		Check("debugger: addresses used by the instructions", ok && !checker.HasError() && missing.empty());
	}

public:
	FeatureChecks(fs::path folder, fs::path home) : _folder(folder), _home(home) {}

	int Run(const vector<string>& parts)
	{
		auto run = [&](const char* name, void (FeatureChecks::*check)()) {
			if(parts.empty() || std::find(parts.begin(), parts.end(), name) != parts.end()) {
				(this->*check)();
			}
		};

		KeyManager::RegisterKeyManager(&_keys);
		run("input", &FeatureChecks::CheckButtons);
		run("input", &FeatureChecks::CheckKeys);
		run("input", &FeatureChecks::CheckMouse);
		run("input", &FeatureChecks::CheckLightGun);
		run("pictures", &FeatureChecks::CheckPictures);
		run("cheats", &FeatureChecks::CheckCheats);
		run("freeze", &FeatureChecks::CheckFrozenMemoryModes);
		run("memory", &FeatureChecks::CheckMemoryViewer);
		run("files", &FeatureChecks::CheckSavedData);
		run("files", &FeatureChecks::CheckFiles);
		run("discs", &FeatureChecks::CheckDiscs);
		run("states", &FeatureChecks::CheckSaveStates);
		run("states", &FeatureChecks::CheckReset);
		run("thread", &FeatureChecks::CheckRunningGame);
		run("debugger", &FeatureChecks::CheckDebugger);
		run("addresses", &FeatureChecks::CheckInstructionAddresses);
		KeyManager::RegisterKeyManager(nullptr);
		return _failures == 0 ? 0 : 1;
	}
};
