#include <algorithm>
#include "NdsEngine.h"

using namespace melonDS;

//melonDS's save states always contain the 16 MB of memory of a DSi: only the first 4 MB exist on a DS
static constexpr uint32_t StateMemoryStart = 16 + 16 + 4; //After the header, the section's header and the type of console
static constexpr uint32_t StateUnusedStart = StateMemoryStart + 0x400000;
static constexpr uint32_t StateUnusedSize = MainRAMMaxSize - 0x400000;

struct NdsStateHeader
{
	static constexpr uint32_t Magic = 0x3153444E; //NDS1
	static constexpr uint32_t HasKeys = 0x80000000;
	static constexpr uint32_t KeyMask = 0xFFFFFF;

	uint32_t Id;
	uint32_t Size;
	uint32_t MicrophoneNoise;
	uint32_t Details; //Bits 0-3: position. Bits 4-27: pressed keys (melonDS doesn't store them) when bit 31 is set.
};

struct NdsCore::Impl
{
	NdsPlatformContext Context;
	std::unique_ptr<NdsEngine> Engine;
	std::vector<uint8_t> StateBuffer;
	bool Threaded3D = false;
	bool StartRenderThread = false; //At the start of the next frame
};

NdsCore::NdsCore() : _impl(new Impl())
{
}

NdsCore::~NdsCore()
{
}

static Firmware CreateFirmware(const NdsUserSettings& settings)
{
	Firmware firmware(0);
	for(Firmware::UserData& data : firmware.GetUserData()) {
		data.FavoriteColor = settings.FavoriteColor & 0x0F;
		data.BirthdayMonth = settings.BirthdayMonth;
		data.BirthdayDay = settings.BirthdayDay;
		data.Settings = (data.Settings & ~0x07) | (uint8_t)settings.Language;

		size_t length = std::min<size_t>(settings.Nickname.size(), 10);
		memset(data.Nickname, 0, sizeof(data.Nickname));
		memcpy(data.Nickname, settings.Nickname.data(), length * sizeof(char16_t));
		data.NameLength = (uint16_t)length;
	}
	firmware.UpdateChecksums();
	return firmware;
}

std::unique_ptr<NdsCore> NdsCore::Create(INdsCoreHost* host, const uint8_t* rom, uint32_t romSize, const std::vector<uint8_t>& saveData, const NdsUserSettings& settings)
{
	std::unique_ptr<NdsCore> core(new NdsCore());
	Impl& impl = *core->_impl;
	impl.Context.Host = host;

	NDSCart::NDSCartArgs cartArgs;
	if(!saveData.empty()) {
		cartArgs.SRAM = std::make_unique<u8[]>(saveData.size());
		memcpy(cartArgs.SRAM.get(), saveData.data(), saveData.size());
		cartArgs.SRAMLength = (uint32_t)saveData.size();
	}

	std::unique_ptr<NDSCart::CartCommon> cart = NDSCart::ParseROM(rom, romSize, &impl.Context, std::move(cartArgs));
	if(!cart) {
		return nullptr;
	}

	NDSArgs args;
	args.JIT = std::nullopt;
	args.Firmware = CreateFirmware(settings);
	args.OutputSampleRate = AudioRate;

	impl.Engine.reset(new NdsEngine(std::move(args), &impl.Context));
	NdsEngine& engine = *impl.Engine;
	engine.SetNDSCart(std::move(cart));
	engine.Reset();

	const NdsDateTime& time = settings.DateTime;
	engine.RTC.SetDateTime(time.Year, time.Month, time.Day, time.Hour, time.Minute, time.Second);

	//The name is only given to homebrew programs that use a memory card
	engine.SetupDirectBoot("game.nds");
	engine.ReleaseScreen();
	engine.Start();
	impl.Context.SaveMemoryWritten = false;
	return core;
}

static void SetRenderThread(NdsEngine& engine, bool enabled)
{
	RendererSettings settings = {};
	settings.ScaleFactor = 1;
	settings.Threaded = enabled;
	engine.GetRenderer().SetRenderSettings(settings);
}

