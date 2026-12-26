#pragma once
#include "pch.h"
#include "Shared/ColorUtilities.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Shared/Video/BaseVideoFilter.h"

//Converts the colors of the console (green: bits 8-11, blue: bits 4-7, red: bits 0-3) to ARGB
class LynxDefaultVideoFilter : public BaseVideoFilter
{
private:
	uint32_t _palette[0x1000] = {};
	VideoConfig _videoConfig = {};

	void InitLookupTable()
	{
		VideoConfig& config = _emu->GetSettings()->GetVideoConfig();
		InitConversionMatrix(config.Hue, config.Saturation);

		for(uint32_t i = 0; i < 0x1000; i++) {
			uint32_t color = GetColor((uint16_t)i);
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
		if(_videoConfig.Hue != config.Hue || _videoConfig.Saturation != config.Saturation || _videoConfig.Contrast != config.Contrast || _videoConfig.Brightness != config.Brightness) {
			InitLookupTable();
		}
		_blendFilter.SetEnabled(_emu->GetSettings()->GetLynxConfig().BlendFrames);
	}

public:
	LynxDefaultVideoFilter(Emulator* emu) : BaseVideoFilter(emu)
	{
		InitLookupTable();
	}

	static uint32_t GetColor(uint16_t color)
	{
		uint8_t r = ColorUtilities::Convert4BitTo8Bit(color & 0x0F);
		uint8_t g = ColorUtilities::Convert4BitTo8Bit((color >> 8) & 0x0F);
		uint8_t b = ColorUtilities::Convert4BitTo8Bit((color >> 4) & 0x0F);
		return 0xFF000000 | (r << 16) | (g << 8) | b;
	}

	void ApplyFilter(uint16_t* ppuOutputBuffer) override
	{
		uint32_t* out = GetOutputBuffer();
		for(uint32_t i = 0, len = _baseFrameInfo.Height * _baseFrameInfo.Width; i < len; i++) {
			out[i] = _palette[ppuOutputBuffer[i] & 0xFFF];
		}
	}
};
