/* Test programs for the Saturn's core. They are used instead of the console's BIOS: ../build.py makes one file for each value of TEST. */
#include "saturn.h"

static u32 random_state = 0x12345678;

static u32 next_random(void)
{
	random_state ^= random_state << 13;
	random_state ^= random_state >> 17;
	random_state ^= random_state << 5;
	return random_state;
}

void second_main(void);

/* Addresses of the labels of debug.s, read by saturn-check */
#define DEBUG_LABEL(i) RESULT(32 + (i))

/* ---- Pictures ---- */

/* NBG0: bitmap of 512x256 pixels with 256 colors, NBG1: characters with 16 colors, a color for the back, sprites of the VDP1 */
static void init_video(u16 mode)
{
	u32 i;
	u32 x;
	u32 y;

	VDP2(0x00) = 0;
	for(i = 0x02; i < 0x120; i += 2) {
		VDP2(i) = 0;
	}

	VDP2(0x0E) = 0x1300; /* 2048 colors, both memories in 2 banks */

	/* Colors 0 to 255: bitmap, 256 to 271: characters */
	for(i = 0; i < 2048; i++) {
		REG16(COLOR_RAM + i * 2) = (u16)(((i >> 3) & 0x1F) | ((i & 0x1F) << 5) | (((i >> 5) & 0x1F) << 10));
	}

	for(y = 0; y < 256; y++) {
		for(x = 0; x < 512; x += 2) {
			u16 color = (u16)((x ^ y) & 0xFF);
			REG16(VDP2_RAM + y * 512 + x) = (u16)((color << 8) | ((color + 1) & 0xFF));
		}
	}

	/* NBG1: 8x8 characters at $40000, names (2 words) at $60000. Character 0 is empty. */
	fill16(VDP2_RAM + 0x40000, 0, 16);
	for(i = 16; i < 16 * 64; i++) {
		REG16(VDP2_RAM + 0x40000 + i * 2) = (u16)(((i >> 1) & 7) == ((i >> 4) & 7) ? 0x1234 * (i & 7) : 0);
	}
	for(i = 0; i < 64 * 64; i++) {
		REG32(VDP2_RAM + 0x60000 + i * 4) = 0x00100000 | (0x2000 + (i % 7 == 0 ? (i & 63) : 0));
	}

	/* Accesses: NBG0's bitmap in A0/A1, NBG1's names in B1 and characters in B0 */
	VDP2(0x10) = 0x44FF;
	VDP2(0x12) = 0xFFFF;
	VDP2(0x14) = 0x44FF;
	VDP2(0x16) = 0xFFFF;
	VDP2(0x18) = 0x55FF;
	VDP2(0x1A) = 0xFFFF;
	VDP2(0x1C) = 0x1FFF;
	VDP2(0x1E) = 0xFFFF;

	VDP2(0x28) = 0x0012; /* NBG0: 512x256 bitmap, 256 colors. NBG1: 16 colors, 1x1 */
	VDP2(0x32) = 0x0000; /* 2 words for each name */
	VDP2(0x3A) = 0x0000; /* planes of 1 page */
	VDP2(0x44) = 0x1818; /* NBG1's planes: page at $60000 */
	VDP2(0x46) = 0x1818;
	VDP2(0x78) = 1;
	VDP2(0x7C) = 1;
	VDP2(0x88) = 1;
	VDP2(0x8C) = 1;

	/* Back: one color, at the end of the VRAM */
	REG16(VDP2_RAM + 0x7FFFE) = 0x7C1F;
	VDP2(0xAC) = 0x0003;
	VDP2(0xAE) = 0xFFFF;

	VDP2(0xE0) = 0x0020; /* Sprites: RGB and palette, type 0 */
	VDP2(0xF0) = 0x0606;
	VDP2(0xF2) = 0x0606;
	VDP2(0xF4) = 0x0606;
	VDP2(0xF6) = 0x0606;
	VDP2(0xF8) = 0x0302; /* NBG1 over NBG0 */
	VDP2(0x20) = 0x0003;
	VDP2(0x00) = 0x8000 | mode;
}

static void write_command(int index, const u16* command)
{
	int i;
	for(i = 0; i < 16; i++) {
		REG16(VDP1_RAM + index * 32 + i * 2) = command[i];
	}
}