void NdsCore::SetThreaded3D(bool enabled)
{
	//The thread counts the lines that it has drawn: it can only start between two frames
	_impl->Threaded3D = enabled;
	_impl->StartRenderThread = enabled && _impl->Engine->GetStatePosition() != NdsStatePosition::BetweenFrames;
	SetRenderThread(*_impl->Engine, enabled && !_impl->StartRenderThread);
}

void NdsCore::SetInput(const NdsInput& input)
{
	NdsEngine& engine = *_impl->Engine;
	engine.SetKeyMask(~input.Buttons & 0xFFF);

	if(input.Touched) {
		engine.TouchScreen(input.TouchX, std::min<uint8_t>(input.TouchY, ScreenHeight - 1));
	} else {
		engine.ReleaseScreen();
	}

	if(input.LidClosed != engine.IsLidClosed()) {
		engine.SetLidClosed(input.LidClosed);
	}

	_impl->Context.BlowInMicrophone = input.Microphone;
}

bool NdsCore::RunFrame()
{
	if(_impl->StartRenderThread) {
		SetThreaded3D(true);
	}
	return _impl->Engine->RunFrame();
}

bool NdsCore::IsFrameAborted()
{
	return _impl->Engine->IsFrameAborted();
}

bool NdsCore::IsPoweredOn()
{
	return !_impl->Context.PoweredOff;
}

bool NdsCore::WasInputRead()
{
	return !_impl->Engine->LagFrameFlag;
}

bool NdsCore::WasSaveMemoryWritten()
{
	bool result = _impl->Context.SaveMemoryWritten;
	_impl->Context.SaveMemoryWritten = false;
	return result;
}

void NdsCore::GetScreens(const uint32_t*& top, const uint32_t*& bottom)
{
	void* buffers[2] = {};
	_impl->Engine->GPU.GetFramebuffers(&buffers[0], &buffers[1]);
	top = (const uint32_t*)buffers[0];
	bottom = (const uint32_t*)buffers[1];
}

uint32_t NdsCore::ReadAudio(int16_t* out, uint32_t maxCount)
{
	return (uint32_t)_impl->Engine->SPU.ReadOutput(out, (int)maxCount);
}

uint64_t NdsCore::GetClock()
{
	return _impl->Engine->GetCurrentClock();
}

uint32_t NdsCore::GetScanline()
{
	return _impl->Engine->GPU.VCount;
}

uint8_t* NdsCore::GetMemory(NdsMemoryId id, uint32_t& size)
{
	return _impl->Engine->GetMemoryPointer(id, size);
}

void NdsCore::DebugWrite(NdsMemoryId id, uint32_t offset, uint8_t value)
{
	_impl->Engine->DebugWrite(id, offset, value);
}

NdsAddress NdsCore::GetAbsoluteAddress(NdsCpuId cpu, uint32_t addr)
{
	return _impl->Engine->GetAbsoluteAddress((int)cpu, addr);
}

int64_t NdsCore::GetRelativeAddress(NdsCpuId cpu, NdsAddress address)
{
	return _impl->Engine->GetRelativeAddress((int)cpu, address);
}

uint8_t NdsCore::PeekRegister(NdsCpuId cpu, uint32_t addr)
{
	uint32_t value = 0;
	_impl->Engine->PeekRegister((int)cpu, addr & ~3, value);
	return (uint8_t)(value >> ((addr & 3) * 8));
}

