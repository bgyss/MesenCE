#include "pch.h"
#include <chrono>
#include <ctime>
#include <thread>
#include "Saturn/SaturnConsole.h"
#include "Saturn/SaturnControlManager.h"
#include "Saturn/SaturnDefaultVideoFilter.h"
#include "Saturn/Debugger/SaturnDebugger.h"
#include "Debugger/Debugger.h"
#include "Debugger/ITraceLogger.h"
#include "Debugger/ScriptManager.h"
#include "Shared/BatteryManager.h"
#include "Shared/CheatManager.h"
#include "Shared/CpuType.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Shared/EventType.h"
#include "Shared/FirmwareHelper.h"
#include "Shared/MemoryOperationType.h"
#include "Shared/MemoryType.h"
#include "Shared/MessageManager.h"
#include "Shared/NotificationManager.h"
#include "Shared/RenderedFrame.h"
#include "Shared/RewindManager.h"
#include "Shared/Audio/SoundMixer.h"
#include "Shared/Video/VideoDecoder.h"
#include "Utilities/FolderUtilities.h"
#include "Utilities/HexUtilities.h"
#include "Utilities/Serializer.h"
#include "Utilities/sha1.h"
#include "Utilities/StringUtilities.h"
#include "Utilities/VirtualFile.h"

SaturnConsole::SaturnConsole(Emulator* emu)
{
	_emu = emu;
	_frameBuffer = new uint32_t[SaturnCore::MaxWidth * SaturnCore::MaxHeight];
	memset(_frameBuffer, 0, SaturnCore::MaxWidth * SaturnCore::MaxHeight * sizeof(uint32_t));
	_frameSize = { 320, 224 };
	_pictureSize = _frameSize;
}

SaturnConsole::~SaturnConsole()
{
	delete[] _frameBuffer;
}

LoadRomResult SaturnConsole::LoadRom(VirtualFile& romFile)
{
	string ext = romFile.GetFileExtension();
	if(romFile.IsArchive()) {
		if(ext != ".cue") {
			MessageManager::DisplayMessage("Error", "Discs can't be opened from an archive: extract all the files first.");
			return LoadRomResult::Failure;
		}
		return LoadRomResult::UnknownType;
	}

	_romPath = romFile.GetFilePath();
	SaturnSettings settings;
	settings.DiscPath = _romPath;

	bool isSaturnDisc = false;
	SaturnDiscInfo info;
	if(!SaturnCore::ReadDiscInfo(settings.DiscPath, isSaturnDisc, info) || !isSaturnDisc) {
		if(ext == ".cue") {
			//Another console's disc
			return LoadRomResult::UnknownType;
		}
		MessageManager::DisplayMessage("Error", "This file isn't a Sega Saturn disc: " + romFile.GetFileName());
		return LoadRomResult::Failure;
	}

	LogDiscInfo(romFile, info);
	InitSettings(settings);

	SaturnRegion region = settings.Region == SaturnRegion::Auto ? info.Region : settings.Region;
	if(!FirmwareHelper::LoadSaturnBios(_emu, SaturnCore::GetBiosName(region), region == SaturnRegion::Japan || region == SaturnRegion::AsiaNtsc)) {
		return LoadRomResult::Failure;
	}

	string cartridgeRom = SaturnCore::GetCartridgeRomName(info);
	if(!cartridgeRom.empty() && (settings.Cartridge == SaturnCartridgeType::Auto || settings.Cartridge == SaturnCartridgeType::Rom)) {
		if(!FirmwareHelper::LoadSaturnCartridge(_emu, cartridgeRom)) {
			return LoadRomResult::Failure;
		}
	}

	_core = SaturnCore::Create(this, settings);
	if(!_core) {
		return LoadRomResult::Failure;
	}

	vector<string> discs = GetDiscList();
	if(ext != ".m3u" && !discs.empty() && discs[0] != _romPath) {
		_saveName = FolderUtilities::GetFilename(discs[0], false);
	}
	_core->SetBackupRam(_emu->GetBatteryManager()->LoadBattery(_saveName + ".bkr"));
	_core->SetCartBackupRam(_emu->GetBatteryManager()->LoadBattery(_saveName + ".bcr"));
	_savedBackupRam = _core->GetBackupRam();
	_savedCartBackupRam = _core->GetCartBackupRam();

	UpdateCurrentDisc();
	RegisterMemory();
	_controlManager.reset(new SaturnControlManager(_emu));
	UpdateCheats();
	return LoadRomResult::Success;
}

