#include "pch.h"
#include "Lynx/LynxConsole.h"
#include "Lynx/LynxApu.h"
#include "Lynx/LynxBootRom.h"
#include "Lynx/LynxCart.h"
#include "Lynx/LynxControlManager.h"
#include "Lynx/LynxCpu.h"
#include "Lynx/LynxDefaultVideoFilter.h"
#include "Lynx/LynxMemoryManager.h"
#include "Lynx/LynxMikey.h"
#include "Lynx/LynxSuzy.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Shared/EventType.h"
#include "Shared/FirmwareHelper.h"
#include "Shared/MessageManager.h"
#include "Shared/NotificationManager.h"
#include "Shared/RenderedFrame.h"
#include "Shared/RewindManager.h"
#include "Shared/SystemActionManager.h"
#include "Shared/Video/VideoDecoder.h"
#include "Utilities/Serializer.h"
#include "Utilities/VirtualFile.h"

LynxConsole::LynxConsole(Emulator* emu)
{
	_emu = emu;
}

LynxConsole::~LynxConsole()
{
	delete[] _workRam;
	delete[] _bootRom;
}

LoadRomResult LynxConsole::LoadRom(VirtualFile& romFile)
{
	vector<uint8_t> romData;
	romFile.ReadFile(romData);
	if(romData.empty() || !LynxGameInfo::Load(romData, _gameInfo)) {
		return LoadRomResult::Failure;
	} else if(_gameInfo.Type != LynxRomType::Homebrew && romFile.GetFileExtension() == ".o") {
		//.o files are programs, not cartridges
		return LoadRomResult::Failure;
	}

	if(_gameInfo.UsesSdCard) {
		MessageManager::DisplayMessage("Warning", "The cartridge's SD card is not supported.");
	}

	_bootRom = new uint8_t[LynxBootRom::Size];
	vector<uint8_t> bootRom;
	bool useBootRom = _gameInfo.Type == LynxRomType::Cartridge && _emu->GetSettings()->GetLynxConfig().UseBootRom && FirmwareHelper::LoadLynxBootRom(_emu, bootRom);
	if(useBootRom) {
		memcpy(_bootRom, bootRom.data(), LynxBootRom::Size);
	} else {
		LynxBootRom::Create(_bootRom);
	}
	_emu->RegisterMemory(MemoryType::LynxBootRom, _bootRom, LynxBootRom::Size);

	_workRam = new uint8_t[LynxMemoryManager::WorkRamSize];
	_emu->GetSettings()->InitializeRam(_emu->GetSettings()->GetLynxConfig().RamPowerOnState, _workRam, LynxMemoryManager::WorkRamSize);
	_emu->RegisterMemory(MemoryType::LynxWorkRam, _workRam, LynxMemoryManager::WorkRamSize);

	_cpu.reset(new LynxCpu());
	_apu.reset(new LynxApu(_emu));
	_cart.reset(new LynxCart(_emu, this, _gameInfo, romData));
	_controlManager.reset(new LynxControlManager(_emu, this));
	_suzy.reset(new LynxSuzy(_cart.get(), _controlManager.get()));
	_mikey.reset(new LynxMikey(_emu, this, _apu.get(), _cart.get()));
	_memoryManager.reset(new LynxMemoryManager(_emu, this, _workRam, _bootRom, !useBootRom));

	_cpu->Init(_emu, _memoryManager.get());
	_memoryManager->Init(_cpu.get(), _suzy.get(), _mikey.get(), _cart.get());
	_suzy->Init(_cpu.get(), _mikey.get(), _workRam);
	_mikey->Init(_cpu.get(), _suzy.get(), _memoryManager.get(), _workRam);

	_cart->LoadBattery();
	_cpu->Reset();

	if(_gameInfo.Type == LynxRomType::Homebrew) {
		StartHomebrew(romData);
	} else if(_gameInfo.Type == LynxRomType::Headerless) {
		vector<uint8_t> encryptedLoader(romData.begin() + _gameInfo.LoaderOffset, romData.end());
		vector<uint8_t> loader = LoadFirstProgram(encryptedLoader);
		if(loader.empty()) {
			return LoadRomResult::Failure;
		}
		StartHomebrew(loader);
	}
	return LoadRomResult::Success;
}

