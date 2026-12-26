! The program that the debugger's tests use (debug.bin, see tools/saturn-check/debugger.h).
! main.c copies it to the work RAM, where the programs of the games are.
	.section .debugcode, "ax"
	.align 4
	.global	_debug_code
	.global	_debug_code_end
	.global	_debug_labels
	.set	BASE, 0x06020000

_debug_code:
loop:
	mov.l	l_counter,r8
	mov.l	@r8,r4
	add	#1,r4
store_counter:
	mov.l	r4,@r8
load_counter:
	mov.l	@r8,r6
	mov.l	l_function,r1
call_function:
	jsr	@r1
	mov	#5,r0
after_call_function:
	mov.l	r0,@(4,r8)
	! The delay slot puts the argument on the stack
call_stack:
	bsr	stack_function
	mov.l	r4,@-r15
after_call_stack:
	add	#4,r15
	mov	#0,r10
call_trap:
	trapa	#33
after_call_trap:
	mov.l	l_update,r1
	jsr	@r1
	nop
	mov.l	l_repeat,r1
	mov.l	@r1,r9
call_repeated:
	bsr	function
	mov	#1,r0
after_call_repeated:
	dt	r9
	bf	call_repeated
	bra	loop
	nop

! R0 + 11
function:
	sts.l	pr,@-r15
	add	#10,r0
call_sub:
	bsr	sub_function
	nop
after_call_sub:
	lds.l	@r15+,pr
	rts
	nop
sub_function:
	rts
	add	#1,r0

stack_function:
	mov.l	@r15,r2
	rts
	add	#2,r2

handle_trap:
	add	#1,r10
	rte
	nop

	! Once per frame
handle_vblank:
	mov.l	r0,@-r15
	mov.l	r1,@-r15
	! The SCU turns all the interrupts off each time that it sends one
	mov.l	l_scu_mask,r1
	mov	#-2,r0
	mov.l	r0,@r1
	mov.l	l_frames,r1
	mov.l	@r1,r0
	add	#1,r0
	mov.l	r0,@r1
	mov.l	@r15+,r1
	mov.l	@r15+,r0
	rte
	nop

	! Often, while the test asks for it (see debug_update in main.c)
handle_timer:
	mov.l	r0,@-r15
	mov.l	r1,@-r15
	mov	#0xFE-256,r1
	shll8	r1
	add	#0x11,r1	! $FFFFFE11: FTCSR
	mov.b	@r1,r0
	mov	#1,r0
	mov.b	r0,@r1
	mov.l	@r15+,r1
	mov.l	@r15+,r0
	rte
	nop

	! Second processor
second_loop:
	mov.l	l_second_counter,r8
	mov.l	@r8,r4
	add	#2,r4
second_store:
	mov.l	r4,@r8
second_call:
	bsr	second_function
	mov	r4,r0
after_second_call:
	mov.l	r0,@(4,r8)
	mov	#50,r1
1:	dt	r1
	bf	1b
	bra	second_loop
	nop
second_function:
	add	#1,r0
	rts
	add	#2,r0

	.align	2
l_counter:		.long	0x06030000
l_function:		.long	BASE + function - _debug_code
l_update:		.long	_debug_update
l_repeat:		.long	0x06030010
l_frames:		.long	0x06030014
l_scu_mask:		.long	0x25FE00A0
l_second_counter:	.long	0x06030100
_debug_code_end:

	! Same order as in tools/saturn-check/debugger.h
	.align	2
_debug_labels:
	.irp	label, loop, store_counter, load_counter, call_function, after_call_function, call_stack, after_call_stack, call_trap, after_call_trap, call_repeated, after_call_repeated, function, call_sub, after_call_sub, sub_function, stack_function, handle_trap, handle_vblank, handle_timer, second_loop, second_store, second_call, after_second_call, second_function
	.long	BASE + \label - _debug_code
	.endr
	.long	0

	! All the instructions that use an address, for the addresses shown by the debugger (EffectiveAddressChecker in debugger.h).
	! main.c calls it once, before the loops.
	.section .text
	.align	2
	.global	_debug_addresses
_debug_addresses:
	sts.l	pr,@-r15
	mov.l	r8,@-r15
	stc.l	gbr,@-r15
	mov.l	a_buffer,r8

	! Two registers
	mov	#4,r0
	mov	#16,r1
	mov.b	r1,@(r0,r8)
	mov.w	r1,@(r0,r8)
	mov.l	r1,@(r0,r8)
	mov.b	@(r0,r8),r2
	mov.w	@(r0,r8),r2
	mov.l	@(r0,r8),r2

	! The register changes before or after
	mov	r8,r3
	add	#64,r3
	mov.b	r1,@-r3
	mov.b	r1,@-r3
	mov.w	r1,@-r3
	mov.l	r1,@-r3
	sts.l	mach,@-r3
	sts.l	macl,@-r3
	stc.l	sr,@-r3
	stc.l	gbr,@-r3
	stc.l	vbr,@-r3
	ldc.l	@r3+,vbr
	ldc.l	@r3+,gbr
	ldc.l	@r3+,sr
	lds.l	@r3+,macl
	lds.l	@r3+,mach
	mov.l	@r3+,r2
	mov.w	@r3+,r2
	mov.b	@r3+,r2

	! Displacement
	mov.b	r0,@(3,r8)
	mov.w	r0,@(6,r8)
	mov.l	r1,@(20,r8)
	mov.b	@(3,r8),r0
	mov.w	@(6,r8),r0
	mov.l	@(20,r8),r2

	! GBR
	ldc	r8,gbr
	mov.b	r0,@(5,gbr)
	mov.w	r0,@(10,gbr)
	mov.l	r0,@(40,gbr)
	mov.b	@(5,gbr),r0
	mov.w	@(10,gbr),r0
	mov.l	@(40,gbr),r0
	mov	#7,r0
	tst.b	#0x01,@(r0,gbr)
	and.b	#0x7F,@(r0,gbr)
	xor.b	#0x11,@(r0,gbr)
	or.b	#0x22,@(r0,gbr)
	tas.b	@r8

	! Jumps
	mov	#(a_function - a_call - 4),r1
a_call:
	bsrf	r1
	nop
	mov	#(a_end - a_jump - 4),r1
a_jump:
	braf	r1
	nop
a_function:
	rts
	nop
a_end:
	ldc.l	@r15+,gbr
	mov.l	@r15+,r8
	lds.l	@r15+,pr
	rts
	nop

	.align	2
a_buffer:		.long	0x06034000
