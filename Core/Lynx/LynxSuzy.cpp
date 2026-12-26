#include "pch.h"
#include "Lynx/LynxSuzy.h"
#include "Lynx/LynxCart.h"
#include "Lynx/LynxControlManager.h"
#include "Lynx/LynxCpu.h"
#include "Lynx/LynxMikey.h"
#include "Utilities/Serializer.h"

LynxSuzy::LynxSuzy(LynxCart* cart, LynxControlManager* controlManager)
{
	_cart = cart;
	_controlManager = controlManager;
	_sprite.ShiftRegisterBit = -1;
	for(uint8_t i = 0; i < 16; i++) {
		_state.PenMap[i] = i;
	}
	InitQuadrants();
}

void LynxSuzy::Init(LynxCpu* cpu, LynxMikey* mikey, uint8_t* workRam)
{
	_cpu = cpu;
	_mikey = mikey;
	_workRam = workRam;
}

void LynxSuzy::InitQuadrants()
{
	//The 4 parts of a sprite are drawn in this order (bit 0: to the left, bit 1: to the top)
	static constexpr uint8_t sequence[4][4] = { { 0, 2, 3, 1 }, { 1, 0, 2, 3 }, { 2, 3, 1, 0 }, { 3, 1, 0, 2 } };
	for(int quad = 0; quad < 4; quad++) {
		for(int start = 0; start < 4; start++) {
			for(int flip = 0; flip < 4; flip++) {
				int direction = sequence[start][quad] ^ flip;
				_quadrants[quad][start][flip] = { (direction & 0x01) != 0, (direction & 0x02) != 0 };
			}
		}
	}
}

uint16_t& LynxSuzy::GetRegister(uint16_t addr)
{
	static_assert(offsetof(LynxSuzyState, ProcAdr) - offsetof(LynxSuzyState, TmpAdr) == 0x2E);
	return (&_state.TmpAdr)[(addr & 0x3F) >> 1];
}

uint32_t LynxSuzy::GetReadWaitStates(uint8_t addr)
{
	//9 clocks per access, 15 for the cartridge
	return addr == 0xB2 || addr == 0xB3 ? 10 : 4;
}

uint8_t LynxSuzy::Read(uint8_t addr)
{
	if(addr <= 0x83 && (_state.SpritesBusy || _state.MathBusy)) {
		_state.UnsafeAccess = true;
	}
	if(addr == 0xB2 || addr == 0xB3) {
		return _cart->Read(addr & 0x01);
	}
	return Peek(addr);
}

uint8_t LynxSuzy::Peek(uint8_t addr)
{
	if(addr < 0x30 || (addr >= 0x40 && addr < 0x70)) {
		uint16_t value = GetRegister(addr);
		return (uint8_t)((addr & 0x01) ? (value >> 8) : value);
	}

	switch(addr) {
		default: return 0xFF;

		case 0x88: return 0x01; //SUZYHREV
		case 0x92:
			//SPRSYS
			return (
				(_state.SpritesBusy ? 0x01 : 0) |
				(_state.StopSprites ? 0x02 : 0) |
				(_state.UnsafeAccess ? 0x04 : 0) |
				(_state.LeftHand ? 0x08 : 0) |
				(_state.VStretch ? 0x10 : 0) |
				(_state.LastCarry ? 0x20 : 0) |
				(_state.MathWarning ? 0x40 : 0) |
				(_state.MathBusy ? 0x80 : 0));

		case 0xB0: return _controlManager->ReadJoystick();
		case 0xB1: return _controlManager->ReadSwitches();
		case 0xB2: return _cart->Peek(0);
		case 0xB3: return _cart->Peek(1);
	}
}

