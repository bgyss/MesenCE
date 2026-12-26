#pragma once
#include "pch.h"
#include <deque>
#include <future>
#include "Shared/BaseControlDevice.h"

class Emulator;

class RewindData
{
private:
	//Bigger states (e.g. the Nintendo DS's: 6.6 MB) are compressed by another thread, which avoids stopping the
	//emulation for the duration of 1 or 2 frames each time
	static constexpr size_t AsyncCompressionSize = 0x200000;

	vector<uint8_t> _saveStateData;
	std::shared_future<vector<uint8_t>> _asyncSaveStateData;
	shared_ptr<vector<uint8_t>> _uncompressedData;

	const vector<uint8_t>& GetCompressedData();
	shared_ptr<vector<uint8_t>> GetLastFullState(deque<RewindData>& prevStates, int32_t position);

	template<typename T>
	static void ProcessXorState(T& data, vector<uint8_t>& fullState);
	void GetUncompressedData(vector<uint8_t>& data, deque<RewindData>& prevStates, int32_t position);

public:
	std::deque<ControlDeviceState> InputLogs[BaseControlDevice::PortCount];
	int32_t FrameCount = 0;
	bool EndOfSegment = false;
	bool IsFullState = false;

	void GetStateData(stringstream& stateData, deque<RewindData>& prevStates, int32_t position);
	uint32_t GetStateSize();

	void LoadState(Emulator* emu, deque<RewindData>& prevStates, int32_t position = -1, bool sendNotification = true);
	void SaveState(Emulator* emu, deque<RewindData>& prevStates, int32_t position = -1);
};
