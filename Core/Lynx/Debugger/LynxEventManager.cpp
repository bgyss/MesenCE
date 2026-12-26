#include "pch.h"
#include "Lynx/Debugger/LynxEventManager.h"
#include "Lynx/LynxConsole.h"
#include "Lynx/LynxCpu.h"
#include "Lynx/LynxDefaultVideoFilter.h"
#include "Lynx/LynxMemoryManager.h"
#include "Debugger/BaseEventManager.h"
#include "Debugger/DebugBreakHelper.h"
#include "Debugger/DebugTypes.h"
#include "Debugger/Debugger.h"

LynxEventManager::LynxEventManager(Debugger* debugger, LynxConsole* console)
{
	_debugger = debugger;
	_console = console;
	_cpu = console->GetCpu();
	_mikey = console->GetMikey();
	_memoryManager = console->GetMemoryManager();

	_ppuBuffer = new uint16_t[LynxMikey::PixelCount];
	memset(_ppuBuffer, 0, LynxMikey::PixelCount * sizeof(uint16_t));
}

LynxEventManager::~LynxEventManager()
{
	delete[] _ppuBuffer;
}

void LynxEventManager::SetPosition(DebugEventInfo& evt)
{
	//Mikey hasn't processed the current instruction yet
	uint32_t cycle = _mikey->GetCycle() + _memoryManager->GetUnprocessedClocks() / LynxMikey::PixelLength;
	uint32_t scanline = _mikey->GetScanline();
	uint32_t cyclesPerLine = _mikey->GetCyclesPerLine();
	if(cycle >= cyclesPerLine) {
		cycle -= cyclesPerLine;
		scanline = scanline + 1 < _mikey->GetLineCount() ? (scanline + 1) : 0;
	}
	evt.Scanline = (int16_t)scanline;
	evt.Cycle = (uint16_t)cycle;
}

void LynxEventManager::AddEvent(DebugEventType type, MemoryOperationInfo& operation, int32_t breakpointId)
{
	DebugEventInfo evt = {};
	evt.Type = type;
	evt.Flags = (uint32_t)EventFlags::ReadWriteOp;
	evt.Operation = operation;
	evt.BreakpointId = breakpointId;
	evt.DmaChannel = -1;
	evt.ProgramCounter = _debugger->GetProgramCounter(CpuType::Lynx, true);
	SetPosition(evt);
	_debugEvents.push_back(evt);
}

void LynxEventManager::AddEvent(DebugEventType type)
{
	DebugEventInfo evt = {};
	evt.Type = type;
	evt.BreakpointId = -1;
	evt.DmaChannel = -1;
	evt.ProgramCounter = _cpu->GetState().PC;
	SetPosition(evt);
	_debugEvents.push_back(evt);
}

DebugEventInfo LynxEventManager::GetEvent(uint16_t y, uint16_t x)
{
	auto lock = _lock.AcquireSafe();

	x /= 2; //convert to cycle value
	y /= 2; //convert to scanline value

	//Search without including larger background color first
	for(DebugEventInfo& evt : _sentEvents) {
		if(evt.Cycle == x && evt.Scanline == y) {
			return evt;
		}
	}

	//If no exact match, extend to the background color
	for(int i = (int)_sentEvents.size() - 1; i >= 0; i--) {
		DebugEventInfo& evt = _sentEvents[i];
		if(std::abs((int)evt.Cycle - (int)x) <= 1 && std::abs((int)evt.Scanline - (int)y) <= 1) {
			return evt;
		}
	}

	DebugEventInfo empty = {};
	empty.ProgramCounter = 0xFFFFFFFF;
	return empty;
}

bool LynxEventManager::ShowPreviousFrameEvents()
{
	return _config.ShowPreviousFrameEvents;
}

void LynxEventManager::SetConfiguration(BaseEventViewerConfig& config)
{
	_config = (LynxEventViewerConfig&)config;
}

EventViewerCategoryCfg LynxEventManager::GetEventConfig(DebugEventInfo& evt)
{
	switch(evt.Type) {
		default: return {};
		case DebugEventType::Breakpoint: return _config.MarkedBreakpoints;
		case DebugEventType::Irq: return _config.Irq;
		case DebugEventType::Register: break;
	}

	bool isRead = evt.Operation.Type == MemoryOperationType::Read;
	uint16_t addr = (uint16_t)evt.Operation.Address;
	uint8_t reg = (uint8_t)addr;
	if((addr & 0xFF00) == 0xFC00) {
		//Suzy
		if(reg == 0xB2 || reg == 0xB3) {
			return _config.CartAccess;
		} else if(isRead) {
			return _config.SuzyRead;
		}
		return reg >= 0x40 && reg < 0x80 ? _config.SuzyMathWrite : _config.SuzySpriteWrite;
	} else if((addr & 0xFF00) == 0xFD00) {
		//Mikey
		if(isRead) {
			return _config.MikeyRead;
		} else if(reg < 0x20) {
			return _config.MikeyTimerWrite;
		} else if(reg <= 0x50) {
			return _config.MikeyAudioWrite;
		} else if(reg >= 0x92 && reg <= 0x95) {
			return _config.MikeyDisplayWrite;
		} else if(reg >= 0xA0 && reg < 0xC0) {
			return _config.MikeyPaletteWrite;
		}
		return _config.MikeySystemWrite;
	}
	return isRead ? _config.MikeyRead : _config.MikeySystemWrite;
}

void LynxEventManager::ConvertScanlineCycleToRowColumn(int32_t& x, int32_t& y)
{
	y *= 2;
	x *= 2;
}

uint32_t LynxEventManager::TakeEventSnapshot(bool forAutoRefresh)
{
	DebugBreakHelper breakHelper(_debugger);
	auto lock = _lock.AcquireSafe();

	//The buffer contains the current frame's lines, followed by the previous frame's
	memcpy(_ppuBuffer, _mikey->GetScreenBuffer(), LynxMikey::PixelCount * sizeof(uint16_t));

	_snapshotCurrentFrame = _debugEvents;
	_snapshotPrevFrame = _prevDebugEvents;
	_snapshotScanline = _mikey->GetScanline();
	_snapshotCycle = _mikey->GetCycle();
	_forAutoRefresh = forAutoRefresh;

	_cyclesPerLine = std::clamp<uint32_t>(_mikey->GetCyclesPerLine(), LynxMikey::ScreenWidth, MaxCyclesPerLine);
	_scanlineCount = std::max<uint32_t>(_mikey->GetLineCount(), LynxMikey::ScreenHeight);
	return _scanlineCount;
}

FrameInfo LynxEventManager::GetDisplayBufferSize()
{
	FrameInfo size;
	size.Width = _cyclesPerLine * 2;
	size.Height = _scanlineCount * 2;
	return size;
}

void LynxEventManager::DrawScreen(uint32_t* buffer)
{
	//The picture is sent at the end of each line
	uint32_t firstCycle = _cyclesPerLine - LynxMikey::ScreenWidth;
	for(uint32_t y = 0; y < LynxMikey::ScreenHeight * 2; y++) {
		uint32_t* row = buffer + (y * _cyclesPerLine + firstCycle) * 2;
		uint16_t* src = _ppuBuffer + (y >> 1) * LynxMikey::ScreenWidth;
		for(uint32_t x = 0; x < LynxMikey::ScreenWidth * 2; x++) {
			row[x] = LynxDefaultVideoFilter::GetColor(src[x >> 1]);
		}
	}
}
