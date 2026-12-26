#include "pch.h"
#include "MD/Debugger/Sh2DisUtils.h"
#include "MD/Sh2/Sh2Core.h"
#include "MD/MdTypes.h"
#include "Debugger/DisassemblyInfo.h"
#include "Debugger/LabelManager.h"
#include "Shared/EmuSettings.h"

void Sh2DisUtils::GetDisassembly(DisassemblyInfo& info, string& out, uint32_t memoryAddr, LabelManager* labelManager, EmuSettings* settings)
{
	(void)labelManager;
	uint8_t* byteCode = info.GetByteCode();
	uint16_t op = (uint16_t)(byteCode[0] << 8 | byteCode[1]);
	string text = Sh2Core::Disassemble(memoryAddr, op);
	if(settings->GetDebugConfig().UseLowerCaseDisassembly) {
		std::transform(text.begin(), text.end(), text.begin(), ::tolower);
	}
	out += text;
}

EffectiveAddressInfo Sh2DisUtils::GetEffectiveAddress(uint16_t op, const M32xSh2State& state)
{
	uint32_t r0 = state.R[0];
	uint32_t rn = state.R[(op >> 8) & 0x0F];
	uint32_t rm = state.R[(op >> 4) & 0x0F];
	uint8_t size = 1 << (op & 0x03);

	switch(op >> 12) {
		case 0x0:
			switch(op & 0x0F) {
				case 0x04:
				case 0x05:
				case 0x06: return { r0 + rn, size }; //MOV Rm,@(R0,Rn)
				case 0x0C:
				case 0x0D:
				case 0x0E: return { r0 + rm, size }; //MOV @(R0,Rm),Rn
			}
			if((op & 0xDF) == 0x03) {
				return { state.PC + 4 + rn, 0 }; //BSRF, BRAF
			}
			break;

		case 0x1: return { rn + (op & 0x0F) * 4, 4 }; //MOV.L Rm,@(disp,Rn)

		case 0x2:
			switch(op & 0x0F) {
				case 0x00:
				case 0x01:
				case 0x02: return { rn, size }; //MOV Rm,@Rn
				case 0x04:
				case 0x05:
				case 0x06: return { rn - size, size }; //MOV Rm,@-Rn
			}
			break;

		case 0x4:
			switch(op & 0xFF) {
				case 0x02:
				case 0x12:
				case 0x22: //STS.L
				case 0x03:
				case 0x13:
				case 0x23: //STC.L
					return { rn - 4, 4 };

				case 0x06:
				case 0x16:
				case 0x26: //LDS.L
				case 0x07:
				case 0x17:
				case 0x27: //LDC.L
					return { rn, 4 };

				case 0x0B:
				case 0x2B: return { rn, 0 }; //JSR, JMP
				case 0x1B: return { rn, 1 }; //TAS.B
			}
			break;

		case 0x5: return { rm + (op & 0x0F) * 4, 4 }; //MOV.L @(disp,Rm),Rn

		case 0x6:
			switch(op & 0x0F) {
				case 0x00:
				case 0x01:
				case 0x02: //MOV @Rm,Rn
				case 0x04:
				case 0x05:
				case 0x06: //MOV @Rm+,Rn
					return { rm, size };
			}
			break;

		case 0x8:
			switch((op >> 8) & 0x0F) {
				case 0x00:
				case 0x04: return { rm + (op & 0x0F), 1 }; //MOV.B (R0 and disp)
				case 0x01:
				case 0x05: return { rm + (op & 0x0F) * 2, 2 }; //MOV.W (R0 and disp)
			}
			break;

		//The address is already in the text
		case 0x9: return { state.PC + 4 + (op & 0xFF) * 2, 2, false }; //MOV.W @(disp,PC),Rn
		case 0xD: return { ((state.PC + 4) & ~3) + (op & 0xFF) * 4, 4, false }; //MOV.L @(disp,PC),Rn

		case 0xC:
			size = 1 << ((op >> 8) & 0x03);
			switch((op >> 8) & 0x0F) {
				case 0x00:
				case 0x01:
				case 0x02: //MOV R0,@(disp,GBR)
				case 0x04:
				case 0x05:
				case 0x06: //MOV @(disp,GBR),R0
					return { state.GBR + (op & 0xFF) * size, size };

				case 0x0C:
				case 0x0D:
				case 0x0E:
				case 0x0F: return { r0 + state.GBR, 1 }; //TST.B, AND.B, XOR.B, OR.B
			}
			break;
	}
	return {};
}

CdlFlags::CdlFlags Sh2DisUtils::GetOpFlags(uint16_t prevOp, uint32_t pc, uint32_t prevPc)
{
	if(pc != prevPc + 2) {
		if(IsJumpToSub(prevOp)) {
			return CdlFlags::SubEntryPoint;
		} else if(IsUnconditionalJump(prevOp) || IsConditionalJump(prevOp)) {
			return CdlFlags::JumpTarget;
		}
	}
	return CdlFlags::None;
}