vector<uint8_t> LynxConsole::LoadFirstProgram(vector<uint8_t>& data)
{
	//The first byte is 256 - the number of encrypted blocks
	uint32_t blockCount = 256 - data[0];
	uint32_t size = blockCount * LynxBootRom::EncryptedBlockSize;
	if(blockCount > LynxBootRom::MaxBlockCount || data.size() < size + 1) {
		return {};
	}
	return LynxBootRom::DecryptLoader(vector<uint8_t>(data.begin() + 1, data.begin() + 1 + size));
}

void LynxConsole::ProcessBootRomCall(uint16_t addr)
{
	if(addr == LynxBootRom::StartAddress) {
		memset(_workRam, 0, LynxMemoryManager::WorkRamSize);
		_workRam[0x05] = 0x00;
		_workRam[0x06] = 0x02;
		InitMikeyRegisters();
	} else if(addr == LynxBootRom::DecryptAddress) {
		vector<uint8_t> data;
		data.push_back(_cart->Read(0));
		uint32_t blockCount = 256 - data[0];
		if(blockCount <= LynxBootRom::MaxBlockCount) {
			for(uint32_t i = 0; i < blockCount * LynxBootRom::EncryptedBlockSize; i++) {
				data.push_back(_cart->Read(0));
			}
		}

		vector<uint8_t> loader = LoadFirstProgram(data);
		if(loader.empty()) {
			MessageManager::DisplayMessage("Error", "The start of the cartridge is invalid.");
		}

		uint16_t target = _workRam[0x05] | (_workRam[0x06] << 8);
		for(uint8_t value : loader) {
			_workRam[target++] = value;
		}

		LynxCpuState& state = _cpu->GetState();
		state.A = 0;
		state.X = 0;
		state.Y = 2;
		state.PS = M6502Flags::Reserved | M6502Flags::Interrupt | M6502Flags::Zero;
	}
}

void LynxConsole::InitMikeyRegisters()
{
	static constexpr uint8_t registers[13][2] = {
		{ 0x00, 0x9E }, //Timer 0: 159 microseconds per line
		{ 0x01, 0x18 },
		{ 0xA0, 0x00 }, //Colors
		{ 0xB0, 0x00 },
		{ 0xAF, 0x0E },
		{ 0xBF, 0x3E },
		{ 0x08, 0x68 }, //Timer 2: 105 lines
		{ 0x09, 0x1F },
		{ 0x93, 0x29 },
		{ 0x94, 0x00 }, //Picture at $2000
		{ 0x95, 0x20 },
		{ 0x92, 0x0D },
		{ 0x90, 0x00 }
	};
	for(auto& reg : registers) {
		_mikey->Write(reg[0], reg[1]);
	}
}

void LynxConsole::StartHomebrew(vector<uint8_t>& program)
{
	memset(_workRam, 0, LynxMemoryManager::WorkRamSize);
	uint16_t target = _gameInfo.LoadAddress;
	for(uint8_t value : program) {
		_workRam[target++] = value;
	}

	LynxCpuState& state = _cpu->GetState();
	state.A = 0;
	state.X = 0;
	state.Y = 0;
	state.SP = 0xFF;
	state.PS = M6502Flags::Reserved | M6502Flags::Interrupt;
	state.PC = _gameInfo.LoadAddress;

	InitMikeyRegisters();
	_mikey->Write(0x92, 0x09);
	for(uint8_t addr = 0xA0; addr < 0xC0; addr++) {
		_mikey->Write(addr, 0x00);
	}

	//The program can use the memory that is normally hidden by the boot ROM
	_memoryManager->SetMapCtl(0x0C);
}

void LynxConsole::Reset()
{
	//The console has no reset button: behave like power cycle
	_emu->ReloadRom(true);
}

void LynxConsole::RunFrame()
{
	uint32_t frame = _mikey->GetFrameCount();
	uint64_t startClock = _memoryManager->GetMasterClock();
	while(frame == _mikey->GetFrameCount()) {
		_cpu->Exec();
		if(_memoryManager->GetMasterClock() - startClock > MaxFrameLength) {
			_mikey->ForceEndOfFrame();
		}
	}
	_apu->PlayQueuedAudio(_mikey->GetClock());
}

