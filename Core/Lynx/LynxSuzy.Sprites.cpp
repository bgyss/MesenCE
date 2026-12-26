#include "pch.h"
#include <bitset>
#include "Lynx/LynxSuzy.h"
#include "Lynx/LynxCpu.h"
#include "Lynx/LynxMikey.h"

// The sprite engine: it reads a list of sprites from the memory, and draws them one line at a time, while the CPU
// sleeps. Each step takes the time the chip needs: the bus and the inside of the chip (unpacking, scaling) work in
// parallel, so a line lasts as long as the slowest of both. See LynxSuzy.h for the origin of this code.

namespace
{
	//Times are in master clocks (16 MHz)
	//Sprites and lines
	constexpr uint32_t RamReadTicks = 2;
	constexpr uint32_t VisibleRowTicks = 60;
	constexpr uint32_t ControlLineTicks = 54;
	constexpr uint32_t LinkedScbControlOverlapTicks = 48;
	constexpr uint32_t ActiveScbStartupTicks = 35;
	constexpr uint32_t PaletteFetchTicks = 8;

	//Bursts of memory accesses, and size of the FIFOs
	constexpr uint32_t CollisionClearBurstTicks = 10;
	constexpr uint32_t CollisionDetectBurstTicks = 18;
	constexpr uint32_t CollisionMergeBurstTicks = 8;
	constexpr uint32_t SourceFifoBurstTicks = 10;
	constexpr uint32_t SourceFifoBytes = 8;
	constexpr uint32_t SourceFifoTurnoverTicks = 1;
	constexpr uint32_t PixelFifoOutputs = 16;
	constexpr uint32_t VideoMergeGroupOutputs = 8;
	constexpr uint32_t VideoWriteBurstTicks = 10;
	constexpr uint32_t VideoReadBurstTicks = 10;
	constexpr uint32_t VideoMergeBurstTicks = 8;

	//Pixels
	constexpr uint32_t XorByteTicks = 2;
	constexpr uint32_t PipelinePixelPairTicks = 5;
	constexpr uint32_t ClippedRowTicks = 46;

	//Sprites that are not packed
	constexpr uint32_t Literal1bppPixelPairTicks = 4;
	constexpr uint32_t LiteralRowInternalTicks = 70;
	constexpr uint32_t Literal4bppUpscaleTicks = 72;
	constexpr uint32_t Literal4bppCollisionTicks = 78;
	constexpr uint32_t Literal4bppSourceOverlapTicks = 8;
	constexpr uint32_t CollisionPipelineGroupTicks = 5;
	constexpr uint32_t UnpackerShiftBits = 12;
	constexpr uint32_t Literal1bppRecordTicks = 5;
	constexpr uint32_t Literal1bppHalfPairTicks = 2;
	constexpr uint32_t PixelBuilderCompleteEndTicks = 4;
	constexpr uint32_t PixelBuilderEvenEndTicks = 6;
	constexpr uint32_t RegularClipFifoTicks = 6;
	constexpr uint32_t VerticalSkipTicks = 18;
	constexpr uint32_t StretchRowTicks = 8;
	constexpr uint32_t TiltRowTicks = 18;

	//Packed sprites
	constexpr uint32_t PackedPacketTicks = 4;
	constexpr uint32_t PackedReadinessTicks = 72;
	constexpr uint32_t PackedScaledPacketTicks = 1;
	constexpr uint32_t PackedScaledPacketPairTicks = 3;
	constexpr uint32_t PackedRowBusTicks = 12;
	constexpr uint32_t PackedRowInternalTicks = 24;
	constexpr uint32_t PackedCollisionHandoffTicks = 3;

	//The display reads the memory during this time
	constexpr uint32_t LcdDmaBurstTicks = 28;
	constexpr uint32_t BusGrantOverheadTicks = 10;
	constexpr uint32_t LcdDmaOverlappableTicks = 10;

	constexpr uint32_t EndOfData = 0xFFFFFFFF;

	uint32_t GetBitCount(uint32_t value)
	{
		return (uint32_t)std::bitset<32>(value).count();
	}
}

uint32_t LynxSuzy::ApplyBusStall(uint32_t* cycles, uint32_t stolenCycles)
{
	if(stolenCycles > 0) {
		_sprite.LcdDmaPendingTicks += stolenCycles;
	}

	if(_sprite.LcdDmaPendingTicks == 0) {
		return *cycles;
	}

	bool accurateTiming = _sprite.Phase >= SpritePhase::ScbFetch && _sprite.Phase <= SpritePhase::ScbNext;
	bool pipelineTiming = _sprite.Phase == SpritePhase::RowPaint;
	bool expansionGrant = pipelineTiming && _state.SprHSiz > 0x0100 &&
		(uint16_t)(_state.SprDLine - _state.TmpAdr) <= 1;
	bool mergerGrant = pipelineTiming && !_sprite.SpriteRowStarted &&
		_sprite.RowVideoPixels > 0 && (_sprite.RowVideoPixels & 7) == 0;
	bool explicitGrant = expansionGrant || mergerGrant;

	if(pipelineTiming && !_sprite.SpriteRowStarted && !explicitGrant) {
		return *cycles;
	}

	if(!explicitGrant) {
		uint32_t grantTicks = std::min(_sprite.LcdDmaPendingTicks, LcdDmaBurstTicks);

		bool warmLiteral1bppGrant = pipelineTiming && _sprite.SpriteRowStarted &&
			!_sprite.RowLcdDmaGranted && _state.SprHSiz == 0x0100 &&
			(_state.SprCtl1 & 0x80) && (_state.SprCtl0 & 0xC0) == 0;

		uint32_t grantOverhead = (accurateTiming && !pipelineTiming &&
											 !_sprite.SpriteRowStarted) ||
				warmLiteral1bppGrant ?
			BusGrantOverheadTicks :
			0;

		uint32_t overlapTicks = pipelineTiming ?
			(grantTicks * LcdDmaOverlappableTicks) /
				LcdDmaBurstTicks :
			0;

		_sprite.LcdDmaPendingTicks -= grantTicks;

		if(pipelineTiming) {
			_sprite.RowLcdDmaGranted = true;
		}

		*cycles += grantTicks + grantOverhead;

		if(pipelineTiming && overlapTicks > 0) {
			AddRowPipelineBusTicks(overlapTicks);
		}

		return *cycles - grantTicks - grantOverhead + overlapTicks;
	}

	if(mergerGrant && !expansionGrant) {
		uint32_t grantTicks = std::min(_sprite.LcdDmaPendingTicks, LcdDmaBurstTicks);
		_sprite.LcdDmaPendingTicks -= grantTicks;
		_sprite.RowLcdDmaGranted = true;
		*cycles += grantTicks + BusGrantOverheadTicks;
		return *cycles - grantTicks - BusGrantOverheadTicks;
	}

	uint32_t internalWindow = 0;
	uint32_t remainingOutputs = (uint32_t)std::max<int32_t>(_sprite.RowEmitCount, 0);

	if(!(_state.SprCtl1 & 0x80) && _sprite.PackState == PackedState::Run) {
		remainingOutputs += _sprite.PackCount;
	}

	uint32_t occupiedWords = std::min(8u, (remainingOutputs + 1) >> 1);
	uint32_t fifoWindow = (8 - occupiedWords) << 1;
	uint32_t turnOutputs = (_sprite.RowOutputPixels & 15) + remainingOutputs;
	bool literal = (_state.SprCtl1 & 0x80) != 0;
	uint32_t bpp = ((_state.SprCtl0 >> 6) & 3) + 1;
	bool sourceLight = bpp < 4 || !literal || _state.SprHSiz > 0x0100;
	uint32_t sourceWindow = 0;

	if(sourceLight && (_sprite.RowEmitCount == 0 || !literal) && _sprite.ShiftRegisterAddress != _state.SprDLine) {
		uint32_t sourceBytes = (4 - (_sprite.RowSourceBytes & 3)) & 3;
		uint32_t lineBytes = (uint16_t)(_state.SprDLine - _sprite.ShiftRegisterAddress - 1);
		sourceBytes = std::min(sourceBytes, lineBytes);
		uint32_t sourceBits = (uint32_t)std::max<int32_t>(_sprite.ShiftRegisterBit + 1, 0) + (sourceBytes << 3);
		uint32_t sourceValues = sourceBits > 0 ? (sourceBits - 1) / bpp : 0;

		sourceWindow = GetRowPipelinePixelTicks(sourceValues, literal ? (int)bpp : 0);

		if(literal && bpp == 2) {
			sourceWindow = std::min(sourceWindow, SourceFifoBurstTicks);
		} else if(literal && bpp == 4 && _state.SprHSiz > 0x0100 &&
			_sprite.RowExpansionOutputs <= PixelFifoOutputs + VideoMergeGroupOutputs) {
			uint32_t expandedOutputs = ((uint32_t)_sprite.RowHAccum + sourceValues * _state.SprHSiz) >> 8;
			uint32_t outputsToGroup = 8 - (_sprite.RowOutputPixels & 7);
			sourceWindow = expandedOutputs >= outputsToGroup ? outputsToGroup << 1 : 0;
		}
	}

	fifoWindow = std::min(fifoWindow, remainingOutputs << 1);

	if(_sprite.RowOutputPixels >= 16 && (turnOutputs >= 16 || (_sprite.RowOutputPixels > 16 && (_sprite.RowOutputPixels & 15) == 0))) {
		fifoWindow = 0;
	}

	if(pipelineTiming) {
		internalWindow = std::max(fifoWindow, sourceWindow);
	}

	if(internalWindow == 0) {
		if(pipelineTiming || _sprite.Cycles > *cycles) {
			return *cycles;
		}
	}

	uint32_t grantTicks = std::min(_sprite.LcdDmaPendingTicks, LcdDmaBurstTicks);
	_sprite.LcdDmaPendingTicks -= grantTicks;
	_sprite.RowLcdDmaGranted = true;
	uint32_t overlapTicks = std::min(grantTicks, internalWindow);

	bool literal4bppExpansion = literal && bpp == 4 && _state.SprHSiz > 0x0100;

	uint32_t grantOverhead = literal4bppExpansion && !_sprite.ExpansionFifoPrimed &&
			internalWindow < BusGrantOverheadTicks ?
		BusGrantOverheadTicks - internalWindow :
		0;

	*cycles += grantTicks + grantOverhead;

	return *cycles - grantTicks - grantOverhead + overlapTicks;
}

