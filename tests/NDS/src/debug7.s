@ ARM7 program for the checks of the debugger: calls between functions (ARM and Thumb), interrupts and software interrupts.
@ The addresses of the labels are written in the main RAM, at $02310100.
	.arm
	.text
	.global main
main:
	ldr	r0, =0x02310100
	ldr	r1, =Labels
1:	ldr	r2, [r1], #4
	str	r2, [r0], #4
	cmp	r2, #0
	bne	1b

	@ VBlank interrupt. The BIOS calls the address at $0380FFFC.
	ldr	r0, =HandleInterrupt
	ldr	r1, =0x0380FFFC
	str	r0, [r1]
	mov	r0, #0x04000000
	mov	r1, #0x0008
	strh	r1, [r0, #4]
	mov	r1, #1
	str	r1, [r0, #0x210]
	str	r1, [r0, #0x208]
	ldr	r0, =ThumbLoop + 1
	bx	r0

HandleInterrupt:
	mov	r0, #0x04000000
	mov	r1, #1
	str	r1, [r0, #0x214]
	ldr	r0, =0x02310004
	ldr	r1, [r0]
	add	r1, r1, #1
	str	r1, [r0]
	bx	lr

ArmFunction:
	stmdb	sp!, {r4, lr}
	mov	r4, r0
	mov	r0, #10
	add	r0, r0, r4
	ldmia	sp!, {r4, lr}
	bx	lr
	.pool

Labels:
	.word	ThumbLoop, CallThumb, AfterCallThumb, CallArm, AfterCallArm, CallSwi, AfterCallSwi, StoreRam
	.word	ThumbFunction, ArmFunction, HandleInterrupt, 0

	.thumb
	.thumb_func
ThumbLoop:
	mov	r4, #0
	ldr	r5, =0x02310000
	ldr	r6, =ArmFunction
1:	mov	r0, r4
CallThumb:
	bl	ThumbFunction
AfterCallThumb:
	bl	CallR6
CallArm = AfterCallThumb
AfterCallArm:
	mov	r0, #100
	mov	r1, #7
CallSwi:
	swi	9				@ Division
AfterCallSwi:
StoreRam:
	str	r4, [r5]
	add	r4, #1
	swi	6				@ Wait for an interrupt
	b	1b

	@ How a Thumb program calls an ARM function on an ARMv4 processor
CallR6:
	bx	r6
	.pool

	.thumb_func
ThumbFunction:
	push	{r4, lr}
	mov	r4, r0
	add	r0, r0, r4
	pop	{r4}
	pop	{r3}
	bx	r3
