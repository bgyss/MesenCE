/* This project's code, included in the middle of sh7095.inc (see patches/mesen.patch): it needs the macros of that file.
 *
 * The same functions as SH7095_Step_w0_C0, SH7095_Step_w0_C1 and SH7095_Step_w1_C0, but the debugger is called before each
 * instruction. */

#ifdef _LOW_ACCURACY_
 #error "This option runs some pairs of instructions together: games wouldn't run in the same way when the debugger is open"
#endif

#define DEFINE_DEBUG_STEP_START \
	SPEPRecover:; \
	if(MDFN_UNLIKELY(z->timestamp >= z->FRT_WDT_NextTS)) { \
		SH7095_FRT_WDT_Update(z); \
		SH7095_FRT_WDT_Recalc_NET(z); \
	} \
	if(MDFN_UNLIKELY(SaturnDebug_ProcessStep(z, which))) { \
		return; \
	} \
	const uint32_t instr = (uint16_t)z->Pipe_ID; \
	const unsigned instr_nyb1 = (instr >> 4) & 0xF; \
	const unsigned instr_nyb2 = (instr >> 8) & 0xF; \
	const sscpu_timestamp_t step_ts = z->timestamp; \
	(void)step_ts;

/* Main processor, only the data uses the cache */
static NO_INLINE void SaturnDebug_Step_w0_C0(SH7095* z)
{
	const unsigned which = 0;
	const bool EmulateICache = false;
	DEFINE_DEBUG_STEP_START
	#include "../src/mednafen/ss/sh7095_ops.inc"
}

/* Main processor, complete cache */
static NO_INLINE void SaturnDebug_Step_w0_C1(SH7095* z)
{
	const unsigned which = 0;
	const bool EmulateICache = true;
	DEFINE_DEBUG_STEP_START
	#include "../src/mednafen/ss/sh7095_ops.inc"
}

/* Second processor, only the data uses the cache (see sh7095s_rsu.inc for the complete cache) */
static NO_INLINE void SaturnDebug_Step_w1_C0(SH7095* z)
{
	const unsigned which = 1;
	const bool EmulateICache = false;
	DEFINE_DEBUG_STEP_START
	#include "../src/mednafen/ss/sh7095_ops.inc"
}

#undef DEFINE_DEBUG_STEP_START
