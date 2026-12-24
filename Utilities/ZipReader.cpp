#include "pch.h"
#include <string.h>
#include <sstream>
#include "ZipReader.h"

ZipReader::ZipReader()
{
	memset(&_zipArchive, 0, sizeof(mz_zip_archive));
}

ZipReader::~ZipReader()
{
	if(_initialized) {
		mz_zip_reader_end(&_zipArchive);
	}
}

bool ZipReader::InternalLoadArchive(void* buffer, size_t size)
{
	if(_initialized) {
		mz_zip_reader_end(&_zipArchive);
		memset(&_zipArchive, 0, sizeof(mz_zip_archive));
		_initialized = false;
	}

	return mz_zip_reader_init_mem(&_zipArchive, buffer, size, 0) != 0;
}

vector<string> ZipReader::InternalGetFileList()
{
	vector<string> fileList;
	if(_initialized) {
		for(int i = 0, len = (int)mz_zip_reader_get_num_files(&_zipArchive); i < len; i++) {
			mz_zip_archive_file_stat file_stat;
			if(!mz_zip_reader_file_stat(&_zipArchive, i, &file_stat)) {
				//MesenCE: skip the entry (its name was read uninitialised)
				std::cout << "mz_zip_reader_file_stat() failed!" << std::endl;
				continue;
			}

			fileList.push_back(file_stat.m_filename);
		}
	}
	return fileList;
}

bool ZipReader::ExtractFile(string filename, vector<uint8_t>& output)
{
	if(_initialized) {
		//MesenCE: miniz allocates the uncompressed size the archive declares before it decompresses,
		//so a 512-byte zip made it allocate gigabytes (found by tools/fuzz/fuzz_archive). Refuse
		//entries declared larger than any file MesenCE loads (a CD image is under 1 GiB).
		int index = mz_zip_reader_locate_file(&_zipArchive, filename.c_str(), nullptr, 0);
		mz_zip_archive_file_stat stat;
		if(index < 0 || !mz_zip_reader_file_stat(&_zipArchive, (mz_uint)index, &stat) || stat.m_uncomp_size > MaxEntrySize) {
			return false;
		}
		size_t uncompSize;
		void* p = mz_zip_reader_extract_to_heap(&_zipArchive, (mz_uint)index, &uncompSize, 0);
		if(!p) {
			return false;
		}

		output = vector<uint8_t>((uint8_t*)p, (uint8_t*)p + uncompSize);

		mz_free(p);

		return true;
	}

	return false;
}