/* The part of this project's code that needs Beetle Saturn's headers. It replaces Beetle Saturn's libretro.c, input.c, link_sci.c
 * and save_writer.c: the functions and variables that these files give to the others are here. */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libretro.h>

#include "mednafen/mednafen-types.h"
#include "mednafen/emuspec.h"
#include "mednafen/general.h"
#include "mednafen/mdfn_gameinfo.h"
#include "mednafen/mempatcher.h"
#include "mednafen/save_writer.h"
#include "mednafen/settings.h"
#include "mednafen/state.h"
#include "mednafen/cdrom/CDUtility.h"
#include "mednafen/cdrom/cdromif.h"
#include "mednafen/video/Deinterlacer.h"
#include "mednafen/video/surface.h"
#include "mednafen/ss/ss.h"
#include "mednafen/ss/cart.h"
#include "mednafen/ss/cart/backup.h"
#include "mednafen/ss/cdb.h"
#include "mednafen/ss/db.h"
#include "mednafen/ss/sci_link.h"
#include "mednafen/ss/sh7095_jit.h"
#include "mednafen/ss/smpc.h"
#include "mednafen/ss/sound.h"
#include "mednafen/ss/vdp1.h"
#include "mednafen/ss/vdp2.h"
#include "calendar_rtc.h"
#include "disc.h"
#include "input.h"
#include "libretro_settings.h"

#include "SaturnGlue.h"

#define STATE_VERSION 0x00103201 /* MEDNAFEN_CORE_VERSION_NUMERIC in libretro.c */
#define SURFACE_WIDTH 704
#define SURFACE_HEIGHT 576

extern MDFNGI EmulatedSS;
extern uint32_t IBufferCount; /* sound.c */

/* ---- What Beetle Saturn's other files expect ---- */

static void Log(enum retro_log_level level, const char* format, ...);

retro_log_printf_t log_cb = Log;
struct retro_calendar_time_interface calendar_rtc_iface;
MDFNGI* MDFNGameInfo = NULL;
bool is_pal = false;
bool cdimagecache = false;
bool use_mednafen_save_method = false; /* SaturnCore reads and writes the backup memory */
char retro_base_directory[4096];

SaturnGlueHost saturnGlueHost;
static struct retro_calendar_time startTime;

static void Log(enum retro_log_level level, const char* format, ...)
{
	if(level != RETRO_LOG_DEBUG && saturnGlueHost.Log) {
		char message[1024];
		size_t length;
		va_list args;
		va_start(args, format);
		vsnprintf(message, sizeof(message), format, args);
		va_end(args);

		length = strlen(message);
		while(length > 0 && (message[length - 1] == '\n' || message[length - 1] == '\r')) {
			message[--length] = 0;
		}
		saturnGlueHost.Log(saturnGlueHost.Context, level == RETRO_LOG_ERROR, message);
	}
}

char* MDFN_MakeFName(char* buf, size_t buflen, MakeFName_Type type, int id1, const char* cd1)
{
	(void)id1;
	if(type == MDFNMKF_FIRMWARE) {
		snprintf(buf, buflen, "%s/%s", retro_base_directory, cd1);
	} else {
		/* The other files (saves) are managed by SaturnCore: give a name in a folder that doesn't exist, so that they can't be opened.
		 * An empty name would stop the program on Windows. */
		snprintf(buf, buflen, "%s/no folder/%s", retro_base_directory, cd1 ? cd1 : "file");
	}
	return buf;
}

/* The console's input only changes between two frames: movies, rewind, etc. need it */
void MDFN_MidSync(void) {}

/* The devices are chosen by SaturnCore before loading a state */
int input_StateAction(StateMem* sm, const unsigned load, const bool data_only)
{
	(void)sm, (void)load, (void)data_only;
	return 1;
}

int input_StateActionDevices(StateMem* sm, const unsigned load, const bool data_only)
{
	(void)sm, (void)load, (void)data_only;
	return 1;
}

/* No cable between two consoles */
void SS_LinkDriverStateSave(uint8_t* blob) { memset(blob, 0, SS_LINK_STATE_BYTES); }
bool SS_LinkDriverStateLoad(const uint8_t* blob)
{
	(void)blob;
	return true;
}

/* The cartridge's backup memory is saved by SaturnCore, too: nothing to write here */
struct save_job
{
	size_t Size;
	uint8_t Data[1];
};

save_job_t* save_job_new(const char* path, size_t len)
{
	(void)path;
	return (save_job_t*)calloc(1, sizeof(struct save_job) + len);
}