void LynxSuzy::AddSpriteCycles(uint32_t cycles)
{
	_sprite.Cycles += cycles;
}

bool LynxSuzy::RowPipelineIsWarm()
{
	return _sprite.QuadRow > 0 || _sprite.SpriteRowStarted ||
		_sprite.RowPipelineWarm;
}

void LynxSuzy::UpdateRowPipelineTiming()
{
	uint32_t rowTicks = std::max(_sprite.RowTimingBusTicks, _sprite.RowTimingInternalTicks);

	bool pipelineXor = _sprite.QuadRow > 0 &&
		(_state.SprCtl1 & 0x80) &&
		(_state.SprCtl0 & 0xC0) == 0xC0 &&
		(_state.SprCtl0 & 0x07) == 6 &&
		_state.SprHSiz > 0x0100;

	if(pipelineXor) {
		rowTicks += ((_sprite.RowOutputPixels + 1) >> 1) * XorByteTicks;
	}

	if(rowTicks > _sprite.RowTimingChargedTicks) {
		AddSpriteCycles(rowTicks - _sprite.RowTimingChargedTicks);
		_sprite.RowTimingChargedTicks = rowTicks;
	}
}

void LynxSuzy::AddRowPipelineBusTicks(uint32_t ticks)
{
	_sprite.RowTimingBusTicks += ticks;
	UpdateRowPipelineTiming();
}

void LynxSuzy::UpdateRowPipelineInternalTiming(uint32_t pipelinePixels, int literalBpp)
{
	_sprite.RowTimingInternalTicks = _sprite.RowTimingInternalBaseTicks +
		GetRowPipelinePixelTicks(pipelinePixels, literalBpp) +
		_sprite.RowPackedPacketTicks;

	UpdateRowPipelineTiming();
}

void LynxSuzy::UpdateRowPipeline2bppTiming()
{
	uint32_t pipelinePixels = std::max(_sprite.RowSourcePixels, _sprite.RowOutputPixels);
	_sprite.RowTimingInternalTicks = _sprite.RowTimingInternalBaseTicks +
		(pipelinePixels << 1) +
		((_sprite.RowSourcePixels << 1) / UnpackerShiftBits) +
		_sprite.RowPackedPacketTicks;

	UpdateRowPipelineTiming();
}

void LynxSuzy::UpdateRowPipeline3bppTiming()
{
	uint32_t pipelinePixels = std::max(_sprite.RowSourcePixels, _sprite.RowOutputPixels);
	_sprite.RowTimingInternalTicks = _sprite.RowTimingInternalBaseTicks +
		(pipelinePixels << 1) + (_sprite.RowSourcePixels >> 2) +
		_sprite.RowPackedPacketTicks;

	UpdateRowPipelineTiming();
}

void LynxSuzy::DiscardRowPipeline3bppClippedOutput()
{
	if(!RowPipelineIsWarm() || _sprite.RowTimingInternalTicks < 2) {
		return;
	}

	//The clip comparator consumes the generated pen before the byte builder.
	uint32_t previousTicks = std::max(_sprite.RowTimingBusTicks, _sprite.RowTimingInternalTicks);

	_sprite.RowTimingInternalTicks -= 2;

	uint32_t clippedTicks = std::max(_sprite.RowTimingBusTicks, _sprite.RowTimingInternalTicks);

	uint32_t discardedTicks = previousTicks - clippedTicks;

	_sprite.RowTimingChargedTicks -= discardedTicks;
	_sprite.Cycles -= discardedTicks;
}

void LynxSuzy::UpdateRowPipeline4bppTiming()
{
	bool packed = !(_state.SprCtl1 & 0x80);
	bool warmRow = RowPipelineIsWarm();

	uint32_t sourceTicks = (_sprite.RowSourcePixels * PipelinePixelPairTicks + 1) >> 1;

	if(warmRow && _sprite.RowVideoPixels > 0 && sourceTicks >= Literal4bppSourceOverlapTicks) {
		sourceTicks -= Literal4bppSourceOverlapTicks;
	}

	uint32_t sourceFifoWindows = (_sprite.RowSourceBytes + SourceFifoBytes) >> 3;

	uint32_t outputTicks = _state.SprHSiz > 0x0100 &&
			_sprite.RowOutputPixels > _sprite.RowSourcePixels ?
		Literal4bppUpscaleTicks + (_sprite.RowOutputPixels << 1) :
		VisibleRowTicks + sourceFifoWindows +
			((_sprite.RowOutputPixels * PipelinePixelPairTicks + 1) >> 1);

	uint32_t collisionMask = _sprite.RowCollisionGroupMask | _sprite.RowCollisionReadGroupMask;

	uint32_t internalTicks = packed ? _sprite.RowTimingInternalTicks : std::max(sourceTicks, outputTicks) + _sprite.RowPackedPacketTicks;

	if(collisionMask != 0) {
		uint32_t collisionGroups = GetBitCount(collisionMask);
		uint32_t completeGroups = _sprite.RowVideoPixels >> 3;
		uint32_t completeMask = completeGroups >= 32 ? 0xFFFFFFFFu : ((1u << completeGroups) - 1);
		uint32_t detectMask = _sprite.RowCollisionGroupMask & completeMask;
		uint32_t detectGroups = GetBitCount(detectMask);

		uint32_t collisionTicks = Literal4bppCollisionTicks +
			(_sprite.RowOutputPixels << 1) +
			collisionGroups * CollisionPipelineGroupTicks;

		if(packed) {
			collisionTicks += PackedCollisionHandoffTicks;

			if((collisionMask & 1) == 0) {
				collisionTicks += CollisionClearBurstTicks - PackedCollisionHandoffTicks;
			}
		}

		if((_state.SprCtl0 & 0x07) != 0) {
			collisionTicks += detectGroups * CollisionMergeBurstTicks;
		}

		internalTicks = std::max(internalTicks, collisionTicks);
	}

	_sprite.RowTimingInternalTicks = internalTicks;

	UpdateRowPipelineTiming();
}

void LynxSuzy::FinalizeRowPipelineLowerDepthCollisionTiming(int32_t dx)
{
	if((_state.SprCtl0 & 0xC0) == 0xC0) {
		return;
	}

	uint32_t collisionMask = _sprite.RowCollisionGroupMask | _sprite.RowCollisionReadGroupMask;

	if(collisionMask == 0) {
		return;
	}

	uint32_t collisionGroups = GetBitCount(collisionMask);
	uint32_t completeGroups = _sprite.RowVideoPixels >> 3;
	uint32_t completeMask = completeGroups >= 32 ? 0xFFFFFFFFu : ((1u << completeGroups) - 1);
	uint32_t detectGroups = GetBitCount(_sprite.RowCollisionGroupMask & completeMask);

	uint32_t collisionTicks = Literal4bppCollisionTicks +
		(_sprite.RowOutputPixels << 1) +
		collisionGroups * CollisionPipelineGroupTicks;

	bool collisionDetect = (_state.SprCtl0 & 0x07) != 0;

	if(collisionDetect) {
		collisionTicks += detectGroups * CollisionMergeBurstTicks;
	}

	_sprite.RowTimingInternalTicks = std::max(_sprite.RowTimingInternalTicks, collisionTicks);

	UpdateRowPipelineTiming();

	bool lowerDepthExpansion = (_state.SprCtl1 & 0x80) && _state.SprHSiz > 0x0100;

	if(lowerDepthExpansion && collisionDetect && _sprite.RowRender) {
		int32_t startX = _sprite.RowX - dx * (int32_t)_sprite.RowOutputPixels;
		int32_t firstVisibleX = dx > 0 ? std::max(startX, 0) : std::min(startX, ScreenWidth - 1);

		if((firstVisibleX & 1) != 0) {
			AddSpriteCycles((CollisionDetectBurstTicks >> 1) + Literal1bppHalfPairTicks);
		}
	}
}

uint32_t LynxSuzy::GetRowPipelinePackedLiteralTicks(bool finalizing)
{
	if(_sprite.RowPackedRleSeen) {
		return 0;
	}

	uint32_t builderTicks = PackedReadinessTicks + GetRowPipelinePixelTicks(_sprite.RowSourcePixels, 0) + (_sprite.RowPackedPacketTicks >> 1);

	uint32_t packetTicks = _sprite.RowPackedPacketTicks >> 1;

	uint32_t fifoHeadroom = packetTicks < PixelFifoOutputs ? PixelFifoOutputs - packetTicks : 0;

	//Packet commands consume the otherwise idle eight-word FIFO startup.
	if(!finalizing || (_sprite.RowOutputPixels & 7) == 0) {
		builderTicks -= fifoHeadroom;
	}

	return builderTicks;
}

