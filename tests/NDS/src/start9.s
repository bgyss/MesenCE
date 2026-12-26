@ ARM9: turns on both TCMs (ITCM at $00000000, DTCM at $0B000000), and sets up the stacks and the variables
	.arm
	.section .init,"ax"
	.global _start
_start:
	mov	r0, #0x04000000
	str	r0, [r0, #0x208]
	ldr	r0, =0x0B00000A
	mcr	p15, 0, r0, c9, c1, 0
	mov	r0, #0x20
	mcr	p15, 0, r0, c9, c1, 1
	mrc	p15, 0, r0, c1, c0, 0
	orr	r0, r0, #0x50000
	mcr	p15, 0, r0, c1, c0, 0
	mov	r0, #0x12
	msr	cpsr_c, r0
	ldr	sp, =0x0B003F00
	mov	r0, #0x1F
	msr	cpsr_c, r0
	ldr	sp, =0x0B003800
	ldr	r0, =__bss_start
	ldr	r1, =__bss_end
	mov	r2, #0
1:	cmp	r0, r1
	strlt	r2, [r0], #4
	blt	1b
	bl	main
2:	b	2b
	.pool
