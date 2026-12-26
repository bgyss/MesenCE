#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include "SaturnCore.h"
#include "SaturnGlue.h"

static_assert((int)SaturnMemoryId::Bios == SATURN_MEM_BIOS && (int)SaturnMemoryId::Count == SATURN_MEM_COUNT);
static_assert((int)SaturnCpuId::Sound == SATURN_CPU_SOUND);
static_assert((int)SaturnCartridgeType::Rom == SATURN_CART_ROM);
static_assert((int)SaturnCacheMode::Accurate == SATURN_CACHE_ACCURATE);

struct SaturnCore::Impl
{
	ISaturnCoreHost* Host = nullptr;
	SaturnSettings Settings;
	SaturnDiscInfo DiscInfo;
	bool IsPal = false;
	uint64_t Clock = 0;

	std::string Disc; //In the drive, empty when it's open
	SaturnDeviceType Devices[SaturnInput::DeviceCount] = {};

	SaturnDeinterlaceMode DeinterlaceMode = SaturnDeinterlaceMode::Weave;
	bool BlendHorizontally = false;
	bool TransparentMeshes = false;
	std::vector<Cheat> Cheats;

	//Only while the engine is used by another console
	std::vector<uint8_t> StoredState;
	std::vector<uint8_t> StoredBackupRam;
	std::vector<uint8_t> StoredCartBackupRam;
	std::vector<SaturnAddress> StoredFrozenBytes;
	bool StoredBackupWritten = false;

	bool Load();
	bool Activate();
	void Suspend();
	bool HasSameConsole(const Impl& other);
	void ApplySettings();
	void SetEngineHost();
	bool SelectDisc(const std::string& path);
	int GetEnginePort(int device);
	void SelectDevice(int device, SaturnDeviceType type);
	std::string FindDisc(const std::string& name);

	bool WriteState(std::vector<uint8_t>& out);
	bool ReadState(const uint8_t* data, uint32_t size);
	std::vector<uint8_t> ReadBackup(bool cartridge);
	void WriteBackup(bool cartridge, const std::vector<uint8_t>& data);
	bool TakeBackupWritten();
};

//The console that is in the engine, and the one that is running a frame
static SaturnCore::Impl* activeCore = nullptr;
static std::atomic<SaturnCore::Impl*> runningCore { nullptr };
static std::recursive_timed_mutex engineMutex;

//Data read by the engine: one block for each device, plus the console's own buttons
static uint8_t deviceData[SaturnInput::DeviceCount + 1][32];

class EngineLock
{
private:
	bool _isLocked = false;
	bool _hasAccess = false;

public:
	EngineLock(const SaturnCore::Impl* core)
	{
		for(int i = 0; i < 500 && !_hasAccess; i++) {
			_isLocked = engineMutex.try_lock_for(std::chrono::milliseconds(10));
			//The debugger can stop a console in the middle of a frame: other threads can use this console then
			_hasAccess = _isLocked || runningCore == core;
		}
	}

	~EngineLock()
	{
		if(_isLocked) {
			engineMutex.unlock();
		}
	}

	bool HasAccess() { return _hasAccess; }
};

static void LogMessage(void* context, bool isError, const char* message)
{
	((SaturnCore::Impl*)context)->Host->ProcessLogMessage(isError, message);
}

static void ProcessInstruction(void* context, int cpu, uint32_t pc, uint16_t opCode)
{
	((SaturnCore::Impl*)context)->Host->ProcessInstruction((SaturnCpuId)cpu, pc, opCode);
}

static void ProcessInterrupt(void* context, int cpu, uint32_t returnAddress, uint32_t address)
{
	((SaturnCore::Impl*)context)->Host->ProcessInterrupt((SaturnCpuId)cpu, returnAddress, address);
}

static uint32_t ProcessRead(void* context, int cpu, uint32_t addr, uint32_t value, uint8_t size, bool isDma)
{
	((SaturnCore::Impl*)context)->Host->ProcessRead((SaturnCpuId)cpu, addr, value, size, isDma);
	return value;
}

static uint32_t ProcessWrite(void* context, int cpu, uint32_t addr, uint32_t value, uint8_t size, bool isDma)
{
	((SaturnCore::Impl*)context)->Host->ProcessWrite((SaturnCpuId)cpu, addr, value, size, isDma);
	return value;
}

static std::filesystem::path ToPath(const std::string& path)
{
	return std::filesystem::u8path(path);
}