void LynxSuzy::UpdateRowPipelinePackedTiming()
{
	uint32_t outputTicks = PackedReadinessTicks +
		(_sprite.RowOutputPixels << 1) + _sprite.RowPackedPacketTicks +
		_sprite.RowPackedBuilderStallTicks;

	uint32_t builderTicks = GetRowPipelinePackedLiteralTicks(false);

	_sprite.RowTimingInternalTicks = std::max(outputTicks, builderTicks);

	UpdateRowPipelineTiming();
}

void LynxSuzy::FinalizeRowPipelinePackedLiteralRun()
{
	if(!_sprite.RowPackedLiteralRun) {
		return;
	}

	if(_sprite.RowPackedRleSeen && _sprite.RowPackedLiteralExcess > 0) {
		uint32_t phase = _sprite.RowOutputPixels & 15;
		uint32_t usedWords = (phase + 1) >> 1;
		uint32_t freeWords = phase == 0 ? 8 : 8 - usedWords;

		bool visibleFifoDrain = _sprite.RowVideoPixels > 0;
		uint32_t visibleHeadroom = _sprite.RowPackedLiteralStartPixels == 0 ? 9 : 8;
		bool fifoOverflow = (uint32_t)_sprite.RowPackedLiteralExcess > visibleHeadroom;

		if((!visibleFifoDrain || fifoOverflow) && (uint32_t)_sprite.RowPackedLiteralExcess > freeWords) {
			uint32_t stallTicks = (uint32_t)_sprite.RowPackedLiteralExcess - freeWords;
			_sprite.RowPackedBuilderStallTicks += stallTicks;
		}
	}

	_sprite.RowPackedLiteralExcess = 0;
	_sprite.RowPackedLiteralStartPixels = 0;
	_sprite.RowPackedLiteralRun = false;

	UpdateRowPipelinePackedTiming();
}

void LynxSuzy::FinalizeRowPipelinePackedTiming()
{
	FinalizeRowPipelinePackedLiteralRun();

	if(!_sprite.RowPackedRleSeen && _sprite.RowLcdDmaGranted) {
		uint32_t packetTicks = _sprite.RowPackedPacketTicks >> 1;
		uint32_t fifoHeadroom = packetTicks < PixelFifoOutputs ? PixelFifoOutputs - packetTicks : 0;

		//LCD ownership exposes handshake and packet-command recovery.
		uint32_t recoveryTicks = LcdDmaBurstTicks + BusGrantOverheadTicks + packetTicks;

		if((_sprite.RowOutputPixels & 7) == 0) {
			recoveryTicks -= fifoHeadroom >> 1;
		}

		AddRowPipelineBusTicks(recoveryTicks);
	}

	uint32_t phase = _sprite.RowOutputPixels & 7;
	uint32_t finalizationTicks = (phase & 1) != 0 ? phase + 1 : (phase > 0 ? phase - 2 : 0);

	uint32_t outputTicks = PackedReadinessTicks +
		(_sprite.RowOutputPixels << 1) + _sprite.RowPackedPacketTicks +
		_sprite.RowPackedBuilderStallTicks + finalizationTicks;

	uint32_t builderTicks = GetRowPipelinePackedLiteralTicks(true);

	_sprite.RowTimingInternalTicks = std::max(outputTicks, builderTicks);

	UpdateRowPipelineTiming();
}

void LynxSuzy::ClearRowPipelineTiming()
{
	_sprite.RowCollisionGroupMask = 0;
	_sprite.RowCollisionReadGroupMask = 0;
	_sprite.RowVideoBurstMask = 0;
	_sprite.RowVideoReadBurstMask = 0;
	_sprite.RowTimingBusTicks = 0;
	_sprite.RowTimingInternalTicks = 0;
	_sprite.RowTimingInternalBaseTicks = 0;
	_sprite.RowTimingChargedTicks = 0;
	_sprite.RowSourceBytes = 0;
	_sprite.RowSourcePixels = 0;
	_sprite.RowOutputPixels = 0;
	_sprite.RowPackedPacketTicks = 0;
	_sprite.RowPackedRleSeen = false;
	_sprite.RowPackedLiteralExcess = 0;
	_sprite.RowPackedBuilderStallTicks = 0;
	_sprite.RowPackedLiteralStartPixels = 0;
	_sprite.RowPackedLiteralRun = false;
	_sprite.RowVideoPixels = 0;
	_sprite.RowVideoWords = 0;
	_sprite.RowLcdDmaGranted = false;
}

void LynxSuzy::ResetRowPipelineTiming(bool visible, bool processPixels, bool literal2bppNaturalEof)
{
	ClearRowPipelineTiming();

	if(!processPixels) {
		_sprite.RowTimingInternalTicks = ClippedRowTicks;
		UpdateRowPipelineTiming();
		return;
	}

	bool literal = (_state.SprCtl1 & 0x80) != 0;
	bool literal1bpp = literal && (_state.SprCtl0 & 0xC0) == 0;
	bool repeatedOrLinked = _sprite.QuadRow > 0 || _sprite.RowPipelineWarm || (literal1bpp && _sprite.SpriteRowStarted);

	bool packedWarm = !literal && (_sprite.QuadRow > 0 || ((_sprite.SpriteRowStarted || _sprite.RowPipelineWarm) && _state.SprHSiz == 0x0100));

	if(packedWarm) {
		_sprite.RowTimingBusTicks = PackedRowBusTicks;
		_sprite.RowTimingInternalBaseTicks = PackedRowInternalTicks;
		_sprite.RowTimingInternalTicks = _sprite.RowTimingInternalBaseTicks;
	} else if(literal && (((_state.SprCtl0 & 0xC0) == 0 || (_state.SprCtl0 & 0xC0) == 0x80) || literal2bppNaturalEof) && repeatedOrLinked) {
		_sprite.RowTimingInternalBaseTicks = LiteralRowInternalTicks;
		_sprite.RowTimingInternalTicks = _sprite.RowTimingInternalBaseTicks;
	}

	if(visible && !packedWarm) {
		_sprite.RowTimingBusTicks += VisibleRowTicks;
	}

	UpdateRowPipelineTiming();
}

void LynxSuzy::AddRowPipelineSourceByte()
{
	if((_sprite.RowSourceBytes & 3) == 0) {
		AddRowPipelineBusTicks(SourceFifoBurstTicks);
	}

	bool literal4bpp = (_state.SprCtl1 & 0x80) && (_state.SprCtl0 & 0xC0) == 0xC0;
	bool warmRow = RowPipelineIsWarm();
	uint32_t sourceStreamBytes = _sprite.RowSourceBytes + 1;

	if(literal4bpp && warmRow && sourceStreamBytes > SourceFifoBytes &&
		(sourceStreamBytes & (SourceFifoBytes - 1)) == 0) {
		AddRowPipelineBusTicks(SourceFifoTurnoverTicks);
	}

	_sprite.RowSourceBytes++;
}

uint32_t LynxSuzy::GetRowPipelinePixelTicks(uint32_t pixels, int literalBpp)
{
	uint32_t pairTicks = PipelinePixelPairTicks;

	if(literalBpp == 1 && RowPipelineIsWarm()) {
		if(pixels <= 3) {
			return 0;
		}

		pairTicks = Literal1bppPixelPairTicks;

		pixels &= ~1u;
	}

	return (pixels * pairTicks + 1) >> 1;
}

void LynxSuzy::AddRowPipelineSourcePixel(int literalBpp)
{
	_sprite.RowSourcePixels++;

	if(literalBpp == 0 && RowPipelineIsWarm() && _state.SprHSiz == 0x0100) {
		UpdateRowPipelinePackedTiming();
	} else if(literalBpp == 3 && (_sprite.QuadRow > 0 || _sprite.RowPipelineWarm)) {
		UpdateRowPipeline3bppTiming();
	} else if(literalBpp == 4 && RowPipelineIsWarm()) {
		UpdateRowPipeline4bppTiming();
	} else if(literalBpp == 2 && _sprite.RowTimingInternalBaseTicks == LiteralRowInternalTicks &&
		(_sprite.QuadRow > 0 || _sprite.RowPipelineWarm)) {
		UpdateRowPipeline2bppTiming();
	} else if(_sprite.RowSourcePixels > _sprite.RowOutputPixels) {
		UpdateRowPipelineInternalTiming(_sprite.RowSourcePixels, literalBpp);
	}
}

