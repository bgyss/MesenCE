#include "pch.h"
#include "Atari/AtariMaria.h"
#include "Atari/Atari7800MemoryManager.h"
#include "Atari/AtariConsole.h"
#include "Shared/Emulator.h"
#include "Shared/EventType.h"
#include "Shared/RenderedFrame.h"
#include "Shared/Video/VideoDecoder.h"
#include "Utilities/Serializer.h"

AtariMaria::AtariMaria(Emulator* emu, AtariConsole* console)
{
	_emu = emu;
	_console = console;

	for(int i = 0; i < 2; i++) {
		_outputBuffers[i] = new uint16_t[ScreenWidth * MaxScreenHeight];
		memset(_outputBuffers[i], 0, ScreenWidth * MaxScreenHeight * sizeof(uint16_t));
	}
	_currentBuffer = _outputBuffers[0];

	_state.Ctrl = 0x60;
	SetNextEvent(LineEvent::LineStart, ClocksPerLine);
}

AtariMaria::~AtariMaria()
{
	delete[] _outputBuffers[0];
	delete[] _outputBuffers[1];
}

void AtariMaria::ResetClock()
{
	//Where the chip is when the console's BIOS starts the game
	_state.Scanline = 244;
	_state.Vblank = false;
	_state.ZoneListAddr = _screenHeight == ScreenHeightPal ? 0x2730 : 0x1F84;
	_state.NextZoneAddr = 0x1FF3;
	_state.DisplayListAddr = 0x2200;
	_state.Offset = 2;
	_lineClock = 0;
	_clock = 434;
	SetNextEvent(LineEvent::Dma, DmaClock);
}

void AtariMaria::SetRegion(bool isPal)
{
	_screenHeight = isPal ? ScreenHeightPal : ScreenHeightNtsc;
}

void AtariMaria::RunDebug(uint32_t clocks)
{
	for(uint32_t i = 0; i < clocks; i++) {
		Run(1);
		_emu->ProcessPpuCycle<CpuType::Atari>();
	}
}

void AtariMaria::SetNextEvent(LineEvent evt, uint32_t cycle)
{
	_nextEvent = evt;
	_nextEventClock = _lineClock + cycle;
}

void AtariMaria::ProcessEvent()
{
	switch(_nextEvent) {
		case LineEvent::LineStart:
			ProcessLineStart();
			if(_state.Scanline == VblankLines) {
				SetNextEvent(LineEvent::ZoneLoad, ZoneLoadClock);
			} else {
				SetNextEvent(LineEvent::LineReset, LineResetClock);
			}
			break;

		case LineEvent::ZoneLoad:
			RequestDma(true);
			SetNextEvent(LineEvent::LineReset, LineResetClock);
			break;

		case LineEvent::LineReset:
			ProcessLineReset();
			SetNextEvent(LineEvent::Dma, DmaClock);
			break;

		case LineEvent::Dma:
			if(IsPictureLine()) {
				RequestDma(false);
			}
			SetNextEvent(LineEvent::LineStart, ClocksPerLine);
			break;
	}
}

void AtariMaria::ProcessLineStart()
{
	_lineClock += ClocksPerLine;
	_state.Scanline++;
	if(_state.Scanline >= GetLineCount()) {
		_state.Vblank = true;
		_console->ProcessEndOfFrame(_currentBuffer, _state.FrameCount);

		_state.Scanline = 0;
		_currentBuffer = _currentBuffer == _outputBuffers[0] ? _outputBuffers[1] : _outputBuffers[0];
		_emu->ProcessEvent(EventType::StartFrame, CpuType::Atari);
	} else if(_state.Scanline == VblankLines) {
		_state.Vblank = false;
	}
}

void AtariMaria::ProcessLineReset()
{
	//Show the buffer that was just filled during the next line, and fill the other one
	Render(ScreenWidth);
	_renderedPixels = 0;
	_writeBuffer ^= 1;
	memset(_lineRam[_writeBuffer], 0, CellCount);
	if(!IsLateSync()) {
		_state.WaitSync = false;
	}
}

void AtariMaria::RequestDma(bool isZoneLoad)
{
	//A new value of CTRL needs 5 clocks to have an effect on the DMA
	bool isLateWrite = _ctrlWriteClock + 5 >= _nextEventClock;
	if(isLateWrite ? _prevDmaEnabled : IsDmaEnabled()) {
		_dmaState = DmaState::Requested;
		_isZoneLoad = isZoneLoad;
	}
}

