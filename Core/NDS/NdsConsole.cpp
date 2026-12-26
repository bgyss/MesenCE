#include "pch.h"
#include <ctime>
#include "NDS/NdsConsole.h"
#include "NDS/NdsControlManager.h"
#include "NDS/NdsDefaultVideoFilter.h"
#include "NDS/Debugger/NdsDebugger.h"
#include "Debugger/Debugger.h"
#include "Debugger/ITraceLogger.h"
#include "Debugger/ScriptManager.h"
#include "Shared/BatteryManager.h"
#include "Shared/CheatManager.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Shared/EventType.h"
#include "Shared/MemoryOperationType.h"
#include "Shared/MessageManager.h"
#include "Shared/NotificationManager.h"
#include "Shared/RenderedFrame.h"
#include "Shared/RewindManager.h"
#include "Shared/Audio/SoundMixer.h"
#include "Shared/Video/VideoDecoder.h"
#include "Utilities/HexUtilities.h"
#include "Utilities/Serializer.h"
#include "Utilities/StringUtilities.h"
#include "Utilities/VirtualFile.h"

NdsConsole::NdsConsole(Emulator* emu)
{
	_emu = emu;
	_frameBuffer = new uint32_t[NdsCore::ScreenWidth * NdsCore::ScreenHeight * 2];
	memset(_frameBuffer, 0, NdsCore::ScreenWidth * NdsCore::ScreenHeight * 2 * sizeof(uint32_t));
	_frameSize = { NdsCore::ScreenWidth, NdsCore::ScreenHeight * 2 };
	_audioBuffer.resize(4096 * 2);
}

NdsConsole::~NdsConsole()
{
	delete[] _frameBuffer;
}

LoadRomResult NdsConsole::LoadRom(VirtualFile& romFile)
{
	vector<uint8_t>& romData = romFile.GetData();
	if(romData.size() < 0x1000) {
		return LoadRomResult::Failure;
	}

	LogRomInfo(romData, romFile);
	if(romData[0x12] == 0x03) {
		MessageManager::DisplayMessage("Error", "This game only works on a DSi, which isn't supported.");
		return LoadRomResult::Failure;
	}
	if(IsEncrypted(romData)) {
		MessageManager::DisplayMessage("Error", "The file of this game is encrypted. Only decrypted files are supported.");
		return LoadRomResult::Failure;
	}

	NdsUserSettings userSettings;
	InitUserSettings(userSettings);

	vector<uint8_t> saveData = _emu->GetBatteryManager()->LoadBattery(".sav");
	_core = NdsCore::Create(this, romData.data(), (uint32_t)romData.size(), saveData, userSettings);
	if(!_core) {
		return LoadRomResult::Failure;
	}

	RegisterMemory(NdsMemoryId::MainRam, MemoryType::NdsMainRam);
	RegisterMemory(NdsMemoryId::SharedWram, MemoryType::NdsSharedWram);
	RegisterMemory(NdsMemoryId::Arm7Wram, MemoryType::NdsArm7Wram);
	RegisterMemory(NdsMemoryId::Itcm, MemoryType::NdsItcm);
	RegisterMemory(NdsMemoryId::Dtcm, MemoryType::NdsDtcm);
	RegisterMemory(NdsMemoryId::PaletteRam, MemoryType::NdsPaletteRam);
	RegisterMemory(NdsMemoryId::VideoRam, MemoryType::NdsVideoRam);
	RegisterMemory(NdsMemoryId::SpriteRam, MemoryType::NdsSpriteRam);
	RegisterMemory(NdsMemoryId::PrgRom, MemoryType::NdsPrgRom);
	RegisterMemory(NdsMemoryId::SaveRam, MemoryType::NdsSaveRam);
	RegisterMemory(NdsMemoryId::Arm9Bios, MemoryType::NdsArm9BootRom);
	RegisterMemory(NdsMemoryId::Arm7Bios, MemoryType::NdsArm7BootRom);

	_controlManager.reset(new NdsControlManager(_emu));
	_threaded3D = false;
	UpdateCheats();
	return LoadRomResult::Success;
}

