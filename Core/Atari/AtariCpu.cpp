#include "pch.h"
#include "Atari/AtariCpu.h"
#include "Atari/AtariMemoryManager.h"
#include "Shared/Emulator.h"
#include "Shared/MemoryOperationType.h"
#include "Shared/Processors/M6502/M6502Engine.inl"
#include "Utilities/Serializer.h"

void AtariCpu::Init(Emulator* emu, AtariMemoryManager* memoryManager)
{
	_emu = emu;
	_memoryManager = memoryManager;
}

template<MemoryOperationType type>
uint8_t AtariCpu::BusRead(uint16_t addr)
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
void AtariCpu::BusWrite(uint16_t addr, uint8_t value)
{
#ifdef DUMMYCPU
	LogMemoryOperation(addr, value, type);
#else
	_memoryManager->Write<type>(addr, value);
#endif
}

void AtariCpu::OnInstruction()
{
#ifndef DUMMYCPU
	_emu->ProcessInstruction<CpuType::Atari>();
#endif
}

void AtariCpu::OnInterrupt(uint16_t originalPc, uint16_t handlerPc, bool nmi)
{
#ifndef DUMMYCPU
	_emu->ProcessInterrupt<CpuType::Atari>(originalPc, handlerPc, nmi);
#endif
}

void AtariCpu::Serialize(Serializer& s)
{
	SV(_state.CycleCount);
	SV(_state.PC);
	SV(_state.SP);
	SV(_state.A);
	SV(_state.X);
	SV(_state.Y);
	SV(_state.PS);
	SV(_state.IrqLine);
	SV(_state.NmiLine);
	SV(_state.Stopped);
	SV(_prevNmiLine);
	SV(_needNmi);
	SV(_prevNeedNmi);
	SV(_runIrq);
	SV(_prevRunIrq);
}

template class M6502Engine<AtariCpu>;
