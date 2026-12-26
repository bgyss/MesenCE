#pragma once
#include "pch.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Shared/Video/BaseVideoFilter.h"

//The picture is already in ARGB format (18 bits are used): only the options for the colors are applied
class NdsDefaultVideoFilter : public BaseVideoFilter
{
private:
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

		_palette.resize(0x40000);
		for(uint32_t i = 0; i < 0x40000; i++) {
			uint8_t r = Convert6BitTo8Bit(i >> 12);
			uint8_t g = Convert6BitTo8Bit(i >> 6);
			uint8_t b = Convert6BitTo8Bit(i);
			ApplyColorOptions(r, g, b, config.Brightness, config.Contrast);
			_palette[i] = 0xFF000000 | (r << 16) | (g << 8) | b;
		}
	}

	static uint8_t Convert6BitTo8Bit(uint32_t color)
	{
		color &= 0x3F;
		return (uint8_t)((color << 2) | (color >> 4));
	}

protected:
	void OnBeforeApplyFilter() override
	{
		VideoConfig& config = _emu->GetSettings()->GetVideoConfig();
		if(_videoConfig.Hue != config.Hue || _videoConfig.Saturation != config.Saturation || _videoConfig.Contrast != config.Contrast || _videoConfig.Brightness != config.Brightness) {
			InitLookupTable();
		}
		_blendFilter.SetEnabled(_emu->GetSettings()->GetNdsConfig().BlendFrames);
	}

public:
	NdsDefaultVideoFilter(Emulator* emu) : BaseVideoFilter(emu)
	{
		InitLookupTable();
	}

	void ApplyFilter(uint16_t* ppuOutputBuffer) override
	{
		uint32_t* out = GetOutputBuffer();
		uint32_t* in = (uint32_t*)ppuOutputBuffer;
		uint32_t pixelCount = _baseFrameInfo.Height * _baseFrameInfo.Width;
		if(_palette.empty()) {
			memcpy(out, in, pixelCount * sizeof(uint32_t));
		} else {
			for(uint32_t i = 0; i < pixelCount; i++) {
				uint32_t color = in[i];
				out[i] = _palette[((color >> 6) & 0x3F000) | ((color >> 4) & 0xFC0) | ((color >> 2) & 0x3F)];
			}
		}
	}
};