uint8_t* save_job_data(save_job_t* job) { return job->Data; }
void save_job_fill_be16(save_job_t* job, const void* src, size_t len) { (void)job, (void)src, (void)len; }
void save_writer_submit(save_job_t* job, bool* failed)
{
	(void)failed;
	free(job);
}
void save_writer_drain(void) {}
void save_writer_stop(void) {}

/* ---- The console ---- */

static bool isLoaded = false;
static MDFN_Surface* surface = NULL;
static int32_t lineWidths[SURFACE_HEIGHT];
static Deinterlacer deinterlacer;
static bool wasInterlaced = false;
static bool isFieldMissing = true; /* The surface doesn't have the other half of the lines of an interlaced picture */
static int deinterlaceMode = DEINT_WEAVE;

static const struct retro_disk_control_ext_callback* discControl = NULL;

typedef struct Cheat
{
	uint32_t Address;
	uint32_t Value;
	uint8_t Size;
	bool IsCondition;
} Cheat;

#define MAX_CHEATS 1024
static Cheat cheats[MAX_CHEATS];
static int cheatCount = 0;

/* disc.c gives its functions to the "environment" */
static bool RETRO_CALLCONV Environment(unsigned cmd, void* data)
{
	switch(cmd) {
		case RETRO_ENVIRONMENT_GET_DISK_CONTROL_INTERFACE_VERSION: *(unsigned*)data = 1; return true;
		case RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE: discControl = (const struct retro_disk_control_ext_callback*)data; return true;
		default: return false;
	}
}

static bool RETRO_CALLCONV GetStartTime(struct retro_calendar_time* time)
{
	*time = startTime;
	return true;
}

/* Days since 1970-01-01 */
static int64_t GetDays(int year, int month, int day)
{
	int64_t y = month <= 2 ? year - 1 : year;
	int64_t era = y / 400;
	int64_t yearOfEra = y - era * 400;
	int64_t dayOfYear = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
	int64_t dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
	return era * 146097 + dayOfEra - 719468;
}

void SaturnGlue_SetHost(const SaturnGlueHost* host)
{
	saturnGlueHost = *host;
}

static void CopyText(char* out, const uint8_t* in, int length)
{
	int i;
	memcpy(out, in, length);
	out[length] = 0;
	for(i = 0; i < length; i++) {
		if((uint8_t)out[i] < 0x20) {
			out[i] = ' ';
		}
	}
	for(i = length - 1; i >= 0 && out[i] == ' '; i--) {
		out[i] = 0;
	}
}

/* Same order of preference as disc.c */
static int GetRegion(const char* areas)
{
	static const struct
	{
		char Letter;
		int Region;
	} regions[] = {
		{ 'U', SMPC_AREA_NA },
		{ 'J', SMPC_AREA_JP },
		{ 'K', SMPC_AREA_KR },
		{ 'E', SMPC_AREA_EU_PAL },
		{ 'B', SMPC_AREA_CSA_NTSC },
		{ 'T', SMPC_AREA_ASIA_NTSC },
		{ 'A', SMPC_AREA_ASIA_PAL },
		{ 'L', SMPC_AREA_CSA_PAL },
	};

	size_t i;
	for(i = 0; i < sizeof(regions) / sizeof(regions[0]); i++) {
		if(strchr(areas, regions[i].Letter)) {
			return regions[i].Region;
		}
	}
	return SMPC_AREA_NA;
}

bool SaturnGlue_ReadDisc(const char* path, bool* isSaturn, SaturnGlueGameInfo* info)
{
	uint8_t sector[2048];
	CDIF* disc;

	memset(info, 0, sizeof(*info));
	*isSaturn = false;

	CDUtility_Init();
	disc = CDIF_Open(path, false);
	if(!disc) {
		return false;
	}

	if(CDIF_ReadSector(disc, sector, 0, 1) && memcmp(sector, "SEGA SEGASATURN ", 16) == 0) {
		*isSaturn = true;
		CopyText(info->ProductId, sector + 0x20, 10);
		CopyText(info->Areas, sector + 0x40, 16);
		CopyText(info->Title, sector + 0x60, 112);
		info->Region = GetRegion(info->Areas);
		info->IsPal = (info->Region & SMPC_AREA__PAL_MASK) != 0;
	}
	CDIF_Close(disc);
	return true;
}

