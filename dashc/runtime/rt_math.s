| Multiplicar y dividir enteros de 32 bits en un 68000, que solo tiene mulu/muls
| y divu/divs de 16 bits. Entrada en d0 y d1, resultado en d0. Como en el resto
| del runtime, d0, d1, a0 y a1 se pueden machacar; los demás registros se guardan.

	.text
	.align	2

| En un 68020 o mejor (__dash_cpu020, de rt.c) los caminos lentos son una sola
| instrucción de 32 bits. Van como .short: el ensamblador está en modo 68000.
	.macro	MULS_L_D1_D0
	.short	0x4C01,0x0800	| muls.l d1,d0
	.endm
	.macro	DIVS_L_D1_D0
	.short	0x4C41,0x0800	| divs.l d1,d0
	.endm
	.macro	DIVSL_L_D1_D1_D0
	.short	0x4C41,0x0801	| divsl.l d1,d1:d0 (resto en d1)
	.endm

| d0 = d0 * d1 (los 32 bits bajos; el signo da igual)
	.globl	__dash_mul
__dash_mul:
	move.w	d0,a0		| ¿caben los dos en 16 bits con signo? muls.w
	cmp.l	a0,d0		| (move.w a un registro de dirección extiende el signo)
	jne	1f
	move.w	d1,a0
	cmp.l	a0,d1
	jne	1f
	muls.w	d1,d0
	rts
1:	tst.b	__dash_cpu020
	jeq	2f
	MULS_L_D1_D0
	rts
2:	move.l	d2,-(sp)
	move.l	d3,-(sp)	| a*b = alo*blo + ((ahi*blo + alo*bhi) << 16)
	move.w	d1,d2
	mulu.w	d0,d2		| d2 = alo*blo
	move.l	d1,d3
	swap	d3
	mulu.w	d0,d3		| d3 = alo*bhi
	swap	d0
	mulu.w	d1,d0		| d0 = ahi*blo
	add.w	d3,d0
	swap	d0
	clr.w	d0
	add.l	d2,d0
	move.l	(sp)+,d3
	move.l	(sp)+,d2
	rts

| Camino rápido de / y %: dividendo >= 0, divisor de 1 a 65535 y cociente de 16
| bits: un solo divu.w, que deja resto:cociente en d0. Si no, salta a 9f.
	.macro	DIVU_RAPIDO
	tst.l	d0
	jmi	9f
	cmp.l	#0xFFFF,d1
	jhi	9f		| también un divisor negativo (sin signo es enorme)
	tst.w	d1
	jeq	9f		| divisor 0: el camino lento da el error
	move.l	d0,a0
	swap	d0
	cmp.w	d1,d0
	jcc	8f		| parte alta del dividendo >= divisor: no cabe
	move.l	a0,d0
	divu.w	d1,d0
	.endm

| d0 = d0 / d1, redondeando hacia cero (como en C)
	.globl	__dash_div
__dash_div:
	DIVU_RAPIDO
	swap	d0
	clr.w	d0
	swap	d0		| el cociente, sin el resto
	rts
8:	move.l	a0,d0
9:	tst.b	__dash_cpu020
	jeq	1f
	tst.l	d1
	jeq	__dash_div_zero
	DIVS_L_D1_D0
	rts
1:	move.l	d3,-(sp)
	move.l	d0,d3
	eor.l	d1,d3		| bit 31 de d3: el signo del cociente
	tst.l	d0
	jpl	5f
	neg.l	d0
5:	tst.l	d1
	jpl	2f
	neg.l	d1
2:	jbsr	__dash_udivmod
	tst.l	d3
	jpl	3f
	neg.l	d0
3:	move.l	(sp)+,d3
	rts

| d0 = d0 % d1, con el signo del dividendo (como en C)
	.globl	__dash_mod
__dash_mod:
	DIVU_RAPIDO
	clr.w	d0
	swap	d0		| el resto
	rts
8:	move.l	a0,d0
9:	tst.b	__dash_cpu020
	jeq	1f
	tst.l	d1
	jeq	__dash_div_zero
	DIVSL_L_D1_D1_D0
	move.l	d1,d0
	rts
1:	move.l	d3,-(sp)
	move.l	d0,d3
	tst.l	d0
	jpl	1f
	neg.l	d0
1:	tst.l	d1
	jpl	2f
	neg.l	d1
2:	jbsr	__dash_udivmod
	move.l	d1,d0
	tst.l	d3
	jpl	3f
	neg.l	d0
3:	move.l	(sp)+,d3
	rts

| d0 / d1 y d0 % d1 con d1 de 2 a 65535 (una constante del programa): el código ya
| probó el divu.w directo, así que d0 es negativo o el cociente no cabe en 16 bits.
| Sin comprobar el divisor: dos divu.w con el valor absoluto. d2 se guarda en a1.
	.macro	DIVK16		| sin signo: d0 = d0 / d1, d2 = d0 % d1
	moveq	#0,d2
	swap	d0
	move.w	d0,d2
	divu.w	d1,d2		| d2 = resto1:cociente1
	move.w	d2,d0
	swap	d0		| d0 = cociente1:parte baja
	move.w	d0,d2		| d2 = resto1:parte baja
	divu.w	d1,d2		| d2 = resto2:cociente2
	move.w	d2,d0		| d0 = cociente1:cociente2
	clr.w	d2
	swap	d2		| d2 = resto2
	.endm

	.globl	__dash_divk
__dash_divk:
	tst.b	__dash_cpu020
	jne	7f
	move.l	d2,a1
	tst.l	d0
	jmi	1f
	DIVK16
	move.l	a1,d2
	rts