void LynxSuzy::AddRowPipelinePackedPacket(bool literal, uint32_t count)
{
	uint32_t packetTicks = PackedPacketTicks;

	if(!literal) {
		//RLE exits the shared pure-literal startup process.
		if(!_sprite.RowPackedRleSeen && RowPipelineIsWarm() && _state.SprHSiz == 0x0100) {
			AddRowPipelineBusTicks(VisibleRowTicks);
		}

		_sprite.RowPackedRleSeen = true;
		FinalizeRowPipelinePackedLiteralRun();
	} else {
		if(!_sprite.RowPackedLiteralRun) {
			_sprite.RowPackedLiteralStartPixels = _sprite.RowOutputPixels;
		}

		uint32_t literalTicks = 2 + ((count * PipelinePixelPairTicks + 1) >> 1);
		uint32_t commonTicks = PackedPacketTicks + (count << 1);
		_sprite.RowPackedLiteralExcess += (int32_t)literalTicks - (int32_t)commonTicks;
		_sprite.RowPackedLiteralRun = true;
	}

	if(_sprite.QuadRow > 0 && _state.SprHSiz > 0x0100) {
		packetTicks = (_sprite.RowPackedPacketTicks % PackedScaledPacketPairTicks) ==
				PackedScaledPacketTicks ?
			PackedScaledPacketPairTicks - PackedScaledPacketTicks :
			PackedScaledPacketTicks;
	}

	_sprite.RowPackedPacketTicks += packetTicks;

	if(RowPipelineIsWarm() && _state.SprHSiz == 0x0100) {
		UpdateRowPipelinePackedTiming();
	} else {
		UpdateRowPipelineInternalTiming(std::max(_sprite.RowSourcePixels, _sprite.RowOutputPixels), 0);
	}
}

void LynxSuzy::AddRowPipelineOutputPixel(int literalBpp)
{
	_sprite.RowOutputPixels++;

	if(literalBpp == 0 && RowPipelineIsWarm() && _state.SprHSiz == 0x0100) {
		UpdateRowPipelinePackedTiming();
	} else if(literalBpp == 4 && RowPipelineIsWarm()) {
		UpdateRowPipeline4bppTiming();
	} else if(literalBpp == 2 && _sprite.RowTimingInternalBaseTicks == LiteralRowInternalTicks &&
		(_sprite.QuadRow > 0 || _sprite.RowPipelineWarm)) {
		UpdateRowPipeline2bppTiming();
	} else if(_sprite.RowOutputPixels > _sprite.RowSourcePixels) {
		if(literalBpp == 3 &&
			(_sprite.QuadRow > 0 || _sprite.RowPipelineWarm)) {
			UpdateRowPipeline3bppTiming();
		} else {
			UpdateRowPipelineInternalTiming(_sprite.RowOutputPixels, literalBpp);
		}
	}
}

void LynxSuzy::AddRowPipelineVideoPixel(int literalBpp)
{
	bool literal1bpp = literalBpp == 1;
	bool literalWordTiming = literalBpp > 1;

	uint32_t group = literalWordTiming ? _sprite.RowVideoWords >> 2 :
													 (literal1bpp ? (_sprite.RowOutputPixels - 1) >> 3 :
																		 (_sprite.RowVideoPixels - 1) >> 3);

	if(group >= 32) {
		return;
	}

	uint32_t burstBit = 1u << group;

	if((_sprite.RowVideoBurstMask & burstBit) == 0) {
		_sprite.RowVideoBurstMask |= burstBit;

		bool first1bppTransaction = literal1bpp &&
			_sprite.RowVideoBurstMask == 1 &&
			_sprite.RowVideoReadBurstMask == 0;

		if(!first1bppTransaction && !literalWordTiming) {
			AddRowPipelineBusTicks((_sprite.RowVideoReadBurstMask & burstBit) != 0 ?
					VideoMergeBurstTicks :
					VideoWriteBurstTicks);
		}
	}
}

void LynxSuzy::AddRowPipelineVideoReadPixel(int literalBpp)
{
	bool literal1bpp = literalBpp == 1;
	bool literalWordTiming = literalBpp > 1;

	uint32_t group = literalWordTiming ? _sprite.RowVideoWords >> 2 :
													 (literal1bpp ? (_sprite.RowOutputPixels - 1) >> 3 :
																		 (_sprite.RowVideoPixels - 1) >> 3);

	if(group >= 32) {
		return;
	}

	uint32_t burstBit = 1u << group;

	if((_sprite.RowVideoReadBurstMask & burstBit) == 0) {
		_sprite.RowVideoReadBurstMask |= burstBit;
		bool first1bppTransaction = literal1bpp && _sprite.RowVideoReadBurstMask == 1 && _sprite.RowVideoBurstMask == 0;

		if(!first1bppTransaction && !literalWordTiming) {
			AddRowPipelineBusTicks((_sprite.RowVideoBurstMask & burstBit) != 0 ?
					VideoMergeBurstTicks :
					VideoReadBurstTicks);
		}
	}
}

void LynxSuzy::AddRowPipelineCollisionPixel()
{
	uint32_t group = (_sprite.RowVideoPixels - 1) >> 3;

	if(group < 32) {
		uint32_t groupBit = 1u << group;

		if((_sprite.RowCollisionGroupMask & groupBit) == 0) {
			_sprite.RowCollisionGroupMask |= groupBit;
			if((_state.SprCtl0 & 0xC0) == 0xC0) {
				UpdateRowPipeline4bppTiming();
			}
		}
	}
}

void LynxSuzy::AddRowPipelineCollisionReadPixel()
{
	uint32_t group = (_sprite.RowVideoPixels - 1) >> 3;

	if(group < 32) {
		uint32_t groupBit = 1u << group;

		if((_sprite.RowCollisionReadGroupMask & groupBit) == 0) {
			_sprite.RowCollisionReadGroupMask |= groupBit;

			if((_state.SprCtl0 & 0xC0) == 0xC0) {
				UpdateRowPipeline4bppTiming();
			}
		}
	}
}

void LynxSuzy::AddRowPipelineCollisionBusTicks(uint32_t ticks, int literalBpp)
{
	if(literalBpp == 0) {
		AddRowPipelineBusTicks(ticks >> 1);
		UpdateRowPipeline4bppTiming();
	} else if(literalBpp == 4) {
		AddRowPipelineBusTicks(ticks);
		UpdateRowPipeline4bppTiming();
	} else if(_state.SprHSiz > 0x0100) {
		uint32_t screenMask = _sprite.RowCollisionBurstMask | _sprite.RowCollisionReadBurstMask;
		uint32_t pipelineMask = _sprite.RowCollisionGroupMask | _sprite.RowCollisionReadGroupMask;

		if(GetBitCount(screenMask) <= GetBitCount(pipelineMask)) {
			AddRowPipelineBusTicks(ticks);
			UpdateRowPipeline4bppTiming();
		}
	} else {
		AddRowPipelineBusTicks(ticks);
		UpdateRowPipeline4bppTiming();
	}
}

void LynxSuzy::AddRowPipelineVideoWord()
{
	AddRowPipelineBusTicks((_sprite.RowVideoWords & 3) == 0 ? 4 : 2);
	_sprite.RowVideoWords++;
}

void LynxSuzy::AdvanceSpriteRow(int32_t dy, bool chargeTransformTiming)
{
	int reloadDepth = (_state.SprCtl1 >> 4) & 0x03;

	if(chargeTransformTiming && reloadDepth >= 2) {
		AddSpriteCycles(StretchRowTicks);
	}

	if(chargeTransformTiming && reloadDepth >= 3) {
		if(!_sprite.RowLcdDmaGranted) {
			AddSpriteCycles(TiltRowTicks);
		}
	}

	_state.SprVPos = (uint16_t)((int16_t)_state.SprVPos + dy);
	_state.TiltAcum = (uint16_t)(_state.TiltAcum + _state.Tilt);
	int32_t tiltCarry = (int16_t)_state.TiltAcum >> 8;
	_state.HPosStrt = (uint16_t)((int16_t)_state.HPosStrt + tiltCarry);
	_state.TiltAcum &= 0x00FF;
	_state.SprHSiz += _state.Stretch;
	_sprite.QuadRow++;
}

void LynxSuzy::SpritesGo()
{
	_sprite.Cycles = 0;
	_state.SpritesBusy = true;
	_sprite.Phase = SpritePhase::Idle;

	_sprite.Phase = SpritePhase::ScbFetch;
	_sprite.SpriteRowStarted = false;
	_sprite.RowPipelineWarm = false;
	_sprite.ExpansionFifoPrimed = false;
	_sprite.ScbControlLinePending = false;
	_sprite.Quadrant = 0;
	_sprite.QuadRow = 0;
	_sprite.QuadPixelHeight = -1;
	_sprite.RowEmitCount = 0;

	if((_state.ScbNext & 0xFF00) == 0) {
		FinishBlitter();
	}
}

void LynxSuzy::FinishBlitter()
{
	_sprite.Cycles = 0;
	_sprite.RowPipelineWarm = false;
	_sprite.ScbControlLinePending = false;
	_state.SpritesBusy = false;
	_state.SprGo = (_state.SprGo & ~0x01);
	_sprite.Phase = SpritePhase::Idle;
	_mikey->SetSuzyDone();
}

bool LynxSuzy::ConsumeBlitterCycleDebt(uint32_t* cycles)
{
	if(_sprite.Cycles >= *cycles) {
		_sprite.Cycles -= *cycles;
		return false;
	}

	*cycles -= _sprite.Cycles;
	_sprite.Cycles = 0;
	return true;
}

void LynxSuzy::StepBlitter(uint32_t cycles)
{
	if(!_cpu->IsHalted()) {
		return;
	}

	if(!(_state.SuzyBusEn & 0x01)) {
		return;
	}

	if(cycles == 0) {
		cycles = 1;
	}

	if(!ConsumeBlitterCycleDebt(&cycles)) {
		return;
	}

	while(_sprite.Phase != SpritePhase::Idle) {
		StepBlitterPhase();

		if(_sprite.Phase == SpritePhase::Idle) {
			return;
		}

		if(!ConsumeBlitterCycleDebt(&cycles)) {
			return;
		}
	}
}

