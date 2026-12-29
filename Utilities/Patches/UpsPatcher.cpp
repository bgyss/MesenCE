#include "pch.h"
#include <assert.h>
#include <cstring>
#include "UpsPatcher.h"
#include "CRC32.h"

int64_t UpsPatcher::ReadBase128Number(std::istream& file)
{
	int64_t result = 0;
	int shift = 0;
	uint8_t buffer;
	while(true) {
		file.read((char*)&buffer, 1);
		if(file.eof()) {
			return -1;
		}
		if(shift > 49) {
			//MesenCE: longer than any valid size (and the shifts below would overflow; found by
			//tools/fuzz/fuzz_patch)
			return -1;
		}
		result += (int64_t)(buffer & 0x7F) << shift;
		shift += 7;
		if(buffer & 0x80) {
			break;
		}
		result += (int64_t)1 << shift;
	}

	return result;
}

bool UpsPatcher::PatchBuffer(string upsFilepath, vector<uint8_t>& input, vector<uint8_t>& output)
{
	ifstream upsFile(upsFilepath, std::ios::in | std::ios::binary);
	if(upsFile) {
		return PatchBuffer(upsFile, input, output);
	}
	return false;
}

bool UpsPatcher::PatchBuffer(std::istream& upsFile, vector<uint8_t>& input, vector<uint8_t>& output)
{
	upsFile.seekg(0, std::ios::end);
	size_t fileSize = (size_t)upsFile.tellg();
	upsFile.seekg(0, std::ios::beg);

	char header[4];
	upsFile.read((char*)&header, 4);
	if(memcmp((char*)&header, "UPS1", 4) != 0) {
		//Invalid UPS file
		return false;
	}

	int64_t inputFileSize = ReadBase128Number(upsFile);
	int64_t outputFileSize = ReadBase128Number(upsFile);
	if(inputFileSize == -1 || outputFileSize == -1) {
		//Invalid file
		return false;
	}

	//MesenCE: the output size comes from the patch. Refuse a patch for another input size before
	//allocating (the input CRC check at the end rejected it anyway, after allocating up to the declared
	//output size: a 28-byte patch asked for 807 MB) and sizes past any ROM, and copy only as much of
	//the input as fits: an output smaller than the input overflowed the buffer. Found by
	//tools/fuzz/fuzz_patch.
	if(inputFileSize != (int64_t)input.size() || outputFileSize > MaxOutputSize) {
		return false;
	}
	output.resize((size_t)outputFileSize);
	std::copy(input.begin(), input.begin() + std::min(input.size(), output.size()), output.begin());

	uint32_t pos = 0;
	while((size_t)upsFile.tellg() < fileSize - 12) {
		int32_t offset = (int32_t)ReadBase128Number(upsFile);
		if(offset == -1) {
			//Invalid file
			return false;
		}

		pos += offset;

		while(true) {
			uint8_t xorValue = 0;
			upsFile.read((char*)&xorValue, 1);
			if((size_t)upsFile.tellg() > fileSize - 12) {
				//Invalid file
				return false;
			}

			if(pos >= output.size()) {
				//MesenCE: a write past the declared output size (unchecked before; tools/fuzz/fuzz_patch)
				return false;
			}
			output[pos] ^= xorValue;
			pos++;

			if(!xorValue) {
				break;
			}
		}
	}

	uint8_t inputChecksum[4];
	uint8_t outputChecksum[4];
	upsFile.read((char*)inputChecksum, 4);
	upsFile.read((char*)outputChecksum, 4);
	uint32_t patchInputCrc = inputChecksum[0] | (inputChecksum[1] << 8) | (inputChecksum[2] << 16) | (inputChecksum[3] << 24);
	uint32_t patchOutputCrc = outputChecksum[0] | (outputChecksum[1] << 8) | (outputChecksum[2] << 16) | (outputChecksum[3] << 24);
	uint32_t inputCrc = CRC32::GetCRC(input.data(), input.size());
	uint32_t outputCrc = CRC32::GetCRC(output.data(), output.size());

	if(patchInputCrc != inputCrc || patchOutputCrc != outputCrc) {
		return false;
	}
	return true;
}