/* Sprites, polygons and lines that depend on the frame's number */
static void draw_sprites(u32 frame, int width, int height)
{
	const s16 x = (s16)(frame * 3 % 200);
	const s16 y = (s16)(frame * 2 % 150);
	u16 commands[8][16] = {
		{ 0x0009, 0, 0, 0, 0, 0, 0, 0, 0, 0, (u16)(width - 1), (u16)(height - 1), 0, 0, 0, 0 }, /* system clipping */
		{ 0x000A, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, /* local coordinates */
		{ 0x0000, 0, 0x00A8, 0, 0x10000 / 8, 0x0410, (u16)x, (u16)y, 0, 0, 0, 0, 0, 0, 0, 0 }, /* sprite, RGB */
		{ 0x0001, 0, 0x00A8, 0, 0x10000 / 8, 0x0410, 200, 20, 0, 0, (u16)(200 + x / 4), 100, 0, 0, 0, 0 }, /* scaled sprite */
		{ 0x0002, 0, 0x00A8, 0, 0x10000 / 8, 0x0410, 40, 120, 90, (u16)(110 + y / 8), 100, 170, 30, 180, 0, 0 }, /* distorted sprite */
		{ 0x0004, 0, 0x00C4, 0xC210, 0, 0, 150, 120, 250, 130, 240, 200, 140, 190, 0x11000 / 8, 0 }, /* polygon, Gouraud */
		{ 0x0004, 0, 0x01C0, 0x83E0, 0, 0, 10, 60, 110, 60, 110, 100, 10, 100, 0, 0 }, /* polygon, mesh */
		{ 0x8000, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }
	};
	int i;
	for(i = 0; i < 8; i++) {
		write_command(i, commands[i]);
	}
}

static void init_sprites(int width, int height)
{
	u32 i;
	VDP1(0x00) = 0;
	VDP1(0x02) = 0;
	VDP1(0x04) = 2; /* draw after each change of frame buffer */
	VDP1(0x06) = 0;
	VDP1(0x08) = 0;
	VDP1(0x0A) = (u16)(((width / 8) << 9) | (height - 1));

	/* 32x16 texture, colors for Gouraud */
	for(i = 0; i < 32 * 16; i++) {
		REG16(VDP1_RAM + 0x10000 + i * 2) = RGB(i & 31, (i >> 5) * 2, 31 - (i & 31));
	}
	REG16(VDP1_RAM + 0x11000) = RGB(31, 0, 0);
	REG16(VDP1_RAM + 0x11002) = RGB(0, 31, 0);
	REG16(VDP1_RAM + 0x11004) = RGB(0, 0, 31);
	REG16(VDP1_RAM + 0x11006) = RGB(31, 31, 31);
	draw_sprites(0, width, height);
}

static void test_video(u16 mode, int width, int height)
{
	u32 frame;
	if(width == 352) {
		/* Other speed for the processors and the pixels */
		smpc_command(0x0E);
	}
	init_sprites(width, height);
	init_video(mode);
	for(frame = 0;; frame++) {
		wait_vblank();
		VDP2(0x70) = (u16)frame; /* NBG0 scroll */
		VDP2(0x74) = (u16)(frame / 2);
		VDP2(0x80) = (u16)(0 - frame);
		draw_sprites(frame, width, height);
		RESULT(0) = frame;
	}
}

/* ---- Buttons, mouse, light gun ---- */

static void test_input(void)
{
	u32 i;
	u32 frame;
	init_video(0);
	VDP2(0x20) = 0;
	REG16(VDP2_RAM + 0x7FFFE) = 0x7FFF; /* white: for the light gun */
	VDP2(0x02) = 0x0200; /* the counters can be read after a signal from outside (light gun) */
	for(frame = 0;; frame++) {
		/* Reading the status clears the light gun's bit */
		u16 all_status = 0;
		u16 status;
		do {
			status = VDP2(0x04);
			all_status |= status;
		} while(status & 0x08);
		do {
			status = VDP2(0x04);
			all_status |= status;
		} while(!(status & 0x08));
		RESULT(17) = all_status;
		RESULT(18) = VDP2(0x08);
		RESULT(19) = VDP2(0x0A);
		SMPC_EXLE = 0x00; /* the next lines make signals, too */

		/* Read the pins of the ports: the light gun's buttons can only be read this way */
		SMPC_DDR(0) = 0;
		SMPC_DDR(1) = 0;
		SMPC_IOSEL = 0x03;
		RESULT(20) = SMPC_PDR(0);
		RESULT(21) = SMPC_PDR(1);
		SMPC_IOSEL = 0x00;

		while(SMPC_SF & 1) {
		}
		SMPC_SF = 1;
		SMPC_IREG(0) = 0;
		SMPC_IREG(1) = 0x0A; /* controllers, now (and not just before the next vertical blank) */
		SMPC_IREG(2) = 0xF0;
		SMPC_COMREG = 0x10; /* INTBACK */
		while(SMPC_SF & 1) {
		}
		for(i = 0; i < 16; i++) {
			RESULT(1 + i) = SMPC_OREG(i);
		}
		SMPC_EXLE = 0x03; /* both ports can send the light gun's signal */
		RESULT(0) = frame;
	}
}

/* ---- Saved data: writes a text and a number that grows each time the program starts ---- */

static void test_backup(void)
{
	static const char text[] = "SAVED BY A TEST";
	u32 i;
	u32 starts = REG8(BACKUP_RAM + 0x2001);
	u32 cart_starts = REG8(CART_CS1 + 0x2001);
	RESULT(1) = starts;
	RESULT(2) = cart_starts;
	REG8(BACKUP_RAM + 0x2001) = (u8)(starts + 1);
	REG8(CART_CS1 + 0x2001) = (u8)(cart_starts + 1);
	for(i = 0; i < sizeof(text); i++) {
		REG8(BACKUP_RAM + 0x2021 + i * 2) = (u8)text[i];
		REG8(CART_CS1 + 0x2021 + i * 2) = (u8)text[i];
	}
	/* The console has only 8 bits for each word, the cartridge says which one it is */
	RESULT(3) = REG16(BACKUP_RAM + 0x2020);
	RESULT(4) = REG16(0x24FFFFFE);
	RESULT(0) = 1;
	for(;;) {
	}
}

/* ---- CD drive ---- */

#define HIRQ REG16(0x25890008)
#define CR1 REG16(0x25890018)
#define CR2 REG16(0x2589001C)
#define CR3 REG16(0x25890020)
#define CR4 REG16(0x25890024)

static u16 cd_result[4];

static void cd_command(u16 cr1, u16 cr2, u16 cr3, u16 cr4)
{
	u32 timeout = 2000000;
	HIRQ = (u16)~0x0001;
	CR1 = cr1;
	CR2 = cr2;
	CR3 = cr3;
	CR4 = cr4;
	while(!(HIRQ & 0x0001) && --timeout) {
	}
	cd_result[0] = CR1;
	cd_result[1] = CR2;
	cd_result[2] = CR3;
	cd_result[3] = CR4;
}

/* Reads 8 sectors, then plays the music */
static void read_disc(void)
{
	u32 i;
	u32 sum = 0;
	u32 sector;
	cd_command(0x0400, 0, 0, 0x040F); /* initialize the drive */
	cd_command(0x4800, 0, 0, 0xFC00); /* reset the selectors */
	cd_command(0xE000, 0, 0, 0); /* check the disc */
	for(i = 0; i < 600; i++) {
		wait_vblank();
		cd_command(0x0000, 0, 0, 0);
		if((cd_result[0] >> 8) == 0x01 || (cd_result[0] >> 8) == 0x02) {
			break;
		}
	}
	RESULT(1) = i;
	cd_command(0xE100, 0, 0, 0);
	RESULT(2) = (cd_result[0] << 16) | cd_result[1];
	RESULT(3) = (cd_result[2] << 16) | cd_result[3];

	cd_command(0x6000, 0, 0, 0); /* sectors of 2048 bytes */
	cd_command(0x3000, 0, 0x0000, 0); /* the drive's data goes to selector 0 */
	/* 8 sectors, from sector 16 (the disc starts with 150 sectors of silence) */
	cd_command(0x1080, 150 + 16, 0x0080, 8);
	for(sector = 0; sector < 8; sector++) {
		for(i = 0; i < 600; i++) {
			cd_command(0x5100, 0, 0x0000, 0);
			if(cd_result[3] > 0) {
				break;
			}
			wait_vblank();
		}
		if(cd_result[3] == 0) {
			break;
		}
		HIRQ = (u16)~0x0002;
		cd_command(0x6300, 0, 0x0000, 1); /* take a sector and delete it */
		for(i = 0; i < 100000 && !(HIRQ & 0x0002); i++) {
		}
		for(i = 0; i < 1024; i++) {
			u16 value = REG16(0x25898000);
			if(i == 0) {
				RESULT(8 + sector) = value;
			}
			REG16(0x26020000 + sector * 2048 + i * 2) = value;
			sum += value * (i + 1);
		}
		cd_command(0x0600, 0, 0, 0);
	}
	RESULT(4) = sector;
	RESULT(5) = sum;

	/* Track 2: music */
	cd_command(0x1000, 0x0201, 0x0000, 0x0299);
}

static void test_cd(void)
{
	u32 frame;
	u32 i;
	u32 reads = 0;
	int is_open = 0;
	init_video(0);

	/* Sound of the CD: slots 16 and 17 give the input of the drive to the output */
	REG16(SCSP + 0x400) = 0x020F;
	REG16(SCSP + 16 * 32 + 0x16) = 0x00FF; /* left */
	REG16(SCSP + 17 * 32 + 0x16) = 0x00EF; /* right */

	for(i = 0; i < 60; i++) {
		wait_vblank();
	}
	read_disc();
	RESULT(20) = ++reads;

	for(frame = 0;; frame++) {
		u8 status;
		wait_vblank();
		cd_command(0x0000, 0, 0, 0);
		RESULT(6) = (cd_result[0] << 16) | cd_result[1];
		RESULT(7) = (cd_result[2] << 16) | cd_result[3];
		RESULT(0) = frame + 1;

		/* Another disc: read it when the drive is ready (paused or stopped) */
		status = (cd_result[0] >> 8) & 0x0F;
		if(status == 6) {
			is_open = 1;
		} else if(is_open && (status == 1 || status == 2)) {
			is_open = 0;
			read_disc();
			RESULT(20) = ++reads;
		}
	}
}

/* ---- Sound: slots written by the SH-2, and a program for the 68000 that changes their frequency ---- */

static const u16 sound_program[] = {
	0x0000, 0x8000, /* SP */
	0x0000, 0x0400, /* PC */
};

static const u16 sound_code[] = {
	0x46FC, 0x2700, /* move #$2700, sr */
	0x41F9, 0x0010, 0x0000, /* lea $100000, a0 */
	0x43F8, 0x1000, /* lea $1000.w, a1 */
	0x7000, /* moveq #0, d0 */
	/* loop: */
	0x5280, /* addq.l #1, d0 */
	0x2280, /* move.l d0, (a1) */
	0x3200, /* move.w d0, d1 */
	0xE849, /* lsr.w #4, d1 */
	0x0241, 0x03FF, /* andi.w #$3ff, d1 */
	0x3141, 0x0010, /* move.w d1, $10(a0): frequency of slot 0 */
	0x60EE /* bra loop */
};

static void test_sound(void)
{
	u32 i;
	u32 frame;
	smpc_command(0x07); /* 68000 off */
	REG16(SCSP + 0x400) = 0x0208;
	for(i = 0; i < 0x40000; i++) {
		REG16(SOUND_RAM + i * 2) = 0;
	}
	for(i = 0; i < sizeof(sound_program) / 2; i++) {
		REG16(SOUND_RAM + i * 2) = sound_program[i];
	}
	for(i = 0; i < sizeof(sound_code) / 2; i++) {
		REG16(SOUND_RAM + 0x400 + i * 2) = sound_code[i];
	}
	/* 16-bit triangle and 8-bit square waves of 64 samples */
	for(i = 0; i < 64; i++) {
		REG16(SOUND_RAM + 0x10000 + i * 2) = (u16)((i < 32 ? i : 63 - i) * 0x700 - 0x7000);
	}
	for(i = 0; i < 32; i++) {
		REG16(SOUND_RAM + 0x11000 + i * 2) = i < 16 ? 0x4040 : 0xC0C0;
	}
	for(i = 0; i < 2; i++) {
		u32 slot = SCSP + i * 32;
		REG16(slot + 0x02) = (u16)(i ? 0x1000 : 0x0000);
		REG16(slot + 0x04) = 0;
		REG16(slot + 0x06) = 63;
		REG16(slot + 0x08) = 0x001F;
		REG16(slot + 0x0A) = 0x001F;
		REG16(slot + 0x0C) = 0;
		REG16(slot + 0x0E) = 0;
		REG16(slot + 0x10) = (u16)(i ? 0x0880 : 0x0000);
		REG16(slot + 0x12) = 0;
		REG16(slot + 0x14) = 0;
		REG16(slot + 0x16) = (u16)(i ? 0xAF00 : 0xA000 | 0x1F00);
		REG16(slot + 0x00) = (u16)(0x0820 | (i ? 0x10 : 0) | 1);
	}
	REG16(SCSP) = 0x1821; /* start the slots */
	smpc_command(0x06); /* 68000 on */
	for(frame = 0;; frame++) {
		wait_vblank();
		RESULT(1) = REG32(SOUND_RAM + 0x1000);
		RESULT(0) = frame;
	}
}

/* ---- Both processors, the cache, multiplications, the timer: each one makes a checksum ---- */

static u32 compute(u32 count, volatile u32* buffer)
{
	u32 i;
	u32 sum = 1;
	for(i = 0; i < count; i++) {
		buffer[i & 63] += sum;
		sum = sum * 1664525 + buffer[(i * 7) & 63] + (sum >> 13);
		sum ^= (u32)(((s32)(sum | 1) >> 3) / (s32)((i & 15) + 1));
	}
	return sum;
}

/* The second processor writes to its own places in the work RAM, with and without the cache (see test_writes) */
static void write_with_second_processor(void)
{
	static const u32 targets[2] = { 0x06044000, 0x20245000 };
	u32 round;
	u32 i;
	u32 j;
	u32 value = 0x87654321;
	for(round = 0;; round++) {
		for(i = 0; i < 2; i++) {
			for(j = 0; j < 32; j++) {
				value ^= value << 13;
				value ^= value >> 17;
				value ^= value << 5;
				if(j < 8) {
					((volatile u32*)targets[i])[j] = value;
				}
				if(j >= 16) {
					((volatile u16*)targets[i])[j] = (u16)(value >> 8);
				}
				((volatile u8*)targets[i])[64 + j] = (u8)(value >> 16);
			}
			RESULT(24 + i) = *(volatile u32*)targets[i];
		}
	}
}

void second_main(void)
{
	volatile u32* buffer = (volatile u32*)(WORK_RAM_LOW + 0x1000);
	u32 i;
	REG8(0xFFFFFE92) = 0x10;
	REG8(0xFFFFFE92) = 0x01; /* cache on */
	if(TEST == 9) {
		write_with_second_processor();
	}
	if(TEST == 11) {
		((void (*)(void))DEBUG_LABEL(19))();
	}
	for(i = 0;; i++) {
		RESULT(5) = compute(500, buffer);
		RESULT(4) = i + 1;
	}
}

static void start_second_processor(void)
{
	smpc_command(0x03);
	REG32(0x26000200) = 0x5EC0BD;
	smpc_command(0x02);
}

static void test_processors(void)
{
	volatile u32* buffer = (volatile u32*)(WORK_RAM_HIGH + 0x30000);
	u32 frame;
	REG8(0xFFFFFE92) = 0x10;
	REG8(0xFFFFFE92) = 0x01; /* cache on */
	start_second_processor();
	for(frame = 0;; frame++) {
		RESULT(1) = compute(400, buffer);
		wait_vblank();
		RESULT(0) = frame;
	}
}

/* ---- Writes to all the memories, in all the ways that exist: used to check the frozen memory ----
 * The same addresses are always written, with other values each time. */

#define TARGET_COUNT 8

static void scu_dma(u32 from, u32 to, u32 size, u32 add)
{
	REG32(SCU + 0x00) = from;
	REG32(SCU + 0x04) = to;
	REG32(SCU + 0x08) = size;
	REG32(SCU + 0x0C) = add;
	REG32(SCU + 0x14) = 7; /* started by a register */
	REG32(SCU + 0x10) = 0x101;
	while(REG32(SCU + 0x7C) & 0x10) {
	}
}

static void cpu_dma(u32 from, u32 to, u32 count)
{
	REG32(0xFFFFFF8C) = 0;
	(void)REG32(0xFFFFFF8C);
	REG32(0xFFFFFF80) = from;
	REG32(0xFFFFFF84) = to;
	REG32(0xFFFFFF88) = count;
	REG32(0xFFFFFFB0) = 1;
	REG32(0xFFFFFF8C) = 0x5A11; /* both addresses grow, 32 bits, started now, burst */
	while(!(REG32(0xFFFFFF8C) & 2)) {
	}
}

static void test_writes(void)
{
	static const u32 targets[TARGET_COUNT] = {
		0x06040000, 0x26041000, 0x00240000, 0x20241000, VDP1_RAM + 0x20000, VDP2_RAM + 0x20000, COLOR_RAM + 0x400, SOUND_RAM + 0x20000
	};
	u32 round;
	u32 i;
	u32 j;
	init_video(0);
	smpc_command(0x07);
	REG8(0xFFFFFE92) = 0x10;
	REG8(0xFFFFFE92) = 0x01; /* cache on */
	start_second_processor();
	for(round = 1;; round++) {
		for(i = 0; i < TARGET_COUNT; i++) {
			volatile u32* target = (volatile u32*)targets[i];
			volatile u8* bytes = (volatile u8*)targets[i];
			volatile u16* words = (volatile u16*)targets[i];
			/* $00-$1F: 32 bits, $20-$3F: 16 bits, $40-$5F: 8 bits (not possible for the color RAM), $60-$7F: SCU DMA, $80-$9F: SH-2 DMA */
			for(j = 0; j < 8; j++) {
				target[j] = next_random();
			}
			for(j = 16; j < 32; j++) {
				words[j] = (u16)next_random();
			}
			for(j = 64; j < 96; j++) {
				if(i != 6) {
					bytes[j] = (u8)next_random();
				}
			}
			for(j = 0; j < 8; j++) {
				REG32(0x26050000 + j * 4) = next_random();
				REG32(0x26058000 + j * 4) = next_random();
			}
			if(i >= 4) {
				/* The SCU copies from the work RAM to the other chips */
				scu_dma(0x06050000, (targets[i] & 0x07FFFFFF) + 0x60, 32, 0x101);
			}
			cpu_dma(0x26058000, (targets[i] | UNCACHED) + 0x80, 8);
			/* What the processor reads (in the cache, for the first and the third ones) */
			RESULT(16 + i) = target[0];
			RESULT(32 + i) = target[1];
		}
		/* From the VDP2 to the work RAM */
		scu_dma((VDP2_RAM & 0x07FFFFFF) + 0x20000, 0x06042000, 64, 0x102);
		for(j = 0; j < 32; j++) {
			REG8(BACKUP_RAM + 0x4001 + j * 2) = (u8)next_random();
		}
		RESULT(0) = round;
	}
}

/* ---- Nothing ---- the memory viewer and the cheats write, the program copies what it sees ---- */

static void test_memory(void)
{
	volatile u32* cached = (volatile u32*)0x06040000;
	u32 frame;
	init_sprites(320, 224);
	init_video(0);
	REG8(0xFFFFFE92) = 0x10;
	REG8(0xFFFFFE92) = 0x01; /* cache on */
	cached[0] = 0x11223344;
	cached[1] = 0x55667788;
	for(frame = 0;; frame++) {
		RESULT(1) = cached[0];
		RESULT(2) = cached[1];
		RESULT(3) = REG32(VDP2_RAM + 0x10000);
		RESULT(4) = REG16(COLOR_RAM + 2);
		RESULT(0) = frame;
		wait_vblank();
	}
}

/* ---- For the debugger: the 3 processors run small functions all the time, with interrupts (see debug.s) ---- */

#if TEST == 11
extern const u16 debug_code[];
extern const u16 debug_code_end[];
extern const u32 debug_labels[];
extern void debug_addresses(void);

/* Called by debug.s in each of its loops */
void debug_update(void)
{
	static u32 old_period;
	u32 period = REG32(0x26030018);
	REG32(0x26031000) = REG32(0x26030000);
	scu_dma(0x06031000, (VDP2_RAM & 0x07FFFFFF) + 0x10000, 16, 0x101);
	cpu_dma(0x26031000, 0x26032000, 4);
	if(period != old_period) {
		/* The timer's interrupt */
		old_period = period;
		REG8(0xFFFFFE10) = 0x01;
		REG8(0xFFFFFE14) = (u8)(period >> 8);
		REG8(0xFFFFFE15) = (u8)period;
		REG8(0xFFFFFE12) = 0;
		REG8(0xFFFFFE13) = 0;
		(void)REG8(0xFFFFFE11);
		REG8(0xFFFFFE11) = 0x01;
		REG8(0xFFFFFE10) = period ? 0x09 : 0x01;
	}
}

static const u16 debug_sound_code[] = {
	0x46FC, 0x2000, /* move #$2000, sr */
	/* $404: */
	0x5278, 0x1000, /* addq.w #1, $1000.w */
	0x6106, /* $408: bsr $410 */
	0x31C0, 0x1002, /* $40A: move.w d0, $1002.w */
	0x60F4, /* bra $404 */
	/* $410: */
	0x3038, 0x1000, /* move.w $1000.w, d0 */
	0x5C40, /* addq.w #6, d0 */
	0x4E75, /* rts */
};

/* $480: interrupt of the timer A */
static const u16 debug_sound_interrupt[] = {
	0x33FC, 0x0000, 0x0010, 0x0418, /* move.w #0, $100418 */
	0x33FC, 0x0040, 0x0010, 0x0422, /* move.w #$40, $100422 */
	0x4E73 /* rte */
};

static void test_debug(void)
{
	u32 i;
	init_video(0);
	debug_addresses();
	for(i = 0; i < (u32)(debug_code_end - debug_code); i++) {
		REG16(0x26020000 + i * 2) = debug_code[i];
	}
	for(i = 0; debug_labels[i]; i++) {
		DEBUG_LABEL(i) = debug_labels[i];
	}
	for(i = 0; i < 0x400; i += 4) {
		REG32(0x26030000 + i) = 0;
	}
	REG32(0x26030010) = 4;

	smpc_command(0x07); /* 68000 off */
	REG16(SCSP + 0x400) = 0x0208;
	for(i = 0; i < 0x2000; i += 2) {
		REG16(SOUND_RAM + i) = 0;
	}
	REG32(SOUND_RAM + 0) = 0x8000;
	REG32(SOUND_RAM + 4) = 0x400;
	REG32(SOUND_RAM + 0x68) = 0x480;
	for(i = 0; i < sizeof(debug_sound_code) / 2; i++) {
		REG16(SOUND_RAM + 0x400 + i * 2) = debug_sound_code[i];
	}
	for(i = 0; i < sizeof(debug_sound_interrupt) / 2; i++) {
		REG16(SOUND_RAM + 0x480 + i * 2) = debug_sound_interrupt[i];
	}
	REG16(SCSP + 0x418) = 0;
	REG16(SCSP + 0x422) = 0x7FF;
	REG16(SCSP + 0x424) = 0;
	REG16(SCSP + 0x426) = 0x40; /* level 2 */
	REG16(SCSP + 0x428) = 0;
	REG16(SCSP + 0x41E) = 0x40;
	smpc_command(0x06); /* 68000 on */

	REG8(0xFFFFFE92) = 0x10;
	REG8(0xFFFFFE92) = 0x01; /* cache on */
	start_second_processor();

	/* Interrupts of the main processor. ICR: the SCU gives their numbers. */
	REG16(0xFFFFFEE0) = 0x0001;
	for(i = 0; i < 128; i++) {
		REG32(0x26028000 + i * 4) = DEBUG_LABEL(16);
	}
	REG32(0x26028000 + 0x40 * 4) = DEBUG_LABEL(17);
	REG32(0x26028000 + 0x61 * 4) = DEBUG_LABEL(18);
	REG16(0xFFFFFE66) = 0x6061; /* VCRC */
	REG16(0xFFFFFE60) = 0x0E00; /* IPRB */
	REG32(SCU + 0xA4) = 0;
	REG32(SCU + 0xA0) = 0x0000BFFE;
	__asm__ volatile("ldc %0,vbr" : : "r"(0x06028000));
	__asm__ volatile("ldc %0,sr" : : "r"(0));
	((void (*)(void))DEBUG_LABEL(0))();
}
#endif

void main(void)
{
	/* No interrupts: all the programs look at the registers */
	REG32(SCU + 0xA0) = 0x0000BFFF;
	VDP2(0x00) = 0x8000; /* the picture must be on to know where the beam is */
	RESULT(0) = 0;
	switch(TEST) {
		case 0: test_video(0x0000, 320, 224); break;
		case 1: test_video(0x0011, 352, 240); break;
		case 2: test_video(0x00C3, 352, 224); break; /* 704x448, interlaced */
		case 3: test_video(0x0002, 320, 224); break; /* 640x224 */
		case 4: test_input(); break;
		case 5: test_backup(); break;
		case 6: test_cd(); break;
		case 7: test_sound(); break;
		case 8: test_processors(); break;
		case 9: test_writes(); break;
#if TEST == 11
		case 11: test_debug(); break;
#endif
		default: test_memory(); break;
	}
}
