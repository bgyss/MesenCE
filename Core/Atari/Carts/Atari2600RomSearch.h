#pragma once
#include "pch.h"

//Looks for the byte sequences that identify a type of cartridge or controller
class Atari2600RomSearch
{
private:
	vector<uint8_t>& _rom;

public:
	Atari2600RomSearch(vector<uint8_t>& rom) : _rom(rom) {}

	bool Has(std::initializer_list<uint8_t> signature, uint32_t minCount = 1, size_t start = 0, size_t length = SIZE_MAX)
	{
		size_t end = start + std::min(length, _rom.size() - std::min(start, _rom.size()));
		uint32_t count = 0;
		for(size_t i = start; i + signature.size() <= end; i++) {
			if(std::equal(signature.begin(), signature.end(), _rom.begin() + i)) {
				if(++count == minCount) {
					return true;
				}
				i += signature.size() - 1;
			}
		}
		return false;
	}

	bool HasAny(std::initializer_list<std::initializer_list<uint8_t>> signatures, uint32_t minCount = 1)
	{
		for(const std::initializer_list<uint8_t>& signature : signatures) {
			if(Has(signature, minCount)) {
				return true;
			}
		}
		return false;
	}

	//Some cartridges end with the name of their type
	bool EndsWith(std::initializer_list<uint8_t> signature) { return Has(signature, 1, _rom.size() - std::min<size_t>(_rom.size(), 8)); }
};
