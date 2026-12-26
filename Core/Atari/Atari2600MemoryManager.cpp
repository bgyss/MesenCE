#include "pch.h"
#include "Atari/Atari2600MemoryManager.h"
#include "Atari/AtariConsole.h"
#include "Atari/Carts/Atari2600CartAr.h"
#include "Shared/MemoryType.h"
#include "Utilities/Serializer.h"

Atari2600MemoryManager::Atari2600MemoryManager(Emulator* emu, AtariConsole* console, AtariCpu* cpu, AtariTia* tia, AtariRiot* riot, Atari2600Cart* cart, Atari2600CartType cartType, vector<uint8_t>& romData) : AtariMemoryManager(emu, console, cpu)
{
	_tia = tia;
	_riot = riot;
	_cart = cart;
	_cartHasClock = cart->HasClock();
	_cartWatchesConsole = cart->WatchesConsoleAccess();

	_prgRomSize = (uint32_t)romData.size();
	_prgRom = new uint8_t[_prgRomSize];
	memcpy(_prgRom, romData.data(), _prgRomSize);
	_emu->RegisterMemory(MemoryType::AtariPrgRom, _prgRom, _prgRomSize);

	console->InitializeRam(riot->GetRam(), AtariRiot::RamSize);
	_emu->RegisterMemory(MemoryType::AtariWorkRam, riot->GetRam(), AtariRiot::RamSize);

	_cartRamSize = cart->GetRamSize();
	if(_cartRamSize) {
		_cartRam = new uint8_t[_cartRamSize];
		console->InitializeRam(_cartRam, _cartRamSize);
		_emu->RegisterMemory(MemoryType::AtariCartRam, _cartRam, _cartRamSize);
	}

	if(cartType == Atari2600CartType::AR) {
		((Atari2600CartAr*)cart)->SetMemoryManager(this);
	}
	cart->Init(cartType, _prgRom, _prgRomSize, _cartRam, _cartRamSize);
}

Atari2600MemoryManager::~Atari2600MemoryManager()
{
	delete[] _prgRom;
	delete[] _cartRam;
}

void Atari2600MemoryManager::ExecCpuCycle(uint16_t addr)
{
	_tia->ExecCpuCycle();
	_riot->ExecCpuCycle();
	if(_cartHasClock) {
		_cart->ExecCpuCycle();
	}
}

void Atari2600MemoryManager::ExecReadCycles(uint16_t addr)
{
	//WSYNC
	while(_tia->IsCpuHalted()) {
		ExecCpuCycle(addr);
		_cpu->ProcessWaitCycle();
	}
	ExecCpuCycle(addr);
}

uint8_t Atari2600MemoryManager::ReadBus(uint16_t addr)
{
	if(IsCartAddress(addr)) {
		return _cart->Read(addr, _openBus);
	}

	uint8_t value = (addr & 0x80) ? _riot->Read(addr) : _tia->Read((uint8_t)addr, _openBus);
	if(_cartWatchesConsole) {
		_cart->OnConsoleAccess(addr & 0xFFF, value, false);
	}
	return value;
}

void Atari2600MemoryManager::WriteBus(uint16_t addr, uint8_t value)
{
	if(IsCartAddress(addr)) {
		_cart->Write(addr, value);
		return;
	}

	if(addr & 0x80) {
		_riot->Write(addr, value);
	} else {
		_tia->Write((uint8_t)addr, value);
	}

	if(_cartWatchesConsole) {
		_cart->OnConsoleAccess(addr & 0xFFF, value, true);
	}
}

uint16_t Atari2600MemoryManager::GetUniqueAddress(uint16_t addr)
{
	if(IsCartAddress(addr)) {
		return 0xF000 | (addr & 0xFFF);
	}
	return IsRamAddress(addr) ? (addr & 0xFF) : addr;
}

uint8_t Atari2600MemoryManager::DebugRead(uint16_t addr)
{
	if(IsCartAddress(addr)) {
		return _cart->Peek(addr);
	}
	return (addr & 0x80) ? _riot->Peek(addr) : _tia->Peek((uint8_t)addr, 0);
}

void Atari2600MemoryManager::DebugWrite(uint16_t addr, uint8_t value)
{
	if(IsCartAddress(addr)) {
		_cart->DebugWrite(addr, value);
	} else if(IsRamAddress(addr)) {
		_riot->GetRam()[addr & 0x7F] = value;
	} else if(addr & 0x80) {
		_riot->Write(addr, value);
	} else {
		_tia->Write((uint8_t)addr, value);
	}
}

AddressInfo Atari2600MemoryManager::GetAbsoluteAddress(uint16_t addr)
{
	if(IsCartAddress(addr)) {
		return _cart->GetAbsoluteAddress(addr);
	} else if(IsRamAddress(addr)) {
		return { addr & 0x7F, MemoryType::AtariWorkRam };
	}
	return { -1, MemoryType::None };
}

int32_t Atari2600MemoryManager::GetRelativeAddress(AddressInfo& absAddress)
{
	if(absAddress.Type == MemoryType::AtariWorkRam) {
		return 0x80 | (absAddress.Address & 0x7F);
	}
	return _cart->GetRelativeAddress(absAddress);
}

void Atari2600MemoryManager::Serialize(Serializer& s)
{
	SV(_openBus);
	if(_cartRamSize) {
		SVArray(_cartRam, _cartRamSize);
	}
}