void LynxSuzy::Write(uint8_t addr, uint8_t value)
{
	if(addr <= 0x83 && (_state.SpritesBusy || _state.MathBusy)) {
		_state.UnsafeAccess = true;
	}

	if((addr >= 0x52 && addr <= 0x57) || (addr >= 0x60 && addr <= 0x63) || (addr >= 0x6C && addr <= 0x6F)) {
		WriteMathRegister(addr, value);
		return;
	} else if(addr < 0x30 || (addr >= 0x40 && addr < 0x70)) {
		//Writing the low byte also clears the high byte
		uint16_t& reg = GetRegister(addr);
		reg = (addr & 0x01) ? ((reg & 0xFF) | (value << 8)) : value;
		return;
	}

	switch(addr) {
		case 0x80: _state.SprCtl0 = value; break;
		case 0x81: _state.SprCtl1 = value; break;
		case 0x82: _state.SprColl = value; break;
		case 0x83: _state.SprInit = value; break;
		case 0x90: _state.SuzyBusEn = value; break;

		case 0x91:
			_state.SprGo = value;
			_state.StopSprites = false;
			if(value & 0x01) {
				SpritesGo();
			} else if(_state.SpritesBusy) {
				FinishBlitter();
			}
			break;

		case 0x92:
			_state.StopSprites = (value & 0x02) != 0;
			if(value & 0x04) {
				_state.UnsafeAccess = false;
			}
			_state.LeftHand = (value & 0x08) != 0;
			_state.VStretch = (value & 0x10) != 0;
			_state.DontCollide = (value & 0x20) != 0;
			_state.Accumulate = (value & 0x40) != 0;
			_state.SignedMath = (value & 0x80) != 0;
			break;

		case 0xB2:
		case 0xB3:
			_cart->Write(addr & 0x01, value);
			break;
	}
}

//The math registers are the same ones as the sprites' (AB = HPOSSTRT, CD = SPRDLINE, NP = VPOSSTRT, EF = SPRVPOS,
//GH = SPRDOFF, JK = PROCADR, LM = SCBADR), but writing to them also does the calculations.
void LynxSuzy::WriteMathRegister(uint8_t addr, uint8_t value)
{
	uint16_t& reg = GetRegister(addr);
	reg = (addr & 0x01) ? ((reg & 0xFF) | (value << 8)) : value;

	auto makePositive = [&](bool& isNegative) {
		if(_state.SignedMath) {
			isNegative = IsNegative(reg);
			if(isNegative) {
				reg = (uint16_t)-reg;
			}
		}
	};

	switch(addr) {
		case 0x53: makePositive(_isNegativeCd); break;

		case 0x55:
			makePositive(_isNegativeAb);
			Multiply();
			break;

		case 0x63: Divide(); break;
		case 0x6C: _state.MathWarning = false; break;
	}
}

bool LynxSuzy::IsNegative(uint16_t value)
{
	//Hardware bugs: 0 is negative, and $8000 is positive
	return value == 0 || ((value & 0x8000) && value != 0x8000);
}

void LynxSuzy::Multiply()
{
	//ABxCD = EFGH, added to JKLM
	_state.LastCarry = false;
	uint32_t result = (uint32_t)_state.HPosStrt * _state.SprDLine;
	if(_state.SignedMath && _isNegativeAb != _isNegativeCd) {
		_state.LastCarry = result != 0;
		result = (uint32_t)-(int32_t)result;
	}
	_state.SprVPos = (uint16_t)(result >> 16);
	_state.SprDOff = (uint16_t)result;

	if(_state.Accumulate) {
		uint64_t sum = (uint64_t)(((uint32_t)_state.ProcAdr << 16) | _state.ScbAdr) + result;
		_state.LastCarry = sum > UINT32_MAX;
		_state.MathWarning = sum > UINT32_MAX;
		_state.ProcAdr = (uint16_t)(sum >> 16);
		_state.ScbAdr = (uint16_t)sum;
	}

	_state.UnsafeAccess = true;
	_state.MathBusy = true;
	_mathCycles = (_state.Accumulate || _state.SignedMath) ? 54 : 44;
}

