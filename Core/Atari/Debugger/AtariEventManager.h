#pragma once
#include "pch.h"
#include "Debugger/DebugTypes.h"
#include "Debugger/BaseEventManager.h"
#include "Utilities/SimpleLock.h"

enum class DebugEventType;
struct DebugEventInfo;
class AtariCpu;
class AtariVideo;
class AtariConsole;
class Debugger;

struct AtariEventViewerConfig : public BaseEventViewerConfig
{
	EventViewerCategoryCfg Irq;
	EventViewerCategoryCfg Nmi;
	EventViewerCategoryCfg MarkedBreakpoints;

	EventViewerCategoryCfg TiaSyncWrite;
	EventViewerCategoryCfg TiaColorWrite;
	EventViewerCategoryCfg TiaPlayfieldWrite;
	EventViewerCategoryCfg TiaObjectWrite;
	EventViewerCategoryCfg TiaPositionWrite;
	EventViewerCategoryCfg TiaAudioWrite;
	EventViewerCategoryCfg TiaRead;

	EventViewerCategoryCfg RiotWrite;
	EventViewerCategoryCfg RiotRead;

	EventViewerCategoryCfg MariaSyncWrite;
	EventViewerCategoryCfg MariaColorWrite;
	EventViewerCategoryCfg MariaListWrite;
	EventViewerCategoryCfg MariaRead;

	EventViewerCategoryCfg PokeyWrite;
	EventViewerCategoryCfg PokeyRead;

	bool ShowPreviousFrameEvents;
};

class AtariEventManager final : public BaseEventManager
{
private:
	static constexpr uint32_t MaxScreenWidth = 320;
	static constexpr uint32_t MaxScreenHeight = 313;

	AtariEventViewerConfig _config = {};

	AtariVideo* _video = nullptr;
	AtariCpu* _cpu = nullptr;
	AtariConsole* _console = nullptr;
	Debugger* _debugger = nullptr;

	//Size of the 2600's color clocks (2) and of the 7800's (1)
	uint32_t _cycleWidth = 2;
	uint32_t _scanlineWidth = 228 * 2;
	uint32_t _scanlineCount = 262;
	uint32_t _screenHeight = 228;
	uint32_t _firstVisibleLine = 23;
	uint16_t* _ppuBuffer = nullptr;

	EventViewerCategoryCfg GetTiaWriteConfig(uint8_t addr);
	EventViewerCategoryCfg GetMariaWriteConfig(uint8_t addr);

protected:
	bool ShowPreviousFrameEvents() override;
	void ConvertScanlineCycleToRowColumn(int32_t& x, int32_t& y) override;
	void DrawScreen(uint32_t* buffer) override;

public:
	AtariEventManager(Debugger* debugger, AtariConsole* console, AtariCpu* cpu, AtariVideo* video);
	~AtariEventManager();

	void AddEvent(DebugEventType type, MemoryOperationInfo& operation, int32_t breakpointId = -1) override;
	void AddEvent(DebugEventType type) override;

	EventViewerCategoryCfg GetEventConfig(DebugEventInfo& evt) override;

	uint32_t TakeEventSnapshot(bool forAutoRefresh) override;
	DebugEventInfo GetEvent(uint16_t y, uint16_t x) override;

	FrameInfo GetDisplayBufferSize() override;
	void SetConfiguration(BaseEventViewerConfig& config) override;
};
