#include "pch.h"
#include "Atari/Atari7800MemoryManager.h"
#include "Atari/AtariConsole.h"
#include "Atari/AtariPokey.h"
#include "Shared/MemoryType.h"
#include "Utilities/Serializer.h"

Atari7800MemoryManager::Atari7800MemoryManager(Emulator* emu, AtariConsole* console, AtariCpu* cpu, AtariMaria* maria, AtariTia* tia, AtariRiot* riot, Atari7800Cart* cart, vector<uint8_t>& romData) : AtariMemoryManager(emu, console, cpu)
{
	_maria = maria;
	_tia = tia;
	_riot = riot;
	_cart = cart;
	_pokey[0] = cart->GetPokeyByIndex(0);
	_pokey[1] = cart->GetPokeyByIndex(1);

	for(uint32_t addr = 0; addr < ConsoleAreaEnd; addr += BlockSize) {
		Area& area = _areas[addr / BlockSize];
		if((addr & 0xFCE0) == 0x0000) {
			area = Area::Tia;
		} else if((addr & 0xFCE0) == 0x0020) {
			area = Area::Maria;
		} else if(addr < 0x0200 || addr >= 0x1800) {
			area = Area::WorkRam;
		} else if((addr & 0xFE80) == 0x0280) {
			area = Area::RiotIo;
		} else if((addr & 0xFE80) == 0x0480) {
			area = Area::RiotRam;
		}
	}

	_prgRomSize = (uint32_t)romData.size();
	_prgRom = new uint8_t[_prgRomSize];
	memcpy(_prgRom, romData.data(), _prgRomSize);
	_emu->RegisterMemory(MemoryType::AtariPrgRom, _prgRom, _prgRomSize);

	_workRam = new uint8_t[WorkRamSize];
	console->InitializeRam(_workRam, WorkRamSize);
	_emu->RegisterMemory(MemoryType::AtariWorkRam, _workRam, WorkRamSize);

	console->InitializeRam(riot->GetRam(), AtariRiot::RamSize);
	_emu->RegisterMemory(MemoryType::AtariRiotRam, riot->GetRam(), AtariRiot::RamSize);

	_cartRamSize = Atari7800Cart::GetRamSize(cart->GetInfo());
	if(_cartRamSize) {
		_cartRam = new uint8_t[_cartRamSize];
		console->InitializeRam(_cartRam, _cartRamSize);
		_emu->RegisterMemory(MemoryType::AtariCartRam, _cartRam, _cartRamSize);
	}

	cart->Init(_prgRom, _prgRomSize, _cartRam, _cartRamSize);
}

Atari7800MemoryManager::~Atari7800MemoryManager()
{
	delete[] _prgRom;
	delete[] _workRam;
	delete[] _cartRam;
}

void Atari7800MemoryManager::RunVideo(uint32_t clocks)
{
	if(_emu->IsDebugging()) {
		_maria->RunDebug(clocks);
	} else {
		_maria->Run(clocks);
	}
}

void Atari7800MemoryManager::ExecChipCycle(uint32_t clocks)
{
	//These chips use the CPU's clock
	_riot->ExecCpuCycle();
	if(_pokey[0]) {
		_pokey[0]->ExecCycle(clocks);
	}
	if(_pokey[1]) {
		_pokey[1]->ExecCycle(clocks);
	}
}

void Atari7800MemoryManager::RunAudio()
{
	//The TIA runs at half the speed of the video chip
	_tia->RunAudio(_maria->GetClock() / 2);
}

void Atari7800MemoryManager::ExecDma()
{
	//MARIA starts by using its last address again
	ReadDma(_dmaAddr);

	//The CPU checks the HALT line each time it would use the bus, and restarts 2 cycles after it's released
	int32_t haltClocks = _maria->ExecDma();
	int32_t firstAccess = _cycleEndLength + _cycleStartLength;
	uint32_t cycles = 2;
	if(haltClocks > firstAccess) {
		cycles += (uint32_t)(haltClocks - firstAccess + ClocksPerCycle - 1) / ClocksPerCycle;
	} else if(haltClocks <= 0) {
		//No DMA: the HALT line was only used for a short time
		if(haltClocks <= -(int32_t)ClocksPerCycle) {
			return;
		}
		cycles = 1;
	}

	//The CPU is stopped at the end of its last cycle
	uint32_t firstCycleLength = firstAccess + 2;
	uint32_t clocks = firstCycleLength + (cycles - 1) * ClocksPerCycle;
	_cycleStartLength = 2;
	_cycleEndLength = 0;
	if(haltClocks > firstAccess && GetArea(_dmaAddr) >= Area::Tia) {
		//The last address stays on the bus until the CPU restarts: these cycles are longer if it's a slow chip's
		clocks += (haltClocks - firstAccess) % ClocksPerCycle ? 3 : 2;
		_cycleStartLength = 3;
	}

	RunVideo(clocks);
	ExecChipCycle(clocks - (cycles - 1) * ClocksPerCycle);
	for(uint32_t i = 1; i < cycles; i++) {
		ExecChipCycle(ClocksPerCycle);
	}
	_cpuState->CycleCount += cycles;
}

