#pragma once
#include "pch.h"

class FrozenAddressManager
{
protected:
	unordered_set<uint32_t> _frozenAddresses;

	//RAM that can be accessed through several addresses: all of them are converted to the same one
	struct RamMirror
	{
		uint32_t Mask;
		uint32_t Value;
		uint32_t OffsetMask;
		uint32_t Base;
	};
	vector<RamMirror> _mirrors;

	uint32_t GetUniqueAddress(uint32_t addr)
	{
		for(RamMirror& mirror : _mirrors) {
			if((addr & mirror.Mask) == mirror.Value) {
				return mirror.Base | (addr & mirror.OffsetMask);
			}
		}
		return addr;
	}

public:
	//Addresses that match (addr & mask) == value are the same byte as base + (addr & offsetMask)
	void AddMirror(uint32_t mask, uint32_t value, uint32_t offsetMask, uint32_t base)
	{
		_mirrors.push_back({ mask, value, offsetMask, base });
	}

	void UpdateFrozenAddresses(uint32_t start, uint32_t end, bool freeze)
	{
		if(freeze) {
			for(uint32_t i = start; i <= end; i++) {
				_frozenAddresses.emplace(GetUniqueAddress(i));
			}
		} else {
			for(uint32_t i = start; i <= end; i++) {
				_frozenAddresses.erase(GetUniqueAddress(i));
			}
		}
	}

	bool IsFrozenAddress(uint32_t addr)
	{
		return _frozenAddresses.size() > 0 && _frozenAddresses.find(GetUniqueAddress(addr)) != _frozenAddresses.end();
	}

	void GetFrozenState(uint32_t start, uint32_t end, bool* outState)
	{
		for(uint32_t i = start; i <= end; i++) {
			outState[i - start] = _frozenAddresses.find(GetUniqueAddress(i)) != _frozenAddresses.end();
		}
	}
};