static void UpdateDeinterlacer(void)
{
	/* "Progressive": both fields of each picture are drawn */
	bool progressive = deinterlaceMode == DEINT_OFF;
	VDP2_SetDeinterlaceMode(progressive ? VDP2_DEINT_PROGRESSIVE : VDP2_DEINT_NORMAL);
	Deinterlacer_SetType(&deinterlacer, deinterlaceMode);
}

static int GetCartridgeType(int type, int gameType)
{
	switch(type) {
		case SATURN_CART_NONE: return CART_NONE;
		case SATURN_CART_BACKUP_RAM: return CART_BACKUP_MEM;
		case SATURN_CART_RAM_1M: return CART_EXTRAM_1M;
		case SATURN_CART_RAM_4M: return CART_EXTRAM_4M;
		default: return gameType;
	}
}

bool SaturnGlue_Load(const SaturnGlueOptions* options, SaturnGlueGameInfo* info)
{
	uint8_t id[16];
	char areas[17] = {};
	char productId[17] = {};
	char title[113] = {};
	unsigned region = SMPC_AREA_NA;
	int cartType = CART_BACKUP_MEM;
	unsigned cacheMode = CPUCACHE_EMUMODE_DATA;
	uint32_t hacks;
	static bool initialized = false;

	SaturnGlue_Unload();

	if(!initialized) {
		initialized = true;
		CDUtility_Init();
		Deinterlacer_Init(&deinterlacer);
	}
	disc_init();

	snprintf(retro_base_directory, sizeof(retro_base_directory), "%s", options->FirmwareFolder);

	setting_region = 0;
	setting_cart = CART__RESERVED;
	setting_smpc_autortc = true;
	setting_smpc_autortc_lang = options->Language;
	setting_initial_scanline = 0;
	setting_last_scanline = 239;
	setting_initial_scanline_pal = 0;
	setting_last_scanline_pal = 287;
	setting_multitap_port1 = options->Multitap[0];
	setting_multitap_port2 = options->Multitap[1];
	setting_midsync = false;
	setting_mpeg_card = false;
	setting_gun_crosshair = SETTING_GUN_CROSSHAIR_OFF; /* The application has its own */
	setting_jit_scu = true;
	setting_jit_scsp = true;
	setting_sh2_jit = options->UseJit;
	setting_sh2_interleave = 0;
	CART_Backup_SetSize(false);

	startTime.sec = GetDays(options->DateTime[0], options->DateTime[1], options->DateTime[2]) * 86400 + options->DateTime[3] * 3600 + options->DateTime[4] * 60 + options->DateTime[5];
	startTime.nsec = 0;
	startTime.utc_offset = 0;
	calendar_rtc_iface.interface_version = 1;
	calendar_rtc_iface.get_start_time = GetStartTime;

	MDFNGameInfo = &EmulatedSS;

	disc_register_environment(Environment);
	if(!disc_load_content(options->DiscPath, id, productId, title, areas, false) || discControl->get_num_images() == 0) {
		disc_cleanup();
		return false;
	}

	DetectRegion(&region);
	DB_Lookup(NULL, productId, title, areas, id, &region, &cartType, &cacheMode);
	hacks = DB_LookupHH(productId, id);

	if(options->Region != 0) {
		region = options->Region;
	}
	cartType = GetCartridgeType(options->Cartridge, cartType);
	if(options->CacheMode == SATURN_CACHE_ACCURATE) {
		cacheMode = CPUCACHE_EMUMODE_FULL;
	} else if(options->CacheMode == SATURN_CACHE_FAST && cacheMode == CPUCACHE_EMUMODE_FULL) {
		cacheMode = CPUCACHE_EMUMODE_DATA;
	}

	if(setting_sh2_jit) {
		SS_SH2JIT_Init();
	}

	/* This also closes the disc when it fails */
	if(!InitCommon(cacheMode, hacks, cartType, region, NULL, NULL, NULL)) {
		MDFNMP_Kill();
		MDFNGameInfo = NULL;
		return false;
	}

	surface = MDFN_Surface_New(SURFACE_WIDTH, SURFACE_HEIGHT, SURFACE_WIDTH);
	wasInterlaced = false;
	isFieldMissing = true;
	Deinterlacer_ClearState(&deinterlacer);
	UpdateDeinterlacer();

	disc_select(0);
	cheatCount = 0;
	isLoaded = true;

	memset(info, 0, sizeof(*info));
	info->Region = region;
	info->IsPal = is_pal;
	CopyText(info->ProductId, (const uint8_t*)productId, 16);
	CopyText(info->Title, (const uint8_t*)title, 112);
	CopyText(info->Areas, (const uint8_t*)areas, 16);
	return true;
}