bool NdsConsole::IsEncrypted(vector<uint8_t>& romData)
{
	//The first 2 KB of a game's program are encrypted in the cartridge. The key is in the console's BIOS, which isn't used here.
	//The files of games are normally decrypted: the first 8 bytes are then FF DE FF E7 FF DE FF E7.
	constexpr uint32_t start = 0x4000;
	constexpr uint32_t end = 0x8000;
	constexpr uint32_t encryptedSize = 0x800;
	uint32_t programOffset = romData[0x20] | (romData[0x21] << 8) | (romData[0x22] << 16) | (romData[0x23] << 24);
	if(programOffset != start || romData.size() < end || memcmp(&romData[start], "\xFF\xDE\xFF\xE7", 4) == 0) {
		return false;
	}

	//Encrypted data only has about 8 zeros in 2 KB, a homebrew program has many more
	if(std::count(romData.begin() + start, romData.begin() + start + encryptedSize, 0) >= 32) {
		return false;
	}

	//The checksum in the header is the one of the encrypted data
	uint16_t crc = 0xFFFF;
	for(uint32_t i = start; i < end; i++) {
		crc ^= romData[i];
		for(int j = 0; j < 8; j++) {
			crc = (crc >> 1) ^ ((crc & 1) ? 0xA001 : 0);
		}
	}
	return crc == (romData[0x6C] | (romData[0x6D] << 8));
}

void NdsConsole::LogRomInfo(vector<uint8_t>& romData, VirtualFile& romFile)
{
	MessageManager::Log("-----------------------------");
	MessageManager::Log("File: " + romFile.GetFileName());
	MessageManager::Log("Title: " + StringUtilities::GetString(&romData[0], 12));
	MessageManager::Log("Game Code: " + StringUtilities::GetString(&romData[0x0C], 4));
	MessageManager::Log("Maker Code: " + StringUtilities::GetString(&romData[0x10], 2));
	MessageManager::Log("Size: " + std::to_string(romData.size() / 1024) + " KB");
	MessageManager::Log("-----------------------------");
}

void NdsConsole::InitUserSettings(NdsUserSettings& settings)
{
	NdsConfig& cfg = _emu->GetSettings()->GetNdsConfig();
	settings.Language = (NdsLanguage)cfg.Language;
	settings.FavoriteColor = cfg.FavoriteColor;
	settings.BirthdayMonth = cfg.BirthdayMonth;
	settings.BirthdayDay = cfg.BirthdayDay;

	//The DS's clock is set to the current date and time. Movies need to start at the same time as when they were recorded.
	std::time_t now = std::time(nullptr);
	std::tm tm;
#ifdef _WIN32
	localtime_s(&tm, &now);
#else
	localtime_r(&now, &tm);
#endif

	vector<uint8_t> time = { (uint8_t)(tm.tm_year % 100), (uint8_t)(tm.tm_mon + 1), (uint8_t)tm.tm_mday, (uint8_t)tm.tm_hour, (uint8_t)tm.tm_min, (uint8_t)tm.tm_sec };
	if(_emu->GetSettings()->CheckFlag(EmulationFlags::TestMode)) {
		//Recorded tests must be reproducible
		time = { 10, 1, 1, 12, 0, 0 };
	}
	time = _emu->GetBatteryManager()->GetStartData(".rtc", time);
	if(time.size() >= 6) {
		settings.DateTime = { 2000 + time[0], time[1], time[2], time[3], time[4], time[5] };
	}
}

MemoryType NdsConsole::GetMemoryType(NdsMemoryId id)
{
	switch(id) {
		case NdsMemoryId::MainRam: return MemoryType::NdsMainRam;
		case NdsMemoryId::SharedWram: return MemoryType::NdsSharedWram;
		case NdsMemoryId::Arm7Wram: return MemoryType::NdsArm7Wram;
		case NdsMemoryId::Itcm: return MemoryType::NdsItcm;
		case NdsMemoryId::Dtcm: return MemoryType::NdsDtcm;
		case NdsMemoryId::PaletteRam: return MemoryType::NdsPaletteRam;
		case NdsMemoryId::VideoRam: return MemoryType::NdsVideoRam;
		case NdsMemoryId::SpriteRam: return MemoryType::NdsSpriteRam;
		case NdsMemoryId::PrgRom: return MemoryType::NdsPrgRom;
		case NdsMemoryId::SaveRam: return MemoryType::NdsSaveRam;
		case NdsMemoryId::Arm9Bios: return MemoryType::NdsArm9BootRom;
		case NdsMemoryId::Arm7Bios: return MemoryType::NdsArm7BootRom;
		default: return MemoryType::None;
	}
}