NdsRegisters NdsCore::GetRegisters(NdsCpuId cpu)
{
	ARM& arm = _impl->Engine->GetCpu(cpu);

	NdsRegisters regs = {};
	memcpy(regs.R, arm.R, sizeof(regs.R));
	regs.R[15] -= (arm.CPSR & 0x20) ? 2 : 4;
	regs.Cpsr = arm.CPSR;
	memcpy(regs.UserR8ToR14, arm.R + 8, sizeof(regs.UserR8ToR14));
	memcpy(regs.FiqR8ToR14, arm.R_FIQ, sizeof(regs.FiqR8ToR14));
	regs.FiqSpsr = arm.R_FIQ[7];
	memcpy(regs.SvcR13R14, arm.R_SVC, sizeof(regs.SvcR13R14));
	regs.SvcSpsr = arm.R_SVC[2];
	memcpy(regs.AbtR13R14, arm.R_ABT, sizeof(regs.AbtR13R14));
	regs.AbtSpsr = arm.R_ABT[2];
	memcpy(regs.IrqR13R14, arm.R_IRQ, sizeof(regs.IrqR13R14));
	regs.IrqSpsr = arm.R_IRQ[2];
	memcpy(regs.UndR13R14, arm.R_UND, sizeof(regs.UndR13R14));
	regs.UndSpsr = arm.R_UND[2];
	regs.Halted = arm.Halted != 0;

	//melonDS keeps the user mode's registers in place of the current mode's ones
	switch(arm.CPSR & 0x1F) {
		case 0x11: std::swap_ranges(regs.UserR8ToR14, regs.UserR8ToR14 + 7, regs.FiqR8ToR14); break;
		case 0x12: std::swap_ranges(regs.UserR8ToR14 + 5, regs.UserR8ToR14 + 7, regs.IrqR13R14); break;
		case 0x13: std::swap_ranges(regs.UserR8ToR14 + 5, regs.UserR8ToR14 + 7, regs.SvcR13R14); break;
		case 0x17: std::swap_ranges(regs.UserR8ToR14 + 5, regs.UserR8ToR14 + 7, regs.AbtR13R14); break;
		case 0x1B: std::swap_ranges(regs.UserR8ToR14 + 5, regs.UserR8ToR14 + 7, regs.UndR13R14); break;
	}
	return regs;
}

const uint32_t* NdsCore::GetRegisterValues(NdsCpuId cpu)
{
	return _impl->Engine->GetCpu(cpu).R;
}

uint32_t NdsCore::GetCpsr(NdsCpuId cpu)
{
	return _impl->Engine->GetCpu(cpu).CPSR;
}

bool NdsCore::IsHalted(NdsCpuId cpu)
{
	return _impl->Engine->GetCpu(cpu).Halted != 0;
}

void NdsCore::SetRegisters(NdsCpuId cpu, const NdsRegisters& regs)
{
	ARM& arm = _impl->Engine->GetCpu(cpu);
	NdsInstruction next = _impl->Engine->GetNextInstruction(cpu);

	bool thumb = (regs.Cpsr & 0x20) != 0;
	uint32_t cpsr = (regs.Cpsr & ~0x20) | (next.Thumb ? 0x20 : 0);
	uint32_t previousCpsr = arm.CPSR;
	arm.CPSR = cpsr;
	arm.UpdateMode(previousCpsr, cpsr);
	memcpy(arm.R, regs.R, 15 * sizeof(uint32_t));

	if(regs.R[15] != next.Address || thumb != next.Thumb) {
		SetProgramCounter(cpu, regs.R[15], thumb);
	}
}

void NdsCore::SetProgramCounter(NdsCpuId cpu, uint32_t addr, bool thumb)
{
	//This takes no time
	ARM& arm = _impl->Engine->GetCpu(cpu);
	int cycles = arm.Cycles;
	arm.JumpTo((addr & ~1) | (thumb ? 1 : 0));
	arm.Cycles = cycles;
}

uint64_t NdsCore::GetCpuClock(NdsCpuId cpu)
{
	return _impl->Engine->GetCpuClock(cpu);
}

bool NdsCore::WasInstructionProcessed(NdsCpuId cpu)
{
	return _impl->Engine->WasInstructionProcessed(cpu);
}

NdsInstruction NdsCore::GetNextInstruction(NdsCpuId cpu)
{
	return _impl->Engine->GetNextInstruction(cpu);
}

void NdsCore::SetHooks(bool arm9Instructions, bool arm7Instructions, bool accesses)
{
	_impl->Engine->SetHooks(arm9Instructions, arm7Instructions, accesses);
}