static std::string ToString(const std::filesystem::path& path)
{
	auto text = path.u8string();
	return std::string(text.begin(), text.end());
}

static std::string GetFileName(const std::string& path)
{
	return ToString(ToPath(path).filename());
}

static std::string ToLower(std::string text)
{
	std::transform(text.begin(), text.end(), text.begin(), [](char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; });
	return text;
}

static bool IsDiscList(const std::string& path)
{
	return ToLower(ToString(ToPath(path).extension())) == ".m3u";
}

static SaturnDiscInfo GetDiscInfo(const SaturnGlueGameInfo& info)
{
	SaturnDiscInfo disc;
	disc.ProductId = info.ProductId;
	disc.Title = info.Title;
	disc.Areas = info.Areas;
	disc.Region = (SaturnRegion)info.Region;
	return disc;
}

SaturnCore::SaturnCore()
{
	_impl.reset(new Impl());
}

SaturnCore::~SaturnCore()
{
	std::lock_guard<std::recursive_timed_mutex> lock(engineMutex);
	if(activeCore == _impl.get()) {
		SaturnGlue_Unload();
		activeCore = nullptr;
	}
}

bool SaturnCore::ReadDiscInfo(const std::string& path, bool& isSaturnDisc, SaturnDiscInfo& info)
{
	std::vector<std::string> discs = GetDiscList(path);
	SaturnGlueGameInfo glueInfo = {};
	isSaturnDisc = false;
	if(discs.empty() || !SaturnGlue_ReadDisc(discs[0].c_str(), &isSaturnDisc, &glueInfo)) {
		return false;
	}
	info = ::GetDiscInfo(glueInfo);
	return true;
}

static std::vector<std::string> ReadDiscListFile(const std::string& path)
{
	std::vector<std::string> discs;
	std::ifstream file(ToPath(path), std::ios::binary);
	std::string line;
	bool firstLine = true;
	while(std::getline(file, line)) {
		if(firstLine && line.compare(0, 3, "\xEF\xBB\xBF") == 0) {
			line = line.substr(3);
		}
		firstLine = false;

		while(!line.empty() && (unsigned char)line.back() <= ' ') {
			line.pop_back();
		}
		if(!line.empty() && line[0] != '#') {
			std::filesystem::path disc = ToPath(line);
			discs.push_back(ToString(disc.is_absolute() ? disc : ToPath(path).parent_path() / disc));
		}
	}
	return discs;
}

//Position of the disc's number in a file name, or npos
static size_t FindDiscNumber(const std::string& name)
{
	std::string text = ToLower(name);
	for(const char* word : { "disc", "disk", "cd" }) {
		size_t pos = text.rfind(word);
		while(pos != std::string::npos) {
			size_t number = pos + strlen(word);
			while(number < text.size() && (text[number] == ' ' || text[number] == '_' || text[number] == '-')) {
				number++;
			}
			if(number < text.size() && isdigit((unsigned char)text[number])) {
				return number;
			}
			pos = pos > 0 ? text.rfind(word, pos - 1) : std::string::npos;
		}
	}
	return std::string::npos;
}

std::vector<std::string> SaturnCore::GetDiscList(const std::string& path)
{
	if(IsDiscList(path)) {
		return ReadDiscListFile(path);
	}

	//Same name until the number of the disc, and same type of file
	std::filesystem::path file = ToPath(path);
	std::string name = ToLower(ToString(file.filename()));
	size_t numberPos = FindDiscNumber(name);
	std::vector<std::pair<int, std::string>> discs;
	if(numberPos != std::string::npos) {
		std::error_code error;
		std::string extension = ToLower(ToString(file.extension()));
		for(auto it = std::filesystem::directory_iterator(file.parent_path().empty() ? "." : file.parent_path(), error); !error && it != std::filesystem::directory_iterator(); it.increment(error)) {
			std::string other = ToLower(ToString(it->path().filename()));
			if(FindDiscNumber(other) == numberPos && other.compare(0, numberPos, name, 0, numberPos) == 0 && ToLower(ToString(it->path().extension())) == extension) {
				discs.push_back({ atoi(other.c_str() + numberPos), ToString(file.parent_path() / it->path().filename()) });
			}
		}
		std::sort(discs.begin(), discs.end());
	}

	std::vector<std::string> result;
	for(auto& disc : discs) {
		result.push_back(disc.second);
	}
	if(std::find(result.begin(), result.end(), path) == result.end()) {
		return { path };
	}
	return result;
}

