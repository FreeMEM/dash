| The 64 bit division of libgcc for 68020 or more, without "bfffo Dn{..}": the 68k emulator of AmigaOS 4 gets that
| instruction wrong when it reads a register (it is right when it reads memory: here, the argument in the stack), and
| libgcc comes compiled with it. The other functions of libgcc with bfffo, in bits64.c. Linked before libgcc by
| ./dash --gcc with --cpu 68020 or --fpu (compiler/softfloat.py) and in dashrt_fpu.o (dashc/runtime/build_lib.py).
	.text
	.globl	___udivdi3
	.globl	___umoddi3
	.globl	___divdi3
	.globl	___moddi3

| unsigned long long __udivdi3(n, d): n in 4(sp) and 8(sp), d in 12(sp) and 16(sp); the quotient in d0 and d1
	.even
___udivdi3:
	tst.l	12(sp)
	bne	2f
	move.l	d2,-(sp)		| d of 32 bits: one division, or two if it fits in the high half
	move.l	8(sp),d1
	moveq	#0,d0
	cmp.l	20(sp),d1
	bcs	1f
	move.l	d1,d0
	moveq	#0,d1
	divul.l	20(sp),d1:d0
1:	move.l	12(sp),d2
	divu.l	20(sp),d1:d2
	move.l	d2,d1
	move.l	(sp)+,d2
	rts
2:	movem.l	d2-d7,-(sp)
	movem.l	28(sp),d2-d5		| n in d2 and d3, d in d4 and d5
	cmp.l	d4,d2
	bcs	3f
	bfffo	36(sp){#0:#32},d6
	tst.l	d6
	bne	5f
	cmp.l	d4,d2			| d with its top bit set: 1, or 0 if d is greater
	bne	4f
	cmp.l	d5,d3
	bcc	4f
3:	moveq	#0,d0
	moveq	#0,d1
	movem.l	(sp)+,d2-d7
	rts
4:	moveq	#0,d0
	moveq	#1,d1
	movem.l	(sp)+,d2-d7
	rts
5:	moveq	#32,d7			| both shifted until d has its top bit set; the quotient fits in 32 bits
	sub.l	d6,d7
	lsl.l	d6,d4
	move.l	d5,d0
	lsr.l	d7,d0
	or.l	d0,d4
	lsl.l	d6,d5
	move.l	d2,d1
	lsr.l	d7,d1
	lsl.l	d6,d2
	move.l	d3,d0
	lsr.l	d7,d0
	or.l	d2,d0
	lsl.l	d6,d3
	divu.l	d4,d1:d0
	move.l	d0,d2
	mulu.l	d5,d7:d2
	sub.l	d2,d3
	subx.l	d7,d1
	bcc	6f
	subq.l	#1,d0			| one too many (never two)
6:	move.l	d0,d1
	moveq	#0,d0
	movem.l	(sp)+,d2-d7
	rts

| unsigned long long __umoddi3(n, d): the remainder in d0 and d1
	.even
___umoddi3:
	tst.l	12(sp)
	bne	2f
	move.l	4(sp),d1
	cmp.l	16(sp),d1
	bcs	1f
	move.l	d1,d0
	moveq	#0,d1
	divul.l	16(sp),d1:d0
1:	move.l	8(sp),d0
	divu.l	16(sp),d1:d0
	moveq	#0,d0
	rts
2:	movem.l	d2-d7,-(sp)
	movem.l	28(sp),d2-d5
	cmp.l	d4,d2
	bcs	4f
	bfffo	36(sp){#0:#32},d6
	tst.l	d6
	bne	5f
	cmp.l	d4,d2
	bne	3f
	cmp.l	d5,d3
	bcs	4f
3:	sub.l	d5,d3
	subx.l	d4,d2
4:	move.l	d2,d0
	move.l	d3,d1
	movem.l	(sp)+,d2-d7
	rts
5:	moveq	#32,d7
	sub.l	d6,d7
	lsl.l	d6,d4
	move.l	d5,d0
	lsr.l	d7,d0
	or.l	d0,d4
	lsl.l	d6,d5
	move.l	d2,d1
	lsr.l	d7,d1
	lsl.l	d6,d2
	move.l	d3,d0
	lsr.l	d7,d0
	or.l	d2,d0
	lsl.l	d6,d3
	divu.l	d4,d1:d0
	mulu.l	d5,d2:d0
	sub.l	d0,d3
	subx.l	d2,d1
	bcc	6f
	add.l	d5,d3
	addx.l	d4,d1
6:	move.l	d1,d0
	lsr.l	d6,d0
	lsl.l	d7,d1
	lsr.l	d6,d3
	or.l	d3,d1
	movem.l	(sp)+,d2-d7
	rts

| long long __divdi3(n, d) and __moddi3(n, d): with none negative, the unsigned ones; if not, those with the signs out
	.even
___divdi3:
	move.b	4(sp),d0
	or.b	12(sp),d0
	bpl	___udivdi3
	move.l	d2,-(sp)
	moveq	#0,d2
	move.l	20(sp),d1
	move.l	16(sp),d0
	bpl	1f
	neg.l	d1
	negx.l	d0
	not.b	d2
1:	move.l	d1,-(sp)
	move.l	d0,-(sp)
	move.l	20(sp),d1
	move.l	16(sp),d0
	bpl	2f
	neg.l	d1
	negx.l	d0
	not.b	d2
2:	move.l	d1,-(sp)
	move.l	d0,-(sp)
	bsr	___udivdi3
	lea	16(sp),sp
	tst.b	d2
	beq	3f
	neg.l	d1
	negx.l	d0
3:	move.l	(sp)+,d2
	rts

	.even
___moddi3:
	move.b	4(sp),d0
	or.b	12(sp),d0
	bpl	___umoddi3
	move.l	d2,-(sp)
	moveq	#0,d2
	move.l	20(sp),d1
	move.l	16(sp),d0
	bpl	1f
	neg.l	d1
	negx.l	d0
1:	move.l	d1,-(sp)
	move.l	d0,-(sp)
	move.l	20(sp),d1
	move.l	16(sp),d0
	bpl	2f
	neg.l	d1
	negx.l	d0
	not.b	d2			| (the sign of the remainder is that of n)
2:	move.l	d1,-(sp)
	move.l	d0,-(sp)
	bsr	___umoddi3
	lea	16(sp),sp
	tst.b	d2
	beq	3f
	neg.l	d1
	negx.l	d0
3:	move.l	(sp)+,d2
	rts