1:	neg.l	d0
	DIVK16
	neg.l	d0
	move.l	a1,d2
	rts
7:	DIVS_L_D1_D0
	rts

	.globl	__dash_modk
__dash_modk:
	tst.b	__dash_cpu020
	jne	7f
	move.l	d2,a1
	tst.l	d0
	jmi	1f
	DIVK16
	move.l	d2,d0
	move.l	a1,d2
	rts
1:	neg.l	d0
	DIVK16
	move.l	d2,d0
	neg.l	d0
	move.l	a1,d2
	rts
7:	DIVSL_L_D1_D1_D0
	move.l	d1,d0
	rts

| sin signo: d0 = d0 / d1, d1 = d0 % d1. Un divisor 0 es un error del programa.
__dash_udivmod:
	tst.l	d1
	jeq	__dash_div_zero
	move.l	d2,-(sp)
	cmp.l	#0xFFFF,d1
	jhi	3f
	moveq	#0,d2		| divisor de 16 bits: dos divu.w
	swap	d0
	move.w	d0,d2		| d2 = parte alta del dividendo
	divu.w	d1,d2		| d2 = resto1:cociente1
	move.w	d2,d0
	swap	d0		| d0 = cociente1:parte baja
	move.w	d0,d2		| d2 = resto1:parte baja
	divu.w	d1,d2		| d2 = resto2:cociente2
	move.w	d2,d0		| d0 = cociente1:cociente2
	clr.w	d2
	swap	d2
	move.l	d2,d1
	move.l	(sp)+,d2
	rts
3:	move.l	d3,-(sp)	| divisor de más de 16 bits: bit a bit
	moveq	#0,d2		| resto
	moveq	#31,d3
4:	add.l	d0,d0		| el bit alto del dividendo pasa a X...
	addx.l	d2,d2		| ...y entra en el resto
	cmp.l	d1,d2
	jcs	5f
	sub.l	d1,d2
	addq.l	#1,d0		| bit del cociente
5:	dbra	d3,4b
	move.l	d2,d1
	move.l	(sp)+,d3
	move.l	(sp)+,d2
	rts

| ---- arranque y salida (sin libnix) ----
| El código de dashc entra con main, los nombres de sus ficheros (para los errores, terminados en 0: van a
| _dash_srcfiles, 63 como mucho) y la pila que quiere en la pila, y en a0 y d0 la línea de órdenes que da
| AmigaDOS. Si la pila del shell es menor, Main va en una nueva (StackSwap de exec, como swapstack de libnix);
| _dash_quit vuelve a la de antes desde donde sea.
	.globl	__dash_start
__dash_start:
	movem.l	d2-d7/a2-a6,-(sp)	| 44 bytes; detrás, main, los ficheros y la pila
	move.l	sp,dash_entry_sp
	move.l	48(sp),a1
	lea	__dash_srcfiles,a2
	moveq	#62,d1
1:	move.l	(a1)+,(a2)+
	dbeq	d1,1b
	move.l	d0,-(sp)
	move.l	a0,-(sp)
	jsr	__dash_init		| _dash_init(línea, largo)
	addq.l	#8,sp
	tst.l	d0
	jne	1f
	move.l	52(sp),-(sp)
	jsr	__dash_stack_get	| la StackSwapStruct de una pila nueva, o 0
	addq.l	#4,sp
	move.l	d0,dash_sss
	jeq	2f
	move.l	d0,a0
	move.l	4.w,a6
	jsr	-732(a6)		| StackSwap: ya en la nueva
2:	jsr	__dash_main_begin	| las excepciones y Ctrl-C, sobre la pila de Main
	move.l	dash_entry_sp,a0
	move.l	44(a0),a0
	jsr	(a0)
	moveq	#0,d0
1:	move.l	d0,-(sp)
	jsr	__dash_quit

| _dash_quit(código): la limpieza de siempre, la pila de antes y vuelta al que lanzó el programa, desde donde sea
	.globl	__dash_quit
__dash_quit:
	move.l	4(sp),d2
	jsr	__dash_finish
	move.l	__dash_sub_rc,d0	| el código de una tarea que acabó con un error, si es mayor
	cmp.l	d0,d2
	jge	2f
	move.l	d0,d2
2:	move.l	dash_sss,d0
	jeq	1f
	clr.l	dash_sss
	move.l	d0,a0
	move.l	4.w,a6
	jsr	-732(a6)		| StackSwap: otra vez en la del shell
	jsr	__dash_stack_free
1:	move.l	d2,d0
	move.l	dash_entry_sp,sp
	movem.l	(sp)+,d2-d7/a2-a6
	lea	12(sp),sp		| main, los ficheros y la pila
	rts

| ---- las rutinas de libgcc que usa el C del runtime: van a las de arriba ----
	.globl	___mulsi3
___mulsi3:
	move.l	4(sp),d0
	move.l	8(sp),d1
	jra	__dash_mul

	.globl	___divsi3
___divsi3:
	move.l	4(sp),d0
	move.l	8(sp),d1
	jra	__dash_div

	.globl	___modsi3
___modsi3:
	move.l	4(sp),d0
	move.l	8(sp),d1
	jra	__dash_mod

	.globl	___udivsi3
___udivsi3:
	move.l	4(sp),d0
	move.l	8(sp),d1
	jra	__dash_udivmod

	.globl	___umodsi3
___umodsi3:
	move.l	4(sp),d0
	move.l	8(sp),d1
	jbsr	__dash_udivmod
	move.l	d1,d0
	rts

	.bss
	.even
dash_entry_sp:
	.skip	4
dash_sss:				| la StackSwapStruct de la pila nueva mientras se usa
	.skip	4
	.text