const char* SaturnCore::GetBiosName(SaturnRegion region)
{
	return region == SaturnRegion::Japan || region == SaturnRegion::AsiaNtsc ? "sega_101.bin" : "mpr-17933.bin";
}

const char* SaturnCore::GetCartridgeRomName(const SaturnDiscInfo& info)
{
	auto isProduct = [&](const char* id) { return info.ProductId.compare(0, strlen(id), id) == 0; };
	if(isProduct("T-3101G") || isProduct("MK-81088")) {
		return "mpr-18811-mx.ic1"; //King of Fighters '95
	} else if(isProduct("T-13308G")) {
		return "mpr-19367-mx.ic1"; //Ultraman
	}
	return "";
}

std::unique_ptr<SaturnCore> SaturnCore::Create(ISaturnCoreHost* host, const SaturnSettings& settings)
{
	std::unique_ptr<SaturnCore> core(new SaturnCore());
	Impl* impl = core->_impl.get();
	impl->Host = host;
	impl->Settings = settings;

	EngineLock lock(impl);
	if(!lock.HasAccess()) {
		host->ProcessLogMessage(true, "Another Saturn game is stopped in the debugger.");
		return nullptr;
	}

	if(activeCore) {
		activeCore->Suspend();
		SaturnGlue_Unload();
		activeCore = nullptr;
	}
	if(!impl->Load()) {
		return nullptr;
	}

	activeCore = impl;
	return core;
}

void SaturnCore::Impl::SetEngineHost()
{
	SaturnGlueHost glueHost = {};
	glueHost.Context = this;
	glueHost.Log = LogMessage;
	glueHost.ProcessInstruction = ::ProcessInstruction;
	glueHost.ProcessInterrupt = ::ProcessInterrupt;
	glueHost.ProcessRead = ::ProcessRead;
	glueHost.ProcessWrite = ::ProcessWrite;
	SaturnGlue_SetHost(&glueHost);
}

//Turns the console on
bool SaturnCore::Impl::Load()
{
	SetEngineHost();

	std::string disc = Settings.DiscPath;
	if(IsDiscList(disc)) {
		std::vector<std::string> discs = GetDiscList(disc);
		if(discs.empty()) {
			return false;
		}
		disc = discs[0];
	}

	SaturnGlueOptions options = {};
	options.DiscPath = disc.c_str();
	options.FirmwareFolder = Settings.FirmwareFolder.c_str();
	options.Region = (int)Settings.Region;
	options.Cartridge = (int)Settings.Cartridge;
	options.CacheMode = (int)Settings.CacheMode;
	options.Language = (int)Settings.Language;
	const SaturnDateTime& time = Settings.DateTime;
	int dateTime[6] = { time.Year, time.Month, time.Day, time.Hour, time.Minute, time.Second };
	memcpy(options.DateTime, dateTime, sizeof(dateTime));
	options.Multitap[0] = Settings.Multitap[0];
	options.Multitap[1] = Settings.Multitap[1];

	SaturnGlueGameInfo info = {};
	if(!SaturnGlue_Load(&options, &info)) {
		return false;
	}

	Disc = disc;
	DiscInfo = ::GetDiscInfo(info);
	IsPal = info.IsPal;

	memset(deviceData, 0, sizeof(deviceData));
	SaturnGlue_SetInput(SaturnInput::DeviceCount, "misc", deviceData[SaturnInput::DeviceCount]);
	for(int i = 0; i < SaturnInput::DeviceCount; i++) {
		SaturnGlue_SetInput(i, "none", deviceData[i]);
	}
	for(int i = 0; i < SaturnInput::DeviceCount; i++) {
		SaturnDeviceType type = Devices[i];
		Devices[i] = SaturnDeviceType::None;
		SelectDevice(i, type);
	}
	ApplySettings();
	return true;
}

void SaturnCore::Impl::ApplySettings()
{
	SaturnGlue_SetVideoOptions((int)DeinterlaceMode, BlendHorizontally, TransparentMeshes);
	SaturnGlue_ClearCheats();
	for(const Cheat& cheat : Cheats) {
		SaturnGlue_AddCheat(cheat.Address, cheat.Value, cheat.Size, cheat.IsCondition);
	}
}

//The engine can be given to another console without starting it again: only the state changes
bool SaturnCore::Impl::HasSameConsole(const Impl& other)
{
	const SaturnSettings& a = Settings;
	const SaturnSettings& b = other.Settings;
	return (
		a.DiscPath == b.DiscPath && a.FirmwareFolder == b.FirmwareFolder && a.Region == b.Region && a.Cartridge == b.Cartridge &&
		a.CacheMode == b.CacheMode && a.Multitap[0] == b.Multitap[0] && a.Multitap[1] == b.Multitap[1]);
}

