#include "pch.h"
#include "Shared/RewindData.h"
#include "Shared/Emulator.h"
#include "Shared/SaveStateManager.h"
#include "Utilities/CompressionHelper.h"

const vector<uint8_t>& RewindData::GetCompressedData()
{
	return _asyncSaveStateData.valid() ? _asyncSaveStateData.get() : _saveStateData;
}

uint32_t RewindData::GetStateSize()
{
	if(_asyncSaveStateData.valid() && _asyncSaveStateData.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
		//Not compressed yet - don't wait for it
		return 0;
	}
	return (uint32_t)GetCompressedData().size();
}

shared_ptr<vector<uint8_t>> RewindData::GetLastFullState(deque<RewindData>& prevStates, int32_t position)
{
	while(position >= 0 && position < prevStates.size()) {
		RewindData& prevState = prevStates[position];
		if(prevState.IsFullState) {
			if(prevState._uncompressedData) {
				return prevState._uncompressedData;
			}

			shared_ptr<vector<uint8_t>> data = std::make_shared<vector<uint8_t>>();
			CompressionHelper::Decompress(prevState.GetCompressedData(), *data);
			return data;
		}
		position--;
	}
	return nullptr;
}

template<typename T>
void RewindData::ProcessXorState(T& data, vector<uint8_t>& fullState)
{
	for(size_t i = 0, len = std::min(fullState.size(), data.size()); i < len; i++) {
		data[i] ^= fullState[i];
	}
}

void RewindData::GetUncompressedData(vector<uint8_t>& data, deque<RewindData>& prevStates, int32_t position)
{
	CompressionHelper::Decompress(GetCompressedData(), data);

	if(!IsFullState) {
		//XOR with the last full state to restore the state's data to its initial state
		position = (position > 0 ? position : (int32_t)prevStates.size()) - 1;
		shared_ptr<vector<uint8_t>> fullState = GetLastFullState(prevStates, position);
		if(fullState) {
			ProcessXorState(data, *fullState);
		}
	}
}

void RewindData::GetStateData(stringstream& stateData, deque<RewindData>& prevStates, int32_t position)
{
	vector<uint8_t> data;
	GetUncompressedData(data, prevStates, position);
	stateData.write((char*)data.data(), data.size());
}

void RewindData::LoadState(Emulator* emu, deque<RewindData>& prevStates, int32_t position, bool sendNotification)
{
	if(GetCompressedData().size() == 0) {
		return;
	}

	vector<uint8_t> data;
	GetUncompressedData(data, prevStates, position);

	stringstream stream;
	stream.write((char*)data.data(), data.size());
	stream.seekg(0, ios::beg);

	emu->Deserialize(stream, SaveStateManager::FileFormatVersion, true, std::nullopt, sendNotification);
}

void RewindData::SaveState(Emulator* emu, deque<RewindData>& prevStates, int32_t position)
{
	std::stringstream state;
	emu->Serialize(state, true, 0);

	string data = state.str();
	shared_ptr<vector<uint8_t>> fullState;

	position = position > 0 ? position : (int32_t)prevStates.size();

	if(position > 0 && (position % 30) != 0) {
		//Only keep what changed since the last full state
		fullState = GetLastFullState(prevStates, position - 1);
	} else {
		IsFullState = true;
		while(position > 0) {
			position--;
			RewindData& prevState = prevStates[position];
			if(prevState.IsFullState) {
				//Get rid of previous full state's uncompressed data once the next full state is added
				prevState._uncompressedData = {};
				break;
			}
		}

		//Keep uncompressed data for the next 30 states - this avoids having to decompress the state 30 times
		_uncompressedData = std::make_shared<vector<uint8_t>>(data.begin(), data.end());
	}

	auto compressState = [](string data, shared_ptr<vector<uint8_t>> fullState) {
		if(fullState) {
			ProcessXorState(data, *fullState);
		}

		vector<uint8_t> compressedData;
		CompressionHelper::Compress(data, 1, compressedData);
		return compressedData;
	};

	if(data.size() >= AsyncCompressionSize) {
		_asyncSaveStateData = std::async(std::launch::async, compressState, std::move(data), fullState).share();
	} else {
		_saveStateData = compressState(std::move(data), fullState);
	}
	FrameCount = 0;
}
