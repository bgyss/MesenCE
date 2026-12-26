#include "pch.h"
#include "Lynx/Debugger/LynxPpuTools.h"
#include "Lynx/LynxConsole.h"
#include "Lynx/LynxDefaultVideoFilter.h"
#include "Lynx/LynxMikey.h"
#include "Lynx/LynxSuzy.h"
#include "Debugger/DebugBreakHelper.h"
#include "Debugger/Debugger.h"

LynxPpuTools::LynxPpuTools(Debugger* debugger, Emulator* emu, LynxConsole* console) : PpuTools(debugger, emu)
{
	_console = console;
}

DebugPaletteInfo LynxPpuTools::GetPaletteInfo(GetPaletteInfoOptions options)
{
	DebugPaletteInfo info = {};
	LynxMikeyState& state = _console->GetMikey()->GetState();
	info.ColorCount = 16;
	info.BgColorCount = 0;
	info.SpriteColorCount = 16;
	info.SpritePaletteOffset = 0;
	info.ColorsPerPalette = 16;
	info.RawFormat = RawPaletteFormat::Gbr444;
	for(int i = 0; i < 16; i++) {
		info.RawPalette[i] = state.Palette[i];
		info.RgbPalette[i] = LynxDefaultVideoFilter::GetColor(state.Palette[i]);
	}
	return info;
}

void LynxPpuTools::SetPaletteColor(int32_t colorIndex, uint32_t color)
{
	DebugBreakHelper helper(_debugger);
	uint8_t r = (color >> 20) & 0x0F;
	uint8_t g = (color >> 12) & 0x0F;
	uint8_t b = (color >> 4) & 0x0F;
	_console->GetMikey()->GetState().Palette[colorIndex & 0x0F] = (g << 8) | (b << 4) | r;
}

uint16_t LynxPpuTools::GetBufferAddress(uint8_t layer)
{
	switch(layer) {
		default:
		case 0: return _console->GetMikey()->GetState().DisplayAddress;
		case 1: return _console->GetSuzy()->GetState().VidBas;
		case 2: return _console->GetSuzy()->GetState().CollBas;
	}
}

FrameInfo LynxPpuTools::GetTilemapSize(GetTilemapOptions options, BaseState& state)
{
	return { LynxMikey::ScreenWidth, LynxMikey::ScreenHeight };
}

DebugTilemapInfo LynxPpuTools::GetTilemap(GetTilemapOptions options, BaseState& state, BaseState& ppuToolsState, uint8_t* vram, uint32_t* palette, uint32_t* outBuffer)
{
	DebugTilemapInfo info = {};
	info.Bpp = 4;
	info.Format = TileFormat::WsBpp4Packed;
	info.TileWidth = 1;
	info.TileHeight = 1;
	info.ColumnCount = LynxMikey::ScreenWidth;
	info.RowCount = LynxMikey::ScreenHeight;
	info.TilemapAddress = GetBufferAddress(options.Layer);
	info.TilesetAddress = info.TilemapAddress;

	bool grayscale = options.DisplayMode == TilemapDisplayMode::Grayscale;
	uint32_t* colors = grayscale ? (uint32_t*)_grayscaleColorsBpp4 : palette;
	uint16_t addr = (uint16_t)info.TilemapAddress;
	for(uint32_t i = 0; i < LynxMikey::PixelCount; i += 2) {
		uint8_t value = vram[addr++];
		outBuffer[i] = colors[value >> 4];
		outBuffer[i + 1] = colors[value & 0x0F];
	}
	return info;
}

DebugTilemapTileInfo LynxPpuTools::GetTilemapTileInfo(uint32_t x, uint32_t y, uint8_t* vram, GetTilemapOptions options, BaseState& baseState, BaseState& ppuToolsState)
{
	DebugTilemapTileInfo info = {};
	if(x >= LynxMikey::ScreenWidth || y >= LynxMikey::ScreenHeight) {
		return info;
	}

	uint16_t addr = (uint16_t)(GetBufferAddress(options.Layer) + (y * LynxMikey::ScreenWidth + x) / 2);
	info.Row = y;
	info.Column = x;
	info.Width = 1;
	info.Height = 1;
	info.TileMapAddress = addr;
	info.PixelData = (x & 0x01) ? (vram[addr] & 0x0F) : (vram[addr] >> 4);
	info.PaletteIndex = 0;
	return info;
}

DebugSpritePreviewInfo LynxPpuTools::GetSpritePreviewInfo(GetSpritePreviewOptions options, BaseState& state, BaseState& ppuToolsState)
{
	DebugSpritePreviewInfo info = {};
	info.Width = EmptyViewSize;
	info.Height = EmptyViewSize;
	info.VisibleWidth = EmptyViewSize;
	info.VisibleHeight = EmptyViewSize;
	return info;
}

void LynxPpuTools::GetSpriteList(GetSpritePreviewOptions options, BaseState& baseState, BaseState& ppuToolsState, uint8_t* vram, uint8_t* oamRam, uint32_t* palette, DebugSpriteInfo outBuffer[], uint32_t* spritePreviews, uint32_t* screenPreview)
{
	std::fill(screenPreview, screenPreview + EmptyViewSize * EmptyViewSize, 0xFF000000);
}
