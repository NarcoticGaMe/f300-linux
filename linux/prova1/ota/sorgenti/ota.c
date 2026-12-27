/* ota: aggiornamenti con ritorno automatico. Gira sul proiettore, sia nella base sia nel sistema.
 *
 *   ota scegli FILE     all'avvio: sceglie la versione, la verifica e la mette in FILE. Stampa il posto (A/B)
 *   ota installa PACCO  verifica il pacco e lo scrive nel posto NON in uso, rilegge, poi lo mette "in prova"
 *   ota conferma POSTO  la versione in funzione sta bene: diventa definitiva
 *   ota torna           mette "in prova" l'altra versione
 *   ota verifica PACCO  solo controllo
 *   ota stato
 *
 * Partizione `recovery` (96 MiB):
 *    0 MiB  base: scelta, U-Boot, kernel, soccorso, questo programma. MAI scritta da qui
 *   40 MiB  due copie dello stato (a 40 e 40,5 MiB)
 *   41 MiB  posto A, 27 MiB        68 MiB  posto B, 27 MiB
 * Qualunque interruzione lascia intatta la versione in uso: lo stato cambia per ultimo, con una scrittura sola
 * nella copia piu' vecchia. Una versione in prova ha UN tentativo: se non viene confermata, al riavvio torna la precedente.
 * Uscite: 0 bene, 1 rifiutato o errore, 2 uso sbagliato, 3 nessuna versione buona (serve il soccorso) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <errno.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <linux/fs.h>
#include "monocypher.h"
#include "monocypher-ed25519.h"
#include "chiave.h"   /* static const uint8_t CHIAVE[32]: solo la parte pubblica */

#define MB (1u<<20)
#define PARTE (96ull*MB)
#define INIZIO 152651   /* settore di `recovery` sul nostro F300 */
#define STATO0 (40ull*MB)
#define STATO1 (40ull*MB+MB/2)
#define POSTO(p) ((p)?68ull*MB:41ull*MB)
#define GRANDE (27u*MB)
#define TESTA 4096u
#define PIENO (GRANDE-TESTA)
#ifndef VBASE
#define VBASE 1        /* versione della base: un pacco puo' chiederne una minima */
#endif
#define MACCHINA "F300-863LP3-V10"

/* tutto little-endian, come il chip e il PC. La firma copre i primi 256 byte */
struct testa{char magia[8];uint32_t formato,lungo,base_min,zero;uint64_t versione;char macchina[32];char nome[64];uint8_t impronta[64];uint8_t resto[64];uint8_t firma[64];};
_Static_assert(offsetof(struct testa,firma)==256,"testa");
struct stato{char magia[8];uint32_t numero;uint8_t attivo,confermato,tentato,motivo;uint8_t resto[16];uint8_t impronta[32];};
_Static_assert(sizeof(struct stato)==64,"stato");
enum{NIENTE,ANNULLATA,ROVINATA};
static const char*MOTIVI[]={"nessuno","la versione nuova non si e' confermata","la versione scelta era rovinata"};

static int dev=-1;static char err[200];static uint8_t*buf;   /* buf: un posto intero, allineato */
static int no(const char*f,...){va_list a;va_start(a,f);vsnprintf(err,sizeof err,f,a);va_end(a);return -1;}

#ifdef PROVA   /* taglio della corrente dopo OTA_TAGLIO blocchi da 4 KiB, l'ultimo scritto a meta' */
static long taglio=-1;
static ssize_t metti(int f,const void*b,size_t n,off_t o){
 for(size_t i=0;i<n;i+=4096){size_t k=n-i<4096?n-i:4096;if(taglio==0){uint8_t m[4096];memset(m,0xa5,4096);memcpy(m,(const char*)b+i,k/2);if(pwrite(f,m,k/2+k/4,o+i)<0){}_exit(99);}if(taglio>0)taglio--;if(pwrite(f,(const char*)b+i,k,o+i)!=(ssize_t)k)return -1;}
 return n;}
#else
#define metti pwrite
#endif

/* legge dal supporto, non dalla memoria di appoggio */
static int leggi(uint64_t o,void*b,size_t n){
 posix_fadvise(dev,o,n,POSIX_FADV_DONTNEED);
 for(size_t i=0;i<n;){ssize_t k=pread(dev,(char*)b+i,n-i,o+i);if(k<=0){if(k<0&&errno==EINTR)continue;return no("lettura non riuscita a %llu",(unsigned long long)(o+i));}i+=k;}
 return 0;}
