// fuzz_state.cpp - libFuzzer harness: the input is a save-state stream (the part of a .mss file
// that Emulator::Deserialize reads, compressed or not) loaded into a console running a small
// built-in ROM, which then runs one frame. Save states come from files users share and, in
// netplay, from the server, so they are untrusted input.
//
// FUZZ_SEED_OUT=dir writes seed states (uncompressed and compressed, after 0 and 30 frames) into
// dir and exits.
#include "fuzz_common.h"
#include "Shared/SaveStateManager.h"
#include "Utilities/Serializer.h"
#include <fstream>
#include <sstream>

static vector<uint8_t> _rom;

static string Save(IConsole& c, int compression)
{
	Serializer s(SaveStateManager::FileFormatVersion, true);
	s.Stream(c, "", -1);
	std::stringstream out;
	s.SaveTo(out, compression);
	return out.str();
}

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
	_rom = Fuzz::MinimalRom(FUZZ_SYSTEM);
	if(const char* dir = getenv("FUZZ_SEED_OUT")) {
		shared_ptr<IConsole> c = Fuzz::Load(FUZZ_SYSTEM, _rom.data(), _rom.size());
		if(!c) {
			fprintf(stderr, "the built-in %s ROM did not load\n", FUZZ_SYSTEM);
			exit(1);
		}
		std::filesystem::create_directories(dir);
		for(int frames : { 0, 30 }) {
			for(int f = 0; f < (frames ? 30 : 0); f++) {
				c->RunFrame();
			}
			for(int level : { 0, 1 }) {
				std::ofstream out(string(dir) + "/seed-f" + std::to_string(frames) + "-c" + std::to_string(level), std::ios::binary);
				out << Save(*c, level);
			}
		}
		Fuzz::Release(c);
		exit(0);
	}
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	shared_ptr<IConsole> console = Fuzz::Load(FUZZ_SYSTEM, _rom.data(), _rom.size());
	if(!console) {
		abort(); // the built-in ROM always loads
	}
	Serializer s(SaveStateManager::FileFormatVersion, false);
	std::stringstream in(string((const char*)data, size));
	if(s.LoadFrom(in)) {
		s.Stream(*console, "", -1);
		console->RunFrame();
	}
	Fuzz::Release(console);
	return 0;
}
