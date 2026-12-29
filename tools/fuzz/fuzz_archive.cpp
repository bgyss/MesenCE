// fuzz_archive.cpp - libFuzzer harness: the input is a .zip or .7z archive (picked by its
// signature, as ArchiveReader::GetReader does). Every file it lists is extracted.
#include "fuzz_common.h"
#include "Utilities/ArchiveReader.h"
#include <sstream>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	std::stringstream in(string((const char*)data, size));
	unique_ptr<ArchiveReader> reader = ArchiveReader::GetReader(in);
	if(reader) {
		vector<uint8_t> out;
		for(const string& name : reader->GetFileList()) {
			out.clear();
			reader->ExtractFile(name, out);
		}
	}
	return 0;
}