NdsMemoryId NdsConsole::GetMemoryId(MemoryType type)
{
	for(int i = 0; i < (int)NdsMemoryId::Count; i++) {
		if(type != MemoryType::None && GetMemoryType((NdsMemoryId)i) == type) {
			return (NdsMemoryId)i;
		}
	}
	return NdsMemoryId::None;
}

void NdsConsole::RegisterMemory(NdsMemoryId id, MemoryType type)
{
	uint32_t size = 0;
	uint8_t* memory = _core->GetMemory(id, size);
	if(memory && size > 0) {
		_emu->RegisterMemory(type, memory, size);
	}
}

void NdsConsole::Reset()
{
	//The console has no reset button, behave like power cycle
	_emu->ReloadRom(true);
}

bool NdsConsole::NeedInstructionHooks(CpuType cpuType)
{
	//Games are much slower when the debugger is called before each instruction: only do it for the tools that need it
	Debugger* debugger = _emu->InternalGetDebugger();
	if(!debugger) {
		return false;
	}

	EmuSettings* settings = _emu->GetSettings();
	return (
		settings->CheckDebuggerFlag(cpuType == CpuType::NdsArm9 ? DebuggerFlags::NdsArm9DebuggerEnabled : DebuggerFlags::NdsArm7DebuggerEnabled) ||
		settings->CheckDebuggerFlag(DebuggerFlags::ProcessorToolsEnabled) ||
		debugger->GetTraceLogger(cpuType)->IsEnabled() ||
		debugger->GetCpuDebugger(cpuType)->IsStepBackRequested() ||
		debugger->GetScriptManager()->HasCpuMemoryCallbacks());
}

void NdsConsole::UpdateSettings()
{
	//The debugger always uses the main processor (ARM9) to stop between two instructions
	_instructionHooks[1] = NeedInstructionHooks(CpuType::NdsArm7);
	_instructionHooks[0] = NeedInstructionHooks(CpuType::NdsArm9) || _instructionHooks[1];
	_core->SetHooks(_instructionHooks[0], _instructionHooks[1], _emu->IsDebugging());

	//States can be saved in the middle of a frame with the debugger: the 3D picture must be complete then
	bool threaded3D = _emu->GetSettings()->GetNdsConfig().EnableThreaded3D && !_instructionHooks[0];
	if(_threaded3D != threaded3D) {
		_threaded3D = threaded3D;
		_core->SetThreaded3D(_threaded3D);
	}
}

void NdsConsole::RunFrame()
{
	UpdateSettings();
	_emu->ProcessEvent(EventType::StartFrame, CpuType::NdsArm9);

	bool frameDone = false;
	while(!frameDone) {
		//When the debugger loads a state, the rest of the state's frame must be run, with its own input
		_core->SetInput(_controlManager->GetInput());
		frameDone = _core->RunFrame();
	}

	if(_core->WasInputRead()) {
		_controlManager->SetInputReadFlag();
	}

	if(_core->WasSaveMemoryWritten()) {
		_saveDelay = 60;
	} else if(_saveDelay > 0 && --_saveDelay == 0) {
		//Write the file soon after the game has saved, instead of only when the game is closed
		SaveBattery();
	}

	uint32_t sampleCount = _core->ReadAudio(_audioBuffer.data(), (uint32_t)_audioBuffer.size() / 2);
	_emu->GetSoundMixer()->PlayAudioBuffer(_audioBuffer.data(), sampleCount, NdsCore::AudioRate);

	if(!_core->IsPoweredOn() && !_powerOffMessageShown) {
		_powerOffMessageShown = true;
		MessageManager::DisplayMessage("NDS", "The game turned off the console. Reset it to start again.");
	}

	UpdateFrameBuffer();
	_emu->ProcessEvent(EventType::EndFrame, CpuType::NdsArm9);
	_frameCount++;
	_emu->GetNotificationManager()->SendNotification(ConsoleNotificationType::PpuFrameDone);

	RenderedFrame frame(_frameBuffer, _frameSize.Width, _frameSize.Height, 1.0, _frameCount, _controlManager->GetPortStates());
	bool rewinding = _emu->GetRewindManager()->IsRewinding();
	_emu->GetVideoDecoder()->UpdateFrame(frame, rewinding, rewinding);

	ProcessDebuggerEndOfFrame();

	_emu->ProcessEndOfFrame();
	_controlManager->UpdateControlDevices();
	_controlManager->UpdateInputState();
}