int32_t AtariMaria::ExecDma()
{
	_dmaState = DmaState::Idle;

	int32_t haltClocks;
	if(IsDmaEnabled() || _ctrlWriteClock == _clock) {
		_fetchClock = _dmaClock;
		_lineResetClock = _nextEvent == LineEvent::LineStart ? (_lineClock + ClocksPerLine + LineResetClock) : _nextEventClock;
		if(_isZoneLoad) {
			_state.NextZoneAddr = _state.ZoneListAddr;
			LoadZone();
		} else {
			_state.DliEnabled = false;
			ProcessDisplayList();
		}
		haltClocks = (int32_t)(_fetchClock + 1 - _clock);
	} else {
		//The game disabled the DMA after the request (it's too late during the CPU's last cycle): nothing is
		//read, but the CPU is still stopped for up to 2 cycles
		haltClocks = (int32_t)(_ctrlWriteClock + 6 - _clock);
		if(haltClocks > 0) {
			_state.DliEnabled = false;
		}
	}

	if(_state.DliEnabled && haltClocks > -4) {
		//The interrupt occurs when the CPU restarts
		_nmiCycles = 2;
	}
	return haltClocks;
}

uint8_t AtariMaria::ReadDma(uint16_t addr)
{
	return _memoryManager->ReadDma(addr);
}

bool AtariMaria::RunFetchClocks(uint32_t count)
{
	//The DMA is aborted when the line ends
	_fetchClock += count;
	if(_fetchClock > _lineResetClock) {
		_fetchClock = _lineResetClock + 1;
		return false;
	}
	return true;
}

bool AtariMaria::IsHole(uint16_t addr)
{
	return (addr & 0x8000) && ((_state.Holey8 && (addr & 0x0800)) || (_state.Holey16 && (addr & 0x1000)));
}

void AtariMaria::LoadZone()
{
	uint8_t flags = ReadDma(_state.NextZoneAddr++);
	_state.Offset = flags & 0x0F;
	_state.Holey8 = (flags & 0x20) != 0;
	_state.Holey16 = (flags & 0x40) != 0;
	_state.DliEnabled |= (flags & 0x80) != 0;

	_state.DisplayListAddr = ReadDma(_state.NextZoneAddr++) << 8;
	_state.DisplayListAddr |= ReadDma(_state.NextZoneAddr++);
	_fetchClock += 6;
}

void AtariMaria::ProcessDisplayList()
{
	uint16_t addr = _state.DisplayListAddr;
	while(RunFetchClocks(4)) {
		uint16_t graphicsAddr = ReadDma(addr);
		uint8_t mode = ReadDma(addr + 1);
		bool isLongHeader = (mode & 0x5F) == 0x40;
		if(isLongHeader) {
			_state.WriteMode = (mode & 0x80) != 0;
		}

		if(!RunFetchClocks(3)) {
			break;
		} else if((mode & 0x5F) == 0) {
			//End of the list, but the chip still reads the rest of the header
			ReadDma(addr + 3);
			break;
		}
		graphicsAddr |= ReadDma(addr + 2) << 8;

		uint8_t paletteAndWidth = mode;
		addr += 3;
		if(isLongHeader) {
			if(!RunFetchClocks(2)) {
				break;
			}
			paletteAndWidth = ReadDma(addr++);
		}

		if(!RunFetchClocks(1)) {
			break;
		}
		_palette = paletteAndWidth >> 5;
		_cellPosition = ReadDma(addr++);

		//The width is stored as a negative number
		uint8_t width = 32 - (paletteAndWidth & 0x1F);
		if(!ProcessObject(graphicsAddr, width, isLongHeader && (mode & 0x20))) {
			break;
		}
	}

	_fetchClock += 2;
	if(_state.Offset == 0) {
		LoadZone();
	} else {
		_state.Offset--;
	}
}