void SaturnConsole::LogDiscInfo(VirtualFile& romFile, const SaturnDiscInfo& info)
{
	MessageManager::Log("-----------------------------");
	MessageManager::Log("File: " + romFile.GetFileName());
	MessageManager::Log("Title: " + info.Title);
	MessageManager::Log("Product number: " + info.ProductId);
	MessageManager::Log("Regions: " + info.Areas);
	MessageManager::Log("-----------------------------");
}

void SaturnConsole::InitSettings(SaturnSettings& settings)
{
	SaturnConfig& cfg = _emu->GetSettings()->GetSaturnConfig();
	settings.FirmwareFolder = FolderUtilities::GetFirmwareFolder();
	settings.Region = (SaturnRegion)cfg.Region;
	settings.Cartridge = (SaturnCartridgeType)cfg.Cartridge;
	settings.CacheMode = (SaturnCacheMode)cfg.CacheMode;
	settings.Language = (SaturnLanguage)cfg.Language;

	//The console's clock is set to the current date and time. Movies need to start at the same time as when they were recorded.
	std::time_t now = std::time(nullptr);
	std::tm tm;
#ifdef _WIN32
	localtime_s(&tm, &now);
#else
	localtime_r(&now, &tm);
#endif

	vector<uint8_t> time = { (uint8_t)(tm.tm_year % 100), (uint8_t)(tm.tm_mon + 1), (uint8_t)tm.tm_mday, (uint8_t)tm.tm_hour, (uint8_t)tm.tm_min, (uint8_t)std::min(tm.tm_sec, 59) };
	if(_emu->GetSettings()->CheckFlag(EmulationFlags::TestMode)) {
		//Recorded tests must be reproducible
		time = { 10, 1, 1, 12, 0, 0 };
	}
	time = _emu->GetBatteryManager()->GetStartData(".rtc", time);
	if(time.size() >= 6) {
		settings.DateTime = { 2000 + time[0], time[1], time[2], time[3], time[4], time[5] };
	}
}

MemoryType SaturnConsole::GetMemoryType(SaturnMemoryId id)
{
	switch(id) {
		case SaturnMemoryId::WorkRamHigh: return MemoryType::SaturnWorkRamHigh;
		case SaturnMemoryId::WorkRamLow: return MemoryType::SaturnWorkRamLow;
		case SaturnMemoryId::Vdp1Ram: return MemoryType::SaturnVdp1Ram;
		case SaturnMemoryId::Vdp1FrameBuffer: return MemoryType::SaturnVdp1FrameBuffer;
		case SaturnMemoryId::Vdp2Ram: return MemoryType::SaturnVdp2Ram;
		case SaturnMemoryId::ColorRam: return MemoryType::SaturnColorRam;
		case SaturnMemoryId::SoundRam: return MemoryType::SaturnSoundRam;
		case SaturnMemoryId::BackupRam: return MemoryType::SaturnBackupRam;
		case SaturnMemoryId::CartRam: return MemoryType::SaturnCartRam;
		case SaturnMemoryId::Bios: return MemoryType::SaturnBootRom;
		default: return MemoryType::None;
	}
}

SaturnMemoryId SaturnConsole::GetMemoryId(MemoryType type)
{
	switch(type) {
		case MemoryType::SaturnWorkRamHigh: return SaturnMemoryId::WorkRamHigh;
		case MemoryType::SaturnWorkRamLow: return SaturnMemoryId::WorkRamLow;
		case MemoryType::SaturnVdp1Ram: return SaturnMemoryId::Vdp1Ram;
		case MemoryType::SaturnVdp1FrameBuffer: return SaturnMemoryId::Vdp1FrameBuffer;
		case MemoryType::SaturnVdp2Ram: return SaturnMemoryId::Vdp2Ram;
		case MemoryType::SaturnColorRam: return SaturnMemoryId::ColorRam;
		case MemoryType::SaturnSoundRam: return SaturnMemoryId::SoundRam;
		case MemoryType::SaturnBackupRam: return SaturnMemoryId::BackupRam;
		case MemoryType::SaturnCartRam: return SaturnMemoryId::CartRam;
		case MemoryType::SaturnBootRom: return SaturnMemoryId::Bios;
		default: return SaturnMemoryId::None;
	}
}

