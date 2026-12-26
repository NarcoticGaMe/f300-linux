/* Mini prova C (piccola, come mini-a): misura il guardiano hardware. EL3, chiamata dalla ROM. Nessun accesso alla memoria interna.
 * Ventola accesa e lampada spenta sempre. Dopo il distacco iniziale (1,5 s) ogni RIATTACCO breve e' un segnale:
 *  1 impulso = contatore fermo, 2 = contatore che cammina; poi un impulso lungo: durata = 1 s + 0,5 s ogni 10 MHz.
 * Poi scadenza vera (2^24 colpi). Se scatta: Maskrom subito. Se no, dopo 12 s: 3 impulsi e riavvio software. */
.globl _start
.macro set32 a,v
	ldr x0,=\a; ldr w1,=\v; str w1,[x0]
.endm
_start:	msr daifset,#0xf
	mov x28,x30
	ldr x0,=0xff040000; ldr w1,[x0]; bic w1,w1,#(1<<4); orr w1,w1,#(1<<17); str w1,[x0]
	ldr w1,[x0,#4]; mov w2,#(1<<4); orr w2,w2,#(1<<17); orr w1,w1,w2; str w1,[x0,#4]
	set32 0xff010200,0xef08a53c
	bl stacca
	set32 0xff300008,0			/* DMA e interruzioni USB spente */
	mov x9,#1500; bl attesa
	/* orologi: tutti aperti (scrittura con maschera), reset del guardiano tolto, riavvio completo (primo tipo) */
	ldr x0,=0xff2b0200; mov w1,#0xffff0000; mov w2,#18
1:	str w1,[x0],#4; subs w2,w2,#1; b.ne 1b
	set32 0xff2b032c,0x00200000		/* softrst_con[11] bit 5 = SRST_WDT_NS_P (181) */
	ldr x0,=0xff2b00c0; ldr w1,[x0]; orr w1,w1,#3; str w1,[x0]
	/* misura: scadenza massima, 100 ms */
	ldr x20,=0xff1e0000
	mov w1,#0xff; str w1,[x20,#4]; mov w1,#1; str w1,[x20]; mov w1,#0x76; str w1,[x20,#12]; dsb sy
	mov x9,#10; bl attesa
	ldr w21,[x20,#8]; mov x9,#100; bl attesa; ldr w22,[x20,#8]
	sub w23,w21,w22				/* colpi in 100 ms */
	mov x24,#1; cbz w23,2f; mov x24,#2
2:	bl impulsi
	mov w1,#20000; udiv w1,w23,w1; add w9,w1,#1000	/* 10 MHz = 1e6 colpi = +50... vedi nota: 1e6/20000=50 ms */
	mov w1,#10; mul w10,w9,w1; mov w1,#9000; sub w9,w10,w1	/* 1000 + 10*(colpi/20000) */
	mov w1,#9000; cmp w9,w1; csel w9,w9,w1,ls
	bl attacca; bl attesa; bl stacca; mov x9,#1500; bl attesa
	/* scadenza vera */
	mov w1,#0x88; str w1,[x20,#4]; mov w1,#0x76; str w1,[x20,#12]; dsb sy
	mov x9,#12000; bl attesa
	mov x24,#3; bl impulsi
	set32 0xff2b00a0,0x30000
	set32 0xff2bc020,0x30000
	set32 0xff2b00bc,0xeca8
	dsb sy
1:	b 1b
impulsi: mov x27,x30			/* x24 impulsi da 0,6 s */
3:	bl attacca; mov x9,#600; bl attesa; bl stacca; mov x9,#600; bl attesa; subs x24,x24,#1; b.ne 3b
	mov x9,#900; bl attesa; ret x27
attacca: ldr x0,=0xff300804; ldr w1,[x0]; bic w1,w1,#2; str w1,[x0]; ret
stacca:	ldr x0,=0xff300804; ldr w1,[x0]; orr w1,w1,#2; str w1,[x0]; ret
attesa:	/* x9 millisecondi, contatore a 24 MHz */
	ldr x10,=24000; mul x9,x9,x10; isb; mrs x11,cntpct_el0; add x11,x11,x9
4:	isb; mrs x12,cntpct_el0; cmp x12,x11; b.lo 4b; ret
.ltorg
