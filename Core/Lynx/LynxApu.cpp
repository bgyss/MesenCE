#include "pch.h"
#include "Lynx/LynxApu.h"
#include "Shared/Audio/SoundMixer.h"
#include "Shared/Emulator.h"
#include "Shared/EmuSettings.h"
#include "Utilities/Serializer.h"

LynxApu::LynxApu(Emulator* emu)
{
	_emu = emu;
	_filterFactor = 1.0 - std::exp(-2.0 * 3.14159265358979323846 * FilterFrequency / SampleRate);

	_soundBuffer = new int16_t[MaxSamples * 2];
	_left = blip_new(MaxSamples);
	_right = blip_new(MaxSamples);
	blip_set_rates(_left, ClockRate, SampleRate);
	blip_set_rates(_right, ClockRate, SampleRate);
}

LynxApu::~LynxApu()
{
	blip_delete(_left);
	blip_delete(_right);
	delete[] _soundBuffer;
}

void LynxApu::UpdateOutput(uint64_t clock, LynxMikeyState& state)
{
	uint32_t* volumes = _emu->GetSettings()->GetLynxConfig().ChannelVolumes;
	int32_t left = 0;
	int32_t right = 0;
	for(int i = 0; i < 4; i++) {
		//Each bit of Stereo disables a channel on one side, and each bit of Panning enables its attenuation (0: silent)
		int32_t output = (int8_t)state.Channels[i].Output * (int32_t)volumes[i];
		uint8_t attenuation = state.Attenuation[i];
		if(!(state.Stereo & (0x10 << i))) {
			left += output * ((state.Panning & (0x10 << i)) ? (attenuation >> 4) : 15);
		}
		if(!(state.Stereo & (0x01 << i))) {
			right += output * ((state.Panning & (0x01 << i)) ? (attenuation & 0x0F) : 15);
		}
	}

	//4 channels at the maximum volume: 4 * 128 * 100 * 15 = 768000 -> 20480
	int16_t outputLeft = (int16_t)(left * 2 / 75);
	int16_t outputRight = (int16_t)(right * 2 / 75);
	if(outputLeft == _prevLeft && outputRight == _prevRight) {
		return;
	}

	uint32_t time = (uint32_t)(clock - _startClock);
	if(outputLeft != _prevLeft) {
		blip_add_delta(_left, time, outputLeft - _prevLeft);
		_prevLeft = outputLeft;
	}
	if(outputRight != _prevRight) {
		blip_add_delta(_right, time, outputRight - _prevRight);
		_prevRight = outputRight;
	}
	if(_outputObserver) {
		_outputObserver(clock, outputLeft, outputRight);
	}
}

void LynxApu::ApplyFilter(int16_t& sample, double& filteredSample)
{
	filteredSample += (sample - filteredSample) * _filterFactor;
	sample = (int16_t)filteredSample;
}

void LynxApu::PlayQueuedAudio(uint64_t clock)
{
	uint32_t length = (uint32_t)(clock - _startClock);
	_startClock = clock;
	blip_end_frame(_left, length);
	blip_end_frame(_right, length);

	uint32_t sampleCount = (uint32_t)blip_read_samples(_left, _soundBuffer, MaxSamples, 1);
	blip_read_samples(_right, _soundBuffer + 1, MaxSamples, 1);

	if(_emu->GetSettings()->GetLynxConfig().EnableLowPassFilter) {
		for(uint32_t i = 0; i < sampleCount; i++) {
			ApplyFilter(_soundBuffer[i * 2], _filteredLeft);
			ApplyFilter(_soundBuffer[i * 2 + 1], _filteredRight);
		}
	}
	_emu->GetSoundMixer()->PlayAudioBuffer(_soundBuffer, sampleCount, SampleRate);
}

void LynxApu::Serialize(Serializer& s)
{
	if(!s.IsSaving()) {
		blip_clear(_left);
		blip_clear(_right);
	}
	if(s.GetFormat() != SerializeFormat::Map) {
		//Hide these entries from the Lua API
		SV(_startClock);
		SV(_prevLeft);
		SV(_prevRight);
	}
}