void NdsCore::SetFrozen(NdsMemoryId id, uint32_t offset, uint32_t count, bool frozen)
{
	_impl->Engine->SetFrozen(id, offset, count, frozen);
}

void NdsCore::GetFrozen(NdsMemoryId id, uint32_t offset, uint32_t count, bool* out)
{
	_impl->Engine->GetFrozen(id, offset, count, out);
}

void NdsCore::SetCheats(const std::vector<std::vector<uint32_t>>& codes)
{
	std::vector<ARCode> cheats;
	for(const std::vector<uint32_t>& code : codes) {
		if(!code.empty() && code.size() % 2 == 0) {
			ARCode cheat = {};
			cheat.Enabled = true;
			cheat.Code = code;
			cheats.push_back(cheat);
		}
	}
	_impl->Engine->AREngine.Cheats = cheats;
}

void NdsCore::SaveState(std::vector<uint8_t>& out)
{
	std::vector<uint8_t>& buffer = _impl->StateBuffer;
	uint32_t length = 0;
	if(buffer.empty()) {
		buffer.resize(MainRAMMaxSize + 0x400000);
	}

	while(true) {
		Savestate state(buffer.data(), (uint32_t)buffer.size(), true);
		if(_impl->Engine->DoSavestate(&state) && !state.Error) {
			length = state.Length();
			break;
		} else if(buffer.size() > 0x10000000) {
			out.clear();
			return;
		}
		//The size of the save memory depends on the game
		buffer.resize(buffer.size() * 2);
	}

	uint32_t details = (uint32_t)_impl->Engine->GetStatePosition() | ((_impl->Engine->KeyInput & NdsStateHeader::KeyMask) << 4) | NdsStateHeader::HasKeys;
	NdsStateHeader header = { NdsStateHeader::Magic, length, _impl->Context.MicrophoneNoise, details };
	uint32_t remaining = length - StateUnusedStart - StateUnusedSize;
	out.resize(sizeof(header) + StateUnusedStart + remaining);
	memcpy(out.data(), &header, sizeof(header));
	memcpy(out.data() + sizeof(header), buffer.data(), StateUnusedStart);
	memcpy(out.data() + sizeof(header) + StateUnusedStart, buffer.data() + StateUnusedStart + StateUnusedSize, remaining);
}

bool NdsCore::LoadState(const uint8_t* data, uint32_t size)
{
	NdsStateHeader header;
	if(size < sizeof(header) + StateUnusedStart) {
		return false;
	}
	memcpy(&header, data, sizeof(header));

	uint32_t remaining = size - sizeof(header) - StateUnusedStart;
	NdsStatePosition position = (NdsStatePosition)(header.Details & 0x0F);
	if(header.Id != NdsStateHeader::Magic || header.Size != StateUnusedStart + StateUnusedSize + remaining || position > NdsStatePosition::BeforeArm7Instruction) {
		return false;
	}

	std::vector<uint8_t>& buffer = _impl->StateBuffer;
	if(buffer.size() < header.Size) {
		buffer.resize(header.Size);
	}
	memcpy(buffer.data(), data + sizeof(header), StateUnusedStart);
	memset(buffer.data() + StateUnusedStart, 0, StateUnusedSize);
	memcpy(buffer.data() + StateUnusedStart + StateUnusedSize, data + sizeof(header) + StateUnusedStart, remaining);

	//The thread that draws the 3D pictures must not run while its data changes
	NdsEngine& engine = *_impl->Engine;
	SetRenderThread(engine, false);
	bool success = engine.LoadState(buffer.data(), header.Size, position);
	engine.DrawNextLines(_impl->Threaded3D);
	SetThreaded3D(_impl->Threaded3D);
	if(!success) {
		return false;
	}

	if(header.Details & NdsStateHeader::HasKeys) {
		engine.KeyInput = (header.Details >> 4) & NdsStateHeader::KeyMask;
	}
	_impl->Context.MicrophoneNoise = header.MicrophoneNoise;
	_impl->Context.SaveMemoryWritten = false;
	engine.RefreshFrozenTcm();
	return true;
}
