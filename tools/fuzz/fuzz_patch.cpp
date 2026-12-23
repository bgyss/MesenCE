// fuzz_patch.cpp - libFuzzer harness: the input is an IPS, UPS or BPS patch (picked by its magic
// bytes, as VirtualFile::ApplyPatch does), applied to a fixed 64 KB buffer.
#include "fuzz_common.h"
#include "Utilities/Patches/IpsPatcher.h"
#include "Utilities/Patches/UpsPatcher.h"
#include "Utilities/Patches/BpsPatcher.h"
#include <sstream>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	static vector<uint8_t> base = [] {
		vector<uint8_t> b(0x10000);
		for(size_t i = 0; i < b.size(); i++) {
			b[i] = (uint8_t)(i * 7 + (i >> 8));
		}
		return b;
	}();
	vector<uint8_t> input = base, output;
	string patch((const char*)data, size);
	if(size < 5) {
		return 0; // VirtualFile::ApplyPatch needs 5 bytes
	}
	if(patch.compare(0, 5, "PATCH") == 0) {
		std::stringstream in(patch);
		IpsPatcher::PatchBuffer(in, input, output);
	} else if(patch.compare(0, 4, "UPS1") == 0) {
		std::stringstream in(patch);
		UpsPatcher::PatchBuffer(in, input, output);
	} else if(patch.compare(0, 4, "BPS1") == 0) {
		std::stringstream in(patch);
		BpsPatcher::PatchBuffer(in, input, output);
	}
	return 0;
}