/* l'unica funzione che scrive: solo stato e posti, mai la base */
static int scrivi(uint64_t o,const void*b,size_t n){
 int bene=(n==4096&&(o==STATO0||o==STATO1));for(int p=0;p<2;p++)if(o>=POSTO(p)&&o+n<=POSTO(p)+GRANDE)bene=1;
 if(!bene||o%4096||n%4096)return no("scrittura fuori dai posti consentiti");
 for(size_t i=0;i<n;){ssize_t k=metti(dev,(const char*)b+i,n-i,o+i);if(k<=0){if(k<0&&errno==EINTR)continue;return no("scrittura non riuscita a %llu",(unsigned long long)(o+i));}i+=k;}
 if(fsync(dev))return no("fsync");
 static uint8_t r[65536] __attribute__((aligned(4096)));
 for(size_t i=0;i<n;i+=sizeof r){size_t k=n-i<sizeof r?n-i:sizeof r;if(leggi(o+i,r,k))return -1;if(memcmp(r,(const char*)b+i,k))return no("riletto diverso a %llu",(unsigned long long)(o+i));}
 return 0;}

static long numero(const char*p){char b[32]={0};int f=open(p,O_RDONLY|O_CLOEXEC);if(f<0)return -1;ssize_t n=read(f,b,31);close(f);return n>0?atol(b):-1;}
static int apri(int scrive){
 char nome[300]="";
#ifdef PROVA
 const char*e=getenv("OTA_DEV");if(getenv("OTA_TAGLIO"))taglio=atol(getenv("OTA_TAGLIO"));if(e)snprintf(nome,sizeof nome,"%s",e);else
#endif
 {DIR*d=opendir("/sys/class/block");if(!d)return no("manca /sys");int quante=0;
  for(struct dirent*x;(x=readdir(d));){if(x->d_name[0]=='.')continue;char p[400],r[600];snprintf(p,sizeof p,"/sys/class/block/%s/uevent",x->d_name);FILE*f=fopen(p,"r");if(!f)continue;int si=0;while(fgets(r,sizeof r,f))if(!strcmp(r,"PARTNAME=recovery\n"))si=1;fclose(f);if(!si)continue;
   char a[400],b[400];snprintf(a,sizeof a,"/sys/class/block/%s/start",x->d_name);snprintf(b,sizeof b,"/sys/class/block/%s/size",x->d_name);
   if(numero(a)!=INIZIO||numero(b)!=(long)(PARTE/512)){closedir(d);return no("recovery in un posto inatteso: non tocco nulla");}
   quante++;snprintf(nome,sizeof nome,"/dev/%s",x->d_name);}
  closedir(d);if(quante!=1)return no("partizione recovery non trovata");}
 dev=open(nome,(scrive?O_RDWR:O_RDONLY)|O_CLOEXEC);if(dev<0)return no("non apro %s: %s",nome,strerror(errno));
 if(lseek(dev,0,SEEK_END)!=(off_t)PARTE)return no("grandezza inattesa");
 if(scrive&&flock(dev,LOCK_EX|LOCK_NB))return no("un altro aggiornamento e' in corso");
 return 0;}

/* --- stato --- */
static void sigilla(struct stato*s,uint8_t h[32]){crypto_blake2b(h,32,(uint8_t*)s,32);}
static int stato_letto(uint64_t o,struct stato*s){static uint8_t b[4096] __attribute__((aligned(4096)));if(leggi(o,b,4096))return 0;memcpy(s,b,sizeof *s);uint8_t h[32];sigilla(s,h);return !memcmp(s->magia,"F300STA1",8)&&!memcmp(h,s->impronta,32)&&s->attivo<2&&s->confermato<2&&s->tentato<2;}
/* torna quale copia vale (0/1), -1 se nessuna */
static int stato_leggi(struct stato*s){struct stato a[2];int v[2]={stato_letto(STATO0,&a[0]),stato_letto(STATO1,&a[1])};int c=v[0]&&v[1]?((int32_t)(a[1].numero-a[0].numero)>0):v[0]?0:v[1]?1:-1;
 if(c<0){memset(s,0,sizeof *s);memcpy(s->magia,"F300STA1",8);s->confermato=1;}else *s=a[c];return c;}
static int stato_scrivi(struct stato*s){struct stato v;int c=stato_leggi(&v);static uint8_t b[4096] __attribute__((aligned(4096)));s->numero=v.numero+1;sigilla(s,s->impronta);memset(b,0,4096);memcpy(b,s,sizeof *s);return scrivi(c==0?STATO1:STATO0,b,4096);}

