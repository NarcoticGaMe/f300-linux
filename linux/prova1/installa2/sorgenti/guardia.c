/* Guardia: unico programma che nutre il guardiano hardware e unico che tocca la lampada.
 * Uso: guardia RADICE LAMPADA_MAX RAFFREDDA DURATA TMAX   (secondi, secondi, secondi, gradi)
 * Ordini (file): RADICE/run/accendi (contiene i secondi), /run/spegni, /run/fine.
 * TETTO (10800 s = 3 ore). Oltre LUNGA (120 s) serve il filo: /run/presente deve cambiare almeno ogni 45 s; lo fa `autonomo`, solo se c'e' un'immagine HDMI viva.
 * Regola: a ogni guasto PRIMA si spegne la lampada, poi ventola accesa per RAFFREDDA secondi, poi si smette
 * di nutrire il guardiano e il chip si riavvia da solo. Se questo programma muore o si blocca: idem, entro ~5 s. */
#ifdef PC
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <sys/ioctl.h>
#include <linux/watchdog.h>
static long ora(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000+t.tv_nsec/1000000;}
static void dormi(long ms){struct timespec t={ms/1000,(ms%1000)*1000000};nanosleep(&t,0);}
static void priorita(void){}
#define apri(p,f) open(p,f)
#else
#include <stddef.h>
#include <linux/watchdog.h>
static long sc(long n,long a,long b,long c,long d,long e,long f){
 register long x8 __asm__("x8")=n,x0 __asm__("x0")=a,x1 __asm__("x1")=b,x2 __asm__("x2")=c,x3 __asm__("x3")=d,x4 __asm__("x4")=e,x5 __asm__("x5")=f;
 __asm__ volatile("svc 0":"+r"(x0):"r"(x8),"r"(x1),"r"(x2),"r"(x3),"r"(x4),"r"(x5):"memory","cc");return x0;}
void *memset(void*d,int c,size_t n){char*p=d;while(n--)*p++=c;return d;}
#define O_RDONLY 0
#define O_WRONLY 1
#define apri(p,f) sc(56,-100,(long)(p),f,0,0,0)
#define read(f,b,n) sc(63,f,(long)(b),n,0,0,0)
#define write(f,b,n) sc(64,f,(long)(b),n,0,0,0)
#define close(f) sc(57,f,0,0,0,0,0)
#define ioctl(f,r,p) sc(29,f,r,(long)(p),0,0,0)
#define unlink(p) sc(35,-100,(long)(p),0,0,0,0)
static long ora(void){long t[2]={0,0};sc(113,1,(long)t,0,0,0,0);return t[0]*1000+t[1]/1000000;}
static void dormi(long ms){long t[2]={ms/1000,(ms%1000)*1000000};sc(101,(long)t,0,0,0,0,0);}
static void priorita(void){int p=50;sc(119,0,1,(long)&p,0,0,0);sc(230,3,0,0,0,0,0);}  /* FIFO + memoria bloccata */
#endif
#ifndef TETTO
#define TETTO 10800
#endif
#ifndef FILO
#define FILO 45000
#define LUNGA 120   /* secondi oltre i quali serve il filo */
#endif
static int mis=0;static long volte=1;static const char*rad="";static int kmsg=-1,wd=-1;static long lmax=110,raff=60,durata=300,tmax=70;
static char pb[256];
static char*P(const char*s){int n=0;for(const char*r=rad;*r&&n<150;)pb[n++]=*r++;while(*s&&n<255)pb[n++]=*s++;pb[n]=0;return pb;}
static long num(const char*s){long v=0;int k=0;while(*s==' ')s++;while(*s>='0'&&*s<='9'&&k++<9)v=v*10+*s++-'0';return k?v:-1;}
static long leggi(const char*p){char b[24];int f=apri(P(p),O_RDONLY);if(f<0)return -1;long n=read(f,b,23);close(f);if(n<=0)return -1;b[n]=0;return num(b);}
static int scrivi(const char*p,const char*s){int n=0;while(s[n])n++;int f=apri(P(p),O_WRONLY);if(f<0)return -1;long r=write(f,s,n);close(f);return r==n?0:-1;}
static int esiste(const char*p){int f=apri(P(p),O_RDONLY);if(f<0)return 0;close(f);return 1;}
static void dico(const char*a,long v,const char*b){char m[200];int n=0;for(const char*s="GUARDIA: ";*s;)m[n++]=*s++;while(*a&&n<120)m[n++]=*a++;
 if(v>=0){char c[24];int k=0;do{c[k++]='0'+v%10;v/=10;}while(v);while(k)m[n++]=c[--k];}while(*b&&n<198)m[n++]=*b++;m[n++]='\n';if(kmsg>=0)(void)!write(kmsg,m,n);}