void LynxSuzy::StepBlitterPhase()
{
	switch(_sprite.Phase) {
		case SpritePhase::ScbFetch: {
			bool firstScb = _sprite.QuadPixelHeight < 0;
			_sprite.QuadPixelHeight = 0;

			if((_state.ScbNext & 0xFF00) == 0) {
				FinishBlitter();
				break;
			}

			_state.ScbAdr = _state.ScbNext;
			_state.TmpAdr = _state.ScbAdr;

			_state.SprCtl0 = RamRead(_state.TmpAdr++);
			_state.SprCtl1 = RamRead(_state.TmpAdr++);
			_state.SprColl = RamRead(_state.TmpAdr++);
			_state.ScbNext = RamReadWord(_state.TmpAdr);
			_state.TmpAdr += 2;
			AddSpriteCycles(5 * RamReadTicks);
			_sprite.CollisionNumber = 0;
			_sprite.EverOn = false;

			if((_state.SprCtl1 & 0x04)) {
				if(_sprite.ScbControlLinePending) {
					AddSpriteCycles(ControlLineTicks);
					_sprite.ScbControlLinePending = false;
				}

				_sprite.RowPipelineWarm = false;

				_sprite.Phase = SpritePhase::ScbNext;
				break;
			}

			if(_sprite.ScbControlLinePending) {
				AddSpriteCycles(ControlLineTicks - LinkedScbControlOverlapTicks);

				_sprite.ScbControlLinePending = false;
			} else {
				_sprite.RowPipelineWarm = false;
			}

			if(!firstScb) {
				AddSpriteCycles(ActiveScbStartupTicks);
			}

			_sprite.Phase = SpritePhase::ScbReload;

			break;
		}

		case SpritePhase::ScbReload: {
			int reloadDepth = (_state.SprCtl1 >> 4) & 0x03;

			_state.SprDLine = RamReadWord(_state.TmpAdr);
			_state.ProcAdr = _state.SprDLine;
			_state.TmpAdr += 2;
			_state.HPosStrt = RamReadWord(_state.TmpAdr);
			_state.TmpAdr += 2;
			_state.VPosStrt = RamReadWord(_state.TmpAdr);
			_state.TmpAdr += 2;
			AddSpriteCycles(6 * RamReadTicks);

			_state.Stretch = 0;
			_state.Tilt = 0;

			if(reloadDepth == 1) {
				_state.SprHSiz = RamReadWord(_state.TmpAdr);
				_state.TmpAdr += 2;
				_state.SprVSiz = RamReadWord(_state.TmpAdr);
				_state.TmpAdr += 2;
				AddSpriteCycles(4 * RamReadTicks);
			} else if(reloadDepth == 2) {
				_state.SprHSiz = RamReadWord(_state.TmpAdr);
				_state.TmpAdr += 2;
				_state.SprVSiz = RamReadWord(_state.TmpAdr);
				_state.TmpAdr += 2;
				_state.Stretch = RamReadWord(_state.TmpAdr);
				_state.TmpAdr += 2;
				AddSpriteCycles(6 * RamReadTicks);
			} else if(reloadDepth == 3) {
				_state.SprHSiz = RamReadWord(_state.TmpAdr);
				_state.TmpAdr += 2;
				_state.SprVSiz = RamReadWord(_state.TmpAdr);
				_state.TmpAdr += 2;
				_state.Stretch = RamReadWord(_state.TmpAdr);
				_state.TmpAdr += 2;
				_state.Tilt = RamReadWord(_state.TmpAdr);
				_state.TmpAdr += 2;
				AddSpriteCycles(8 * RamReadTicks);
			}

			_sprite.Phase = SpritePhase::Palette;
			break;
		}

		case SpritePhase::Palette: {
			bool reloadPalette = !(_state.SprCtl1 & 0x08);

			if(reloadPalette) {
				//A palette starting at xxFA leaves pens C-F unchanged (hardware bug)
				const int bytesToRead = (uint8_t)_state.TmpAdr == 0xFA ? 6 : 8;
				AddSpriteCycles(PaletteFetchTicks);

				for(int i = 0; i < bytesToRead; ++i) {
					uint8_t byte = RamRead(_state.TmpAdr++);
					_state.PenMap[(i << 1) + 0] = (byte >> 4) & 0x0F;
					_state.PenMap[(i << 1) + 1] = (byte & 0x0F);
				}
			}

			_sprite.Phase = SpritePhase::QuadInit;
			break;
		}

		case SpritePhase::QuadInit: {
			_state.HPosStrt = (uint16_t)((int16_t)_state.HPosStrt - (int16_t)_state.HOff);
			_state.VPosStrt = (uint16_t)((int16_t)_state.VPosStrt - (int16_t)_state.VOff);
			_sprite.Quadrant = 0;
			bool startUp = (_state.SprCtl1 & 0x02) != 0;
			bool startLeft = (_state.SprCtl1 & 0x01) != 0;
			int startQuad = (startLeft ? 1 : 0) | (startUp ? 2 : 0);
			Direction sizePos = _quadrants[_sprite.Quadrant][startQuad][0];
			_state.TiltAcum = 0;
			_state.SprVPos = _state.VPosStrt;
			_state.VSizAcum = sizePos.up ? 0 : _state.VSizOff;
			_sprite.SpriteRowStarted = false;
			_sprite.Phase = SpritePhase::LineFetch;
			break;
		}

		case SpritePhase::LineFetch: {
			uint16_t lineAddress = _state.SprDLine;
			uint8_t sprdoff = RamRead(lineAddress);
			bool literal1bppRecord = sprdoff > 1 && _sprite.SpriteRowStarted && (_state.SprCtl1 & 0x80) && (_state.SprCtl0 & 0xC0) == 0;
			AddSpriteCycles(literal1bppRecord ? Literal1bppRecordTicks : RamReadTicks);

			_state.SprDOff = sprdoff;
			_state.TmpAdr = (uint16_t)(lineAddress + 1);
			_state.SprDLine = (uint16_t)(lineAddress + (uint16_t)sprdoff);
			_state.ProcAdr = (sprdoff > 1) ? _state.TmpAdr : _state.SprDLine;

			if(sprdoff <= 1) {
				if(sprdoff == 0 && (_state.ScbNext & 0xFF00) != 0) {
					_sprite.ScbControlLinePending = true;
					_sprite.RowPipelineWarm = _sprite.SpriteRowStarted;
				} else {
					AddSpriteCycles(ControlLineTicks);
				}

				_sprite.QuadRow = 0;
				_sprite.QuadPixelHeight = 0;
				_sprite.Phase = SpritePhase::QuadEnd;
				break;
			}

			_state.VSizAcum = _state.VSizAcum + _state.SprVSiz;
			_sprite.QuadPixelHeight = (int16_t)(_state.VSizAcum >> 8);
			_state.VSizAcum &= 0x00FF;
			_sprite.QuadRow = 0;

			if(_sprite.QuadPixelHeight > 0) {
				_sprite.Phase = SpritePhase::RowBegin;
			} else {
				AddSpriteCycles(VerticalSkipTicks);
				_sprite.Phase = SpritePhase::QuadEnd;
			}
			break;
		}

		case SpritePhase::RowBegin: {
			bool hFlip = (_state.SprCtl0 & 0x20) != 0;
			bool vFlip = (_state.SprCtl0 & 0x10) != 0;
			bool startUp = (_state.SprCtl1 & 0x02) != 0;
			bool startLeft = (_state.SprCtl1 & 0x01) != 0;
			int flip = (hFlip ? 1 : 0) | (vFlip ? 2 : 0);
			int startQuad = (startLeft ? 1 : 0) | (startUp ? 2 : 0);
			Direction pos = _quadrants[_sprite.Quadrant][startQuad][flip];
			Direction sizePos = _quadrants[_sprite.Quadrant][startQuad][0];
			Direction startPos = _quadrants[0][startQuad][flip];
			int32_t dx = pos.left ? -1 : +1;
			int32_t dy = pos.up ? -1 : +1;
			int32_t startX = (int16_t)_state.HPosStrt;
			int32_t startY = (int16_t)_state.SprVPos;
			if(pos.left != startPos.left) {
				startX += dx;
			}

			_sprite.RowX = (int16_t)startX;
			_sprite.RowRender = (uint32_t)startY < (uint32_t)ScreenHeight;
			_sprite.RowHAccum = sizePos.left ? 0 : _state.HSizOff;
			_sprite.RowExpansionOutputs = ((uint32_t)_sprite.RowHAccum + _state.SprHSiz) >> 8;
			_sprite.RowEmitCount = 0;
			_sprite.RowPen = 0;
			_sprite.PackState = PackedState::Header;
			_sprite.PackCount = 0;
			_sprite.PackPen = 0;
			_sprite.PackIsLiteral = false;
			_sprite.PackPixelPair = 0;
			_sprite.RowCollisionBurstMask = 0;
			_sprite.RowCollisionReadBurstMask = 0;
			_sprite.RowCollisionGroupMask = 0;
			_sprite.RowCollisionReadGroupMask = 0;

			bool awayX = (startX < 0 && dx < 0) || (startX >= ScreenWidth && dx > 0);
			bool awayY = (startY < 0 && dy < 0) || (startY >= ScreenHeight && dy > 0);

			if(awayY) {
				ClearRowPipelineTiming();

				while(_sprite.QuadRow < _sprite.QuadPixelHeight) {
					AdvanceSpriteRow(dy, false);
				}

				_sprite.Phase = SpritePhase::QuadEnd;
				break;
			}

			bool skipRow = !_sprite.RowRender || awayX;
			bool literal2bppNaturalEof = false;

			if(!skipRow && (_state.SprCtl1 & 0x80) && (_state.SprCtl0 & 0xC0) == 0x40 && _sprite.QuadRow > 0) {
				uint32_t sourceBytes = (uint16_t)(_state.SprDLine - _state.TmpAdr);
				uint32_t sourcePixels = (sourceBytes << 2) - 1;
				uint32_t outputPixels = ((uint32_t)_sprite.RowHAccum + sourcePixels * _state.SprHSiz) >> 8;
				uint32_t outputsBeforeClip = dx > 0 ? (uint32_t)(ScreenWidth - startX) : (uint32_t)(startX + 1);
				literal2bppNaturalEof = outputPixels <= outputsBeforeClip;
			}

			ResetRowPipelineTiming(_sprite.RowRender, !skipRow, literal2bppNaturalEof);

			if(skipRow) {
				_state.ProcAdr = _state.SprDLine;
				_sprite.Phase = SpritePhase::RowEnd;
				break;
			}

			ShiftRegisterReset(_state.TmpAdr);

			_sprite.Phase = SpritePhase::RowPaint;
			break;
		}

		case SpritePhase::RowPaint: {
			bool hFlip = (_state.SprCtl0 & 0x20) != 0;
			bool vFlip = (_state.SprCtl0 & 0x10) != 0;
			bool startUp = (_state.SprCtl1 & 0x02) != 0;
			bool startLeft = (_state.SprCtl1 & 0x01) != 0;
			int flip = (hFlip ? 1 : 0) | (vFlip ? 2 : 0);
			int startQuad = (startLeft ? 1 : 0) | (startUp ? 2 : 0);
			Direction pos = _quadrants[_sprite.Quadrant][startQuad][flip];
			int32_t dx = pos.left ? -1 : +1;
			int bpp = ((_state.SprCtl0 >> 6) & 0x03) + 1;
			int type = (_state.SprCtl0 & 0x07);
			bool collide = !_state.DontCollide && !(_state.SprColl & 0x20);
			uint8_t collisionId = (_state.SprColl & 0x0F);
			bool done;

			if((_state.SprCtl1 & 0x80)) {
				done = DrawSpriteLineLiteralStep(_state.SprDLine, dx, bpp, type, collide, collisionId);
			} else {
				done = DrawSpriteLinePackedStep(_state.SprDLine, dx, bpp, type, collide, collisionId);
			}

			if(done) {
				_state.ProcAdr = _state.SprDLine;
				_sprite.Phase = SpritePhase::RowEnd;
			}

			break;
		}

		case SpritePhase::RowEnd: {
			bool hFlip = (_state.SprCtl0 & 0x20) != 0;
			bool vFlip = (_state.SprCtl0 & 0x10) != 0;
			bool startUp = (_state.SprCtl1 & 0x02) != 0;
			bool startLeft = (_state.SprCtl1 & 0x01) != 0;
			int flip = (hFlip ? 1 : 0) | (vFlip ? 2 : 0);
			int startQuad = (startLeft ? 1 : 0) | (startUp ? 2 : 0);
			Direction pos = _quadrants[_sprite.Quadrant][startQuad][flip];
			int32_t dx = pos.left ? -1 : +1;
			int32_t dy = pos.up ? -1 : +1;
			bool warmRow = RowPipelineIsWarm();

			bool pipelineLiteral4bpp = warmRow &&
				(_state.SprCtl1 & 0x80) &&
				(_state.SprCtl0 & 0xC0) == 0xC0 &&
				_state.SprHSiz > 0x0100;

			bool pipelineLowerDepthExpansion =
				(_state.SprCtl1 & 0x80) &&
				(_state.SprCtl0 & 0xC0) != 0xC0 &&
				_state.SprHSiz > 0x0100;

			if(!(_state.SprCtl1 & 0x80) && warmRow && _state.SprHSiz == 0x0100) {
				FinalizeRowPipelinePackedTiming();
			}

			if(pipelineLiteral4bpp) {
				UpdateRowPipeline4bppTiming();
			}

			if(!pipelineLowerDepthExpansion) {
				FinalizeRowPipelineLowerDepthCollisionTiming(dx);
			}

			if(warmRow && _sprite.RowOutputPixels > 0) {
				int32_t lastVisibleX = _sprite.RowRender ? _sprite.RowX - dx : (dx > 0 ? ScreenWidth - 1 : 0);
				bool partialWord = dx > 0 ? (lastVisibleX & 1) == 0 : (lastVisibleX & 1) != 0;
				bool packed = !(_state.SprCtl1 & 0x80);
				bool literal1bpp = (_state.SprCtl1 & 0x80) && (_state.SprCtl0 & 0xC0) == 0;

				if(literal1bpp) {
					bool literalWarm = RowPipelineIsWarm();

					if(literalWarm) {
						uint32_t finalizationTicks = 0;
						uint32_t pipelinePixels = std::max(_sprite.RowSourcePixels, _sprite.RowOutputPixels);

						if((pipelinePixels & 1) != 0 && (_sprite.RowRender || _sprite.RowSourceBytes >= 3)) {
							finalizationTicks += Literal1bppHalfPairTicks;
						}

						if(partialWord) {
							finalizationTicks += PixelBuilderEvenEndTicks;
						} else if(_sprite.RowRender && (pipelinePixels & 1) == 0) {
							finalizationTicks += PixelBuilderCompleteEndTicks;
						}

						if(!_sprite.RowRender) {
							int32_t startX = _sprite.RowX - dx * (int32_t)_sprite.RowOutputPixels;
							uint32_t visiblePixels = dx > 0 ?
								(uint32_t)(ScreenWidth - std::max(startX, 0)) :
								(uint32_t)(std::min(startX, ScreenWidth - 1) + 1);

							if((visiblePixels & 1) != 0 && ((((visiblePixels - 1) >> 4) & 1) != 0)) {
								finalizationTicks += RegularClipFifoTicks;
							}
						}

						if(finalizationTicks > 0) {
							_sprite.RowTimingInternalTicks += finalizationTicks;
							UpdateRowPipelineTiming();
						}
					}
				} else if(packed) {
					if(partialWord) {
						bool videoAccess = (_sprite.RowVideoBurstMask | _sprite.RowVideoReadBurstMask) != 0;

						if(videoAccess && _sprite.RowVideoPixels > 0) {
							uint32_t finalGroup = (_sprite.RowVideoPixels - 1) >> 3;

							if(finalGroup < 32) {
								uint32_t finalBit = 1u << finalGroup;
								if((_sprite.RowVideoBurstMask & finalBit) != 0 &&
									(_sprite.RowVideoReadBurstMask & finalBit) == 0) {
									AddSpriteCycles(VideoMergeBurstTicks >> 1);
								}
							}
						}
					}
				} else {
					bool videoAccess = (_sprite.RowVideoBurstMask | _sprite.RowVideoReadBurstMask) != 0;

					if(partialWord && videoAccess) {
						AddRowPipelineVideoWord();

						uint32_t finalGroup = (_sprite.RowVideoWords - 1) >> 2;
						if(finalGroup < 32) {
							uint32_t finalBit = 1u << finalGroup;
							_sprite.RowVideoReadBurstMask |= finalBit;
						}
					}

					for(uint32_t group = 0; group < 20; group++) {
						uint32_t groupBit = 1u << group;
						if((_sprite.RowVideoBurstMask & groupBit) != 0 &&
							(_sprite.RowVideoReadBurstMask & groupBit) != 0) {
							uint32_t firstWord = group << 2;
							if(firstWord >= _sprite.RowVideoWords) {
								break;
							}

							uint32_t words = std::min(4u, _sprite.RowVideoWords - firstWord);
							AddRowPipelineBusTicks(words << 1);
						}
					}
				}

				if(packed) {
					uint32_t screenCollisionMask = _sprite.RowCollisionBurstMask | _sprite.RowCollisionReadBurstMask;
					uint32_t pipelineCollisionMask = _sprite.RowCollisionGroupMask | _sprite.RowCollisionReadGroupMask;

					if(GetBitCount(screenCollisionMask) > GetBitCount(pipelineCollisionMask)) {
						int type = _state.SprCtl0 & 0x07;
						bool readOnly = _sprite.RowPen == 0x0E && (type == 0 || type == 2 || type == 6 || type == 7);

						uint32_t ticks = type == 0 || readOnly ?
							CollisionClearBurstTicks :
							CollisionDetectBurstTicks;
						AddSpriteCycles(ticks >> 1);
					}

					if(!_sprite.RowRender) {
						AddSpriteCycles(RegularClipFifoTicks);

						if((_state.SprCtl0 & 0x07) != 0 &&
							(_sprite.RowVideoPixels & 7) != 0 &&
							_sprite.RowCollisionGroupMask != 0) {
							AddSpriteCycles(CollisionPipelineGroupTicks);
						}
					}
				}

				bool pipelineXor = (_state.SprCtl0 & 0xC0) == 0xC0 &&
					(_state.SprCtl0 & 0x07) == 6 &&
					_sprite.RowRender && !partialWord &&
					_sprite.RowOutputPixels > 16 &&
					_sprite.RowPen != 0 && _sprite.RowPen != 0x0E;

				if(pipelineXor) {
					AddSpriteCycles(4);
				}
			}

			if(pipelineLowerDepthExpansion) {
				FinalizeRowPipelineLowerDepthCollisionTiming(dx);
			}

			if(_sprite.RowSourcePixels > 0) {
				_sprite.SpriteRowStarted = true;
			}

			AdvanceSpriteRow(dy, true);
			_sprite.Phase = (_sprite.QuadRow < _sprite.QuadPixelHeight) ? SpritePhase::RowBegin : SpritePhase::QuadEnd;
			break;
		}

		case SpritePhase::QuadEnd: {
			if(_state.VStretch) {
				int16_t add = (int16_t)_state.Stretch * (int16_t)_sprite.QuadPixelHeight;
				_state.SprVSiz += add;
			}

			if((uint8_t)_state.SprDOff == 0) {
				_sprite.Phase = SpritePhase::SpriteEnd;
				break;
			}

			if((uint8_t)_state.SprDOff == 1) {
				bool hFlip = (_state.SprCtl0 & 0x20) != 0;
				bool vFlip = (_state.SprCtl0 & 0x10) != 0;
				bool startUp = (_state.SprCtl1 & 0x02) != 0;
				bool startLeft = (_state.SprCtl1 & 0x01) != 0;
				int flip = (hFlip ? 1 : 0) | (vFlip ? 2 : 0);
				int startQuad = (startLeft ? 1 : 0) | (startUp ? 2 : 0);

				_sprite.Quadrant = (_sprite.Quadrant + 1) & 3;
				Direction pos = _quadrants[_sprite.Quadrant][startQuad][flip];
				Direction sizePos = _quadrants[_sprite.Quadrant][startQuad][0];
				Direction startPos = _quadrants[0][startQuad][flip];
				int32_t dy = pos.up ? -1 : +1;

				_state.SprVPos = _state.VPosStrt;
				_state.VSizAcum = sizePos.up ? 0 : _state.VSizOff;

				if(pos.up != startPos.up) {
					_state.SprVPos = (uint16_t)((int16_t)_state.SprVPos + dy);
				}
			}

			_sprite.Phase = SpritePhase::LineFetch;
			break;
		}

		case SpritePhase::SpriteEnd: {
			uint16_t colpos = _state.ScbAdr + _state.CollOff;
			bool collide = !_state.DontCollide && !(_state.SprColl & 0x20);
			int type = (_state.SprCtl0 & 0x07);

			if(collide) {
				switch(type) {
					case 2:
					case 3:
					case 4:
					case 6:
					case 7:
						RamWrite(colpos, _sprite.CollisionNumber);
						break;
					default:
						break;
				}
			}

			if((_state.SprGo & 0x04)) {
				uint8_t depository = RamRead(colpos);
				depository = _sprite.EverOn ? (depository & ~0x80) : (depository | 0x80);
				RamWrite(colpos, depository);
			}

			_sprite.Phase = SpritePhase::ScbNext;
			break;
		}

		case SpritePhase::ScbNext: {
			if(_state.StopSprites || ((_state.ScbNext & 0xFF00) == 0)) {
				if(_sprite.ScbControlLinePending) {
					AddSpriteCycles(ControlLineTicks);
					_sprite.ScbControlLinePending = false;
					break;
				}

				FinishBlitter();
			} else {
				_sprite.SpriteRowStarted = false;
				_sprite.ExpansionFifoPrimed = false;
				_sprite.Phase = SpritePhase::ScbFetch;
			}

			break;
		}

		default:
			FinishBlitter();
			break;
	}
}