SaturnCpuId SaturnConsole::GetCpuId(CpuType type)
{
	switch(type) {
		case CpuType::SaturnSlave: return SaturnCpuId::Second;
		case CpuType::SaturnM68k: return SaturnCpuId::Sound;
		default: return SaturnCpuId::Main;
	}
}

void SaturnConsole::RegisterMemory()
{
	for(int i = 1; i < (int)SaturnMemoryId::Count; i++) {
		SaturnMemoryId id = (SaturnMemoryId)i;
		uint32_t size = 0;
		bool swapped = false;
		uint8_t* memory = _core->GetMemory(id, size, swapped);
		if(memory && size > 0) {
			_emu->RegisterMemory(GetMemoryType(id), memory, size);
		}
	}
}

void SaturnConsole::ProcessMemoryMoved()
{
	if(_core) {
		RegisterMemory();
	}
}

void SaturnConsole::Reset()
{
	_core->Reset();
}

static DebuggerFlags GetDebuggerFlag(CpuType cpuType)
{
	switch(cpuType) {
		case CpuType::SaturnSlave: return DebuggerFlags::SaturnSlaveDebuggerEnabled;
		case CpuType::SaturnM68k: return DebuggerFlags::SaturnM68kDebuggerEnabled;
		default: return DebuggerFlags::SaturnMasterDebuggerEnabled;
	}
}

bool SaturnConsole::NeedInstructionHooks(CpuType cpuType)
{
	//Games are much slower when the debugger is called before each instruction: only do it for the tools that need it
	Debugger* debugger = _emu->InternalGetDebugger();
	return debugger && (_emu->GetSettings()->CheckDebuggerFlag(GetDebuggerFlag(cpuType)) || _emu->GetSettings()->CheckDebuggerFlag(DebuggerFlags::ProcessorToolsEnabled) || debugger->GetTraceLogger(cpuType)->IsEnabled() || debugger->GetCpuDebugger(cpuType)->IsStepBackRequested() || debugger->GetScriptManager()->HasCpuMemoryCallbacks());
}

void SaturnConsole::UpdateSettings()
{
	SaturnConfig& cfg = _emu->GetSettings()->GetSaturnConfig();
	_core->SetVideoOptions((SaturnDeinterlaceMode)cfg.DeinterlaceMode, cfg.BlendPixels, cfg.TransparentMeshes);

	//The debugger always uses the main processor to stop between two instructions
	_instructionHooks[1] = NeedInstructionHooks(CpuType::SaturnSlave);
	_instructionHooks[2] = NeedInstructionHooks(CpuType::SaturnM68k);
	_instructionHooks[0] = NeedInstructionHooks(CpuType::SaturnMaster) || _instructionHooks[1] || _instructionHooks[2];
	_core->SetHooks(_instructionHooks[0], _instructionHooks[1], _instructionHooks[2], _emu->IsDebugging());
}

void SaturnConsole::ProcessDiscChange()
{
	{
		auto lock = _discLock.AcquireSafe();
		if(_hasDiscRequest) {
			_hasDiscRequest = false;
			_core->SetDisc("");
			_nextDisc = _requestedDisc;
			_openDriveCounter = OpenDriveFrames;
			_currentDisc = _nextDisc;
		}
	}

	if(_openDriveCounter > 0 && --_openDriveCounter == 0) {
		string name = FolderUtilities::GetFilename(_nextDisc, true);
		if(_core->SetDisc(_nextDisc)) {
			MessageManager::DisplayMessage("Saturn", "Disc in the drive: " + name);
		} else {
			MessageManager::DisplayMessage("Error", "CouldNotLoadFile", name);
		}
		_nextDisc.clear();
		UpdateCurrentDisc();
	}
}

