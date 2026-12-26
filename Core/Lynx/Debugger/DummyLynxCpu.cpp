#include "pch.h"
#include "Lynx/Debugger/DummyLynxCpu.h"

#define DUMMYCPU
#define LynxCpu DummyLynxCpu
#include "Lynx/LynxCpu.cpp"
#undef LynxCpu
#undef DUMMYCPU

void DummyLynxCpu::SetDummyState(LynxCpuState& state)
{
	_memOpCounter = 0;
	_state = state;
	_state.IrqLine = false;
	_state.Stopped = false;
	_runIrq = false;
	_prevRunIrq = false;
}

uint32_t DummyLynxCpu::GetOperationCount()
{
	return _memOpCounter;
}

void DummyLynxCpu::LogMemoryOperation(uint32_t addr, uint8_t value, MemoryOperationType type)
{
	if(_memOpCounter < std::size(_memOperations)) {
		_memOperations[_memOpCounter] = {
			addr,
			(int32_t)value,
			type,
			MemoryType::LynxMemory
		};
		_memOpCounter++;
	}
}

MemoryOperationInfo DummyLynxCpu::GetOperationInfo(uint32_t index)
{
	return _memOperations[index];
}
