#pragma once

#include "pch.h"

class BpsPatcher
{
private:
	//MesenCE: the largest output a patch may declare (the largest ROMs are 64 MB; ZipReader uses the same bound)
	static constexpr int64_t MaxOutputSize = 1ll << 30;
	static int64_t ReadBase128Number(std::istream& file);

public:
	static bool PatchBuffer(std::istream& bpsFile, vector<uint8_t>& input, vector<uint8_t>& output);
	static bool PatchBuffer(string bpsFilepath, vector<uint8_t>& input, vector<uint8_t>& output);
};