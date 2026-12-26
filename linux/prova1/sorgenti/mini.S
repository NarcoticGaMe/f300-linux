/* Mini prova: gira a 0 in EL3, chiamata dalla ROM. Nessun accesso alla memoria interna.
 * 1) ventola accesa, lampada spenta  2) USB staccata 1 s  3) attesa 2 s
 * 4) segno "torna in Maskrom" e riavvio: software, oppure (GUARDIANO) lasciato al guardiano hardware */
.globl _start
_start:	msr daifset,#0xf
	ldr x0,=0xff040000; ldr w1,[x0]; bic w1,w1,#(1<<4); orr w1,w1,#(1<<17); str w1,[x0]
	ldr w1,[x0,#4]; mov w2,#(1<<4); orr w2,w2,#(1<<17); orr w1,w1,w2; str w1,[x0,#4]
	ldr x0,=0xff010200; ldr w1,=0xef08a53c; str w1,[x0]
	ldr x0,=0xff300804; ldr w1,[x0]; orr w1,w1,#2; str w1,[x0]
	mov x9,#1; bl attesa
	ldr x0,=0xff300804; ldr w1,[x0]; bic w1,w1,#2; str w1,[x0]
	mov x9,#2; bl attesa
#ifdef GUARDIANO
	ldr x0,=0xff2b00c0; ldr w1,[x0]; bic w1,w1,#3; str w1,[x0]
	ldr x0,=0xff1e0000; mov w1,#0xcc; str w1,[x0,#4]; mov w1,#1; str w1,[x0]; mov w1,#0x76; str w1,[x0,#12]; dsb sy
	mov x9,#40; bl attesa
	/* se siamo qui il guardiano non e' scattato: due stacchi e riavvio software */
	ldr x0,=0xff300804; ldr w1,[x0]; orr w1,w1,#2; str w1,[x0]; mov x9,#4; bl attesa
#endif
	ldr x0,=0xff2b00a0; mov w1,#0x30000; str w1,[x0]
	ldr x2,=0xff2bc020; str w1,[x2]
	mov w1,#0xeca8; str w1,[x0,#28]; dsb sy
1:	b 1b
attesa:	/* x9 secondi, contatore a 24 MHz avviato dal 471 */
	ldr x10,=24000000; mul x9,x9,x10; isb; mrs x11,cntpct_el0; add x11,x11,x9
2:	isb; mrs x12,cntpct_el0; cmp x12,x11; b.lo 2b; ret
.ltorg
