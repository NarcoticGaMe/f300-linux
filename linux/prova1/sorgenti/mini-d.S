/* Mini prova D: il riavvio del guardiano scatta alla PRIMA scadenza? RPL = lunghezza dell'impulso (CR bit 4:2).
 * Lampada spenta; ventola non toccata (dura pochi secondi, chip fermo). USB staccata fino al riavvio: 2^27 colpi a ~64 MHz = ~2,1 s per scadenza. */
.globl _start
.macro set32 a,v
	ldr x0,=\a; ldr w1,=\v; str w1,[x0]
.endm
_start:	msr daifset,#0xf
	ldr x0,=0xff040000; ldr w1,[x0]; bic w1,w1,#(1<<4); str w1,[x0]
	ldr w1,[x0,#4]; orr w1,w1,#(1<<4); str w1,[x0,#4]
	set32 0xff010200,0xef08a53c
	ldr x0,=0xff300804; ldr w1,[x0]; orr w1,w1,#2; str w1,[x0]
	set32 0xff300008,0
	ldr x0,=0xff2b0200; mov w1,#0xffff0000; mov w2,#18
1:	str w1,[x0],#4; subs w2,w2,#1; b.ne 1b
	set32 0xff2b032c,0x00200000
	ldr x0,=0xff2b00c0; ldr w1,[x0]; orr w1,w1,#3; str w1,[x0]
	set32 0xff1e0004,0xbb
	set32 0xff1e0000,(1|(RPL<<2))
	set32 0xff1e000c,0x76
	dsb sy
	ldr x9,=24000*40000; isb; mrs x11,cntpct_el0; add x11,x11,x9
4:	isb; mrs x12,cntpct_el0; cmp x12,x11; b.lo 4b
	set32 0xff2b00a0,0x30000	/* dopo 40 s: riavvio software */
	set32 0xff2bc020,0x30000
	set32 0xff2b00bc,0xeca8
1:	b 1b
.ltorg