void NdsConsole::ProcessDebuggerEndOfFrame()
{
	//The debugger's windows can always stop the console here
	if(_emu->InternalGetDebugger()) {
		UpdateInstructions();
		GetDebugger(NdsCpuId::Arm9)->ProcessEndOfFrame(_instructionHooks[0]);
		GetDebugger(NdsCpuId::Arm7)->ProcessEndOfFrame(_instructionHooks[1]);
	}
}

NdsDebugger* NdsConsole::GetDebugger(NdsCpuId cpu)
{
	return (NdsDebugger*)_emu->InternalGetDebugger()->GetCpuDebugger(cpu == NdsCpuId::Arm7 ? CpuType::NdsArm7 : CpuType::NdsArm9);
}

void NdsConsole::UpdateFrameBuffer()
{
	constexpr uint32_t width = NdsCore::ScreenWidth;
	constexpr uint32_t height = NdsCore::ScreenHeight;

	const uint32_t* top;
	const uint32_t* bottom;
	_core->GetScreens(top, bottom);

	if(_emu->GetSettings()->GetNdsConfig().ScreenLayout == NdsScreenLayout::Horizontal) {
		for(uint32_t y = 0; y < height; y++) {
			memcpy(_frameBuffer + y * width * 2, top + y * width, width * sizeof(uint32_t));
			memcpy(_frameBuffer + y * width * 2 + width, bottom + y * width, width * sizeof(uint32_t));
		}
		_frameSize = { width * 2, height };
	} else {
		memcpy(_frameBuffer, top, width * height * sizeof(uint32_t));
		memcpy(_frameBuffer + width * height, bottom, width * height * sizeof(uint32_t));
		_frameSize = { width, height * 2 };
	}
}

void NdsConsole::UpdateCheats()
{
	//All the codes are given as a single one: each cheat ends with a line that stops its conditions and loops
	vector<uint32_t> code;
	for(CheatCode& cheat : _emu->GetCheatManager()->GetCheats()) {
		if(cheat.Type == CheatType::NdsActionReplay) {
			string line = cheat.Code;
			if(line.size() == 16) {
				code.push_back((uint32_t)HexUtilities::FromHex(line.substr(0, 8)));
				code.push_back((uint32_t)HexUtilities::FromHex(line.substr(8, 8)));
			}
		}
	}

	if(code.empty()) {
		_core->SetCheats({});
	} else {
		_core->SetCheats({ code });
	}
}

void NdsConsole::ProcessNotification(ConsoleNotificationType type, void* parameter)
{
	if(type == ConsoleNotificationType::CheatsChanged && _core) {
		UpdateCheats();
	}
}

void NdsConsole::SaveBattery()
{
	if(_core) {
		uint32_t size = 0;
		uint8_t* saveRam = _core->GetMemory(NdsMemoryId::SaveRam, size);
		if(saveRam && size > 0) {
			_emu->GetBatteryManager()->SaveBattery(".sav", saveRam, size);
		}
	}
}

BaseControlManager* NdsConsole::GetControlManager()
{
	return _controlManager.get();
}

ConsoleRegion NdsConsole::GetRegion()
{
	return ConsoleRegion::Ntsc;
}

ConsoleType NdsConsole::GetConsoleType()
{
	return ConsoleType::Nds;
}

vector<CpuType> NdsConsole::GetCpuTypes()
{
	return { CpuType::NdsArm9, CpuType::NdsArm7 };
}

RomFormat NdsConsole::GetRomFormat()
{
	return RomFormat::Nds;
}

double NdsConsole::GetFps()
{
	return (double)NdsCore::ClockRate / NdsCore::ClocksPerFrame;
}

BaseVideoFilter* NdsConsole::GetVideoFilter(bool getDefaultFilter)
{
	return new NdsDefaultVideoFilter(_emu);
}