void SaturnConsole::UpdateCurrentDisc()
{
	auto lock = _discLock.AcquireSafe();
	_currentDisc = _openDriveCounter > 0 ? _nextDisc : _core->GetDisc();
}

void SaturnConsole::RunFrame()
{
	UpdateSettings();
	ProcessDiscChange();
	_emu->ProcessEvent(EventType::StartFrame, CpuType::SaturnMaster);

	SaturnInput input;
	_controlManager->GetInput(input, _pictureSize);
	_controlManager->SetInputReadFlag();

	SaturnFrame frame;
	if(_core->RunFrame(input, frame)) {
		_emu->GetSoundMixer()->PlayAudioBuffer((int16_t*)frame.Audio, frame.AudioCount, SaturnCore::AudioRate);
		UpdateFrameBuffer(frame);
	} else {
		//Another Saturn game (e.g. the history viewer's) is stopped in the debugger
		std::this_thread::sleep_for(std::chrono::duration<int, std::milli>(10));
	}

	if(_core->WasBackupRamWritten()) {
		_saveDelay = 60;
	} else if(_saveDelay > 0 && --_saveDelay == 0) {
		//Write the file soon after the game has saved, instead of only when the game is closed
		SaveBattery();
	}

	_emu->ProcessEvent(EventType::EndFrame, CpuType::SaturnMaster);
	_frameCount++;
	_emu->GetNotificationManager()->SendNotification(ConsoleNotificationType::PpuFrameDone);

	double scale = _frameSize.Width > 352 ? 0.5 : 1.0;
	RenderedFrame renderedFrame(_frameBuffer, _frameSize.Width, _frameSize.Height, scale, _frameCount, _controlManager->GetPortStates());
	bool rewinding = _emu->GetRewindManager()->IsRewinding();
	_emu->GetVideoDecoder()->UpdateFrame(renderedFrame, rewinding, rewinding);

	ProcessDebuggerEndOfFrame();

	_emu->ProcessEndOfFrame();
	_controlManager->UpdateControlDevices();
	_controlManager->UpdateInputState();
}

void SaturnConsole::ProcessDebuggerEndOfFrame()
{
	//The debugger's windows can always stop the console here
	if(_emu->InternalGetDebugger()) {
		UpdateInstructions();
		for(int i = 0; i < 3; i++) {
			GetDebugger((SaturnCpuId)i)->ProcessEndOfFrame(_instructionHooks[i]);
		}
	}
}

SaturnDebugger* SaturnConsole::GetDebugger(SaturnCpuId cpu)
{
	static constexpr CpuType types[3] = { CpuType::SaturnMaster, CpuType::SaturnSlave, CpuType::SaturnM68k };
	return (SaturnDebugger*)_emu->InternalGetDebugger()->GetCpuDebugger(types[(int)cpu]);
}

void SaturnConsole::UpdateFrameBuffer(const SaturnFrame& frame)
{
	//The pictures have 320 to 704 pixels and 224 to 512 lines. When one of the two is doubled, always double the other one, too.
	bool highResX = frame.Width > 352;
	bool highResY = frame.Interlaced;
	uint32_t width = highResY && !highResX ? frame.Width * 2 : frame.Width;
	uint32_t repeatLines = highResX && !highResY ? 2 : 1;

	uint32_t* out = _frameBuffer;
	for(int y = 0; y < frame.Height; y++) {
		int lineWidth = 0;
		const uint32_t* in = frame.GetLine(y, lineWidth);
		if(lineWidth == (int)width) {
			memcpy(out, in, width * sizeof(uint32_t));
		} else if(lineWidth * 2 == (int)width) {
			for(int x = 0; x < lineWidth; x++) {
				out[x * 2] = in[x];
				out[x * 2 + 1] = in[x];
			}
		} else {
			for(uint32_t x = 0; x < width; x++) {
				out[x] = in[x * lineWidth / width];
			}
		}
		out += width;

		if(repeatLines == 2) {
			memcpy(out, out - width, width * sizeof(uint32_t));
			out += width;
		}
	}

	_frameSize = { width, frame.Height * repeatLines };
	bool isHighRes = width > 352;
	_pictureSize = isHighRes ? FrameInfo { _frameSize.Width / 2, _frameSize.Height / 2 } : _frameSize;
}

