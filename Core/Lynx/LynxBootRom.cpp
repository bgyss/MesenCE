#include "pch.h"
#include <array>
#include "Lynx/LynxBootRom.h"

namespace
{
	//Most significant byte first
	typedef std::array<uint8_t, LynxBootRom::EncryptedBlockSize> Number;

	//Public key of the cartridges: they are signed with RSA, exponent 3
	// clang-format off
	constexpr Number PublicModulus = {
		0x35, 0xB5, 0xA3, 0x94, 0x28, 0x06, 0xD8, 0xA2, 0x26, 0x95, 0xD7, 0x71, 0xB2, 0x3C, 0xFD, 0x56, 0x1C,
		0x4A, 0x19, 0xB6, 0xA3, 0xB0, 0x26, 0x00, 0x36, 0x5A, 0x30, 0x6E, 0x3C, 0x4D, 0x63, 0x38, 0x1B, 0xD4,
		0x1C, 0x13, 0x64, 0x89, 0x36, 0x4C, 0xF2, 0xBA, 0x2A, 0x58, 0xF4, 0xFE, 0xE1, 0xFD, 0xAC, 0x7E, 0x79
	};
	// clang-format on

	void Add(Number& a, const Number& b)
	{
		uint32_t sum = 0;
		for(int i = (int)a.size() - 1; i >= 0; i--) {
			sum += a[i] + b[i];
			a[i] = (uint8_t)sum;
			sum >>= 8;
		}
	}

	void Reduce(Number& a)
	{
		//std::array's comparison starts with the first element, which is the most significant one here
		while(a >= PublicModulus) {
			int32_t difference = 0;
			for(int i = (int)a.size() - 1; i >= 0; i--) {
				difference += a[i] - PublicModulus[i];
				a[i] = (uint8_t)difference;
				difference >>= 8;
			}
		}
	}

	Number MultiplyModulo(const Number& a, const Number& b)
	{
		Number result = {};
		for(uint8_t value : b) {
			for(int bit = 7; bit >= 0; bit--) {
				Add(result, Number(result));
				Reduce(result);
				if(value & (1 << bit)) {
					Add(result, a);
					Reduce(result);
				}
			}
		}
		return result;
	}
}

vector<uint8_t> LynxBootRom::DecryptLoader(const vector<uint8_t>& encryptedLoader)
{
	vector<uint8_t> loader;
	uint8_t sum = 0;
	for(size_t start = 0; start + EncryptedBlockSize <= encryptedLoader.size(); start += EncryptedBlockSize) {
		Number block;
		for(uint32_t i = 0; i < EncryptedBlockSize; i++) {
			block[i] = encryptedLoader[start + EncryptedBlockSize - 1 - i];
		}
		Reduce(block);

		//Each byte is the difference with the previous one. The first byte of the number isn't used.
		Number result = MultiplyModulo(block, MultiplyModulo(block, block));
		for(uint32_t i = EncryptedBlockSize - 1; i > 0; i--) {
			sum += result[i];
			loader.push_back(sum);
		}
	}
	return loader;
}

void LynxBootRom::Create(uint8_t* bootRom)
{
	//Selects block A of the cartridge
	static constexpr uint8_t selectBlockJump[] = { 0x4C, 0x80, 0xFE }; //JMP $FE80
	static constexpr uint8_t selectBlock[] = {
		0xA0, 0x02, //LDY #$02
		0x8C,
		0x87,
		0xFD, //STY SYSCTL1
		0x38, //SEC (marks the end of the 8 bits)
		0x2A, //ROL
		0xA2,
		0x00, //LDX #$00
		0x90,
		0x02, //BCC $FE8D
		0xA2,
		0x02, //LDX #$02
		0x8E,
		0x8B,
		0xFD, //STX IODAT
		0xA2,
		0x03, //LDX #$03
		0x8E,
		0x87,
		0xFD, //STX SYSCTL1
		0x8C,
		0x87,
		0xFD, //STY SYSCTL1
		0x0A, //ASL
		0xD0,
		0xEC, //BNE $FE87
		0xA2,
		0x00, //LDX #$00
		0x60 //RTS
	};

	//Clears the memory, and loads the first program of the cartridge
	static constexpr uint8_t start[] = {
		0xA9, 0x00, //LDA #$00
		0x20,
		0x00,
		0xFE, //JSR $FE00
		0x4C,
		0x4A,
		0xFE //JMP $FE4A
	};

	//Decrypts it, and runs it
	static constexpr uint8_t decrypt[] = { 0x4C, 0x00, 0x02 }; //JMP $0200

	static constexpr uint8_t reset[] = {
		0x78, //SEI
		0xD8, //CLD
		0xA2,
		0xFF, //LDX #$FF
		0x9A, //TXS
		0xA9,
		0x02, //LDA #$02
		0x8D,
		0x8B,
		0xFD, //STA IODAT
		0xA9,
		0x03, //LDA #$03
		0x8D,
		0x8A,
		0xFD, //STA IODIR
		0x4C,
		0x19,
		0xFE //JMP $FE19
	};

	static constexpr uint8_t vectors[] = { 0x00, 0x30, 0x80, 0xFF, 0x80, 0xFF };

	memset(bootRom, 0xFF, Size);
	memcpy(bootRom + 0x000, selectBlockJump, sizeof(selectBlockJump));
	memcpy(bootRom + 0x019, start, sizeof(start));
	memcpy(bootRom + 0x04A, decrypt, sizeof(decrypt));
	memcpy(bootRom + 0x080, selectBlock, sizeof(selectBlock));
	memcpy(bootRom + 0x180, reset, sizeof(reset));
	memcpy(bootRom + 0x1FA, vectors, sizeof(vectors));
}
