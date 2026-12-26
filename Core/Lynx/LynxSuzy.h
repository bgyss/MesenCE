#pragma once
#include "pch.h"
#include "Lynx/LynxTypes.h"
#include "Utilities/ISerializable.h"

class LynxCart;
class LynxConsole;
class LynxControlManager;
class LynxCpu;
class LynxMemoryManager;
class LynxMikey;

// Suzy: sprites, 16-bit multiplications and divisions, buttons, and access to the cartridge.
//
// Ported from Gearlynx (src/suzy*, Copyright (c) 2025 Ignacio Sanchez, GPL v3 or later). The timing of the sprites
// comes from its measurements of a real console with a logic analyzer.
class LynxSuzy final : public ISerializable
{
public:
	static constexpr int32_t ScreenWidth = 160;
	static constexpr int32_t ScreenHeight = 102;

private:
	enum class SpritePhase : uint8_t
	{
		Idle,
		ScbFetch, //Sprite control block: the description of a sprite
		ScbReload,
		Palette,
		QuadInit, //A sprite has up to 4 parts, one in each direction from its position
		LineFetch,
		RowBegin,
		RowPaint,
		RowEnd,
		QuadEnd,
		SpriteEnd,
		ScbNext
	};

	enum class PackedState : uint8_t
	{
		Header,
		Literal,
		RunPen,
		Run
	};

	struct Direction
	{
		bool left;
		bool up;
	};

	//Everything the engine has to remember between two steps
	struct SpriteState
	{
		SpritePhase Phase;
		uint32_t Cycles; //Until the next step

		uint8_t CollisionNumber;
		bool EverOn;

		uint8_t Quadrant;
		int16_t QuadRow;
		int16_t QuadPixelHeight;
		bool SpriteRowStarted;
		bool RowPipelineWarm;
		bool ScbControlLinePending;

		uint16_t ShiftRegisterAddress;
		uint8_t ShiftRegisterCurrent;
		int32_t ShiftRegisterBit;

		//Current line
		int16_t RowX;
		int16_t RowEmitCount;
		uint16_t RowHAccum;
		bool RowRender;
		uint8_t RowPen;
		PackedState PackState;
		uint8_t PackCount;
		uint8_t PackPen;
		bool PackIsLiteral;
		uint8_t PackPixelPair;

		//Time taken by the current line
		uint32_t RowExpansionOutputs;
		bool RowPackedRleSeen;
		uint32_t RowCollisionBurstMask;
		uint32_t RowCollisionReadBurstMask;
		uint32_t RowCollisionGroupMask;
		uint32_t RowCollisionReadGroupMask;
		uint32_t RowVideoBurstMask;
		uint32_t RowVideoReadBurstMask;
		uint32_t RowTimingBusTicks;
		uint32_t RowTimingInternalTicks;
		uint32_t RowTimingInternalBaseTicks;
		uint32_t RowTimingChargedTicks;
		uint32_t RowSourceBytes;
		uint32_t RowSourcePixels;
		uint32_t RowOutputPixels;
		uint32_t RowPackedPacketTicks;
		int32_t RowPackedLiteralExcess;
		uint32_t RowPackedBuilderStallTicks;
		uint32_t RowPackedLiteralStartPixels;
		bool RowPackedLiteralRun;
		uint32_t RowVideoPixels;
		uint32_t RowVideoWords;
		bool ExpansionFifoPrimed;
		bool RowLcdDmaGranted;
		uint32_t LcdDmaPendingTicks;
	};

	LynxCpu* _cpu = nullptr;
	LynxMikey* _mikey = nullptr;
	LynxCart* _cart = nullptr;
	LynxControlManager* _controlManager = nullptr;
	uint8_t* _workRam = nullptr;

	LynxSuzyState _state = {};
	SpriteState _sprite = {};
	Direction _quadrants[4][4][4] = {};

	uint32_t _mathCycles = 0;
	bool _isNegativeAb = false;
	bool _isNegativeCd = false;

	uint16_t& GetRegister(uint16_t addr);
	static bool IsNegative(uint16_t value);
	void WriteMathRegister(uint8_t addr, uint8_t value);
	void Multiply();
	void Divide();
	void InitQuadrants();