PpuFrameInfo NdsConsole::GetPpuFrame()
{
	PpuFrameInfo frame = {};
	frame.FirstScanline = 0;
	frame.FrameCount = _frameCount;
	frame.Width = _frameSize.Width;
	frame.Height = _frameSize.Height;
	frame.ScanlineCount = ScanlineCount;
	frame.CycleCount = ClocksPerLine / ClocksPerDot;
	frame.FrameBufferSize = frame.Width * frame.Height * sizeof(uint32_t);
	frame.FrameBuffer = (uint8_t*)_frameBuffer;
	return frame;
}

uint32_t NdsConsole::GetFrameCount()
{
	return _frameCount;
}

uint64_t NdsConsole::GetMasterClock()
{
	return _core->GetClock();
}

uint32_t NdsConsole::GetMasterClockRate()
{
	return NdsCore::ClockRate;
}

AudioTrackInfo NdsConsole::GetAudioTrackInfo()
{
	return {};
}

void NdsConsole::ProcessAudioPlayerAction(AudioPlayerActionParams p)
{
}

AddressInfo NdsConsole::GetAbsoluteAddress(uint32_t relAddress, CpuType cpuType)
{
	NdsAddress addr = _core->GetAbsoluteAddress(GetCpuId(cpuType), FromDebuggerAddress(relAddress));
	if(addr.Offset < 0) {
		return { -1, MemoryType::None };
	}
	return { addr.Offset, GetMemoryType(addr.Memory) };
}

AddressInfo NdsConsole::GetAbsoluteAddress(AddressInfo& relAddress)
{
	return GetAbsoluteAddress((uint32_t)relAddress.Address, relAddress.Type == MemoryType::NdsArm7Memory ? CpuType::NdsArm7 : CpuType::NdsArm9);
}

AddressInfo NdsConsole::GetRelativeAddress(AddressInfo& absAddress, CpuType cpuType)
{
	NdsMemoryId id = GetMemoryId(absAddress.Type);
	if(id != NdsMemoryId::None) {
		int64_t addr = _core->GetRelativeAddress(GetCpuId(cpuType), { absAddress.Address, id });
		if(addr >= 0) {
			return { (int32_t)ToDebuggerAddress((uint32_t)addr), cpuType == CpuType::NdsArm7 ? MemoryType::NdsArm7Memory : MemoryType::NdsArm9Memory };
		}
	}
	return { -1, MemoryType::None };
}

uint8_t NdsConsole::DebugRead(uint32_t addr, CpuType cpuType)
{
	NdsAddress target = _core->GetAbsoluteAddress(GetCpuId(cpuType), FromDebuggerAddress(addr));
	if(target.Offset >= 0) {
		uint32_t size = 0;
		uint8_t* memory = _core->GetMemory(target.Memory, size);
		if((uint32_t)target.Offset < size) {
			return memory[target.Offset];
		}
	} else if((addr >> 24) == 0x04) {
		return _core->PeekRegister(GetCpuId(cpuType), addr);
	}
	return 0;
}

void NdsConsole::DebugWrite(MemoryType type, uint32_t offset, uint8_t value)
{
	_core->DebugWrite(GetMemoryId(type), offset, value);
}

static GbaCpuFlags GetCpuFlags(uint32_t value)
{
	GbaCpuFlags flags = {};
	flags.Mode = (GbaCpuMode)(value & 0x1F);
	flags.Thumb = (value & 0x20) != 0;
	flags.FiqDisable = (value & 0x40) != 0;
	flags.IrqDisable = (value & 0x80) != 0;
	flags.Overflow = (value & 0x10000000) != 0;
	flags.Carry = (value & 0x20000000) != 0;
	flags.Zero = (value & 0x40000000) != 0;
	flags.Negative = (value & 0x80000000) != 0;
	return flags;
}

