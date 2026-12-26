#include "pch.h"
#include "Lynx/LynxCpu.h"
#include "Lynx/LynxMemoryManager.h"
#include "Shared/Emulator.h"
#include "Shared/MemoryOperationType.h"
#include "Shared/Processors/M65C02/M65C02Engine.inl"
#include "Utilities/Serializer.h"

void LynxCpu::Init(Emulator* emu, LynxMemoryManager* memoryManager)
{
	_emu = emu;
	_memoryManager = memoryManager;
}

void LynxCpu::Exec()
{
#ifdef DUMMYCPU
	M65C02Engine<LynxCpu>::Exec();
#else
	if(_state.Stopped) {
		_emu->ProcessHaltedCpu<CpuType::Lynx>();
		_memoryManager->ProcessHaltedCpu();
	} else {
		M65C02Engine<LynxCpu>::Exec();
	}
	_memoryManager->RunChips();
	_state.CycleCount = _memoryManager->GetMasterClock();
#endif
}

template<MemoryOperationType type>
uint8_t LynxCpu::BusRead(uint16_t addr)
{
#ifdef DUMMYCPU
	uint8_t value = _memoryManager->DebugRead(addr);
	LogMemoryOperation(addr, value, type);
	return value;
#else
	return _memoryManager->Read<type>(addr);
#endif
}

template<MemoryOperationType type>
void LynxCpu::BusWrite(uint16_t addr, uint8_t value)
{
#ifdef DUMMYCPU
	LogMemoryOperation(addr, value, type);
#else
	_memoryManager->Write<type>(addr, value);
#endif
}

void LynxCpu::BusIgnoreNextByte(uint16_t addr)
{
#ifdef DUMMYCPU
	BusRead<MemoryOperationType::DummyRead>(addr);
#else
	_memoryManager->IgnoreNextByte(addr);
#endif
}

void LynxCpu::OnInstruction()
{
#ifndef DUMMYCPU
	_emu->ProcessInstruction<CpuType::Lynx>();
#endif
}

void LynxCpu::OnInterrupt(uint16_t originalPc, uint16_t handlerPc)
{
#ifndef DUMMYCPU
	_emu->ProcessInterrupt<CpuType::Lynx>(originalPc, handlerPc, false);
#endif
}

void LynxCpu::OnJump()
{
#ifndef DUMMYCPU
	_memoryManager->CloseMemoryPage();
#endif
}

void LynxCpu::Serialize(Serializer& s)
{
	SV(_state.CycleCount);
	SV(_state.PC);
	SV(_state.SP);
	SV(_state.A);
	SV(_state.X);
	SV(_state.Y);
	SV(_state.PS);
	SV(_state.IrqLine);
	SV(_state.Stopped);
	SV(_runIrq);
	SV(_prevRunIrq);
}

template class M65C02Engine<LynxCpu>;