	void AddSpriteCycles(uint32_t cycles);
	bool RowPipelineIsWarm();
	void UpdateRowPipelineTiming();
	void AddRowPipelineBusTicks(uint32_t ticks);
	void UpdateRowPipelineInternalTiming(uint32_t pipelinePixels, int literalBpp);
	void UpdateRowPipeline2bppTiming();
	void UpdateRowPipeline3bppTiming();
	void DiscardRowPipeline3bppClippedOutput();
	void UpdateRowPipeline4bppTiming();
	void FinalizeRowPipelineLowerDepthCollisionTiming(int32_t dx);
	uint32_t GetRowPipelinePackedLiteralTicks(bool finalizing);
	void UpdateRowPipelinePackedTiming();
	void FinalizeRowPipelinePackedLiteralRun();
	void FinalizeRowPipelinePackedTiming();
	void ClearRowPipelineTiming();
	void ResetRowPipelineTiming(bool visible, bool processPixels, bool literal2bppNaturalEof);
	void AddRowPipelineSourceByte();
	uint32_t GetRowPipelinePixelTicks(uint32_t pixels, int literalBpp);
	void AddRowPipelineSourcePixel(int literalBpp);
	void AddRowPipelinePackedPacket(bool literal, uint32_t count);
	void AddRowPipelineOutputPixel(int literalBpp);
	void AddRowPipelineVideoPixel(int literalBpp);
	void AddRowPipelineVideoReadPixel(int literalBpp);
	void AddRowPipelineCollisionPixel();
	void AddRowPipelineCollisionReadPixel();
	void AddRowPipelineCollisionBusTicks(uint32_t ticks, int literalBpp);
	void AddRowPipelineVideoWord();
	void AdvanceSpriteRow(int32_t dy, bool chargeTransformTiming);

	void SpritesGo();
	void FinishBlitter();
	bool ConsumeBlitterCycleDebt(uint32_t* cycles);
	void StepBlitter(uint32_t cycles);
	void StepBlitterPhase();
	bool DrawSpriteEmitPen(uint8_t pen, int32_t dx, int type, bool collide, uint8_t collisionId, int literalBpp);
	bool DrawSpriteLineLiteralStep(uint16_t dataEnd, int32_t dx, int bpp, int type, bool collide, uint8_t collisionId);
	bool DrawSpriteLinePackedStep(uint16_t dataEnd, int32_t dx, int bpp, int type, bool collide, uint8_t collisionId);
	void DrawPixel(int32_t x, int32_t y, uint8_t pen, int type, bool collide, uint8_t collisionId, int literalBpp);

	uint8_t RamRead(uint16_t address);
	uint16_t RamReadWord(uint16_t address);
	void RamWrite(uint16_t address, uint8_t value);
	void ShiftRegisterReset(uint16_t address);
	uint32_t ShiftRegisterGetBits(int n, uint16_t stopAddr);

public:
	LynxSuzy(LynxCart* cart, LynxControlManager* controlManager);

	void Init(LynxCpu* cpu, LynxMikey* mikey, uint8_t* workRam);
	void SetControlManager(LynxControlManager* controlManager) { _controlManager = controlManager; }

	//The display reads the memory during stolenCycles. Returns how long the sprite engine can work in the meantime, and
	//adds the time the bus is not available to cycles.
	uint32_t ApplyBusStall(uint32_t* cycles, uint32_t stolenCycles);

	__forceinline void Exec(uint32_t cycles)
	{
		if(_sprite.Phase != SpritePhase::Idle) {
			StepBlitter(cycles);
		}
		if(_mathCycles) {
			if(_mathCycles > cycles) {
				_mathCycles -= cycles;
			} else {
				_mathCycles = 0;
				_state.MathBusy = false;
			}
		}
	}

	bool IsBusy() { return _state.SpritesBusy; }
	bool IsBusEnabled() { return (_state.SuzyBusEn & 0x01) != 0; }
	bool IsLeftHanded() { return _state.LeftHand; }

	//Number of additional master clocks that an access takes
	uint32_t GetReadWaitStates(uint8_t addr);

	uint8_t Read(uint8_t addr);
	uint8_t Peek(uint8_t addr);
	void Write(uint8_t addr, uint8_t value);

	LynxSuzyState& GetState() { return _state; }

	void Serialize(Serializer& s) override;
};