void SaturnConsole::UpdateCheats()
{
	vector<SaturnCore::Cheat> cheats;
	for(CheatCode& cheat : _emu->GetCheatManager()->GetCheats()) {
		string code = cheat.Code;
		if(cheat.Type == CheatType::SaturnActionReplay && code.size() == 12) {
			uint32_t address = (uint32_t)HexUtilities::FromHex(code.substr(1, 7));
			uint32_t value = (uint32_t)HexUtilities::FromHex(code.substr(8, 4));
			switch(code[0]) {
				case '1': cheats.push_back({ address & ~0x01, value, 2, false }); break;
				case '3': cheats.push_back({ address, value & 0xFF, 1, false }); break;
				case 'D':
				case 'd': cheats.push_back({ address & ~0x01, value, 2, true }); break;
				default: break; //Codes for the cartridge itself (F6000914C305, B60028000000)
			}
		}
	}
	_core->SetCheats(cheats);
}

void SaturnConsole::ProcessNotification(ConsoleNotificationType type, void* parameter)
{
	if(type == ConsoleNotificationType::CheatsChanged && _core) {
		UpdateCheats();
	}
}

void SaturnConsole::SaveBattery()
{
	if(_core) {
		auto save = [this](string extension, vector<uint8_t> data, vector<uint8_t>& savedData) {
			//Don't create files for games that don't save anything
			if(!data.empty() && data != savedData) {
				_emu->GetBatteryManager()->SaveBattery(_saveName + extension, data.data(), (uint32_t)data.size());
				savedData = data;
			}
		};
		save(".bkr", _core->GetBackupRam(), _savedBackupRam);
		save(".bcr", _core->GetCartBackupRam(), _savedCartBackupRam);
	}
}

BaseControlManager* SaturnConsole::GetControlManager()
{
	return _controlManager.get();
}

ConsoleRegion SaturnConsole::GetRegion()
{
	if(_core->IsPal()) {
		return ConsoleRegion::Pal;
	}
	SaturnRegion region = _core->GetDiscInfo().Region;
	return region == SaturnRegion::Japan || region == SaturnRegion::AsiaNtsc ? ConsoleRegion::NtscJapan : ConsoleRegion::Ntsc;
}

ConsoleType SaturnConsole::GetConsoleType()
{
	return ConsoleType::Saturn;
}

vector<CpuType> SaturnConsole::GetCpuTypes()
{
	return { CpuType::SaturnMaster, CpuType::SaturnSlave, CpuType::SaturnM68k };
}

RomFormat SaturnConsole::GetRomFormat()
{
	return RomFormat::SaturnCdRom;
}

double SaturnConsole::GetFps()
{
	return _core->GetFps();
}

BaseVideoFilter* SaturnConsole::GetVideoFilter(bool getDefaultFilter)
{
	return new SaturnDefaultVideoFilter(_emu);
}

PpuFrameInfo SaturnConsole::GetPpuFrame()
{
	PpuFrameInfo frame = {};
	frame.FirstScanline = 0;
	frame.FrameCount = _frameCount;
	frame.Width = _frameSize.Width;
	frame.Height = _frameSize.Height;
	frame.ScanlineCount = _core->IsPal() ? 313 : 263;
	frame.CycleCount = 455;
	frame.FrameBufferSize = frame.Width * frame.Height * sizeof(uint32_t);
	frame.FrameBuffer = (uint8_t*)_frameBuffer;
	return frame;
}

uint32_t SaturnConsole::GetFrameCount()
{
	return _frameCount;
}

string SaturnConsole::GetHash(HashType hashType)
{
	//The discs are too big to read them completely: use what identifies the game
	const SaturnDiscInfo& info = _core->GetDiscInfo();
	string text = info.ProductId + "|" + info.Areas + "|" + info.Title;
	vector<uint8_t> data(text.begin(), text.end());
	return SHA1::GetHash(data);
}

uint64_t SaturnConsole::GetMasterClock()
{
	return _core->GetClock();
}

uint32_t SaturnConsole::GetMasterClockRate()
{
	return _core->GetClockRate();
}

