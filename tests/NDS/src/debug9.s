@ ARM9 program for the checks of the debugger: calls between functions (ARM and Thumb), interrupts, software interrupts,
@ and a stack in the DTCM. The addresses of the labels are written in the main RAM, at $02300100.
	.arm
	.text
	.global main
main:
	ldr	r0, =0x02300100
	ldr	r1, =Labels
1:	ldr	r2, [r1], #4
	str	r2, [r0], #4
	cmp	r2, #0
	bne	1b

	@ Stack for the software interrupts
	mov	r0, #0x13
	msr	cpsr_c, r0
	ldr	sp, =0x0B003FA0
	mov	r0, #0x1F
	msr	cpsr_c, r0

	@ VBlank interrupt. The BIOS calls the address at the end of the DTCM.
	ldr	r0, =HandleInterrupt
	ldr	r1, =0x0B003FFC
	str	r0, [r1]
	mov	r0, #0x04000000
	mov	r1, #0x0008
	strh	r1, [r0, #4]
	mov	r1, #1
	str	r1, [r0, #0x210]
	str	r1, [r0, #0x208]

	mov	r4, #0
	ldr	r5, =0x0B000200
	ldr	r6, =0x02300000

Loop:
	mov	r0, r4
CallArm:
	bl	ArmFunction
AfterCallArm:
	mov	r0, #5
CallThumb:
	blx	ThumbFunction
AfterCallThumb:
	ldr	r3, =ArmFunction
CallRegister:
	blx	r3
AfterCallRegister:
	ldr	r3, =ArmFunction
	mov	lr, pc
CallOld:
	bx	r3
AfterCallOld:
	mov	r0, #100
	mov	r1, #7
CallSwi:
	swi	0x090000			@ Division
AfterCallSwi:
StoreDtcm:
	str	r4, [r5, #4]
LoadDtcm:
	ldr	r1, [r5, #4]
PushDtcm:
	stmdb	sp!, {r0, r4, lr}
	ldmia	sp!, {r0, r4, lr}
StoreRam:
	str	r4, [r6]
LoadRam:
	ldrh	r1, [r6, #2]
	add	r4, r4, #1

	ldr	r0, [r6, #8]
	cmp	r0, #0
	bne	RepeatCalls

	@ The next loop starts after the next interrupt
	mov	r0, #0
	mcr	p15, 0, r0, c7, c0, 4
	b	Loop

RepeatCalls:
	@ Only when the checks ask for it (with the value of timer 0's registers): many calls, while the timer interrupts them
	mov	r7, #0x04000000
	str	r0, [r7, #0x100]
	mov	r0, #0x09
	str	r0, [r7, #0x210]
	mov	r8, #0xC00
CallRepeated:
	blx	ThumbFunction
AfterCallRepeated:
	subs	r8, r8, #1
	bne	CallRepeated
	mov	r0, #0x01
	str	r0, [r7, #0x210]
	mov	r0, #0
	str	r0, [r7, #0x100]
	b	Loop

ArmFunction:
	stmdb	sp!, {r4, lr}
	mov	r4, r0
CallArmSub:
	bl	ArmSubFunction
AfterCallArmSub:
	add	r0, r0, r4
	ldmia	sp!, {r4, pc}

ArmSubFunction:
	mov	r0, #10
	bx	lr

HandleInterrupt:
	mov	r0, #0x04000000
	ldr	r1, [r0, #0x214]
	str	r1, [r0, #0x214]
	ldr	r0, =0x02300004
	tst	r1, #0x01
	addeq	r0, r0, #8
	ldr	r1, [r0]
	add	r1, r1, #1
	str	r1, [r0]
	bx	lr
	.pool

Labels:
	.word	Loop, CallArm, AfterCallArm, CallThumb, AfterCallThumb, CallRegister, AfterCallRegister, CallOld, AfterCallOld
	.word	CallSwi, AfterCallSwi, StoreDtcm, LoadDtcm, PushDtcm, StoreRam, LoadRam
	.word	ArmFunction, CallArmSub, AfterCallArmSub, ArmSubFunction, HandleInterrupt
	.word	ThumbFunction, CallThumbSub, AfterCallThumbSub, ThumbSubFunction, CallRepeated, AfterCallRepeated, 0

	.thumb
	.thumb_func
ThumbFunction:
	push	{r4, lr}
	mov	r4, r0
	ldr	r3, [sp]			@ Slower than the instructions around it: some interrupts will be taken inside "bl"
CallThumbSub:
	bl	ThumbSubFunction
AfterCallThumbSub:
	add	r0, r0, r4
	pop	{r4, pc}

	.thumb_func
ThumbSubFunction:
	mov	r0, #20
	bx	lr