//Keeps everything that is in the engine, so that another console can use it
void SaturnCore::Impl::Suspend()
{
	WriteState(StoredState);
	StoredBackupRam = ReadBackup(false);
	StoredCartBackupRam = ReadBackup(true);
	StoredBackupWritten = TakeBackupWritten();

	StoredFrozenBytes.clear();
	std::vector<uint8_t> frozen;
	for(int id = 1; id < (int)SaturnMemoryId::Count; id++) {
		uint32_t size;
		bool swapped;
		if(SaturnGlue_GetMemory(id, &size, &swapped)) {
			frozen.resize(size);
			SaturnDebug_GetFrozen(id, 0, size, (bool*)frozen.data());
			for(uint32_t i = 0; i < size; i++) {
				if(frozen[i]) {
					StoredFrozenBytes.push_back({ (int32_t)i, (SaturnMemoryId)id });
				}
			}
		}
	}
	SaturnDebug_Clear();
}

//Puts this console in the engine
bool SaturnCore::Impl::Activate()
{
	if(activeCore == this) {
		return true;
	}

	bool isLoaded = false;
	if(activeCore) {
		Impl* previous = activeCore;
		previous->Suspend();
		activeCore = nullptr;
		if(HasSameConsole(*previous)) {
			isLoaded = true;
			SetEngineHost();
			memcpy(Devices, previous->Devices, sizeof(Devices));
			Disc = previous->Disc;
			ApplySettings();
		} else {
			SaturnGlue_Unload();
		}
	}

	if(!isLoaded && !Load()) {
		return false;
	}

	activeCore = this;
	Host->ProcessMemoryMoved();
	if(!ReadState(StoredState.data(), (uint32_t)StoredState.size())) {
		Host->ProcessLogMessage(true, "The game can't continue.");
	}
	StoredState.clear();
	StoredState.shrink_to_fit();
	for(SaturnAddress& address : StoredFrozenBytes) {
		SaturnDebug_SetFrozen((int)address.Memory, address.Offset, 1, true);
	}
	StoredFrozenBytes.clear();
	return true;
}

bool SaturnCore::IsPal()
{
	return _impl->IsPal;
}

double SaturnCore::GetFps()
{
	//Clocks for each frame: 1820 dots (NTSC) or 1820 (PAL) of the 352-pixel mode, in 263 or 313 lines
	return _impl->IsPal ? 49.92012779552716 : 59.82650314089141;
}

uint32_t SaturnCore::GetClockRate()
{
	return _impl->IsPal ? 1734687500 : 1746818182;
}

uint64_t SaturnCore::GetClock()
{
	return GetCpuClock(SaturnCpuId::Main);
}

uint64_t SaturnCore::GetCpuClock(SaturnCpuId cpu)
{
	return _impl->Clock + (activeCore == _impl.get() ? SaturnDebug_GetFrameClocks(cpu == SaturnCpuId::Second ? SATURN_CPU_SECOND : SATURN_CPU_MAIN) : 0);
}

bool SaturnCore::HasInstructionCache()
{
	return activeCore == _impl.get() && SaturnDebug_HasInstructionCache();
}

void SaturnCore::GetScreenPosition(uint32_t& line, uint32_t& dot)
{
	int y = 0;
	int x = 0;
	if(activeCore == _impl.get()) {
		SaturnDebug_GetScreenPosition(&y, &x);
	}
	line = y;
	dot = x;
}

const SaturnDiscInfo& SaturnCore::GetDiscInfo()
{
	return _impl->DiscInfo;
}

//The engine's number of a device: a port has 6 numbers with a multitap, and only one without. Returns -1 when it can't be used.
int SaturnCore::Impl::GetEnginePort(int device)
{
	int port = device / 6;
	int index = device % 6;
	if(index > 0 && !Settings.Multitap[port]) {
		return -1;
	}
	return (port == 0 ? 0 : (Settings.Multitap[0] ? 6 : 1)) + index;
}

void SaturnCore::Impl::SelectDevice(int device, SaturnDeviceType type)
{
	static constexpr const char* names[] = { "none", "gamepad", "3dpad", "mouse", "gun" };
	if(Devices[device] != type) {
		Devices[device] = type;
		int port = GetEnginePort(device);
		if(port >= 0) {
			SaturnGlue_SetInput(port, names[(int)type], deviceData[port]);
		}
	}
}