AudioTrackInfo SaturnConsole::GetAudioTrackInfo()
{
	return {};
}

void SaturnConsole::ProcessAudioPlayerAction(AudioPlayerActionParams p)
{
}

vector<string> SaturnConsole::GetDiscList()
{
	return SaturnCore::GetDiscList(_romPath);
}

string SaturnConsole::GetCurrentDisc()
{
	auto lock = _discLock.AcquireSafe();
	return _hasDiscRequest ? _requestedDisc : _currentDisc;
}

void SaturnConsole::ChangeDisc(string path)
{
	auto lock = _discLock.AcquireSafe();
	_requestedDisc = path;
	_hasDiscRequest = true;
}

AddressInfo SaturnConsole::GetAbsoluteAddress(uint32_t relAddress, CpuType cpuType)
{
	if(cpuType == CpuType::SaturnM68k) {
		if(relAddress < 0x100000) {
			return { (int32_t)(relAddress & 0x7FFFF), MemoryType::SaturnSoundRam };
		}
		return { -1, MemoryType::None };
	}

	SaturnAddress addr = _core->GetAbsoluteAddress(relAddress);
	if(addr.Offset < 0) {
		return { -1, MemoryType::None };
	}
	return { addr.Offset, GetMemoryType(addr.Memory) };
}

AddressInfo SaturnConsole::GetAbsoluteAddress(AddressInfo& relAddress)
{
	return GetAbsoluteAddress((uint32_t)relAddress.Address, relAddress.Type == MemoryType::SaturnM68kMemory ? CpuType::SaturnM68k : CpuType::SaturnMaster);
}

AddressInfo SaturnConsole::GetRelativeAddress(AddressInfo& absAddress, CpuType cpuType)
{
	if(cpuType == CpuType::SaturnM68k) {
		if(absAddress.Type == MemoryType::SaturnSoundRam) {
			return { absAddress.Address, MemoryType::SaturnM68kMemory };
		}
		return { -1, MemoryType::None };
	}

	int64_t addr = _core->GetRelativeAddress({ absAddress.Address, GetMemoryId(absAddress.Type) });
	if(addr >= 0) {
		return { (int32_t)addr, cpuType == CpuType::SaturnSlave ? MemoryType::SaturnSlaveMemory : MemoryType::SaturnMasterMemory };
	}
	return { -1, MemoryType::None };
}

uint8_t SaturnConsole::DebugRead(uint32_t addr, CpuType cpuType)
{
	AddressInfo target = GetAbsoluteAddress(addr, cpuType);
	return target.Address >= 0 ? ReadMemory(target.Type, target.Address) : 0;
}

void SaturnConsole::DebugWrite(uint32_t addr, CpuType cpuType, uint8_t value)
{
	AddressInfo target = GetAbsoluteAddress(addr, cpuType);
	if(target.Address >= 0) {
		WriteMemory(target.Type, target.Address, value);
	}
}

uint8_t SaturnConsole::ReadMemory(MemoryType type, uint32_t offset)
{
	return _core->ReadMemory(GetMemoryId(type), offset);
}

void SaturnConsole::WriteMemory(MemoryType type, uint32_t offset, uint8_t value)
{
	_core->WriteMemory(GetMemoryId(type), offset, value);
}

SaturnSh2State SaturnConsole::GetSh2State(CpuType cpuType)
{
	SaturnSh2Registers regs = _core->GetSh2Registers(GetCpuId(cpuType));
	SaturnSh2State state = {};
	state.CycleCount = _core->GetCycleCount(GetCpuId(cpuType));
	memcpy(state.R, regs.R, sizeof(state.R));
	state.PC = regs.PC;
	state.PR = regs.PR;
	state.GBR = regs.GBR;
	state.VBR = regs.VBR;
	state.MACH = regs.MACH;
	state.MACL = regs.MACL;
	state.SR = regs.SR;
	state.Sleeping = regs.Sleeping || regs.Off;
	return state;
}

