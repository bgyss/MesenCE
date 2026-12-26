#pragma once
#include "pch.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Shared/Video/BaseVideoFilter.h"

//The picture is already in RGB format: only the options for the colors are applied
class SaturnDefaultVideoFilter : public BaseVideoFilter
{
private:
	//With options for the colors: 7 bits are used for each color (the console has 5 or 8 bits, depending on the game)
	static constexpr uint32_t PaletteSize = 1 << 21;
	vector<uint32_t> _palette;
	VideoConfig _videoConfig = {};

	void InitLookupTable()
	{
		VideoConfig& config = _emu->GetSettings()->GetVideoConfig();
		_videoConfig = config;
		if(config.Hue == 0 && config.Saturation == 0 && config.Brightness == 0 && config.Contrast == 0) {
			_palette.clear();
			return;
		}

		InitConversionMatrix(config.Hue, config.Saturation);

		_palette.resize(PaletteSize);
		for(uint32_t i = 0; i < PaletteSize; i++) {
			uint8_t r = Convert7BitTo8Bit(i >> 14);
			uint8_t g = Convert7BitTo8Bit(i >> 7);
			uint8_t b = Convert7BitTo8Bit(i);
			ApplyColorOptions(r, g, b, config.Brightness, config.Contrast);
			_palette[i] = 0xFF000000 | (r << 16) | (g << 8) | b;
		}
	}

	static uint8_t Convert7BitTo8Bit(uint32_t color)
	{
		color &= 0x7F;
		return (uint8_t)((color << 1) | (color >> 6));
	}

protected:
	void OnBeforeApplyFilter() override
	{
		VideoConfig& config = _emu->GetSettings()->GetVideoConfig();
		if(_videoConfig.Hue != config.Hue || _videoConfig.Saturation != config.Saturation || _videoConfig.Contrast != config.Contrast || _videoConfig.Brightness != config.Brightness) {
			InitLookupTable();
		}
		_blendFilter.SetEnabled(_emu->GetSettings()->GetSaturnConfig().BlendFrames);
	}

public:
	SaturnDefaultVideoFilter(Emulator* emu) : BaseVideoFilter(emu)
	{
		InitLookupTable();
	}

	//High resolution pictures have twice as many pixels, in both directions
	HudScaleFactors GetScaleFactor() override
	{
		double scale = _baseFrameInfo.Width > 352 ? 2.0 : 1.0;
		return { scale, scale };
	}

	void ApplyFilter(uint16_t* ppuOutputBuffer) override
	{
		FrameInfo frame = _frameInfo;
		OverscanDimensions overscan = GetOverscan();
		uint32_t* out = GetOutputBuffer();
		uint32_t* in = (uint32_t*)ppuOutputBuffer + overscan.Top * _baseFrameInfo.Width + overscan.Left;

		for(uint32_t y = 0; y < frame.Height; y++) {
			if(_palette.empty()) {
				for(uint32_t x = 0; x < frame.Width; x++) {
					out[x] = in[x] | 0xFF000000;
				}
			} else {
				for(uint32_t x = 0; x < frame.Width; x++) {
					uint32_t color = in[x];
					out[x] = _palette[((color >> 3) & 0x1FC000) | ((color >> 2) & 0x3F80) | ((color >> 1) & 0x7F)];
				}
			}
			out += frame.Width;
			in += _baseFrameInfo.Width;
		}
	}
};