static void WriteDeviceData(int port, const SaturnDeviceInput& input)
{
	uint8_t* data = deviceData[port];
	auto write16 = [&](int offset, uint32_t value) {
		data[offset] = (uint8_t)value;
		data[offset + 1] = (uint8_t)(value >> 8);
	};
	auto isPressed = [&](uint32_t button) { return (input.Buttons & button) != 0; };

	memset(data, 0, sizeof(deviceData[0]));
	switch(input.Type) {
		case SaturnDeviceType::None: break;
		case SaturnDeviceType::ControlPad: write16(0, input.Buttons); break;

		case SaturnDeviceType::AnalogPad:
			write16(0, (input.Buttons & 0x7F7) | (input.Buttons & SaturnButtons::Start) | 0x1000);
			write16(2, std::clamp(input.X, 0, 65535));
			write16(4, std::clamp(input.Y, 0, 65535));
			write16(6, isPressed(SaturnButtons::R) ? 65535 : 0);
			write16(8, isPressed(SaturnButtons::L) ? 65535 : 0);
			break;

		case SaturnDeviceType::Mouse:
			write16(0, (uint32_t)std::clamp(input.X, -255, 255));
			write16(2, (uint32_t)std::clamp(input.Y, -255, 255));
			data[4] = (isPressed(SaturnButtons::A) ? 1 : 0) | (isPressed(SaturnButtons::B) ? 2 : 0) | (isPressed(SaturnButtons::C) ? 4 : 0) | (isPressed(SaturnButtons::Start) ? 8 : 0);
			break;

		case SaturnDeviceType::LightGun: {
			int16_t x = -16384;
			int16_t y = -16384;
			if(!input.Offscreen) {
				SaturnGlue_GetGunPosition(input.X, input.Y, input.PictureWidth, input.PictureHeight, &x, &y);
			}
			write16(0, (uint16_t)x);
			write16(2, (uint16_t)y);
			data[4] = (isPressed(SaturnButtons::A) ? (input.Offscreen ? 4 : 1) : 0) | (isPressed(SaturnButtons::Start) ? 2 : 0);
			break;
		}
	}
}

bool SaturnCore::RunFrame(const SaturnInput& input, SaturnFrame& frame)
{
	EngineLock lock(_impl.get());
	if(!lock.HasAccess() || !_impl->Activate()) {
		return false;
	}

	for(int i = 0; i < SaturnInput::DeviceCount; i++) {
		_impl->SelectDevice(i, input.Devices[i].Type);
		int port = _impl->GetEnginePort(i);
		if(port >= 0) {
			WriteDeviceData(port, input.Devices[i]);
		}
	}
	deviceData[SaturnInput::DeviceCount][0] = input.ResetButton ? 1 : 0;

	runningCore = _impl.get();
	SaturnGlueFrame glueFrame = {};
	while(!SaturnGlue_RunFrame(&glueFrame)) {
		//The debugger has loaded a state: run the rest of the state's frame
	}
	runningCore = nullptr;

	_impl->Clock += glueFrame.Clocks;
	frame.Pixels = glueFrame.Pixels;
	frame.Pitch = glueFrame.Pitch;
	frame.Height = glueFrame.Lines;
	frame.Interlaced = glueFrame.Interlaced;
	frame.LineWidths = glueFrame.LineWidths;
	frame.Width = 320;
	for(int y = 0; y < frame.Height; y++) {
		int width;
		frame.GetLine(y, width);
		frame.Width = std::max(frame.Width, width);
	}
	frame.Audio = glueFrame.Audio;
	frame.AudioCount = glueFrame.AudioCount;
	return true;
}

void SaturnCore::Reset()
{
	EngineLock lock(_impl.get());
	if(lock.HasAccess() && _impl->Activate()) {
		SaturnGlue_Reset();
	}
}

void SaturnCore::SetVideoOptions(SaturnDeinterlaceMode deinterlaceMode, bool blendHorizontally, bool transparentMeshes)
{
	if(_impl->DeinterlaceMode != deinterlaceMode || _impl->BlendHorizontally != blendHorizontally || _impl->TransparentMeshes != transparentMeshes) {
		_impl->DeinterlaceMode = deinterlaceMode;
		_impl->BlendHorizontally = blendHorizontally;
		_impl->TransparentMeshes = transparentMeshes;

		EngineLock lock(_impl.get());
		if(lock.HasAccess() && activeCore == _impl.get()) {
			SaturnGlue_SetVideoOptions((int)deinterlaceMode, blendHorizontally, transparentMeshes);
		}
	}
}