void SaturnConsole::SetSh2State(CpuType cpuType, SaturnSh2State& state)
{
	SaturnSh2Registers regs;
	memcpy(regs.R, state.R, sizeof(regs.R));
	regs.PR = state.PR;
	regs.GBR = state.GBR;
	regs.VBR = state.VBR;
	regs.MACH = state.MACH;
	regs.MACL = state.MACL;
	regs.SR = state.SR;
	_core->SetSh2Registers(GetCpuId(cpuType), regs);
	if(state.PC != _core->GetSh2Registers(GetCpuId(cpuType)).PC) {
		_core->SetProgramCounter(GetCpuId(cpuType), state.PC);
	}
	UpdateInstructions();
}

SaturnM68kState SaturnConsole::GetM68kState()
{
	SaturnM68kRegisters regs = _core->GetM68kRegisters();
	SaturnM68kState state = {};
	state.CycleCount = _core->GetCycleCount(SaturnCpuId::Sound);
	memcpy(state.D, regs.D, sizeof(state.D));
	memcpy(state.A, regs.A, sizeof(state.A));
	state.Usp = regs.Usp;
	state.Ssp = regs.Ssp;
	state.PC = regs.PC;
	state.SR = regs.SR;
	state.IrqLevel = regs.IrqLevel;
	state.Stopped = regs.Stopped;
	state.Halted = regs.Halted;
	return state;
}

void SaturnConsole::SetM68kState(SaturnM68kState& state)
{
	SaturnM68kRegisters regs;
	memcpy(regs.D, state.D, sizeof(regs.D));
	memcpy(regs.A, state.A, sizeof(regs.A));
	regs.Usp = state.Usp;
	regs.Ssp = state.Ssp;
	regs.SR = state.SR;
	_core->SetM68kRegisters(regs);
	_core->SetProgramCounter(SaturnCpuId::Sound, state.PC);
	UpdateInstructions();
}

void SaturnConsole::SetProgramCounter(CpuType cpuType, uint32_t addr)
{
	_core->SetProgramCounter(GetCpuId(cpuType), addr);
	UpdateInstructions();
}

void SaturnConsole::UpdateInstructions()
{
	for(int i = 0; i < 2; i++) {
		SaturnSh2Registers regs = _core->GetSh2Registers((SaturnCpuId)i);
		_instructions[i] = { regs.PC, regs.OpCode };
	}
	uint32_t pc = _core->GetM68kRegisters().PC;
	_instructions[2] = { pc, (uint16_t)((DebugRead(pc, CpuType::SaturnM68k) << 8) | DebugRead(pc + 1, CpuType::SaturnM68k)) };
}

SaturnState SaturnConsole::GetState()
{
	SaturnState state = {};
	state.Master = GetSh2State(CpuType::SaturnMaster);
	state.Slave = GetSh2State(CpuType::SaturnSlave);
	state.SoundCpu = GetM68kState();
	state.Ppu.FrameCount = _frameCount;
	_core->GetScreenPosition(state.Ppu.Scanline, state.Ppu.Cycle);
	return state;
}

void SaturnConsole::GetConsoleState(BaseState& state, ConsoleType consoleType)
{
	(SaturnState&)state = GetState();
}

void SaturnConsole::ProcessLogMessage(bool isError, const char* message)
{
	if(isError) {
		MessageManager::DisplayMessage("Saturn", message);
	} else {
		MessageManager::Log(string("[Saturn] ") + message);
	}
}

void SaturnConsole::ProcessInstruction(SaturnCpuId cpu, uint32_t pc, uint16_t opCode)
{
	_instructions[(int)cpu] = { pc, opCode };
	switch(cpu) {
		case SaturnCpuId::Main: _emu->ProcessInstruction<CpuType::SaturnMaster>(); break;
		case SaturnCpuId::Second: _emu->ProcessInstruction<CpuType::SaturnSlave>(); break;
		case SaturnCpuId::Sound: _emu->ProcessInstruction<CpuType::SaturnM68k>(); break;
	}
}