bool AtariMaria::ProcessObject(uint16_t graphicsAddr, uint8_t width, bool isIndirect)
{
	uint16_t offset = _state.Offset << 8;
	for(uint8_t i = 0; i < width; i++, graphicsAddr++) {
		uint16_t addr = graphicsAddr + offset;
		if(isIndirect) {
			//The object is a list of characters: read the character, then 1 or 2 bytes of its graphics
			if(!RunFetchClocks(4)) {
				return false;
			}

			addr = ((_state.CharBase << 8) | ReadDma(graphicsAddr)) + offset;
			uint32_t clocks = 2;
			if(_state.Ctrl & 0x10) {
				if(!RunFetchClocks(2)) {
					return false;
				}
				if(!IsHole(addr)) {
					WriteCells(ReadDma(addr));
				}
				addr++;
				clocks = 3;
			}

			if(!IsDmaEnabled()) {
				//The CPU disabled the DMA during its last cycle: the list stops here
				_fetchClock += clocks - 1;
				return false;
			} else if(!RunFetchClocks(clocks)) {
				return false;
			}
		} else if(!RunFetchClocks(3)) {
			//The next address is already on the bus
			ReadDma(addr);
			return false;
		}

		if(IsHole(addr)) {
			//The chip doesn't read anything more for this object
			return true;
		}
		WriteCells(ReadDma(addr));
	}
	return true;
}

void AtariMaria::WriteCells(uint8_t data)
{
	//The end of the line swaps the buffers just before the DMA stops: the last bytes end up in the next line
	while(_fetchClock + 2 >= _lineResetClock && _nextEventClock <= _lineResetClock) {
		ProcessEvent();
	}

	uint8_t* cells = _lineRam[_writeBuffer];
	bool isTransparent = !(_state.Ctrl & 0x04);
	auto writeCell = [=](uint8_t position, uint8_t cell) {
		if((cell & 0x03) || !isTransparent) {
			cells[position] = cell;
		}
	};

	if(_state.WriteMode) {
		uint8_t palette = (_palette & 0x04) << 2;
		writeCell(_cellPosition, palette | (data & 0x0C) | (data >> 6));
		writeCell(_cellPosition + 1, palette | ((data & 0x03) << 2) | ((data >> 4) & 0x03));
		_cellPosition += 2;
	} else {
		uint8_t palette = _palette << 2;
		writeCell(_cellPosition, palette | (data >> 6));
		writeCell(_cellPosition + 1, palette | ((data >> 4) & 0x03));
		writeCell(_cellPosition + 2, palette | ((data >> 2) & 0x03));
		writeCell(_cellPosition + 3, palette | (data & 0x03));
		_cellPosition += 4;
	}
}

void AtariMaria::UpdateColors()
{
	_colorsChanged = false;

	uint8_t mask = (_state.Ctrl & 0x80) ? 0x0F : 0xFF; //No color burst: black and white
	auto getColor = [=](uint8_t palette, uint8_t color) -> uint8_t {
		return (color ? _state.Colors[palette][color - 1] : _state.Background) & mask;
	};

	for(uint8_t cell = 0; cell < 32; cell++) {
		uint8_t left = 0;
		uint8_t right = 0;
		uint8_t palette = cell >> 2;
		switch(_state.Ctrl & 0x03) {
			case 0:
			case 1:
				//160 pixels
				left = cell & 0x03;
				right = left;
				break;

			case 2:
				//320 pixels, the palette's bits are used as the low bits of the colors (320B, 320D)
				left = (cell & 0x02) | ((cell >> 3) & 0x01);
				right = ((cell & 0x01) << 1) | ((cell >> 2) & 0x01);
				palette &= 0x04;
				break;

			case 3:
				//320 pixels, 1 bit per pixel (320A, 320C)
				left = cell & 0x02;
				right = (cell & 0x01) << 1;
				break;
		}
		_cellColors[0][cell] = getColor(palette, left);
		_cellColors[1][cell] = getColor(palette, right);
	}
}

void AtariMaria::Render(uint32_t endPixel)
{
	if(!IsPictureLine() || _renderedPixels >= endPixel) {
		return;
	}

	if(_colorsChanged) {
		UpdateColors();
	}

	uint16_t* row = _currentBuffer + (_state.Scanline - VblankLines) * ScreenWidth;
	uint8_t* cells = _lineRam[_writeBuffer ^ 1];
	for(uint32_t x = _renderedPixels; x < endPixel; x++) {
		row[x] = _cellColors[x & 0x01][cells[x >> 1]];
	}
	_renderedPixels = endPixel;
}

