#include "pch.h"
#include "Atari/Debugger/DummyAtariCpu.h"

#define DUMMYCPU
#define AtariCpu DummyAtariCpu
#include "Atari/AtariCpu.cpp"
#undef AtariCpu
#undef DUMMYCPU

void DummyAtariCpu::SetDummyState(AtariCpuState& state)
{
	_memOpCounter = 0;
	_state = state;
	_state.IrqLine = false;
	_state.NmiLine = false;
	_prevNmiLine = false;
	_needNmi = false;
	_prevNeedNmi = false;
	_runIrq = false;
	_prevRunIrq = false;
}

uint32_t DummyAtariCpu::GetOperationCount()
{
	return _memOpCounter;
}

void DummyAtariCpu::LogMemoryOperation(uint32_t addr, uint8_t value, MemoryOperationType type)
{
	if(_memOpCounter < std::size(_memOperations)) {
		_memOperations[_memOpCounter] = {
			addr,
			(int32_t)value,
			type,
			MemoryType::AtariMemory
		};
		_memOpCounter++;
	}
}

MemoryOperationInfo DummyAtariCpu::GetOperationInfo(uint32_t index)
{
	return _memOperations[index];
}
