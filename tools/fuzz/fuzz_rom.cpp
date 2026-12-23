// fuzz_rom.cpp - libFuzzer harness: the input is a ROM file for one console (FUZZ_SYSTEM, set
// per binary by tools/fuzz/Makefile). It runs the console's whole LoadRom path (header parsing,
// game database lookups, mapper or cartridge setup, battery RAM) and, with FUZZ_FRAMES=N, N frames.
#include "fuzz_common.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	shared_ptr<IConsole> console = Fuzz::Load(FUZZ_SYSTEM, data, size);
	if(console) {
		for(int i = 0; i < Fuzz::Frames(); i++) {
			console->RunFrame();
		}
		Fuzz::Release(console);
	}
	return 0;
}