void LynxConsole::ProcessEndOfFrame(uint16_t* frameBuffer, uint32_t& frameCount)
{
	_emu->ProcessEvent(EventType::EndFrame, CpuType::Lynx);
	frameCount++;

	_emu->GetNotificationManager()->SendNotification(ConsoleNotificationType::PpuFrameDone);

	RenderedFrame frame(frameBuffer, LynxMikey::ScreenWidth, LynxMikey::ScreenHeight, 1.0, frameCount, _controlManager->GetPortStates());
	bool rewinding = _emu->GetRewindManager()->IsRewinding();
	_emu->GetVideoDecoder()->UpdateFrame(frame, rewinding, rewinding);

	if(!_mikey->IsPoweredOn()) {
		//Games turn the console off when nobody plays for a few minutes: turn it on again
		_emu->GetSystemActionManager()->PowerCycle();
	}

	_emu->ProcessEndOfFrame();
	_controlManager->UpdateControlDevices();
	_controlManager->UpdateInputState();
}

void LynxConsole::SaveBattery()
{
	if(_cart) {
		_cart->SaveBattery();
	}
}

BaseControlManager* LynxConsole::GetControlManager()
{
	return _controlManager.get();
}

ConsoleRegion LynxConsole::GetRegion()
{
	return ConsoleRegion::Ntsc;
}

ConsoleType LynxConsole::GetConsoleType()
{
	return ConsoleType::Lynx;
}

vector<CpuType> LynxConsole::GetCpuTypes()
{
	return { CpuType::Lynx };
}

RomFormat LynxConsole::GetRomFormat()
{
	return RomFormat::Lynx;
}

double LynxConsole::GetFps()
{
	return _mikey->GetFps();
}

BaseVideoFilter* LynxConsole::GetVideoFilter(bool getDefaultFilter)
{
	return new LynxDefaultVideoFilter(_emu);
}

void LynxConsole::GetScreenRotationOverride(uint32_t& rotation)
{
	if(_emu->GetSettings()->GetLynxConfig().AutoRotate) {
		switch(_gameInfo.Rotation) {
			case LynxRotation::None: break;
			case LynxRotation::Left: rotation = 270; break;
			case LynxRotation::Right: rotation = 90; break;
			case LynxRotation::UpsideDown: rotation = 180; break;
		}
	}
}

PpuFrameInfo LynxConsole::GetPpuFrame()
{
	LynxMikeyState& state = _mikey->GetState();
	PpuFrameInfo frame = {};
	frame.FirstScanline = 0;
	frame.FrameCount = state.FrameCount;
	frame.Width = LynxMikey::ScreenWidth;
	frame.Height = LynxMikey::ScreenHeight;
	frame.ScanlineCount = state.LineCount;
	frame.CycleCount = _mikey->GetCyclesPerLine();
	frame.FrameBufferSize = frame.Width * frame.Height * sizeof(uint16_t);
	frame.FrameBuffer = (uint8_t*)_mikey->GetScreenBuffer();
	return frame;
}

uint32_t LynxConsole::GetFrameCount()
{
	return _mikey->GetFrameCount();
}

uint64_t LynxConsole::GetMasterClock()
{
	return _memoryManager->GetMasterClock();
}

uint32_t LynxConsole::GetMasterClockRate()
{
	return 16000000;
}

AudioTrackInfo LynxConsole::GetAudioTrackInfo()
{
	return {};
}

void LynxConsole::ProcessAudioPlayerAction(AudioPlayerActionParams p)
{
}

AddressInfo LynxConsole::GetAbsoluteAddress(uint32_t relAddress)
{
	return _memoryManager->GetAbsoluteAddress((uint16_t)relAddress);
}

AddressInfo LynxConsole::GetAbsoluteAddress(AddressInfo& relAddress)
{
	return GetAbsoluteAddress(relAddress.Address);
}

AddressInfo LynxConsole::GetRelativeAddress(AddressInfo& absAddress, CpuType cpuType)
{
	return { _memoryManager->GetRelativeAddress(absAddress), MemoryType::LynxMemory };
}

LynxState LynxConsole::GetState()
{
	LynxState state = {};
	state.Cpu = _cpu->GetState();
	state.Suzy = _suzy->GetState();
	state.Mikey = _mikey->GetState();
	state.Cart = _cart->GetState();
	if(_cart->GetEeprom()) {
		state.Eeprom = _cart->GetEeprom()->GetState();
	}
	state.MemoryManager = _memoryManager->GetState();
	return state;
}

void LynxConsole::GetConsoleState(BaseState& state, ConsoleType consoleType)
{
	(LynxState&)state = GetState();
}

void LynxConsole::Serialize(Serializer& s)
{
	SV(_cpu);
	SV(_suzy);
	SV(_mikey);
	SV(_apu);
	SV(_cart);
	SV(_controlManager);
	SV(_memoryManager);
}
