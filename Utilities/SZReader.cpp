#include "pch.h"
#include <algorithm>
#include <cstring>
#include "SZReader.h"
#include "Utilities/UTF8Util.h"
#include "SevenZip/7zMemBuffer.h"

SZReader::SZReader()
{
}

SZReader::~SZReader()
{
	SzArEx_Free(&_archive, &_allocImp);
}

bool SZReader::InternalLoadArchive(void* buffer, size_t size)
{
	if(_initialized) {
		SzArEx_Free(&_archive, &_allocImp);
		_initialized = false;
	}

	ISzAlloc allocImp { SzAlloc, SzFree };
	ISzAlloc allocTempImp { SzAllocTemp, SzFreeTemp };

	MemBufferInit(&_memBufferStream, &_lookStream, buffer, size);
	CrcGenerateTable();
	SzArEx_Init(&_archive);

	return !SzArEx_Open(&_archive, &_lookStream.s, &allocImp, &allocTempImp);
}

//MesenCE: names were copied into a fixed 2000-byte buffer, so a name over 999 UTF-16 units overflowed
//the heap (SzArEx_GetFileNameUtf16 writes the whole name). Size the buffer from the name's length.
string SZReader::GetEntryName(uint32_t index)
{
	size_t len = SzArEx_GetFileNameUtf16(&_archive, index, nullptr);
	vector<uint16_t> buffer(len + 1, 0);
	SzArEx_GetFileNameUtf16(&_archive, index, buffer.data());
	std::u16string name;
	for(size_t i = 0; i < len && buffer[i]; i++) {
		name.push_back((char16_t)buffer[i]);
	}
	return utf8::utf8::encode(name);
}

bool SZReader::ExtractFile(string filename, vector<uint8_t>& output)
{
	bool result = false;
	if(_initialized) {
		uint32_t blockIndex = 0xFFFFFFFF;
		uint8_t* outBuffer = 0;
		size_t outBufferSize = 0;

		for(uint32_t i = 0; i < _archive.NumFiles; i++) {
			size_t offset = 0;
			size_t outSizeProcessed = 0;
			unsigned isDir = SzArEx_IsDir(&_archive, i);
			if(isDir) {
				continue;
			}

			string entryName = GetEntryName(i);
			if(filename == entryName) {
				WRes res = SzArEx_Extract(&_archive, &_lookStream.s, i, &blockIndex, &outBuffer, &outBufferSize, &offset, &outSizeProcessed, &_allocImp, &_allocTempImp);
				if(res == SZ_OK) {
					output = vector<uint8_t>(outBuffer + offset, outBuffer + offset + outSizeProcessed);
					result = true;
				}
				IAlloc_Free(&_allocImp, outBuffer);
				break;
			}
		}
	}

	return result;
}

vector<string> SZReader::InternalGetFileList()
{
	vector<string> filenames;

	if(_initialized) {
		for(uint32_t i = 0; i < _archive.NumFiles; i++) {
			unsigned isDir = SzArEx_IsDir(&_archive, i);
			if(isDir) {
				continue;
			}

			filenames.push_back(GetEntryName(i));
		}
	}

	return filenames;
}