/* scelta: primo programma della partizione `recovery` (per l'U-Boot originale e' "il kernel"). EL2, MMU spenta.
 * Mette in sicurezza lampada e ventola, guarda il tasto unico e poi:
 *   tasto tenuto premuto, oppure 2 avvii di Linux falliti di fila -> nostro U-Boot -> Linux di SOCCORSO
 *   altrimenti -> nostro U-Boot -> Linux normale. Sempre con guardiano hardware e sentinella
 * Non legge e non scrive la memoria interna. Il contatore sta in RAM (0x30102000): lo azzera Linux quando e' sano, o la corrente tolta. */
typedef unsigned int u32; typedef unsigned long long u64;
#define R(a) (*(volatile u32*)(unsigned long)(a))
#define CARICO 0x280000ull                      /* dove l'U-Boot originale mette il kernel */
#define CASA   0x30110000ull                    /* qui il programma si sposta: 0x200000 serve all'U-Boot originale */
#define CONTA  0x30102000ull
struct pezzo{u32 da,lungo;u64 a;};             /* riempita da impacchetta_recovery.py */
struct testa{u32 magia,x;struct pezzo ub,fit,orig;   /* orig.a = indirizzo della lettera nella FIT gia' copiata */};
__asm__(".section .avvio,\"ax\"\n.globl _start\n"
"_start: b 1f\n .long 0\n .quad 0x80000\n .quad 0\n .quad 0xa\n .quad 0,0,0\n .ascii \"ARM\\x64\"\n .long 0\n"   /* intestazione di un kernel ARM64; la grandezza la mette lo script */
".globl tabella\ntabella: .long 0x5ce17a00,0\n .quad 0,0,0,0,0,0\n"
"1: msr daifset,#0xf\n adr x0,_start\n ldr x1,=0x30110000\n mov x2,#0x2000\n2: ldp x3,x4,[x0],#16\n stp x3,x4,[x1],#16\n subs x2,x2,#16\n b.ne 2b\n"
" dsb sy\n ic iallu\n dsb sy\n isb\n ldr x0,=0x30118000\n mov sp,x0\n ldr x0,=principale\n br x0\n.ltorg\n.text\n");
extern struct testa tabella;
static u64 ora(void){u64 v;__asm__ volatile("isb; mrs %0,cntpct_el0":"=r"(v));return v;}
static void fino(u64 us){u64 f=ora()+us*24;while(ora()<f);}
static void sicuro(void){R(0xff040000)=(R(0xff040000)&~0x10u)|0x20000;R(0xff040004)|=0x20010;}
/* convertitore dei tasti: canale 2, 10 bit. Tasto premuto = vicino a zero, libero = 1023 */
static u32 tasto(void){R(0xff288008)=0;R(0xff28800c)=8;R(0xff288008)=8|0x20|2;for(int i=0;i<200;i++){if(R(0xff288008)&0x40)break;fino(5);}u32 v=R(0xff288000)&0x3ff;R(0xff288008)=0;return v;}
static void copia(const struct pezzo*p){volatile u64*d=(void*)p->a;const volatile u64*s=(void*)(CARICO+p->da);for(u32 n=(p->lungo+7)/8;n--;)*d++=*s++;}
static void salta(u64 a){__asm__ volatile("dsb sy; ic iallu; dsb sy; isb; mov x0,xzr; mov x1,xzr; mov x2,xzr; mov x3,xzr; br %0"::"r"(a):"x0","x1","x2","x3");__builtin_unreachable();}
void principale(void){
 sicuro();
 u32 n=R(CONTA)==0x5ce17a01?R(CONTA+4):0,giu=0;if(n>9)n=9;
 for(int i=0;i<20;i++){giu+=tasto()<100;fino(5000);}
 int soccorso=giu>=16||n>=2;
 R(CONTA)=0x5ce17a01;R(CONTA+4)=n+1;
 R(0xff010200)=0;                               /* un blocco riavvia normalmente, non in Maskrom */
 for(int i=0;i<18;i++)R(0xff2b0200+4*i)=0xffff0000;
 R(0xff2b032c)=0x200000;R(0xff2b00c0)|=3;R(0xff1e0004)=0xff;R(0xff1e0000)=0x1d;R(0xff1e000c)=0x76;   /* come spl.c */
 copia(&tabella.ub);R(0xff1e000c)=0x76;copia(&tabella.fit);if(soccorso)*(volatile unsigned char*)tabella.orig.a='s';R(0xff1e000c)=0x76;salta(tabella.ub.a);}