NdsCpuState NdsConsole::GetCpuState(CpuType cpuType)
{
	NdsRegisters regs = _core->GetRegisters(GetCpuId(cpuType));

	NdsInstruction instruction = _core->GetNextInstruction(GetCpuId(cpuType));

	NdsCpuState state = {};
	memcpy(state.R, regs.R, sizeof(state.R));
	state.CPSR = GetCpuFlags(regs.Cpsr);
	state.Stopped = regs.Halted;
	state.Pipeline.Execute = { ToDebuggerAddress(instruction.Address), instruction.OpCode };
	state.CycleCount = _core->GetClock();

	memcpy(state.UserRegs, regs.UserR8ToR14, sizeof(state.UserRegs));
	memcpy(state.FiqRegs, regs.FiqR8ToR14, sizeof(state.FiqRegs));
	memcpy(state.IrqRegs, regs.IrqR13R14, sizeof(state.IrqRegs));
	memcpy(state.SupervisorRegs, regs.SvcR13R14, sizeof(state.SupervisorRegs));
	memcpy(state.AbortRegs, regs.AbtR13R14, sizeof(state.AbortRegs));
	memcpy(state.UndefinedRegs, regs.UndR13R14, sizeof(state.UndefinedRegs));
	state.FiqSpsr = GetCpuFlags(regs.FiqSpsr);
	state.IrqSpsr = GetCpuFlags(regs.IrqSpsr);
	state.SupervisorSpsr = GetCpuFlags(regs.SvcSpsr);
	state.AbortSpsr = GetCpuFlags(regs.AbtSpsr);
	state.UndefinedSpsr = GetCpuFlags(regs.UndSpsr);
	return state;
}

void NdsConsole::SetCpuState(CpuType cpuType, NdsCpuState& state)
{
	//Q flag: not in the debugger's state
	uint32_t cpsr = (_core->GetRegisters(GetCpuId(cpuType)).Cpsr & 0x08000000) | state.CPSR.ToInt32();
	NdsRegisters regs = {};
	memcpy(regs.R, state.R, sizeof(regs.R));
	regs.Cpsr = cpsr;
	_core->SetRegisters(GetCpuId(cpuType), regs);
	UpdateInstructions();
}

void NdsConsole::SetProgramCounter(CpuType cpuType, uint32_t addr, bool thumb)
{
	_core->SetProgramCounter(GetCpuId(cpuType), FromDebuggerAddress(addr), thumb);
	UpdateInstructions();
}

void NdsConsole::UpdateInstructions()
{
	for(int i = 0; i < 2; i++) {
		_instructions[i] = _core->GetNextInstruction((NdsCpuId)i);
		_instructions[i].Address = ToDebuggerAddress(_instructions[i].Address);
	}
}

NdsState NdsConsole::GetState()
{
	NdsState state = {};
	state.Arm9 = GetCpuState(CpuType::NdsArm9);
	state.Arm7 = GetCpuState(CpuType::NdsArm7);
	state.Ppu.FrameCount = _frameCount;
	state.Ppu.Scanline = _core->GetScanline();
	state.Ppu.Cycle = GetLineClock() / ClocksPerDot;
	return state;
}

void NdsConsole::GetConsoleState(BaseState& state, ConsoleType consoleType)
{
	(NdsState&)state = GetState();
}

void NdsConsole::ProcessInstruction(NdsCpuId cpu, const NdsInstruction& instruction)
{
	_instructions[(int)cpu] = instruction;
	_instructions[(int)cpu].Address = ToDebuggerAddress(instruction.Address);
	if(instruction.SecondHalf) {
		if(_emu->InternalGetDebugger()) {
			GetDebugger(cpu)->ProcessSecondHalf();
		}
	} else if(cpu == NdsCpuId::Arm9) {
		_emu->ProcessInstruction<CpuType::NdsArm9>();
	} else {
		_emu->ProcessInstruction<CpuType::NdsArm7>();
	}
}

void NdsConsole::ProcessInterrupt(NdsCpuId cpu, uint32_t returnAddress, uint32_t address)
{
	if(cpu == NdsCpuId::Arm9) {
		_emu->ProcessInterrupt<CpuType::NdsArm9>(ToDebuggerAddress(returnAddress), ToDebuggerAddress(address), false);
	} else {
		_emu->ProcessInterrupt<CpuType::NdsArm7>(returnAddress, address, false);
	}
}