void SaturnGlue_Unload(void)
{
	if(isLoaded) {
		isLoaded = false;
		SaturnDebug_Clear();
		CloseGame();
		MDFNMP_Kill();
		MDFNGameInfo = NULL;
		MDFN_Surface_Delete(surface);
		surface = NULL;
	}
}

void SaturnGlue_Reset(void)
{
	if(isLoaded) {
		SS_Reset(false);
	}
}

static void ApplyCheats(void)
{
	int i;
	int j;
	for(i = 0; i < cheatCount; i++) {
		const Cheat* cheat = &cheats[i];
		bool isEqual = true;
		for(j = 0; j < cheat->Size; j++) {
			int memory;
			const int32_t offset = SaturnDebug_GetOffset(cheat->Address + j, &memory);
			const uint8_t value = (uint8_t)(cheat->Value >> ((cheat->Size - 1 - j) * 8));
			if(offset < 0) {
				isEqual = false;
			} else if(cheat->IsCondition) {
				isEqual &= SaturnDebug_Read(memory, offset) == value;
			} else {
				SaturnDebug_Write(memory, offset, value);
			}
		}

		if(cheat->IsCondition && !isEqual) {
			i++;
		}
	}
}

/* Uses the lines that were just drawn for those of the other half, too. Without this, the first picture after loading a state, or
 * after a change of resolution, would have lines of another picture. */
static void FillMissingField(const EmulateSpecStruct* spec)
{
	int y;
	for(y = spec->DisplayRect.y; y < spec->DisplayRect.y + spec->DisplayRect.h; y++) {
		if((y & 1) != spec->InterlaceField) {
			const uint32_t* source = spec->surface->pixels + (y ^ 1) * spec->surface->pitchinpix;
			memcpy(spec->surface->pixels + y * spec->surface->pitchinpix, source, SURFACE_WIDTH * sizeof(uint32_t));
			lineWidths[y] = lineWidths[y ^ 1];
		}
	}
}

/* Number of lines of the picture (without the borders), from the VDP2's TVMD register */
static int GetActiveLines(void)
{
	int mode = (VDP2_Read16_DB(0x05F80000) >> 4) & 0x03;
	if(is_pal) {
		return mode == 0 ? 224 : (mode == 1 ? 240 : 256);
	}
	return (mode & 0x01) ? 240 : 224;
}

bool SaturnGlue_RunFrame(SaturnGlueFrame* frame)
{
	EmulateSpecStruct spec;
	int visibleLines = is_pal ? 288 : 240;
	int activeLines;
	int firstLine;

	if(cheatCount > 0) {
		ApplyCheats();
	}

	memset(&spec, 0, sizeof(spec));
	spec.surface = surface;
	spec.LineWidths = lineWidths;
	SaturnDebug_BeginFrame();
	Emulate(&spec);
	if(!SaturnDebug_EndFrame(spec.MasterCycles, &frame->Clocks)) {
		IBufferCount = 0;
		return false;
	}

	if(spec.InterlaceOn) {
		if(!wasInterlaced) {
			Deinterlacer_ClearState(&deinterlacer);
			isFieldMissing = true;
		}
		if(isFieldMissing && deinterlaceMode == DEINT_WEAVE) {
			FillMissingField(&spec);
		}
		isFieldMissing = false;
		Deinterlacer_Process(&deinterlacer, spec.surface, &spec.DisplayRect, spec.LineWidths, spec.InterlaceField);
		wasInterlaced = deinterlaceMode != DEINT_BOB;
	} else {
		wasInterlaced = false;
	}

	activeLines = GetActiveLines();
	firstLine = (visibleLines - activeLines) / 2;
	if(wasInterlaced) {
		activeLines *= 2;
		firstLine *= 2;
	}

	frame->Pixels = surface->pixels + firstLine * surface->pitchinpix;
	frame->Pitch = surface->pitchinpix;
	frame->Lines = activeLines;
	frame->Interlaced = wasInterlaced;
	frame->LineWidths = lineWidths + firstLine;
	frame->Audio = &IBuffer[0][0];
	frame->AudioCount = spec.SoundBufSize;
	return true;
}