std::string SaturnCore::GetDisc()
{
	return _impl->Disc;
}

bool SaturnCore::Impl::SelectDisc(const std::string& path)
{
	if(path != Disc) {
		bool isSaturnDisc = false;
		SaturnGlueGameInfo info = {};
		if(!path.empty() && !SaturnGlue_ReadDisc(path.c_str(), &isSaturnDisc, &info)) {
			return false;
		}
		if(!SaturnGlue_SetDisc(path.empty() ? nullptr : path.c_str())) {
			return false;
		}
		Disc = path;
	}
	return true;
}

bool SaturnCore::SetDisc(const std::string& path)
{
	EngineLock lock(_impl.get());
	return lock.HasAccess() && _impl->Activate() && _impl->SelectDisc(path);
}

uint8_t* SaturnCore::GetMemory(SaturnMemoryId id, uint32_t& size, bool& swapped)
{
	size = 0;
	return activeCore == _impl.get() ? SaturnGlue_GetMemory((int)id, &size, &swapped) : nullptr;
}

uint8_t SaturnCore::ReadMemory(SaturnMemoryId id, uint32_t offset)
{
	uint32_t size = 0;
	bool swapped = false;
	uint8_t* memory = GetMemory(id, size, swapped);
	return memory && offset < size ? memory[swapped ? offset ^ 1 : offset] : 0;
}

void SaturnCore::WriteMemory(SaturnMemoryId id, uint32_t offset, uint8_t value)
{
	if(activeCore == _impl.get()) {
		SaturnDebug_Write((int)id, offset, value);
	}
}

SaturnAddress SaturnCore::GetAbsoluteAddress(uint32_t addr)
{
	int memory = SATURN_MEM_NONE;
	int32_t offset = activeCore == _impl.get() ? SaturnDebug_GetOffset(addr, &memory) : -1;
	return offset >= 0 ? SaturnAddress { offset, (SaturnMemoryId)memory } : SaturnAddress {};
}

int64_t SaturnCore::GetRelativeAddress(SaturnAddress address)
{
	return address.Offset >= 0 && activeCore == _impl.get() ? SaturnDebug_GetAddress((int)address.Memory, address.Offset) : -1;
}

void SaturnCore::SetFrozen(SaturnMemoryId id, uint32_t offset, uint32_t count, bool frozen)
{
	if(activeCore == _impl.get()) {
		SaturnDebug_SetFrozen((int)id, offset, count, frozen);
	}
}

void SaturnCore::GetFrozen(SaturnMemoryId id, uint32_t offset, uint32_t count, bool* out)
{
	if(activeCore == _impl.get()) {
		SaturnDebug_GetFrozen((int)id, offset, count, out);
	} else {
		memset(out, 0, count * sizeof(bool));
	}
}

void SaturnCore::SetHooks(bool mainInstructions, bool secondInstructions, bool soundInstructions, bool accesses)
{
	EngineLock lock(_impl.get());
	if(lock.HasAccess() && _impl->Activate()) {
		SaturnDebug_SetHooks(mainInstructions, secondInstructions, soundInstructions, accesses);
	}
}

SaturnSh2Registers SaturnCore::GetSh2Registers(SaturnCpuId cpu)
{
	SaturnSh2Registers regs;
	if(activeCore == _impl.get()) {
		SaturnGlueSh2 state = {};
		SaturnDebug_GetSh2((int)cpu, &state);
		memcpy(regs.R, state.R, sizeof(regs.R));
		regs.PC = state.PC;
		regs.PR = state.PR;
		regs.GBR = state.GBR;
		regs.VBR = state.VBR;
		regs.MACH = state.MACH;
		regs.MACL = state.MACL;
		regs.SR = state.SR;
		regs.OpCode = state.OpCode;
		regs.Sleeping = state.IsSleeping;
		regs.Off = state.IsOff;
	}
	return regs;
}

void SaturnCore::SetSh2Registers(SaturnCpuId cpu, const SaturnSh2Registers& regs)
{
	if(activeCore == _impl.get()) {
		SaturnGlueSh2 state = {};
		memcpy(state.R, regs.R, sizeof(state.R));
		state.PR = regs.PR;
		state.GBR = regs.GBR;
		state.VBR = regs.VBR;
		state.MACH = regs.MACH;
		state.MACL = regs.MACL;
		state.SR = regs.SR;
		SaturnDebug_SetSh2((int)cpu, &state);
	}
}