void LynxSuzy::Divide()
{
	//EFGH / NP = ABCD, remainder in LM (JK = 0)
	uint32_t dividend = ((uint32_t)_state.SprVPos << 16) | _state.SprDOff;
	uint16_t divisor = _state.VPosStrt;
	uint32_t quotient = UINT32_MAX;
	uint16_t remainder = 0;
	_state.MathWarning = divisor == 0;
	_state.LastCarry = divisor == 0;
	if(divisor) {
		quotient = dividend / divisor;
		remainder = (uint16_t)(dividend % divisor);
		_state.LastCarry = remainder != 0;
	}

	_state.HPosStrt = (uint16_t)(quotient >> 16);
	_state.SprDLine = (uint16_t)quotient;
	_state.ProcAdr = 0;
	_state.ScbAdr = remainder;

	//The smaller the divisor, the longer it takes
	uint32_t leadingZeros = 16;
	while(divisor) {
		divisor >>= 1;
		leadingZeros--;
	}
	_state.UnsafeAccess = true;
	_state.MathBusy = true;
	_mathCycles = 176 + 14 * leadingZeros;
}

void LynxSuzy::Serialize(Serializer& s)
{
	for(int i = 0; i < 24; i++) {
		SVI((&_state.TmpAdr)[i]);
	}
	SV(_state.SprCtl0);
	SV(_state.SprCtl1);
	SV(_state.SprColl);
	SV(_state.SprInit);
	SV(_state.SuzyBusEn);
	SV(_state.SprGo);
	SVArray(_state.PenMap, 16);
	SV(_state.SignedMath);
	SV(_state.Accumulate);
	SV(_state.DontCollide);
	SV(_state.VStretch);
	SV(_state.LeftHand);
	SV(_state.UnsafeAccess);
	SV(_state.StopSprites);
	SV(_state.MathBusy);
	SV(_state.MathWarning);
	SV(_state.LastCarry);
	SV(_state.SpritesBusy);

	SV(_mathCycles);
	SV(_isNegativeAb);
	SV(_isNegativeCd);

	SV(_sprite.Phase);
	SV(_sprite.Cycles);
	SV(_sprite.CollisionNumber);
	SV(_sprite.EverOn);
	SV(_sprite.Quadrant);
	SV(_sprite.QuadRow);
	SV(_sprite.QuadPixelHeight);
	SV(_sprite.SpriteRowStarted);
	SV(_sprite.RowPipelineWarm);
	SV(_sprite.ScbControlLinePending);
	SV(_sprite.ShiftRegisterAddress);
	SV(_sprite.ShiftRegisterCurrent);
	SV(_sprite.ShiftRegisterBit);
	SV(_sprite.RowX);
	SV(_sprite.RowEmitCount);
	SV(_sprite.RowHAccum);
	SV(_sprite.RowRender);
	SV(_sprite.RowPen);
	SV(_sprite.PackState);
	SV(_sprite.PackCount);
	SV(_sprite.PackPen);
	SV(_sprite.PackIsLiteral);
	SV(_sprite.PackPixelPair);
	SV(_sprite.RowExpansionOutputs);
	SV(_sprite.RowPackedRleSeen);
	SV(_sprite.RowCollisionBurstMask);
	SV(_sprite.RowCollisionReadBurstMask);
	SV(_sprite.RowCollisionGroupMask);
	SV(_sprite.RowCollisionReadGroupMask);
	SV(_sprite.RowVideoBurstMask);
	SV(_sprite.RowVideoReadBurstMask);
	SV(_sprite.RowTimingBusTicks);
	SV(_sprite.RowTimingInternalTicks);
	SV(_sprite.RowTimingInternalBaseTicks);
	SV(_sprite.RowTimingChargedTicks);
	SV(_sprite.RowSourceBytes);
	SV(_sprite.RowSourcePixels);
	SV(_sprite.RowOutputPixels);
	SV(_sprite.RowPackedPacketTicks);
	SV(_sprite.RowPackedLiteralExcess);
	SV(_sprite.RowPackedBuilderStallTicks);
	SV(_sprite.RowPackedLiteralStartPixels);
	SV(_sprite.RowPackedLiteralRun);
	SV(_sprite.RowVideoPixels);
	SV(_sprite.RowVideoWords);
	SV(_sprite.ExpansionFifoPrimed);
	SV(_sprite.RowLcdDmaGranted);
	SV(_sprite.LcdDmaPendingTicks);
}