bool LynxSuzy::DrawSpriteEmitPen(uint8_t pen, int32_t dx, int type, bool collide, uint8_t collisionId, int literalBpp)
{
	if(_sprite.RowEmitCount <= 0) {
		return false;
	}

	if(_sprite.RowRender) {
		AddRowPipelineOutputPixel(literalBpp);

		if((dx > 0 && _sprite.RowX >= ScreenWidth) || (dx < 0 && _sprite.RowX < 0)) {
			if(literalBpp == 3) {
				DiscardRowPipeline3bppClippedOutput();
			}

			_sprite.RowRender = false;
			_sprite.RowX = (int16_t)(_sprite.RowX + dx);
			_sprite.RowEmitCount--;
			return true;
		}

		DrawPixel(_sprite.RowX, (int16_t)_state.SprVPos, pen, type, collide, collisionId, literalBpp);

		bool collisionGroupComplete =
			(_state.SprCtl0 & 0xC0) == 0xC0 &&
			(literalBpp == 0 || (literalBpp == 4 && _state.SprHSiz > 0x0100)) &&
			_sprite.QuadRow > 0 &&
			(_sprite.RowVideoPixels & 7) == 0 &&
			(_sprite.RowCollisionGroupMask | _sprite.RowCollisionReadGroupMask) != 0;

		if(collisionGroupComplete) {
			UpdateRowPipeline4bppTiming();
		}

		if(literalBpp > 1 && (uint32_t)_sprite.RowX < (uint32_t)ScreenWidth) {
			bool wordComplete = dx > 0 ? (_sprite.RowX & 1) != 0 : (_sprite.RowX & 1) == 0;
			if(wordComplete) {
				AddRowPipelineVideoWord();
			}
		}

		_sprite.RowX = (int16_t)(_sprite.RowX + dx);
	} else {
		_sprite.RowX = (int16_t)(_sprite.RowX + (dx * _sprite.RowEmitCount));
		_sprite.RowEmitCount = 1;
	}

	_sprite.RowEmitCount--;
	return false;
}

