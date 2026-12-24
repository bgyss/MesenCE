// fuzz_cue.cpp - libFuzzer harness: the input is a .cue sheet, parsed by CdReader::LoadCue (used
// by the PC Engine CD and Sega CD loaders). The sheet lives in a temporary folder that holds a
// small BINARY track file and a valid 16-bit stereo 44.1 kHz WAVE file, so sheets that name
// "track.bin" or "track.wav" get past the file checks. After a successful load, the first and
// last sector of every track are read.
#include "fuzz_common.h"
#include "Shared/CdReader.h"
#include <fstream>

static string _cuePath;

static void WriteLe(std::ofstream& out, uint32_t v, int bytes)
{
	for(int i = 0; i < bytes; i++) {
		out.put((char)(v >> (i * 8)));
	}
}

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
	std::filesystem::path dir = std::filesystem::temp_directory_path() / "mesen-fuzz-cue";
	std::filesystem::create_directories(dir);
	{
		std::ofstream bin(dir / "track.bin", std::ios::binary);
		string sector(2352, '\0');
		for(int i = 0; i < 64; i++) {
			sector[15] = 1; // mode 1
			bin << sector;
		}
	}
	{
		uint32_t dataSize = 2352 * 16;
		std::ofstream wav(dir / "track.wav", std::ios::binary);
		wav << "RIFF";
		WriteLe(wav, 36 + dataSize, 4);
		wav << "WAVEfmt ";
		WriteLe(wav, 16, 4);
		WriteLe(wav, 1, 2); // PCM
		WriteLe(wav, 2, 2); // stereo
		WriteLe(wav, 44100, 4);
		WriteLe(wav, 44100 * 4, 4); // byte rate
		WriteLe(wav, 4, 2); // block align
		WriteLe(wav, 16, 2); // bits per sample
		wav << "data";
		WriteLe(wav, dataSize, 4);
		wav << string(dataSize, '\0');
	}
	_cuePath = (dir / "disc.cue").string();
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	VirtualFile cue(data, size, _cuePath);
	DiscInfo disc = {};
	if(CdReader::LoadCue(cue, disc)) {
		vector<uint8_t> sector;
		for(TrackInfo& trk : disc.Tracks) {
			for(uint32_t s : { trk.FirstSector, trk.LastSector }) {
				sector.clear();
				disc.ReadDataSector(s, sector);
				disc.ReadLeftSample(s, 0);
			}
		}
	}
	return 0;
}
