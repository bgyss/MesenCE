// state_compare.h - save-state helpers shared by the save-state test tools
// (tools/savestate-roundtrip/roundtrip.cpp and tools/determinism-check/determinism.cpp).
//
// Include after pch.h, Shared/SaveStateManager.h and Utilities/Serializer.h.
#pragma once
#include <map>
#include <sstream>

namespace StateCompare
{

	// The binary save-state stream of a console (the same Serializer stream Emulator::Serialize
	// uses, uncompressed).
	inline string SaveState(IConsole& c, SerializeFormat format = SerializeFormat::Binary)
	{
		Serializer s(SaveStateManager::FileFormatVersion, true, format);
		s.Stream(c, "", -1);
		std::stringstream out;
		s.SaveTo(out, 0);
		return out.str();
	}

	inline bool LoadState(IConsole& c, const string& data)
	{
		Serializer s(SaveStateManager::FileFormatVersion, false);
		std::stringstream in(data);
		if(!s.LoadFrom(in)) {
			return false;
		}
		s.Stream(c, "", -1);
		return true;
	}

	// Parse the uncompressed binary save-state stream (a 1-byte compression flag, then
	// repeated: key '\0', uint32 size, size bytes) into key -> value bytes, in order.
	inline vector<std::pair<string, string>> ParseState(const string& data)
	{
		vector<std::pair<string, string>> fields;
		size_t pos = 1;
		while(pos < data.size()) {
			size_t end = data.find('\0', pos);
			if(end == string::npos || end + 5 > data.size()) {
				break;
			}
			string key = data.substr(pos, end - pos);
			uint32_t size;
			memcpy(&size, data.data() + end + 1, 4);
			pos = end + 5;
			fields.push_back({ key, data.substr(pos, size) });
			pos += size;
		}
		return fields;
	}

	// BaseMapper stores an inaccessible page either as {type, offset, NoAccess}
	// (SetCpuMemoryMapping with NoAccess) or as the "unmapped" sentinel
	// (RemoveCpuMemoryMapping). RestorePrgChrState turns the former into the latter on
	// load, so the bytes differ although behaviour is identical (both read open bus).
	// Blank out type/offset for NoAccess pages so only behavioural differences remain.
	inline void Canonicalize(vector<std::pair<string, string>>& fields)
	{
		std::map<string, string*> byKey;
		for(auto& f : fields) {
			byKey[f.first] = &f.second;
		}
		for(const char* bus : { "prg", "chr" }) {
			string* access = byKey[string("mapper.") + bus + "MemoryAccess"];
			string* type = byKey[string("mapper.") + bus + "MemoryType"];
			string* offset = byKey[string("mapper.") + bus + "MemoryOffset"];
			if(!access || !type || !offset) {
				continue;
			}
			size_t pages = bus[0] == 'p' ? 0x100 : 0x40;
			if(access->size() % pages || type->size() % pages || offset->size() % pages) {
				continue;
			}
			size_t aw = access->size() / pages, tw = type->size() / pages, ow = offset->size() / pages;
			for(size_t i = 0; i < pages; i++) {
				bool noAccess = true;
				for(size_t b = 0; b < aw; b++) {
					noAccess &= (*access)[i * aw + b] == 0;
				}
				if(noAccess) {
					std::fill(type->begin() + i * tw, type->begin() + (i + 1) * tw, 0);
					std::fill(offset->begin() + i * ow, offset->begin() + (i + 1) * ow, 0);
				}
			}
		}
	}

	inline bool SameBehaviour(const string& a, const string& b)
	{
		if(a == b) {
			return true;
		}
		auto fa = ParseState(a), fb = ParseState(b);
		Canonicalize(fa);
		Canonicalize(fb);
		return fa == fb;
	}

	inline string Describe(const string& expected, const string& actual)
	{
		std::ostringstream ss;
		if(expected.size() != actual.size()) {
			ss << "size " << expected.size() << " vs " << actual.size();
			return ss.str();
		}
		if(expected.size() <= 8) {
			uint64_t e = 0, a = 0;
			memcpy(&e, expected.data(), expected.size());
			memcpy(&a, actual.data(), actual.size());
			ss << "expected " << e << ", actual " << a;
			return ss.str();
		}
		size_t first = 0, count = 0;
		for(size_t i = 0; i < expected.size(); i++) {
			if(expected[i] != actual[i]) {
				if(!count) {
					first = i;
				}
				count++;
			}
		}
		ss << count << " of " << expected.size() << " bytes differ, first at +" << first << " (expected "
			<< (int)(uint8_t)expected[first] << ", actual " << (int)(uint8_t)actual[first] << ")";
		return ss.str();
	}

	// The first maxLines state fields that differ between two save states, one per line,
	// each prefixed by indent.
	inline string DiffFields(const string& expected, const string& actual, int maxLines, const string& indent = "    ")
	{
		auto fa = ParseState(expected);
		auto fb = ParseState(actual);
		Canonicalize(fa);
		Canonicalize(fb);
		std::map<string, string> mb(fb.begin(), fb.end());
		std::ostringstream out;
		int shown = 0;
		for(auto& [key, value] : fa) {
			auto it = mb.find(key);
			if(it == mb.end()) {
				out << indent << key << ": missing after load\n";
			} else if(it->second != value) {
				out << indent << key << ": " << Describe(value, it->second) << "\n";
			} else {
				continue;
			}
			if(++shown >= maxLines) {
				break;
			}
		}
		return out.str();
	}

} // namespace StateCompare
