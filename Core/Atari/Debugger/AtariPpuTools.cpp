#include "pch.h"
#include "Atari/Debugger/AtariPpuTools.h"
#include "Atari/AtariConsole.h"
#include "Atari/AtariDefaultVideoFilter.h"
#include "Atari/AtariMaria.h"
#include "Atari/AtariTia.h"
#include "Debugger/DebugBreakHelper.h"
#include "Debugger/Debugger.h"

AtariPpuTools::AtariPpuTools(Debugger* debugger, Emulator* emu, AtariConsole* console) : PpuTools(debugger, emu)
{
	_console = console;
}

DebugPaletteInfo AtariPpuTools::GetPaletteInfo(GetPaletteInfoOptions options)
{
	if(_console->GetModel() == AtariModel::Atari7800) {
		return GetMariaPaletteInfo();
	}

	DebugPaletteInfo info = {};
	AtariTiaState& state = _console->GetTia()->GetState();

	//COLUBK, COLUPF, COLUP0, COLUP1
	uint8_t colors[4] = { state.ColorBk, state.ColorPf, state.ColorP0, state.ColorP1 };
	info.ColorCount = 4;
	info.BgColorCount = 2;
	info.SpriteColorCount = 2;
	info.SpritePaletteOffset = 2;
	info.ColorsPerPalette = 4;
	info.RawFormat = RawPaletteFormat::Indexed;
	for(int i = 0; i < 4; i++) {
		info.RawPalette[i] = colors[i];
		info.RgbPalette[i] = 0xFF000000 | AtariDefaultVideoFilter::GetColor(_console->GetModel(), _console->GetTvSystem(), colors[i]);
	}
	return info;
}

DebugPaletteInfo AtariPpuTools::GetMariaPaletteInfo()
{
	//8 palettes of 3 colors, and the background's color
	DebugPaletteInfo info = {};
	AtariMariaState& state = _console->GetMaria()->GetState();
	info.ColorCount = 32;
	info.BgColorCount = 0;
	info.SpriteColorCount = 32;
	info.SpritePaletteOffset = 0;
	info.ColorsPerPalette = 4;
	info.RawFormat = RawPaletteFormat::Indexed;
	for(int i = 0; i < 32; i++) {
		uint8_t color = (i & 0x03) ? state.Colors[i >> 2][(i & 0x03) - 1] : state.Background;
		info.RawPalette[i] = color;
		info.RgbPalette[i] = 0xFF000000 | AtariDefaultVideoFilter::GetColor(_console->GetModel(), _console->GetTvSystem(), color);
	}
	return info;
}

void AtariPpuTools::SetPaletteColor(int32_t colorIndex, uint32_t color)
{
	DebugBreakHelper helper(_debugger);
	if(_console->GetModel() == AtariModel::Atari7800) {
		AtariMariaState state = _console->GetMaria()->GetState();
		if(colorIndex & 0x03) {
			state.Colors[(colorIndex >> 2) & 0x07][(colorIndex & 0x03) - 1] = (uint8_t)color;
		} else {
			state.Background = (uint8_t)color;
		}
		_console->GetMaria()->SetState(state);
		return;
	}

	AtariTiaState state = _console->GetTia()->GetState();
	switch(colorIndex) {
		case 0: state.ColorBk = (uint8_t)color; break;
		case 1: state.ColorPf = (uint8_t)color; break;
		case 2: state.ColorP0 = (uint8_t)color; break;
		case 3: state.ColorP1 = (uint8_t)color; break;
	}
	_console->GetTia()->SetState(state);
}

DebugTilemapInfo AtariPpuTools::GetTilemap(GetTilemapOptions options, BaseState& state, BaseState& ppuToolsState, uint8_t* vram, uint32_t* palette, uint32_t* outBuffer)
{
	std::fill(outBuffer, outBuffer + EmptyViewSize * EmptyViewSize, 0xFF000000);
	return {};
}

DebugSpritePreviewInfo AtariPpuTools::GetSpritePreviewInfo(GetSpritePreviewOptions options, BaseState& state, BaseState& ppuToolsState)
{
	DebugSpritePreviewInfo info = {};
	info.Width = EmptyViewSize;
	info.Height = EmptyViewSize;
	info.VisibleWidth = EmptyViewSize;
	info.VisibleHeight = EmptyViewSize;
	return info;
}

void AtariPpuTools::GetSpriteList(GetSpritePreviewOptions options, BaseState& baseState, BaseState& ppuToolsState, uint8_t* vram, uint8_t* oamRam, uint32_t* palette, DebugSpriteInfo outBuffer[], uint32_t* spritePreviews, uint32_t* screenPreview)
{
	std::fill(screenPreview, screenPreview + EmptyViewSize * EmptyViewSize, 0xFF000000);
}