bool LynxSuzy::DrawSpriteLineLiteralStep(uint16_t dataEnd, int32_t dx, int bpp, int type, bool collide, uint8_t collisionId)
{
	while(true) {
		if(_sprite.RowEmitCount > 0) {
			return DrawSpriteEmitPen(_sprite.RowPen, dx, type, collide, collisionId, bpp);
		}

		if(_sprite.ShiftRegisterAddress == dataEnd) {
			return true;
		}

		uint32_t pi = ShiftRegisterGetBits(bpp, dataEnd);
		if(pi == EndOfData) {
			return true;
		}

		AddRowPipelineSourcePixel(bpp);

		_sprite.RowPen = _state.PenMap[pi & 0x0F];

		uint32_t hAccum = (uint32_t)_sprite.RowHAccum + (uint32_t)_state.SprHSiz;
		_sprite.RowEmitCount = (int16_t)(hAccum >> 8);
		_sprite.RowHAccum = (uint16_t)(hAccum & 0xFF);
	}
}

bool LynxSuzy::DrawSpriteLinePackedStep(uint16_t dataEnd, int32_t dx, int bpp, int type, bool collide, uint8_t collisionId)
{
	while(true) {
		if(_sprite.RowEmitCount > 0) {
			return DrawSpriteEmitPen(_sprite.RowPen, dx, type, collide, collisionId, 0);
		}

		switch(_sprite.PackState) {
			case PackedState::Header: {
				if(_sprite.ShiftRegisterAddress == dataEnd) {
					return true;
				}

				uint32_t header = ShiftRegisterGetBits(5, dataEnd);
				if(header == 0 || header == EndOfData) {
					return true;
				}

				_sprite.PackIsLiteral = (header & 0x10) != 0;
				_sprite.PackCount = (uint8_t)((header & 0x0F) + 1);
				AddRowPipelinePackedPacket(_sprite.PackIsLiteral, _sprite.PackCount);

				_sprite.PackState = _sprite.PackIsLiteral ? PackedState::Literal : PackedState::RunPen;
				break;
			}

			case PackedState::Literal: {
				if(_sprite.PackCount == 0) {
					_sprite.PackState = PackedState::Header;
					break;
				}

				uint32_t pi = ShiftRegisterGetBits(bpp, dataEnd);
				if(pi == EndOfData) {
					return true;
				}

				_sprite.RowPen = _state.PenMap[pi & 0x0F];
				_sprite.PackCount--;
				AddRowPipelineSourcePixel(0);

				uint32_t hAccum = (uint32_t)_sprite.RowHAccum + (uint32_t)_state.SprHSiz;
				_sprite.RowEmitCount = (int16_t)(hAccum >> 8);
				_sprite.RowHAccum = (uint16_t)(hAccum & 0xFF);
				break;
			}

			case PackedState::RunPen: {
				uint32_t pixelIndex = ShiftRegisterGetBits(bpp, dataEnd);
				if(pixelIndex == EndOfData) {
					return true;
				}

				_sprite.PackPen = _state.PenMap[pixelIndex & 0x0F];
				_sprite.PackState = PackedState::Run;
				break;
			}

			case PackedState::Run: {
				if(_sprite.PackCount == 0) {
					_sprite.PackState = PackedState::Header;
					break;
				}

				_sprite.RowPen = _sprite.PackPen;
				_sprite.PackCount--;
				AddRowPipelineSourcePixel(0);

				uint32_t hAccum = (uint32_t)_sprite.RowHAccum + (uint32_t)_state.SprHSiz;
				_sprite.RowEmitCount = (int16_t)(hAccum >> 8);
				_sprite.RowHAccum = (uint16_t)(hAccum & 0xFF);
				break;
			}

			default:
				return true;
		}
	}
}

