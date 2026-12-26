/* Lettore del registro di Linux rimasto in RAM (472 piccolo, EL3, chiamato dalla ROM). Ventola accesa, lampada spenta.
 * Trasmette al Pi con gli stacchi della USB: attacco corto = 0, lungo = 1, lunghissimo = inizio blocco. Nessun accesso alla memoria interna. */
typedef unsigned int u32; typedef unsigned long long u64; typedef unsigned char u8;
#define R(a) (*(volatile u32*)(unsigned long)(a))
#ifndef N
#define N 1024
#endif
__asm__(".section .avvio,\"ax\"\n.globl _start\n_start: msr daifset,#0xf\n ldr x0,=0x80000\n mov sp,x0\n mrs x1,cptr_el3\n bic x1,x1,#0x400\n msr cptr_el3,x1\n isb\n b principale\n.ltorg\n.text\n");
static u64 ora(void){u64 v;__asm__ volatile("isb; mrs %0,cntpct_el0":"=r"(v));return v;}
static u64 fin;
static void fino(u32 us){fin+=us*24ull;while(ora()<fin);}
static void impulso(u32 su,u32 giu){R(0xff300804)&=~2u;fino(su);R(0xff300804)|=2;fino(giu);}
static u8 crc;
static void byte(u32 b){R(0xff1e000c)=0x76;for(int i=7;i>=0;i--){u32 k=b>>i&1;impulso(k?UNO:ZERO,GAP);}
 crc^=b;for(int i=0;i<8;i++)crc=crc&0x80?(crc<<1)^7:crc<<1;}
static u8 msg[N+64];static u32 n;
static void agg(const char*s){while(*s)msg[n++]=*s++;}
static void esa(u32 v){for(int i=28;i>=0;i-=4)msg[n++]="0123456789abcdef"[v>>i&15];msg[n++]=' ';}
static u8 leggi(u64 a){u32 w=R(a&~3ull);return w>>((a&3)*8);}
#define PR 0x30030000ull   /* zona console di ramoops, posizione vista sul proiettore */
#define LB 0x1e549c0ull    /* __log_buf del kernel, indirizzo fisico */
void principale(void){
 u32 g0=R(0xff040000),g1=R(0xff040004),g2=R(0xff040050);  /* piedini come li ha lasciati il riavvio: bit4 lampada, bit17 ventola */
 R(0xff040000)=(R(0xff040000)&~0x10u)|0x20000;R(0xff040004)|=0x20010;
 R(0xff010200)=0xef08a53c;R(0xff300804)|=2;R(0xff300008)=0;
 for(int i=0;i<18;i++)R(0xff2b0200+4*i)=0xffff0000;
 R(0xff2b032c)=0x200000;R(0xff2b00c0)|=3;R(0xff1e0004)=0xff;R(0xff1e0000)=0x1d;R(0xff1e000c)=0x76;
 for(u32 i=0;i<N+64;i++)msg[i]=0;n=0;
 u32 s=R(PR),st=R(PR+4),sz=R(PR+8);
 agg("G ");esa(g0);esa(g1);esa(g2);
 agg("\nS ");if(R(0x30101000)==0x5e477e11){for(int i=1;i<9;i++)esa(R(0x30101000+4*i));R(0x30101000)=0;}else agg("assente ");
 agg("\nP ");esa(s);esa(st);esa(sz);
 u32 cap=0x80000-12,bs=0;
 /* fine del registro del kernel: scorro i record */
 u64 o=LB,ult=LB;u32 nr=0;
 while(o<LB+0x80000&&nr<6000){u32 l=R(o+8);u32 len=l&0xffff,t=l>>16;if(len<16||len>1100||(len&3)||t>len-16)break;ult=o;o+=len;nr++;}
 (void)ult;(void)bs;
 agg("L ");esa(nr);esa((u32)(o-LB));agg("\n");
 u32 spazio=N-n;
 if(!(s==0x43474244&&sz<=cap&&st<=cap&&sz>200)){
 /* tutto il testo leggibile nel registro del kernel, anche a pezzi (la cache non svuotata lascia buchi) */
 for(u32 a=0;a<0xf0000;a+=0x1000)if(R(0x30000000+a)==0x43474244){agg("R");esa(a);esa(R(0x30000004+a));esa(R(0x30000008+a));}
 agg("[testo] ");u32 tot=0,posto=N-n;
 for(int g=0;g<2;g++){u32 salta=g&&tot>posto?tot-posto:0;
 for(u32 i=0;i<0x40000&&n<N;){u32 k=0;while(k<1000&&i+k<0x40000){u8 c=leggi(LB+i+k);if(c<32||c>126)break;k++;}
  if(k>=8){if(!g)tot+=k+1;else if(salta>=k+1)salta-=k+1;else{salta=0;for(u32 j=0;j<k&&n<N;j++)msg[n++]=leggi(LB+i+j);if(n<N)msg[n++]='\n';}}
  i+=k?k:1;if(!(i&255))R(0xff1e000c)=0x76;}}
 }else if(s==0x43474244&&sz<=cap&&st<=cap&&sz>200){ /* ultimi byte della console */
  agg("[ramoops]\n");spazio=N-n;u32 q=sz<spazio?sz:spazio;
  for(u32 i=0;i<q;i++){u32 p=(st+cap-q+i)%cap;if(sz<cap)p=sz-q+i;msg[n++]=leggi(PR+12+p);}
 }else if(nr){agg("[log_buf]\n");spazio=N-n;
  /* prendo gli ultimi record che ci stanno */
  u32 tot=0;u64 p=LB;for(u32 k=0;k<nr;k++){u32 l=R(p+8);tot+=(l>>16)+1;p+=l&0xffff;}
  p=LB;for(u32 k=0;k<nr&&n<N;k++){u32 l=R(p+8),t=l>>16;if(tot<=spazio)for(u32 i=0;i<t&&n<N;i++)msg[n++]=leggi(p+16+i);if(tot<=spazio&&n<N)msg[n++]='\n';tot-=t+1;p+=l&0xffff;}
 }else{agg("[niente] ");for(u32 i=0;i<16;i++)esa(R(LB+4*i));agg("| ");for(u32 i=0;i<8;i++)esa(R(PR+12+4*i));}
 fin=ora();fino(1500000);
 static const u32 cal[6]={1000,2000,4000,8000,16000,32000};
 for(int k=0;k<3;k++)for(int i=0;i<6;i++)impulso(cal[i],20000);
 fino(300000);
 for(int giro=0;giro<2;giro++)for(u32 b=0;b*32<n;b++){
  impulso(INIZIO,GAP);crc=0;byte(b);for(u32 i=0;i<32;i++)byte(msg[b*32+i]);byte(crc);}
 fino(500000);
 R(0xff2b00a0)=0x30000;R(0xff2bc020)=0x30000;R(0xff2b00b8)=0xfdb9;for(;;);
}
