#pragma once
#include "pch.h"
#include "Atari/AtariConsole.h"
#include "Atari/AtariPalettes.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Shared/Video/BaseVideoFilter.h"

//Converts the color codes output by the console (hue: bits 4-7, luminance: bits 0-3) to ARGB
class AtariDefaultVideoFilter : public BaseVideoFilter
{
private:
	uint32_t _palette[256] = {};
	VideoConfig _videoConfig = {};
	AtariTvSystem _tvSystem = AtariTvSystem::Ntsc;
	AtariConsole* _console = nullptr;

	void InitLookupTable()
	{
		VideoConfig& config = _emu->GetSettings()->GetVideoConfig();
		InitConversionMatrix(config.Hue, config.Saturation);

		for(int i = 0; i < 256; i++) {
			uint32_t color = GetColor(_console->GetModel(), _tvSystem, (uint8_t)i);
			uint8_t r = (uint8_t)(color >> 16);
			uint8_t g = (uint8_t)(color >> 8);
			uint8_t b = (uint8_t)color;
			if(config.Hue != 0 || config.Saturation != 0 || config.Brightness != 0 || config.Contrast != 0) {
				ApplyColorOptions(r, g, b, config.Brightness, config.Contrast);
			}
			_palette[i] = 0xFF000000 | (r << 16) | (g << 8) | b;
		}
		_videoConfig = config;
	}

protected:
	void OnBeforeApplyFilter() override
	{
		VideoConfig& config = _emu->GetSettings()->GetVideoConfig();
		AtariTvSystem tvSystem = _console->GetTvSystem();
		if(_tvSystem != tvSystem || _videoConfig.Hue != config.Hue || _videoConfig.Saturation != config.Saturation || _videoConfig.Contrast != config.Contrast || _videoConfig.Brightness != config.Brightness) {
			_tvSystem = tvSystem;
			InitLookupTable();
		}
		_blendFilter.SetEnabled(_console->IsFrameBlendingEnabled());
	}

public:
	AtariDefaultVideoFilter(Emulator* emu, AtariConsole* console) : BaseVideoFilter(emu)
	{
		_console = console;
		_tvSystem = console->GetTvSystem();
		InitLookupTable();
	}

	static uint32_t GetColor(AtariModel model, AtariTvSystem tvSystem, uint8_t colorCode)
	{
		if(model == AtariModel::Atari7800) {
			return Atari7800Palette[tvSystem == AtariTvSystem::Pal ? ((Atari7800PalHues[colorCode >> 4] << 4) | (colorCode & 0x0F)) : colorCode];
		}

		switch(tvSystem) {
			default:
			case AtariTvSystem::Ntsc: return AtariPaletteNtsc[colorCode >> 1];
			case AtariTvSystem::Pal: return AtariPalettePal[colorCode >> 1];
			case AtariTvSystem::Secam: return AtariPaletteSecam[colorCode >> 1];
		}
	}

	void ApplyFilter(uint16_t* ppuOutputBuffer) override
	{
		uint32_t* out = GetOutputBuffer();
		FrameInfo frame = _frameInfo;
		OverscanDimensions overscan = GetOverscan();
		for(uint32_t y = 0; y < frame.Height; y++) {
			uint16_t* in = ppuOutputBuffer + (y + overscan.Top) * _baseFrameInfo.Width + overscan.Left;
			for(uint32_t x = 0; x < frame.Width; x++) {
				out[y * frame.Width + x] = _palette[in[x] & 0xFF];
			}
		}
	}
};