void AtariMaria::RenderUntil(uint32_t delay)
{
	uint32_t cycle = GetCycle() + delay;
	if(cycle > FirstPixelClock && _nextEvent == LineEvent::LineReset) {
		Render(std::min(cycle - FirstPixelClock, ScreenWidth));
	}
}

uint8_t AtariMaria::Read(uint8_t addr, uint8_t openBus)
{
	//The only register that can be read is MSTAT, and only its bit 7 is connected
	if((addr & 0x1F) == 0x08) {
		return (_state.Vblank ? 0x80 : 0) | (openBus & 0x7F);
	}
	return openBus;
}

void AtariMaria::Write(uint8_t addr, uint8_t value)
{
	addr &= 0x1F;
	switch(addr) {
		case 0x00:
			RenderUntil(2);
			_state.Background = value;
			_colorsChanged = true;
			break;

		case 0x04:
			_state.WaitSync = true;
			_syncWriteClock = _clock;
			break;
		case 0x08: break;
		case 0x0C: _state.ZoneListAddr = (_state.ZoneListAddr & 0x00FF) | (value << 8); break;
		case 0x10: _state.ZoneListAddr = (_state.ZoneListAddr & 0xFF00) | value; break;
		case 0x14: _state.CharBase = value; break;
		case 0x18: break;

		case 0x1C:
			//The pixels' format changes 1 clock after the color burst
			RenderUntil(4);
			_prevDmaEnabled = IsDmaEnabled();
			_ctrlWriteClock = _clock;
			_state.Ctrl = (_state.Ctrl & 0x7F) | (value & 0x80);
			_colorsChanged = true;
			RenderUntil(5);
			_state.Ctrl = value;
			_colorsChanged = true;
			break;

		default:
			RenderUntil(2);
			_state.Colors[addr >> 2][(addr & 0x03) - 1] = value;
			_colorsChanged = true;
			break;
	}
}

AtariMariaState& AtariMaria::GetState()
{
	_state.Cycle = GetCycle();
	return _state;
}

void AtariMaria::SetState(AtariMariaState& state)
{
	_state = state;
	_colorsChanged = true;
}

uint16_t* AtariMaria::GetScreenBuffer(bool previousBuffer)
{
	return (previousBuffer == (_currentBuffer == _outputBuffers[0])) ? _outputBuffers[1] : _outputBuffers[0];
}

void AtariMaria::DebugSendFrame()
{
	//Blank everything after the beam's current position
	uint32_t cycle = GetCycle();
	RenderUntil(0);
	uint32_t offset = 0;
	if(IsPictureLine()) {
		offset = (_state.Scanline - VblankLines) * ScreenWidth;
		if(cycle > FirstPixelClock) {
			offset += std::min(cycle - FirstPixelClock, ScreenWidth);
		}
	}
	std::fill(_currentBuffer + offset, _currentBuffer + _screenHeight * ScreenWidth, 0);

	RenderedFrame frame(_currentBuffer, ScreenWidth, _screenHeight, 1.0, _state.FrameCount);
	_emu->GetVideoDecoder()->UpdateFrame(frame, false, false);
}

void AtariMaria::Serialize(Serializer& s)
{
	SV(_state.FrameCount);
	SV(_state.Scanline);
	SV(_state.Vblank);
	SV(_state.WaitSync);
	SV(_state.Background);
	uint8_t* colors = _state.Colors[0];
	SVArray(colors, 24);
	SV(_state.Ctrl);
	SV(_state.CharBase);
	SV(_state.ZoneListAddr);
	SV(_state.NextZoneAddr);
	SV(_state.DisplayListAddr);
	SV(_state.Offset);
	SV(_state.Holey8);
	SV(_state.Holey16);
	SV(_state.DliEnabled);
	SV(_state.WriteMode);

	SV(_clock);
	SV(_lineClock);
	SV(_nextEventClock);
	SV(_syncWriteClock);
	SV(_ctrlWriteClock);
	SV(_prevDmaEnabled);
	SV(_nextEvent);
	SV(_dmaState);
	SV(_isZoneLoad);
	SV(_dmaClock);
	SV(_nmiCycles);

	uint8_t* lineRam = _lineRam[0];
	SVArray(lineRam, 2 * 256);
	SV(_writeBuffer);
	SV(_renderedPixels);

	if(!s.IsSaving()) {
		_colorsChanged = true;
	}
}
