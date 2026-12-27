| La comprobación de arranque de ./dash --gcc --fpu: un 68020 o más y una FPU; si no, la alerta con 68020 o 68881 y código 20.
| gcc pide ___fpucheck a libnix con -m68881 (-u); la de aquí se enlaza antes y ocupa su sitio (compiler/softfloat.py).
| La de libnix solo mira AFF_68881 (bit 4). Un 68040 lo tiene apagado mientras no está su 68040.library, que es la que hace las
| instrucciones que le faltan (fintrz, fmovecr...): el programa salía sin empezar. Aquí basta con AFF_FPU40 (bit 6), como en
| ./dash directo: PiStorm (Emu68) y Amiberry las tienen todas; en un 68040 de verdad sin su librería, la primera que falte para
| el programa con el mensaje de Dash (TRAP_RUNTIME). Lo vio Tachyon midiendo en Amiberry.
	.text
	.even
	.globl	___fpucheck
___fpucheck:
	move.l	#0x68020,d1
	move.l	_SysBase,a1
	move.w	0x128(a1),d0		| AttnFlags
	btst	#1,d0
	jeq	2f
	move.l	#0x68881,d1
	btst	#4,d0
	jne	1f
	btst	#6,d0
	jeq	2f
1:	fmove.l	fpcr,d0			| al más cercano
	and.w	#0xffcf,d0
	fmove.l	d0,fpcr
	rts
2:	move.l	a1,a6
	move.l	d1,d7
	jsr	-0x6c(a6)		| Alert
	pea	20.w
	jsr	_exit

	.section .list___INIT_LIST__
	.long	___fpucheck
	.long	0x30			| antes que nadie (-80), como la de libnix