template<CpuType cpuType>
static void ProcessDebuggerRead(Emulator* emu, uint32_t addr, uint32_t& value, uint8_t size, MemoryOperationType type)
{
	switch(size) {
		case 1: emu->ProcessMemoryRead<cpuType, 1>(addr, value, type); break;
		case 2: emu->ProcessMemoryRead<cpuType, 2>(addr, value, type); break;
		case 4: emu->ProcessMemoryRead<cpuType, 4>(addr, value, type); break;
	}
}

template<CpuType cpuType>
static void ProcessDebuggerWrite(Emulator* emu, uint32_t addr, uint32_t& value, uint8_t size, MemoryOperationType type)
{
	switch(size) {
		case 1: emu->ProcessMemoryWrite<cpuType, 1>(addr, value, type); break;
		case 2: emu->ProcessMemoryWrite<cpuType, 2>(addr, value, type); break;
		case 4: emu->ProcessMemoryWrite<cpuType, 4>(addr, value, type); break;
	}
}

void NdsConsole::ProcessRead(NdsCpuId cpu, uint32_t addr, uint32_t& value, uint8_t size, bool isDma)
{
	MemoryOperationType type = isDma ? MemoryOperationType::DmaRead : MemoryOperationType::Read;
	if(cpu == NdsCpuId::Arm9) {
		ProcessDebuggerRead<CpuType::NdsArm9>(_emu, ToDebuggerAddress(addr), value, size, type);
	} else {
		ProcessDebuggerRead<CpuType::NdsArm7>(_emu, addr, value, size, type);
	}
}

void NdsConsole::ProcessWrite(NdsCpuId cpu, uint32_t addr, uint32_t& value, uint8_t size, bool isDma)
{
	MemoryOperationType type = isDma ? MemoryOperationType::DmaWrite : MemoryOperationType::Write;
	if(cpu == NdsCpuId::Arm9) {
		ProcessDebuggerWrite<CpuType::NdsArm9>(_emu, addr, value, size, type);
	} else {
		ProcessDebuggerWrite<CpuType::NdsArm7>(_emu, addr, value, size, type);
	}
}

void NdsConsole::ProcessLogMessage(const char* message)
{
	_emu->DebugLog(message);
}

void NdsConsole::Serialize(Serializer& s)
{
	SV(_controlManager);
	SV(_frameCount);

	if(s.GetFormat() == SerializeFormat::Map) {
		//Used by Lua scripts: the engine's data has no names, only give the processors' registers
		NdsState state = GetState();
		SVArray(state.Arm9.R, 16);
		SVArray(state.Arm7.R, 16);
		SV(state.Arm9.CPSR.Mode);
		SV(state.Arm9.CPSR.Thumb);
		SV(state.Arm9.CPSR.FiqDisable);
		SV(state.Arm9.CPSR.IrqDisable);
		SV(state.Arm9.CPSR.Overflow);
		SV(state.Arm9.CPSR.Carry);
		SV(state.Arm9.CPSR.Zero);
		SV(state.Arm9.CPSR.Negative);
		SV(state.Arm7.CPSR.Mode);
		SV(state.Arm7.CPSR.Thumb);
		SV(state.Arm7.CPSR.FiqDisable);
		SV(state.Arm7.CPSR.IrqDisable);
		SV(state.Arm7.CPSR.Overflow);
		SV(state.Arm7.CPSR.Carry);
		SV(state.Arm7.CPSR.Zero);
		SV(state.Arm7.CPSR.Negative);
		SV(state.Ppu.Scanline);
		SV(state.Ppu.Cycle);
		return;
	}

	uint32_t stateSize = 0;
	if(s.IsSaving()) {
		_core->SaveState(_stateData);
		stateSize = (uint32_t)_stateData.size();
	}
	SV(stateSize);

	if(!s.IsSaving()) {
		_stateData.clear();
		_stateData.resize(std::min<uint32_t>(stateSize, 0x8000000));
	}
	SVArray(_stateData.data(), (uint32_t)_stateData.size());

	if(!s.IsSaving()) {
		if(!_core->LoadState(_stateData.data(), (uint32_t)_stateData.size())) {
			s.SetErrorFlag();
		}

		UpdateInstructions();
		if(_emu->InternalGetDebugger()) {
			GetDebugger(NdsCpuId::Arm9)->UpdatePreviousInstruction();
			GetDebugger(NdsCpuId::Arm7)->UpdatePreviousInstruction();
		}
	}
}