SaturnM68kRegisters SaturnCore::GetM68kRegisters()
{
	SaturnM68kRegisters regs;
	if(activeCore == _impl.get()) {
		SaturnGlueM68k state = {};
		SaturnDebug_GetM68k(&state);
		memcpy(regs.D, state.D, sizeof(regs.D));
		memcpy(regs.A, state.A, sizeof(regs.A));
		regs.Usp = state.Usp;
		regs.Ssp = state.Ssp;
		regs.PC = state.PC;
		regs.SR = state.SR;
		regs.IrqLevel = state.IrqLevel;
		regs.Stopped = state.IsStopped;
		regs.Halted = state.IsHalted;
	}
	return regs;
}

void SaturnCore::SetM68kRegisters(const SaturnM68kRegisters& regs)
{
	if(activeCore == _impl.get()) {
		SaturnGlueM68k state = {};
		memcpy(state.D, regs.D, sizeof(state.D));
		memcpy(state.A, regs.A, sizeof(state.A));
		state.Usp = regs.Usp;
		state.Ssp = regs.Ssp;
		state.SR = regs.SR;
		SaturnDebug_SetM68k(&state);
	}
}

void SaturnCore::SetProgramCounter(SaturnCpuId cpu, uint32_t addr)
{
	if(activeCore == _impl.get()) {
		SaturnDebug_SetProgramCounter((int)cpu, addr);
	}
}

uint64_t SaturnCore::GetCycleCount(SaturnCpuId cpu)
{
	return activeCore == _impl.get() ? SaturnDebug_GetCycles((int)cpu) : 0;
}

bool SaturnCore::IsFrameAborted()
{
	return activeCore == _impl.get() && SaturnDebug_IsFrameAborted();
}

std::vector<uint8_t> SaturnCore::Impl::ReadBackup(bool cartridge)
{
	if(activeCore != this) {
		return cartridge ? StoredCartBackupRam : StoredBackupRam;
	}

	uint32_t size = 0;
	bool swapped = false;
	const char* extension;
	const uint8_t* data = cartridge ? SaturnGlue_GetCartBackup(&size, &extension, &swapped) : SaturnGlue_GetMemory(SATURN_MEM_BACKUP_RAM, &size, &swapped);
	std::vector<uint8_t> result(data ? size : 0);
	for(uint32_t i = 0; i < result.size(); i++) {
		result[i] = data[swapped ? i ^ 1 : i];
	}
	return result;
}

void SaturnCore::Impl::WriteBackup(bool cartridge, const std::vector<uint8_t>& source)
{
	if(activeCore == this) {
		uint32_t size = 0;
		bool swapped = false;
		const char* extension;
		uint8_t* data = cartridge ? SaturnGlue_GetCartBackup(&size, &extension, &swapped) : SaturnGlue_GetMemory(SATURN_MEM_BACKUP_RAM, &size, &swapped);
		if(data && source.size() == size) {
			for(uint32_t i = 0; i < size; i++) {
				data[swapped ? i ^ 1 : i] = source[i];
			}
		}
	}
}

bool SaturnCore::Impl::TakeBackupWritten()
{
	bool written = StoredBackupWritten;
	StoredBackupWritten = false;
	if(activeCore == this) {
		written |= SaturnGlue_WasBackupWritten();
		written |= SaturnGlue_WasCartBackupWritten();
	}
	return written;
}

std::vector<uint8_t> SaturnCore::GetBackupRam()
{
	return _impl->ReadBackup(false);
}

std::vector<uint8_t> SaturnCore::GetCartBackupRam()
{
	return _impl->ReadBackup(true);
}

void SaturnCore::SetBackupRam(const std::vector<uint8_t>& data)
{
	_impl->WriteBackup(false, data);
}

void SaturnCore::SetCartBackupRam(const std::vector<uint8_t>& data)
{
	_impl->WriteBackup(true, data);
}

bool SaturnCore::WasBackupRamWritten()
{
	return _impl->TakeBackupWritten();
}

void SaturnCore::SetCheats(const std::vector<Cheat>& cheats)
{
	EngineLock lock(_impl.get());
	_impl->Cheats = cheats;
	if(lock.HasAccess() && activeCore == _impl.get()) {
		_impl->ApplySettings();
	}
}

//---- States: a header with what isn't in the engine's state, then the engine's state ----

