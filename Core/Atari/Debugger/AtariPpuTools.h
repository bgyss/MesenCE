#pragma once
#include "pch.h"
#include "Debugger/PpuTools.h"

class Debugger;
class Emulator;
class AtariConsole;

//The consoles have no tilemaps, and objects are only defined line by line: only the palette viewer (and
//the tile viewer, on the cartridge's data) have something to show
class AtariPpuTools final : public PpuTools
{
private:
	//The viewers can be left open when an Atari game is loaded, and can't show an empty picture
	static constexpr uint32_t EmptyViewSize = 8;

	AtariConsole* _console = nullptr;

	DebugPaletteInfo GetMariaPaletteInfo();

public:
	AtariPpuTools(Debugger* debugger, Emulator* emu, AtariConsole* console);

	DebugPaletteInfo GetPaletteInfo(GetPaletteInfoOptions options) override;
	void SetPaletteColor(int32_t colorIndex, uint32_t color) override;

	DebugTilemapTileInfo GetTilemapTileInfo(uint32_t x, uint32_t y, uint8_t* vram, GetTilemapOptions options, BaseState& baseState, BaseState& ppuToolsState) override { return {}; }
	FrameInfo GetTilemapSize(GetTilemapOptions options, BaseState& state) override { return { EmptyViewSize, EmptyViewSize }; }
	DebugTilemapInfo GetTilemap(GetTilemapOptions options, BaseState& state, BaseState& ppuToolsState, uint8_t* vram, uint32_t* palette, uint32_t* outBuffer) override;

	DebugSpritePreviewInfo GetSpritePreviewInfo(GetSpritePreviewOptions options, BaseState& state, BaseState& ppuToolsState) override;
	void GetSpriteList(GetSpritePreviewOptions options, BaseState& baseState, BaseState& ppuToolsState, uint8_t* vram, uint8_t* oamRam, uint32_t* palette, DebugSpriteInfo outBuffer[], uint32_t* spritePreviews, uint32_t* screenPreview) override;
};
