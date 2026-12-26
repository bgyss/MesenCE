#include "pch.h"
#include "Lynx/LynxMemoryManager.h"
#include "Lynx/LynxBootRom.h"
#include "Lynx/LynxCart.h"
#include "Lynx/LynxConsole.h"
#include "Lynx/LynxCpu.h"
#include "Lynx/LynxMikey.h"
#include "Lynx/LynxSuzy.h"
#include "Utilities/Serializer.h"

LynxMemoryManager::LynxMemoryManager(Emulator* emu, LynxConsole* console, uint8_t* workRam, uint8_t* bootRom, bool hasDefaultBootRom)
{
	_emu = emu;
	_console = console;
	_cheatManager = emu->GetCheatManager();
	_workRam = workRam;
	_bootRom = bootRom;
	_hasDefaultBootRom = hasDefaultBootRom;
}

void LynxMemoryManager::Init(LynxCpu* cpu, LynxSuzy* suzy, LynxMikey* mikey, LynxCart* cart)
{
	_cpu = cpu;
	_cpuState = &cpu->GetState();
	_suzy = suzy;
	_mikey = mikey;
	_cart = cart;
}

LynxMemoryManager::Area LynxMemoryManager::GetArea(uint16_t addr)
{
	//Bits 0-3 disable: Suzy, Mikey, the boot ROM, the boot ROM's vectors
	if(addr < SuzyStart || addr == MapCtlAddress - 1) {
		return Area::Ram;
	} else if(addr < MikeyStart) {
		return (_state.MapCtl & 0x01) ? Area::Ram : Area::Suzy;
	} else if(addr < BootRomStart) {
		return (_state.MapCtl & 0x02) ? Area::Ram : Area::Mikey;
	} else if(addr == MapCtlAddress) {
		return Area::MapCtl;
	}
	return (_state.MapCtl & (addr > MapCtlAddress ? 0x08 : 0x04)) ? Area::Ram : Area::BootRom;
}

bool LynxMemoryManager::IsRegister(uint16_t addr)
{
	Area area = GetArea(addr);
	return area == Area::Suzy || area == Area::Mikey || area == Area::MapCtl;
}

//Mikey has to be up to date when the CPU accesses its registers
void LynxMemoryManager::SyncMikey()
{
	while(_clocks > _mikeyClocks) {
		uint32_t clocks = _clocks - _mikeyClocks;
		_mikeyClocks = _clocks;
		_mikey->Exec(clocks);
	}
}

uint8_t LynxMemoryManager::ReadHighMemory(uint16_t addr, MemoryOperationType type)
{
	switch(GetArea(addr)) {
		default:
		case Area::Ram: return _workRam[addr];

		case Area::Suzy:
			_clocks += _suzy->GetReadWaitStates((uint8_t)addr);
			return _suzy->Read((uint8_t)addr);

		case Area::Mikey:
			if((addr & 0xFF) < 0x40) {
				_clocks += _mikey->GetAccessDelay((uint8_t)addr, _clocks - _mikeyClocks);
			}
			SyncMikey();
			return _mikey->Read((uint8_t)addr);

		case Area::BootRom:
			if(_hasDefaultBootRom && type == MemoryOperationType::ExecOpCode && (addr == LynxBootRom::StartAddress || addr == LynxBootRom::DecryptAddress)) {
				_console->ProcessBootRomCall(addr);
			}
			return _bootRom[addr & (LynxBootRom::Size - 1)];

		case Area::MapCtl: return (_state.MapCtl | 0x70) ^ 0x80;
	}
}

void LynxMemoryManager::WriteHighMemory(uint16_t addr, uint8_t value)
{
	switch(GetArea(addr)) {
		case Area::Ram:
		case Area::BootRom: _workRam[addr] = value; break;
		case Area::Suzy: _suzy->Write((uint8_t)addr, value); break;

		case Area::Mikey:
			if((addr & 0xFF) < 0x40) {
				_clocks += _mikey->GetAccessDelay((uint8_t)addr, _clocks - _mikeyClocks);
			}
			SyncMikey();
			_mikey->Write((uint8_t)addr, value);
			break;

		case Area::MapCtl: _state.MapCtl = value; break;
	}
}

void LynxMemoryManager::RunChips()
{
	uint32_t clocks = _clocks;
	uint32_t mikeyClocks = _mikeyClocks;
	uint32_t displayDmaClocks = _displayDmaClocks;
	_clocks = 0;
	_mikeyClocks = 0;
	_displayDmaClocks = 0;

	uint32_t suzyClocks = _suzy->ApplyBusStall(&clocks, displayDmaClocks);
	_masterClock += clocks;

	bool isCpuHalted = _cpu->IsHalted();
	if(!isCpuHalted) {
		_suzy->Exec(suzyClocks);
	}
	if(clocks > mikeyClocks) {
		_mikey->Exec(clocks - mikeyClocks);
	}
	if(isCpuHalted && _cpu->IsHalted()) {
		//An interrupt stops the sprites, until the CPU gives the bus back
		_suzy->Exec(suzyClocks);
	}
}

uint8_t LynxMemoryManager::DebugRead(uint16_t addr)
{
	switch(GetArea(addr)) {
		default:
		case Area::Ram: return _workRam[addr];
		case Area::Suzy: return _suzy->Peek((uint8_t)addr);
		case Area::Mikey: return _mikey->Peek((uint8_t)addr);
		case Area::BootRom: return _bootRom[addr & (LynxBootRom::Size - 1)];
		case Area::MapCtl: return (_state.MapCtl | 0x70) ^ 0x80;
	}
}

void LynxMemoryManager::DebugWrite(uint16_t addr, uint8_t value)
{
	switch(GetArea(addr)) {
		case Area::Ram: _workRam[addr] = value; break;
		case Area::Suzy: _suzy->Write((uint8_t)addr, value); break;
		case Area::Mikey: _mikey->Write((uint8_t)addr, value); break;
		case Area::BootRom: _bootRom[addr & (LynxBootRom::Size - 1)] = value; break;
		case Area::MapCtl: _state.MapCtl = value; break;
	}
}

AddressInfo LynxMemoryManager::GetAbsoluteAddress(uint16_t addr)
{
	switch(GetArea(addr)) {
		default: return { -1, MemoryType::None };
		case Area::Ram: return { addr, MemoryType::LynxWorkRam };
		case Area::BootRom: return { addr & (int32_t)(LynxBootRom::Size - 1), MemoryType::LynxBootRom };
	}
}

int32_t LynxMemoryManager::GetRelativeAddress(AddressInfo& absAddress)
{
	uint16_t addr = (uint16_t)absAddress.Address;
	if(absAddress.Type == MemoryType::LynxWorkRam) {
		return GetArea(addr) == Area::Ram ? addr : -1;
	} else if(absAddress.Type == MemoryType::LynxBootRom) {
		addr |= BootRomStart;
		return GetArea(addr) == Area::BootRom ? addr : -1;
	}
	return -1;
}

void LynxMemoryManager::Serialize(Serializer& s)
{
	SV(_state.MapCtl);
	SV(_masterClock);
	SV(_clocks);
	SV(_mikeyClocks);
	SV(_displayDmaClocks);
	SV(_isPageOpen);
	SV(_isFetchFast);
	SVArray(_workRam, WorkRamSize);
}
