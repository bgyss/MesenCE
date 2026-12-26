! Start of the test programs: they replace the console's BIOS, so the two SH-2 processors start here.
	.section .start, "ax"
	.long	_start
	.long	0x060FF000
	.long	_start
	.long	0x060FF000
	! Exceptions and interrupts: only the one that the SMPC sends when it changes the clock is used
	.rept	124
	.long	ignore
	.endr
	.global	_start
ignore:
	rte
	nop
_start:
	! interrupts off, cache off
	mov	#0xF0-256,r0
	extu.b	r0,r0
	ldc	r0,sr
	! The second processor starts here too: the first one says so before it turns it on
	mov.l	l_flag,r1
	mov.l	@r1,r0
	mov.l	l_magic,r2
	cmp/eq	r0,r2
	bt	second
	nop

	! .data: from the ROM to the RAM, .bss: zeros
	mov.l	l_data_rom,r1
	mov.l	l_data_start,r2
	mov.l	l_data_end,r3
1:	cmp/hs	r3,r2
	bt	2f
	mov.l	@r1+,r0
	mov.l	r0,@r2
	bra	1b
	add	#4,r2
2:	mov.l	l_bss_end,r3
	mov	#0,r0
3:	cmp/hs	r3,r2
	bt	4f
	mov.l	r0,@r2
	bra	3b
	add	#4,r2
4:	mov.l	l_main,r1
	jsr	@r1
	nop
5:	bra	5b
	nop

second:
	mov.l	l_stack2,r15
	mov.l	l_main2,r1
	jsr	@r1
	nop
6:	bra	6b
	nop

	.align 2
l_flag:		.long	0x26000200
l_magic:	.long	0x5EC0BD
l_data_rom:	.long	__data_rom
l_data_start:	.long	__data_start
l_data_end:	.long	__data_end
l_bss_end:	.long	__bss_end
l_main:		.long	_main
l_main2:	.long	_second_main
l_stack2:	.long	0x060F8000