/* --- pacchi --- */
static int testa_buona(const uint8_t*b,struct testa*t){
 memcpy(t,b,sizeof *t);
 if(memcmp(t->magia,"F300OTA1",8))return no("non e' un pacco per il proiettore");
 if(crypto_ed25519_check(t->firma,CHIAVE,b,256))return no("firma non valida");
 if(t->formato!=1)return no("formato sconosciuto");
 if(strncmp(t->macchina,MACCHINA,32))return no("pacco per un'altra macchina");
 if(!t->lungo||t->lungo>PIENO)return no("grandezza non valida");
 if(t->base_min>VBASE)return no("serve una base piu' nuova: va installata col cavo");
 t->nome[63]=0;for(char*p=t->nome;*p;p++)if(*p<32||*p>126)return no("nome non valido");
 return 0;}
static int corpo_buono(const struct testa*t,const uint8_t*d){uint8_t h[64];crypto_blake2b(h,64,d,t->lungo);return memcmp(h,t->impronta,64)?no("contenuto rovinato"):0;}
/* legge e verifica un posto intero in buf */
static int posto_buono(int p,struct testa*t){if(leggi(POSTO(p),buf,TESTA)||testa_buona(buf,t))return -1;if(leggi(POSTO(p)+TESTA,buf+TESTA,t->lungo))return -1;return corpo_buono(t,buf+TESTA);}
static int pacco_buono(const char*n,struct testa*t){int f=open(n,O_RDONLY|O_CLOEXEC);struct stat s;if(f<0)return no("non apro %s",n);if(fstat(f,&s)||!S_ISREG(s.st_mode)||s.st_size<=TESTA||s.st_size>GRANDE){close(f);return no("grandezza del pacco non valida");}
 for(off_t i=0;i<s.st_size;){ssize_t k=read(f,buf+i,s.st_size-i);if(k<=0){close(f);return no("pacco illeggibile");}i+=k;}
 close(f);if(testa_buona(buf,t))return -1;if((uint64_t)s.st_size!=(uint64_t)TESTA+t->lungo)return no("pacco incompleto");return corpo_buono(t,buf+TESTA);}

/* la lampada deve essere spenta: lo dice la guardia. Senza guardia non si scrive */
static int spenta(void){const char*n="/run/guardia";
#ifdef PROVA
 if(getenv("OTA_GUARDIA"))n=getenv("OTA_GUARDIA");
#endif
 char b[64]={0};int f=open(n,O_RDONLY|O_CLOEXEC);if(f<0)return 0;ssize_t k=read(f,b,63);close(f);return k>=7&&!strncmp(b,"spenta ",7);}

static int c_scegli(const char*uscita){
 int scrive=1;if(apri(1)){scrive=0;if(dev>=0){close(dev);dev=-1;}if(apri(0))return 3;}
 struct stato s;struct testa t;stato_leggi(&s);int p=s.attivo;
 if(!s.confermato){
  int torna=s.tentato;                       /* ha gia' avuto il suo tentativo e non si e' confermata */
  if(!torna){s.tentato=1;if(!scrive||stato_scrivi(&s))torna=1;}   /* se non posso ricordarmelo, non la provo */
  if(torna){s.attivo^=1;s.confermato=1;s.tentato=0;s.motivo=ANNULLATA;if(scrive)(void)stato_scrivi(&s);p=s.attivo;}}
 if(posto_buono(p,&t)){
  fprintf(stderr,"posto %c: %s\n",'A'+p,err);p^=1;if(posto_buono(p,&t)){fprintf(stderr,"posto %c: %s\n",'A'+p,err);return 3;}
  s.attivo=p;s.confermato=1;s.tentato=0;s.motivo=ROVINATA;if(scrive)(void)stato_scrivi(&s);}
 int f=open(uscita,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600);if(f<0){no("non scrivo %s",uscita);return 3;}
 for(uint32_t i=0;i<t.lungo;){ssize_t k=write(f,buf+TESTA+i,t.lungo-i);if(k<=0){close(f);no("memoria piena");return 3;}i+=k;}
 close(f);printf("%c\n",'A'+p);fprintf(stderr,"avvio %s dal posto %c%s\n",t.nome,'A'+p,s.confermato?"":" IN PROVA");return 0;}

