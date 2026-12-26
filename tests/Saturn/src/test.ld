/* The BIOS is at 0, the variables are in the second half of the work RAM */
MEMORY
{
	rom (rx) : ORIGIN = 0, LENGTH = 512K
	ram (rwx) : ORIGIN = 0x06080000, LENGTH = 256K
}

SECTIONS
{
	.text : { *(.start) *(.text*) *(.debugcode) *(.rodata*) . = ALIGN(4); } > rom
	__data_rom = LOADADDR(.data);
	.data : { __data_start = .; *(.data*) . = ALIGN(4); __data_end = .; } > ram AT > rom
	.bss : { *(.bss*) *(COMMON) . = ALIGN(4); __bss_end = .; } > ram
	/DISCARD/ : { *(.comment) *(.eh_frame*) }
}
