/* Sentinella: gira da sola sul quarto core, fuori da Linux (che parte con nr_cpus=3). MMU spenta, solo registri fisici.
 * Difesa indipendente dal guardiano hardware: legge il SUO contatore per sapere se Linux e' vivo e i piedini di lampada e ventola.
 *  - Linux fermo (nessun pasto): 3 s se la guardia e' attiva (scadenza corta), 26 s durante l'avvio
 *  - con la lampada accesa, chip oltre 75 gradi per 1 s (lettura propria del sensore, codice 533)
 *  - lampada accesa da piu' di TETTO (10830 s), o lampada accesa con ventola non comandata per 1 s
 * In ogni caso: PRIMA spegne la lampada, 50 ms, poi riavvio completo da software (primo tipo: rilascia i piedini).
 * Esiti in RAM a 0x30101000, letti da lettore.bin. */
typedef unsigned int u32; typedef unsigned long long u64;
#define R(a) (*(volatile u32*)(unsigned long)(a))
#ifndef DR
#define DR 0xff040000
#define DDR 0xff040004
#define TORR 0xff1e0004
#define CCVR 0xff1e0008
#endif
#define E(i) R(0x30101000+4*(i))
#define LAMP (1u<<4)
#define VENT (1u<<17)
#define MS 24000ull
#ifndef TS
#define TS 0xff280020
#endif
#define CALDO 533u
__asm__(".section .avvio,\"ax\"\n.globl _start\n_start: msr daifset,#0xf\n ldr x0,=0x30104000\n mov sp,x0\n b principale\n.ltorg\n.text\n");
static u64 ora(void){u64 v;__asm__ volatile("isb; mrs %0,cntpct_el0":"=r"(v));return v;}
static void fino(u64 t){while(ora()<t)__asm__ volatile("yield");}
static void buio(void){R(DR)&=~LAMP;R(DDR)|=LAMP;}
void principale(void){
 u64 i=ora(),pasto=i,accesa=0,noventola=0,maxp=0,scotta=0,letto=0;u32 maxc=0;u32 prima=R(CCVR),giri=0,pasti=0,tp=R(TORR)&15;
 for(int k=0;k<16;k++)E(k)=0;
 E(0)=0x5e477e11;
 for(;;){
  u64 o=ora();u32 c=R(CCVR),t=R(TORR)&15,d=R(DR),dd=R(DDR),motivo=0;
  if(t!=tp){tp=t;pasto=o;pasti++;}   /* scadenza cambiata da Linux: vale come pasto */
  else if(c>prima){ /* ricaricato: pasto vero, oppure scadenza passata senza riavvio (era quasi a zero) */
   if(prima<(1u<<(16+t))/64)motivo=5;
   else{if(o-pasto>maxp&&t<15)maxp=o-pasto;pasto=o;pasti++;}}
  prima=c;
  if(o-pasto>(t<15?3000:26000)*MS)motivo=t<15?1:2;
  int l=(d&LAMP)&&(dd&LAMP),v=(d&VENT)&&(dd&VENT);
  if(l){if(!accesa)accesa=o;if(o-accesa>TETTO*MS)motivo=3;}else accesa=0;
  if(l&&!v){if(!noventola)noventola=o;if(o-noventola>1000*MS)motivo=4;}else noventola=0;
  if(t<15&&o-pasto<1000*MS&&o-letto>100*MS){letto=o;u32 a=R(TS)&0xfff,b=R(TS+4)&0xfff;if(b>a)a=b;if(a>maxc)maxc=a;
   if(l&&a>=CALDO){if(!scotta)scotta=o;if(o-scotta>1000*MS)motivo=6;}else scotta=0;}
  if(pasti>20&&t<15&&o-i>120000*MS)R(0x30102000)=0;   /* Linux sano da 2 minuti: azzera il conto degli avvii falliti */
  if(!(giri++&255)){E(3)=pasti;E(4)=(u32)(maxp/MS);E(5)=(u32)((o-i)/MS);E(6)=t|maxc<<16;}
  if(motivo){
   buio();E(1)=motivo;E(2)=l;E(5)=(u32)((o-i)/MS);E(7)=(u32)((o-pasto)/MS);E(8)=c;E(3)=pasti;E(4)=(u32)(maxp/MS);
   __asm__ volatile("dsb sy");u64 f=ora()+50*MS;while(ora()<f)buio();
#ifdef INRAM
   R(0xff010200)=0xef08a53c;   /* prova in RAM: torna in Maskrom */
#else
   R(0xff010200)=0;   /* installata: riavvio normale, non in Maskrom */
#endif
   R(0xff2b00a0)=0x30000;R(0xff2bc020)=0x30000;R(0xff2b00b8)=0xfdb9;__asm__ volatile("dsb sy");
   for(;;)buio();}
  fino(o+MS);}}