static int c_installa(const char*n){
 struct testa t,q;struct stato s;if(pacco_buono(n,&t))return 1;if(!spenta()){no("lampada non spenta: riprova a lampada spenta");return 1;}
 if(apri(1))return 1;stato_leggi(&s);if(!s.confermato){no("l'ultima versione e' ancora in prova: aspetta due minuti");return 1;}
 int p=s.attivo^1;uint64_t o=POSTO(p);static uint8_t z[TESTA] __attribute__((aligned(4096)));
 uint8_t*altro=0;if(posix_memalign((void**)&altro,4096,GRANDE)){no("memoria");return 1;}   /* il pacco resta in `altro`, buf serve a rileggere */
 uint32_t tutto=(TESTA+t.lungo+4095)&~4095u;memset(altro,0,GRANDE);memcpy(altro,buf,TESTA+t.lungo);
 printf("scrivo %s nel posto %c\n",t.nome,'A'+p);fflush(stdout);
 if(scrivi(o,z,TESTA))return 1;                                      /* prima il posto diventa non valido */
 for(uint32_t i=TESTA;i<tutto;i+=MB){if(!spenta()){no("lampada accesa durante la scrittura: mi fermo, resta la versione di prima");return 1;}uint32_t k=tutto-i<MB?tutto-i:MB;if(scrivi(o+i,altro+i,k))return 1;}
 if(scrivi(o,altro,TESTA))return 1;                                  /* poi la testa firmata */
 if(posto_buono(p,&q)||memcmp(&t,&q,sizeof t)){if(!err[0])no("riletto diverso");return 1;}
 s.attivo=p;s.confermato=0;s.tentato=0;s.motivo=NIENTE;if(stato_scrivi(&s))return 1;   /* e solo alla fine si cambia versione */
 printf("scritto e riletto. Al prossimo avvio parte %s, in prova\n",t.nome);return 0;}

static int c_conferma(const char*p){
 if(strcmp(p,"A")&&strcmp(p,"B")){no("posto?");return 2;}
 struct stato s;if(apri(1))return 1;stato_leggi(&s);if(s.attivo!=p[0]-'A'){no("la versione in funzione non e' quella attiva");return 1;}
 if(s.confermato){puts("gia' confermata");return 0;}
 if(!s.tentato){no("versione non ancora avviata");return 1;}
 s.confermato=1;s.tentato=0;s.motivo=NIENTE;if(stato_scrivi(&s))return 1;puts("confermata");return 0;}
static int c_torna(void){
 struct stato s;struct testa t;if(!spenta()){no("lampada non spenta");return 1;}
 if(apri(1))return 1;stato_leggi(&s);if(!s.confermato){no("versione in prova: basta riavviare per tornare indietro");return 1;}
 if(posto_buono(s.attivo^1,&t))return 1;
 s.attivo^=1;s.confermato=0;s.tentato=0;s.motivo=NIENTE;if(stato_scrivi(&s))return 1;printf("al prossimo avvio parte %s, in prova\n",t.nome);return 0;}
static int c_stato(void){
 struct stato s;struct testa t;if(apri(0))return 1;int c=stato_leggi(&s);printf("base %d, stato %s\n",VBASE,c<0?"mai scritto":s.confermato?"confermato":s.tentato?"in prova, in funzione":"in prova dal prossimo avvio");
 for(int p=0;p<2;p++){if(posto_buono(p,&t))printf("%c%c %s\n",'A'+p,s.attivo==p?'*':' ',err);else{printf("%c%c %s, versione %llu, impronta ",'A'+p,s.attivo==p?'*':' ',t.nome,(unsigned long long)t.versione);for(int i=0;i<8;i++)printf("%02x",t.impronta[i]);puts("");}}
 if(s.motivo&&s.motivo<3)printf("ultimo ritorno: %s\n",MOTIVI[s.motivo]);return 0;}

int main(int n,char**a){
 const char*c=n>1?a[1]:"";struct testa t;int r=2;
 if(posix_memalign((void**)&buf,4096,GRANDE)){fprintf(stderr,"ota: memoria\n");return !strcmp(c,"scegli")?3:1;}
 if(n==3&&!strcmp(c,"scegli"))r=c_scegli(a[2]);
 else if(n==3&&!strcmp(c,"installa"))r=c_installa(a[2]);
 else if(n==3&&!strcmp(c,"conferma"))r=c_conferma(a[2]);
 else if(n==3&&!strcmp(c,"verifica")){r=pacco_buono(a[2],&t)?1:0;if(!r)printf("firma e contenuto buoni: %s, versione %llu\n",t.nome,(unsigned long long)t.versione);}
 else if(n==2&&!strcmp(c,"torna"))r=c_torna();
 else if(n==2&&!strcmp(c,"stato"))r=c_stato();
 else no("uso: ota scegli FILE | installa PACCO | conferma A|B | torna | verifica PACCO | stato");
 if(r&&err[0])fprintf(stderr,"ota: %s\n",err);return r;}