void LynxSuzy::DrawPixel(int32_t x, int32_t y, uint8_t pen, int type, bool collide, uint8_t collisionId, int literalBpp)
{
	if((uint32_t)x >= (uint32_t)ScreenWidth) {
		return;
	}
	if((uint32_t)y >= (uint32_t)ScreenHeight) {
		return;
	}

	_sprite.EverOn = true;
	bool transparent = false;
	bool nonCollidable = false;

	_sprite.RowVideoPixels++;
	if(literalBpp == 4 && _state.SprHSiz > 0x0100 && _sprite.RowVideoPixels >= 8) {
		_sprite.ExpansionFifoPrimed = true;
	}

	switch(type & 0x07) {
		case 0: //Background
		case 1: //Background, doesn't collide
			transparent = false;
			nonCollidable = true;
			break;
		case 2: //Boundary-shadow
			transparent = (pen == 0x00) || (pen == 0x0F);
			nonCollidable = (pen == 0x00) || (pen == 0x0E);
			break;
		case 3: //Boundary
			transparent = (pen == 0x00) || (pen == 0x0F);
			nonCollidable = (pen == 0x00);
			break;
		case 4: //Normal
			transparent = (pen == 0x00);
			nonCollidable = transparent;
			break;
		case 5: //Doesn't collide
			transparent = (pen == 0x00);
			nonCollidable = true;
			break;
		case 6: //Exclusive-or shadow
		case 7: //Shadow
			transparent = (pen == 0x00);
			nonCollidable = (pen == 0x00) || (pen == 0x0E);
			break;
	}

	if(transparent) {
		AddRowPipelineVideoReadPixel(literalBpp);
	} else {
		AddRowPipelineVideoPixel(literalBpp);
	}

	if(transparent && nonCollidable) {
		return;
	}

	uint16_t pixelOffset = (uint16_t)(y * (ScreenWidth / 2)) + (uint16_t)(x >> 1);
	bool isLeft = ((x & 1) == 0);
	bool pipelineCollision = (((_state.SprCtl0 & 0xC0) != 0xC0 && literalBpp > 0) ||
		((_state.SprCtl0 & 0xC0) == 0xC0 &&
			(literalBpp == 0 || (literalBpp == 4 && _state.SprHSiz > 0x0100)) &&
			_sprite.QuadRow > 0));

	if(collide) {
		if(type == 0) {
			//Background
			uint32_t burstBit = 1u << (x >> 3);

			if(pen == 0x0E) {
				if(pipelineCollision) {
					AddRowPipelineCollisionReadPixel();
				}

				if((_sprite.RowCollisionReadBurstMask & burstBit) == 0) {
					_sprite.RowCollisionReadBurstMask |= burstBit;
					uint32_t ticks = (_sprite.RowCollisionBurstMask & burstBit) != 0 ?
						CollisionMergeBurstTicks :
						CollisionClearBurstTicks;

					if(pipelineCollision) {
						AddRowPipelineCollisionBusTicks(ticks, literalBpp);
					} else {
						AddSpriteCycles(ticks);
					}
				}
			} else {
				if(pipelineCollision) {
					AddRowPipelineCollisionPixel();
				}

				if((_sprite.RowCollisionBurstMask & burstBit) == 0) {
					_sprite.RowCollisionBurstMask |= burstBit;
					uint32_t ticks = (_sprite.RowCollisionReadBurstMask & burstBit) != 0 ?
						CollisionMergeBurstTicks :
						CollisionClearBurstTicks;

					if(pipelineCollision) {
						AddRowPipelineCollisionBusTicks(ticks, literalBpp);
					} else {
						AddSpriteCycles(ticks);
					}
				}

				uint16_t collAddr = _state.CollBas + pixelOffset;
				uint8_t back = RamRead(collAddr);

				if(isLeft) {
					back = (uint8_t)((back & 0x0F) | (collisionId << 4));
				} else {
					back = (uint8_t)((back & 0xF0) | (collisionId & 0x0F));
				}

				RamWrite(collAddr, back);
			}
		} else if(nonCollidable && pen == 0x0E && (type == 2 || type == 6 || type == 7)) {
			uint32_t burstBit = 1u << (x >> 3);

			if(pipelineCollision) {
				AddRowPipelineCollisionReadPixel();
			}

			if(((_sprite.RowCollisionBurstMask | _sprite.RowCollisionReadBurstMask) & burstBit) == 0) {
				_sprite.RowCollisionReadBurstMask |= burstBit;
				if(pipelineCollision) {
					AddRowPipelineCollisionBusTicks(CollisionClearBurstTicks, literalBpp);
				} else {
					AddSpriteCycles(CollisionClearBurstTicks);
				}
			}
		} else if(!nonCollidable) {
			uint32_t burstBit = 1u << (x >> 3);

			if(pipelineCollision) {
				AddRowPipelineCollisionPixel();
			}

			if((_sprite.RowCollisionBurstMask & burstBit) == 0) {
				_sprite.RowCollisionBurstMask |= burstBit;
				uint32_t ticks = (_sprite.RowCollisionReadBurstMask & burstBit) != 0 ?
					CollisionMergeBurstTicks :
					CollisionDetectBurstTicks;

				if(pipelineCollision) {
					AddRowPipelineCollisionBusTicks(ticks, literalBpp);
				} else {
					AddSpriteCycles(ticks);
				}
			}

			uint16_t collAddr = _state.CollBas + pixelOffset;
			uint8_t back = RamRead(collAddr);
			uint8_t backNib = isLeft ? (back >> 4) : (back & 0x0F);

			if(backNib > _sprite.CollisionNumber) {
				_sprite.CollisionNumber = backNib;
			}

			if(isLeft) {
				back = (uint8_t)((back & 0x0F) | (collisionId << 4));
			} else {
				back = (uint8_t)((back & 0xF0) | (collisionId & 0x0F));
			}

			RamWrite(collAddr, back);
		}
	}

	if(!transparent) {
		uint16_t videoAddr = _state.VidBas + pixelOffset;
		uint8_t videoByte = RamRead(videoAddr);
		bool isXor = ((type & 0x07) == 6);
		uint8_t newNib = pen;

		if(isXor) {
			bool pipelineXor = literalBpp == 4 && _state.SprHSiz > 0x0100 && _sprite.QuadRow > 0;

			if(isLeft) {
				newNib ^= (uint8_t)((videoByte >> 4) & 0x0F);
				videoByte = (uint8_t)((videoByte & 0x0F) | ((newNib & 0x0F) << 4));
			} else {
				newNib ^= (uint8_t)(videoByte & 0x0F);
				videoByte = (uint8_t)((videoByte & 0xF0) | (newNib & 0x0F));
			}

			if(!pipelineXor && (_sprite.RowVideoPixels & 1) != 0) {
				AddSpriteCycles(XorByteTicks);
			}
		} else {
			if(isLeft) {
				videoByte = (uint8_t)((videoByte & 0x0F) | ((newNib & 0x0F) << 4));
			} else {
				videoByte = (uint8_t)((videoByte & 0xF0) | (newNib & 0x0F));
			}
		}

		RamWrite(videoAddr, videoByte);
	}
}

uint8_t LynxSuzy::RamRead(uint16_t address)
{
	return _workRam[address];
}

uint16_t LynxSuzy::RamReadWord(uint16_t address)
{
	return (uint16_t)(_workRam[address] | (_workRam[(uint16_t)(address + 1)] << 8));
}

void LynxSuzy::RamWrite(uint16_t address, uint8_t value)
{
	_workRam[address] = value;
}

void LynxSuzy::ShiftRegisterReset(uint16_t address)
{
	_sprite.ShiftRegisterAddress = address;
	_state.ProcAdr = address;
	_sprite.ShiftRegisterCurrent = RamRead(address);
	_sprite.ShiftRegisterBit = 7;
	AddRowPipelineSourceByte();
}

uint32_t LynxSuzy::ShiftRegisterGetBits(int n, uint16_t stopAddr)
{
	if(_sprite.ShiftRegisterAddress == stopAddr) {
		return EndOfData;
	}

	int bitsInCurrentByte = (_sprite.ShiftRegisterBit + 1);
	uint16_t bytesRemainingAfterCurrent = (uint16_t)((stopAddr - 1) - _sprite.ShiftRegisterAddress);
	int remainingBits = bitsInCurrentByte + (int)bytesRemainingAfterCurrent * 8;

	//Hardware quirk: refuse when exactly equal, dropping the last bit
	if(n >= remainingBits) {
		return EndOfData;
	}

	uint32_t mask = (1u << n) - 1;

	if(n <= bitsInCurrentByte) {
		uint32_t value = ((uint32_t)_sprite.ShiftRegisterCurrent >> (bitsInCurrentByte - n)) & mask;
		_sprite.ShiftRegisterBit -= n;
		return value;
	}

	int bitsFromNextByte = n - bitsInCurrentByte;
	uint32_t window = (uint32_t)_sprite.ShiftRegisterCurrent << 8;

	_sprite.ShiftRegisterAddress++;
	_state.ProcAdr = _sprite.ShiftRegisterAddress;
	_sprite.ShiftRegisterCurrent = RamRead(_sprite.ShiftRegisterAddress);
	_sprite.ShiftRegisterBit = 7 - bitsFromNextByte;

	AddRowPipelineSourceByte();

	window |= _sprite.ShiftRegisterCurrent;
	return (window >> (8 - bitsFromNextByte)) & mask;
}
