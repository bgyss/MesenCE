#pragma once
#include "pch.h"
#include <array>

//MD5 (RFC 1321), used to recognize files listed in databases that use it
class Md5
{
public:
	static std::array<uint8_t, 16> GetHash(const uint8_t* data, size_t size)
	{
		static constexpr uint8_t shift[4][4] = { { 7, 12, 17, 22 }, { 5, 9, 14, 20 }, { 4, 11, 16, 23 }, { 6, 10, 15, 21 } };

		uint32_t sine[64];
		for(int i = 0; i < 64; i++) {
			sine[i] = (uint32_t)(int64_t)std::floor(std::fabs(std::sin(i + 1.0)) * 4294967296.0);
		}

		//Padding: a 1 bit, zeros, and the length in bits
		vector<uint8_t> tail(data + (size & ~(size_t)63), data + size);
		tail.push_back(0x80);
		while(tail.size() % 64 != 56) {
			tail.push_back(0);
		}
		for(int i = 0; i < 8; i++) {
			tail.push_back((uint8_t)(((uint64_t)size * 8) >> (i * 8)));
		}

		uint32_t state[4] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476 };
		for(size_t i = 0, len = size / 64; i < len; i++) {
			ProcessBlock(state, data + i * 64, sine, shift);
		}
		for(size_t i = 0; i < tail.size(); i += 64) {
			ProcessBlock(state, tail.data() + i, sine, shift);
		}

		std::array<uint8_t, 16> hash;
		for(int i = 0; i < 16; i++) {
			hash[i] = (uint8_t)(state[i / 4] >> ((i % 4) * 8));
		}
		return hash;
	}

private:
	static void ProcessBlock(uint32_t state[4], const uint8_t* block, const uint32_t sine[64], const uint8_t shift[4][4])
	{
		uint32_t a = state[0];
		uint32_t b = state[1];
		uint32_t c = state[2];
		uint32_t d = state[3];
		for(int i = 0; i < 64; i++) {
			uint32_t f;
			int index;
			switch(i / 16) {
				case 0:
					f = (b & c) | (~b & d);
					index = i;
					break;
				case 1:
					f = (d & b) | (~d & c);
					index = (5 * i + 1) % 16;
					break;
				case 2:
					f = b ^ c ^ d;
					index = (3 * i + 5) % 16;
					break;
				default:
					f = c ^ (b | ~d);
					index = (7 * i) % 16;
					break;
			}

			const uint8_t* word = block + index * 4;
			f += a + sine[i] + (word[0] | (word[1] << 8) | (word[2] << 16) | ((uint32_t)word[3] << 24));
			a = d;
			d = c;
			c = b;
			uint8_t bits = shift[i / 16][i % 4];
			b += (f << bits) | (f >> (32 - bits));
		}
		state[0] += a;
		state[1] += b;
		state[2] += c;
		state[3] += d;
	}
};