void SaturnConsole::ProcessInterrupt(SaturnCpuId cpu, uint32_t returnAddress, uint32_t address)
{
	switch(cpu) {
		case SaturnCpuId::Main: _emu->ProcessInterrupt<CpuType::SaturnMaster>(returnAddress, address, false); break;
		case SaturnCpuId::Second: _emu->ProcessInterrupt<CpuType::SaturnSlave>(returnAddress, address, false); break;
		case SaturnCpuId::Sound: _emu->ProcessInterrupt<CpuType::SaturnM68k>(returnAddress, address, false); break;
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

void SaturnConsole::ProcessRead(SaturnCpuId cpu, uint32_t addr, uint32_t& value, uint8_t size, bool isDma)
{
	MemoryOperationType type = isDma ? MemoryOperationType::DmaRead : MemoryOperationType::Read;
	switch(cpu) {
		case SaturnCpuId::Main: ProcessDebuggerRead<CpuType::SaturnMaster>(_emu, addr, value, size, type); break;
		case SaturnCpuId::Second: ProcessDebuggerRead<CpuType::SaturnSlave>(_emu, addr, value, size, type); break;
		case SaturnCpuId::Sound: ProcessDebuggerRead<CpuType::SaturnM68k>(_emu, addr, value, size, type); break;
	}
}

void SaturnConsole::ProcessWrite(SaturnCpuId cpu, uint32_t addr, uint32_t& value, uint8_t size, bool isDma)
{
	MemoryOperationType type = isDma ? MemoryOperationType::DmaWrite : MemoryOperationType::Write;
	switch(cpu) {
		case SaturnCpuId::Main: ProcessDebuggerWrite<CpuType::SaturnMaster>(_emu, addr, value, size, type); break;
		case SaturnCpuId::Second: ProcessDebuggerWrite<CpuType::SaturnSlave>(_emu, addr, value, size, type); break;
		case SaturnCpuId::Sound: ProcessDebuggerWrite<CpuType::SaturnM68k>(_emu, addr, value, size, type); break;
	}
}

void SaturnConsole::Serialize(Serializer& s)
{
	SV(_controlManager);
	SV(_frameCount);

	if(s.GetFormat() == SerializeFormat::Map) {
		//Used by Lua scripts: the engine's data has no names, only give the processors' registers
		SaturnState state = GetState();
		SVArray(state.Master.R, 16);
		SV(state.Master.PC);
		SV(state.Master.PR);
		SV(state.Master.GBR);
		SV(state.Master.VBR);
		SV(state.Master.MACH);
		SV(state.Master.MACL);
		SV(state.Master.SR);
		SVArray(state.Slave.R, 16);
		SV(state.Slave.PC);
		SV(state.Slave.PR);
		SV(state.Slave.GBR);
		SV(state.Slave.VBR);
		SV(state.Slave.MACH);
		SV(state.Slave.MACL);
		SV(state.Slave.SR);
		SVArray(state.SoundCpu.D, 8);
		SVArray(state.SoundCpu.A, 8);
		SV(state.SoundCpu.PC);
		SV(state.SoundCpu.SR);
		SV(state.Ppu.Scanline);
		SV(state.Ppu.Cycle);
		return;
	}

	string discName = FolderUtilities::GetFilename(_nextDisc, true);
	vector<uint8_t> nextDisc(discName.begin(), discName.end());
	SVVector(nextDisc);
	SV(_openDriveCounter);

	vector<uint8_t> stateData;
	uint32_t stateSize = 0;
	if(s.IsSaving()) {
		_core->SaveState(stateData);
		stateSize = (uint32_t)stateData.size();
	}
	SV(stateSize);

	if(!s.IsSaving()) {
		stateData.resize(std::min<uint32_t>(stateSize, 0x8000000));
	}
	SVArray(stateData.data(), (uint32_t)stateData.size());

	if(!s.IsSaving()) {
		if(!_core->LoadState(stateData.data(), (uint32_t)stateData.size())) {
			s.SetErrorFlag();
		}

		if(_emu->InternalGetDebugger()) {
			UpdateInstructions();
			for(int i = 0; i < 3; i++) {
				GetDebugger((SaturnCpuId)i)->UpdatePreviousInstruction();
			}
		}

		_nextDisc.clear();
		for(string& disc : GetDiscList()) {
			if(FolderUtilities::GetFilename(disc, true) == string(nextDisc.begin(), nextDisc.end())) {
				_nextDisc = disc;
			}
		}
		if(_nextDisc.empty()) {
			_openDriveCounter = 0;
		}
		UpdateCurrentDisc();
	}
}
