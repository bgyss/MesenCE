#pragma once
#include "pch.h"
#include "Shared/RewindManager.h"

class Emulator;
class IDebugger;

struct StepBackCacheEntry
{
	stringstream SaveState;
	uint64_t Clock;
};

struct StepBackConfig
{
	uint64_t CurrentCycle;
	uint32_t CyclesPerScanline;
	uint32_t CyclesPerFrame;

	//A state is saved for each instruction of the last cycles before the target
	uint64_t StateCycleLimit = 600; //Default to 600 clocks to avoid retry when NES sprite DMA occurs (~512 cycles)
	uint32_t MaxStateCount = UINT32_MAX;
};

enum class StepBackType
{
	Instruction,
	Scanline,
	Frame
};

class StepBackManager
{
private:
	Emulator* _emu = nullptr;
	RewindManager* _rewindManager = nullptr;
	IDebugger* _debugger = nullptr;

	deque<StepBackCacheEntry> _cache;
	uint64_t _targetClock = 0;
	uint64_t _prevClock = 0;
	bool _active = false;
	bool _allowRetry = false;
	uint64_t _stateClockLimit = 0;

public:
	StepBackManager(Emulator* emu, IDebugger* debugger);

	void StepBack(StepBackType type);
	bool CheckStepBack();

	void ResetCache() { _cache.clear(); }
	bool IsActive() { return _active; }
	bool IsRewinding() { return _active || _rewindManager->IsRewinding(); }
};