#define LAMP "/sys/class/gpio/gpio4/value"
#define VENT "/sys/class/gpio/gpio17/value"
static int spegni(void){scrivi(LAMP,"0");return leggi(LAMP)==0;}
static long caldo(void){long m=-1;char p[]="/sys/class/thermal/thermal_zone0/temp";for(int z=0;z<4;z++){p[31]='0'+z;long t=leggi(p);if(t>m)m=t;}return m<0?-1:m/1000;}
static int panno(void){char b[256];int f=apri(P("/run/schermo.log"),O_RDONLY);if(f<0)return 0;long n=read(f,b,255);close(f);for(long i=0;i+6<=n;i++)if(b[i]=='A'&&b[i+1]=='C'&&b[i+2]=='C'&&b[i+3]=='E'&&b[i+4]=='S'&&b[i+5]=='O')return 1;return 0;}
static void nutri(void){if(wd>=0)(void)!write(wd,".",1);}
static long resta(void){int g=-1;return ioctl(wd,WDIOC_GETTIMELEFT,&g)<0?-1:g;}
/* Misura del guardiano: conteggio residuo ogni 250 ms, con e senza cibo. Lampada spenta e ventola accesa. */
static void osserva(const char*n,int q,int meta){dico(n,-1,"");long t0=ora();for(int i=0;i<q;i++){long g=resta();spegni();dico("  resta s ",g,"");dico("    a ms ",ora()-t0,"");if(leggi(VENT)!=1||caldo()>=tmax)scrivi("/sys/class/gpio/gpio17/direction","high");dormi(250);if(meta)nutri();}}
static void misura(void){int t=4;dico("MISURA apertura",-1,"");spegni();
 osserva("1 senza cibo, tempo di fabbrica",12,0);nutri();osserva("2 dopo un pasto",4,0);
 dico("SETTIMEOUT esito 0=ok: ",ioctl(wd,WDIOC_SETTIMEOUT,&t)?1:0,"");osserva("3 dopo il cambio, senza cibo",12,0);
 nutri();osserva("4 dopo un pasto",12,0);osserva("5 con cibo ogni 250 ms",16,1);
 osserva("6 fame",120,0);nutri();osserva("7 un pasto e poi fame",60,0);}