//Version 1 didn't have the part for the debugger
static constexpr uint32_t StateVersion = 2;

bool SaturnCore::Impl::WriteState(std::vector<uint8_t>& out)
{
	std::string discName = GetFileName(Disc);
	auto write = [&](uint64_t value, int size) {
		for(int i = 0; i < size; i++) {
			out.push_back((uint8_t)(value >> (i * 8)));
		}
	};

	uint8_t* data = nullptr;
	SaturnGluePosition position = {};
	uint32_t size = SaturnGlue_SaveState(&data, &position);

	out.clear();
	if(size == 0) {
		return false;
	}

	out.reserve(size + 512);
	write(StateVersion, 4);
	write(Clock + position.FrameClocks, 8);
	write(position.Type, 1);
	write(position.InterlaceField, 1);
	for(int i = 0; i < 2; i++) {
		write(position.IsDelaySlotKnown[i], 1);
		write(position.DelaySlotAddress[i], 4);
	}
	write(position.Cycles, 8);
	write(position.SoundCycles, 8);
	for(SaturnDeviceType device : Devices) {
		write((uint64_t)device, 1);
	}
	write(discName.size(), 2);
	out.insert(out.end(), discName.begin(), discName.end());
	write(size, 4);
	out.insert(out.end(), data, data + size);
	free(data);
	return true;
}

std::string SaturnCore::Impl::FindDisc(const std::string& name)
{
	if(name.empty() || GetFileName(Disc) == name) {
		return name.empty() ? "" : Disc;
	}
	for(const std::string& disc : GetDiscList(Settings.DiscPath)) {
		if(GetFileName(disc) == name) {
			return disc;
		}
	}
	return ToString(ToPath(Settings.DiscPath).parent_path() / ToPath(name));
}

bool SaturnCore::Impl::ReadState(const uint8_t* data, uint32_t size)
{
	const uint8_t* end = data + size;
	bool isValid = true;
	auto read = [&](int count) {
		uint64_t value = 0;
		if(end - data < count) {
			isValid = false;
			return value;
		}
		for(int i = 0; i < count; i++) {
			value |= (uint64_t)*(data++) << (i * 8);
		}
		return value;
	};

	uint32_t version = (uint32_t)read(4);
	if(version == 0 || version > StateVersion) {
		return false;
	}
	uint64_t clock = read(8);
	SaturnGluePosition position = {};
	if(version >= 2) {
		position.Type = (uint8_t)read(1);
		position.InterlaceField = (uint8_t)read(1) & 0x01;
		for(int i = 0; i < 2; i++) {
			position.IsDelaySlotKnown[i] = (uint8_t)read(1);
			position.DelaySlotAddress[i] = (uint32_t)read(4);
		}
		position.Cycles = read(8);
		position.SoundCycles = read(8);
	}
	SaturnDeviceType devices[SaturnInput::DeviceCount];
	for(SaturnDeviceType& device : devices) {
		device = (SaturnDeviceType)std::min<uint64_t>(read(1), (uint64_t)SaturnDeviceType::LightGun);
	}
	uint32_t nameSize = (uint32_t)read(2);
	if(!isValid || (uint32_t)(end - data) < nameSize) {
		return false;
	}
	std::string discName((const char*)data, nameSize);
	data += nameSize;
	uint32_t stateSize = (uint32_t)read(4);
	if(!isValid || (uint32_t)(end - data) != stateSize) {
		return false;
	}

	std::string disc = FindDisc(discName);
	if(!SelectDisc(disc)) {
		std::string message = "Disc not found: " + discName;
		Host->ProcessLogMessage(true, message.c_str());
	}

	//The engine only loads the state of a device when it's connected
	for(int i = 0; i < SaturnInput::DeviceCount; i++) {
		SelectDevice(i, devices[i]);
	}

	if(!SaturnGlue_LoadState(data, stateSize, &position)) {
		return false;
	}
	Clock = clock;
	SaturnDebug_RefreshFrozen();
	return true;
}

bool SaturnCore::SaveState(std::vector<uint8_t>& out)
{
	EngineLock lock(_impl.get());
	if(activeCore == _impl.get()) {
		return lock.HasAccess() && _impl->WriteState(out);
	}
	out = _impl->StoredState;
	return true;
}

bool SaturnCore::LoadState(const uint8_t* data, uint32_t size)
{
	EngineLock lock(_impl.get());
	return lock.HasAccess() && _impl->Activate() && _impl->ReadState(data, size);
}