void Atari7800MemoryManager::ExecCpuCycle(uint16_t addr)
{
	if(_maria->IsDmaReady()) {
		ExecDma();
	}

	RunVideo(_cycleEndLength + _cycleStartLength);
	ExecChipCycle(_cycleEndLength + _cycleStartLength);
	_maria->ProcessCpuCycle(_cycleStartLength);

	_cycleStartLength = GetArea(addr) >= Area::Tia ? 3 : 2;
	_cycleEndLength = _cycleStartLength;
	_cpuState->NmiLine = _maria->IsNmiActive();
}

void Atari7800MemoryManager::ExecReadCycles(uint16_t addr)
{
	ExecCpuCycle(addr);
	while(_maria->IsWaitingForSync(_cycleEndLength)) {
		if(_maria->IsDmaReady()) {
			//The CPU is stopped before the end of its cycle, and only checks if it has to wait when it restarts
			ExecDma();
			continue;
		}

		//WSYNC: the read is repeated until the end of the line
		_cpu->ProcessWaitCycle();
		ExecCpuCycle(addr);
	}
}

uint8_t Atari7800MemoryManager::ReadBus(uint16_t addr)
{
	switch(GetArea(addr)) {
		default:
		case Area::Cart: return _cart->Read(addr, _openBus);
		case Area::WorkRam: return _workRam[GetWorkRamOffset(addr)];
		case Area::Maria: return _maria->Read((uint8_t)addr, _openBus);
		case Area::RiotRam:
		case Area::RiotIo: return _riot->Read(addr);

		case Area::Tia:
			RunAudio();
			return _tia->Read((uint8_t)addr, _openBus);
	}
}

void Atari7800MemoryManager::WriteBus(uint16_t addr, uint8_t value)
{
	switch(GetArea(addr)) {
		case Area::Cart: _cart->Write(addr, value); break;
		case Area::WorkRam: _workRam[GetWorkRamOffset(addr)] = value; break;
		case Area::Maria: _maria->Write((uint8_t)addr, value); break;
		case Area::RiotRam:
		case Area::RiotIo: _riot->Write(addr, value); break;

		case Area::Tia:
			RunAudio();
			_tia->Write((uint8_t)addr & 0x1F, value);
			break;
	}
}

uint8_t Atari7800MemoryManager::ReadDma(uint16_t addr)
{
	//The console's other chips don't answer to the video chip
	_dmaAddr = addr;
	_openBus = GetArea(addr) == Area::WorkRam ? _workRam[GetWorkRamOffset(addr)] : _cart->ReadDma(addr, _openBus);
	return _openBus;
}

uint16_t Atari7800MemoryManager::GetUniqueAddress(uint16_t addr)
{
	switch(GetArea(addr)) {
		default: return addr;
		case Area::WorkRam: return addr < 0x200 ? (0x2000 | addr) : addr;
		case Area::RiotRam: return addr & ~0x0100;
	}
}

uint8_t Atari7800MemoryManager::DebugRead(uint16_t addr)
{
	switch(GetArea(addr)) {
		default:
		case Area::Cart: return _cart->Peek(addr);
		case Area::WorkRam: return _workRam[GetWorkRamOffset(addr)];
		case Area::Maria: return _maria->Read((uint8_t)addr, 0);
		case Area::Tia: return _tia->Peek((uint8_t)addr, 0);
		case Area::RiotRam:
		case Area::RiotIo: return _riot->Peek(addr);
	}
}

void Atari7800MemoryManager::DebugWrite(uint16_t addr, uint8_t value)
{
	switch(GetArea(addr)) {
		case Area::Cart: _cart->DebugWrite(addr, value); break;
		case Area::RiotRam: _riot->GetRam()[addr & 0x7F] = value; break;
		default: WriteBus(addr, value); break;
	}
}

bool Atari7800MemoryManager::IsRegister(uint16_t addr)
{
	Area area = GetArea(addr);
	return area == Area::Maria || area == Area::Tia || area == Area::RiotIo || _cart->IsPokeyAddress(addr);
}

AddressInfo Atari7800MemoryManager::GetAbsoluteAddress(uint16_t addr)
{
	switch(GetArea(addr)) {
		case Area::Cart: return _cart->GetAbsoluteAddress(addr);
		case Area::WorkRam: return { GetWorkRamOffset(addr), MemoryType::AtariWorkRam };
		case Area::RiotRam: return { addr & 0x7F, MemoryType::AtariRiotRam };
		default: return { -1, MemoryType::None };
	}
}

int32_t Atari7800MemoryManager::GetRelativeAddress(AddressInfo& absAddress)
{
	if(absAddress.Type == MemoryType::AtariWorkRam) {
		int32_t addr = absAddress.Address & (WorkRamSize - 1);
		//Games use the zero page and the stack through their usual addresses
		bool isLowMemory = (addr & 0x0E00) == 0x0800 && (addr & 0xFF) >= 0x40;
		return isLowMemory ? (addr & 0x01FF) : (0x1800 + addr);
	} else if(absAddress.Type == MemoryType::AtariRiotRam) {
		return 0x0480 | (absAddress.Address & 0x7F);
	}
	return _cart->GetRelativeAddress(absAddress);
}

void Atari7800MemoryManager::Serialize(Serializer& s)
{
	SV(_openBus);
	SV(_dmaAddr);
	SV(_cycleStartLength);
	SV(_cycleEndLength);
	SVArray(_workRam, WorkRamSize);
	if(_cartRamSize) {
		SVArray(_cartRam, _cartRamSize);
	}
}