static int corri(void){
 kmsg=apri(P("/dev/kmsg"),O_WRONLY);
 if(!esiste(LAMP))scrivi("/sys/class/gpio/export","4");
 scrivi("/sys/class/gpio/gpio4/direction","low");
 if(!esiste(VENT))scrivi("/sys/class/gpio/export","17");
 scrivi("/sys/class/gpio/gpio17/direction","high");
 int buono=0,t=4;
 wd=apri(P("/dev/watchdog"),O_WRONLY);
 if(mis&&wd>=0)misura();
 if(wd>=0){int r=ioctl(wd,WDIOC_SETTIMEOUT,&t);int g=0;int r2=ioctl(wd,WDIOC_GETTIMEOUT,&g);
#if defined PC || defined SIM   /* in simulazione il guardiano e' una coda con un lettore che riavvia */
  r=r2=0;g=t;
#endif
  buono=r==0&&r2==0&&g>=1&&g<=10;dico("guardiano hardware, scatta dopo s ",g,buono?"":" NON VALIDO");nutri();}
 else dico("guardiano hardware ASSENTE: lampada vietata",-1,"");
 int lok=spegni();dico("lampada spenta, verificata=",lok,"");priorita();
 long pres=-1,prest=0,inizio=ora(),accesa=0,usati=0,pronta=0,limite=0,fine=0,ultimo=0,sani=0;int guasto=0;
 for(;;){long o=ora();const char*err=0;long v=leggi(VENT),l=leggi(LAMP),c=caldo();
  if(v!=1)err="ventola non accesa";else if(c<0)err="temperatura illeggibile";else if(c>=tmax)err="troppo caldo";
  else if(l<0)err="stato lampada illeggibile";else if(l!=(accesa?1:0))err="lampada in stato inatteso";
  {long p=leggi("/run/presente");if(p>=0&&p!=pres){pres=p;prest=o;}}
  if(accesa&&limite>LUNGA*1000&&o-prest>FILO&&!esiste("/run/spegni")){dico("filo perso: spengo",-1,"");limite=0;}
  if(accesa&&(o-accesa>=limite||esiste("/run/spegni")||esiste("/run/fine"))||(accesa&&err)){
   int k=spegni();usati+=o-accesa;dico("LAMPADA SPENTA dopo ms ",o-accesa,k?" (verificata)":" NON VERIFICATA");accesa=0;pronta=o+raff*1000;volte--;if((volte<1||err||esiste("/run/fine"))&&!fine)fine=o+raff*1000;
   if(!k){dico("spegnimento non riuscito: riavvio subito",-1,"");guasto=2;}}
  if(err){spegni();scrivi("/sys/class/gpio/gpio17/direction","high");sani=0;if(!guasto){guasto=1;dico("GUASTO: ",-1,err);dico("gradi ",c,"");if(!fine||fine>o+raff*1000)fine=o+raff*1000;}}
  else sani++;
  if(esiste("/run/fine")&&!fine){spegni();dico("fine richiesta",-1,"");fine=o;}
  if(o-inizio>=durata*1000&&!accesa&&!fine){dico("tempo scaduto",-1,"");fine=o;}
  if(esiste("/run/accendi")&&!accesa){long s=leggi("/run/accendi");unlink(P("/run/accendi"));
   const char*no=!buono?"guardiano assente":guasto?"c'e' stato un guasto":fine?"prova in chiusura":o<pronta?"raffreddamento in corso":volte<1?"accensioni finite":sani<20?"controlli iniziati da poco":!panno()?"pannello senza immagine":c>=tmax-10?"gia' caldo":s<1?"durata non valida":s>LUNGA&&(!prest||o-prest>FILO)?"manca il filo (/run/presente)":0;
   if(no)dico("lampada RIFIUTATA: ",-1,no);
   else{if(s>lmax)s=lmax;unlink(P("/run/spegni"));nutri();accesa=ora();limite=s*1000;
    if(scrivi(LAMP,"1")||leggi(LAMP)!=1){spegni();accesa=0;dico("lampada: comando non riuscito",-1,"");}
    else dico("LAMPADA ACCESA per s ",s,"");}}
  if(guasto==2||(fine&&o>=fine&&!accesa)){spegni();dico("smetto di nutrire il guardiano: riavvio atteso entro 6 s",-1,"");
   for(int i=0;i<40;i++){dormi(500);if(leggi(LAMP)!=0)spegni();dico("resta s ",resta(),"");
#ifdef PC
    if(i>2)return 0;
#endif
   }
   dico("il guardiano NON e' scattato",-1,"");return 3;}   /* init riavvia con la lampada spenta */
  nutri();
  if(o-ultimo>=(accesa?10000:60000)||!ultimo){{ultimo=o;dico(accesa?"accesa, gradi ":"spenta, gradi ",c,v==1?" ventola 1":" ventola ?");}}
  {char s[80];int n=0;long r=accesa?(limite-(o-accesa))/1000:0;const char*a=accesa?"accesa ":guasto?"guasto ":fine?"chiusura ":"spenta ";while(*a)s[n++]=*a++;
   long q[2]={c<0?0:c,r};for(int i=0;i<2;i++){char d[12];int k=0;long z=q[i];do{d[k++]='0'+z%10;z/=10;}while(z&&k<11);while(k)s[n++]=d[--k];s[n++]=' ';}
   while(n<30)s[n++]=' ';s[n++]='\n';s[n]=0;scrivi("/run/guardia",s);}
  dormi(500);}}
static int avvia(int n,char**a){if(n>1)rad=a[1];if(n>6){if(a[6][0]=='m')mis=1;else{volte=num(a[6]);if(volte<1)volte=1;if(volte>1000)volte=1000;}}long*q[]={&lmax,&raff,&durata,&tmax};for(int i=0;i<4&&i+2<n;i++){long v=num(a[i+2]);if(v>=0)*q[i]=v;}
 if(lmax>TETTO)lmax=TETTO;
 if(tmax>75)tmax=75;
 return corri();}
#ifdef PC
int main(int n,char**a){return avvia(n,a);}
#else
void corpo(long*sp){sc(94,avvia(sp[0],(char**)(sp+1)),0,0,0,0,0);for(;;);}
__asm__(".globl _start\n_start: mov x0,sp\n b corpo\n");
#endif
