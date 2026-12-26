#pragma once
#include "pch.h"
#include "Debugger/DebugTypes.h"
#include "Debugger/BaseEventManager.h"
#include "Lynx/LynxMikey.h"
#include "Utilities/SimpleLock.h"

enum class DebugEventType;
struct DebugEventInfo;
class LynxCpu;
class LynxConsole;
class LynxMemoryManager;
class Debugger;

struct LynxEventViewerConfig : public BaseEventViewerConfig
{
	EventViewerCategoryCfg Irq;
	EventViewerCategoryCfg MarkedBreakpoints;

	EventViewerCategoryCfg SuzySpriteWrite;
	EventViewerCategoryCfg SuzyMathWrite;
	EventViewerCategoryCfg SuzyRead;
	EventViewerCategoryCfg CartAccess;

	EventViewerCategoryCfg MikeyTimerWrite;
	EventViewerCategoryCfg MikeyAudioWrite;
	EventViewerCategoryCfg MikeyDisplayWrite;
	EventViewerCategoryCfg MikeyPaletteWrite;
	EventViewerCategoryCfg MikeySystemWrite;
	EventViewerCategoryCfg MikeyRead;

	bool ShowPreviousFrameEvents;
};

class LynxEventManager final : public BaseEventManager
{
private:
	//Games choose the length of the lines: about 210 cycles at 60 FPS, and 255 at 50 FPS
	static constexpr uint32_t MaxCyclesPerLine = 400;

	LynxEventViewerConfig _config = {};

	LynxMikey* _mikey = nullptr;
	LynxCpu* _cpu = nullptr;
	LynxConsole* _console = nullptr;
	LynxMemoryManager* _memoryManager = nullptr;
	Debugger* _debugger = nullptr;

	uint32_t _cyclesPerLine = 212;
	uint32_t _scanlineCount = 105;
	uint16_t* _ppuBuffer = nullptr;

	void SetPosition(DebugEventInfo& evt);

protected:
	bool ShowPreviousFrameEvents() override;
	void ConvertScanlineCycleToRowColumn(int32_t& x, int32_t& y) override;
	void DrawScreen(uint32_t* buffer) override;

public:
	LynxEventManager(Debugger* debugger, LynxConsole* console);
	~LynxEventManager();

	void AddEvent(DebugEventType type, MemoryOperationInfo& operation, int32_t breakpointId = -1) override;
	void AddEvent(DebugEventType type) override;

	EventViewerCategoryCfg GetEventConfig(DebugEventInfo& evt) override;

	uint32_t TakeEventSnapshot(bool forAutoRefresh) override;
	DebugEventInfo GetEvent(uint16_t y, uint16_t x) override;

	FrameInfo GetDisplayBufferSize() override;
	void SetConfiguration(BaseEventViewerConfig& config) override;
};