void SaturnGlue_SetVideoOptions(int deinterlace, bool blendHorizontally, bool transparentMeshes)
{
	/* Same order as SaturnDeinterlacing */
	static const int modes[] = { DEINT_WEAVE, DEINT_BOB, DEINT_FASTMAD, DEINT_OFF };
	int mode = modes[deinterlace & 0x03];
	if(mode != deinterlaceMode) {
		deinterlaceMode = mode;
		if(isLoaded) {
			UpdateDeinterlacer();
		}
	}

	VDP1_SetMeshImproved(transparentMeshes);
	if(DoHBlend != blendHorizontally) {
		DoHBlend = blendHorizontally;
	}
}

void SaturnGlue_SetInput(int port, const char* type, uint8_t* data)
{
	SS_SetInput(port, type, data);
}

void SaturnGlue_GetGunPosition(int x, int y, int width, int height, int16_t* gunX, int16_t* gunY)
{
	const int activeLines = GetActiveLines();
	const int firstLine = ((is_pal ? 288 : 240) - activeLines) / 2;
	const int border = width % 320 == 0 ? width / 64 : 0;
	*gunX = (int16_t)((2 * (x + border) + 1) * EmulatedSS.mouse_scale_x / (2 * (width + border * 2)));
	*gunY = (int16_t)(firstLine + y * activeLines / height + EmulatedSS.mouse_offs_y);
}

bool SaturnGlue_SetDisc(const char* path)
{
	unsigned index;
	struct retro_game_info disc = {};
	char current[4096];

	if(!path) {
		discControl->set_eject_state(true);
		return true;
	}

	for(index = 0; index < discControl->get_num_images(); index++) {
		if(discControl->get_image_path(index, current, sizeof(current)) && strcmp(current, path) == 0) {
			break;
		}
	}

	if(!discControl->get_eject_state() && discControl->get_image_index() == index) {
		return true;
	}

	if(index == discControl->get_num_images()) {
		disc.path = path;
		if(!discControl->add_image_index()) {
			return false;
		}
		if(!discControl->replace_image_index(index, &disc)) {
			return false;
		}
	}

	/* The drive must be open to change its disc */
	discControl->set_eject_state(true);
	discControl->set_image_index(index);
	discControl->set_eject_state(false);
	return true;
}

uint8_t* SaturnGlue_GetCartBackup(uint32_t* size, const char** extension, bool* swizzled)
{
	void* data = NULL;
	uint64_t length = 0;
	*extension = NULL;
	*size = 0;
	*swizzled = false;
	if(isLoaded) {
		CART_GetNVInfo(extension, &data, swizzled, &length);
		*size = (uint32_t)length;
	}
	return *extension ? (uint8_t*)data : NULL;
}

bool SaturnGlue_WasBackupWritten(void)
{
	bool written = BackupRAM_Dirty;
	BackupRAM_Dirty = false;
	return written;
}

bool SaturnGlue_WasCartBackupWritten(void)
{
	bool written = CartNV_Dirty;
	CartNV_Dirty = false;
	return written;
}

uint32_t SaturnGlue_SaveState(uint8_t** data, SaturnGluePosition* position)
{
	StateMem state;
	*data = NULL;
	if(!SaturnDebug_BeforeSaveState(position)) {
		return 0;
	}

	memset(&state, 0, sizeof(state));
	state.initial_malloc = 0x800000;
	if(!MDFNSS_SaveSM(&state, STATE_VERSION)) {
		free(state.data);
		return 0;
	}
	*data = state.data;
	return state.len;
}

bool SaturnGlue_LoadState(const uint8_t* data, uint32_t size, const SaturnGluePosition* position)
{
	StateMem state;
	bool isValid;
	if(!SaturnDebug_BeforeLoadState()) {
		return false;
	}

	memset(&state, 0, sizeof(state));
	state.data = (uint8_t*)data;
	state.data_frontend = state.data;
	state.len = size;
	isFieldMissing = true;
	Deinterlacer_ClearState(&deinterlacer);
	isValid = MDFNSS_LoadSM(&state, STATE_VERSION) != 0;
	SaturnDebug_AfterLoadState(position);
	return isValid;
}

void SaturnGlue_ClearCheats(void)
{
	cheatCount = 0;
}

void SaturnGlue_AddCheat(uint32_t address, uint32_t value, uint8_t size, bool isCondition)
{
	if(cheatCount < MAX_CHEATS) {
		cheats[cheatCount].Address = address;
		cheats[cheatCount].Value = value;
		cheats[cheatCount].Size = size;
		cheats[cheatCount].IsCondition = isCondition;
		cheatCount++;
	}
}
