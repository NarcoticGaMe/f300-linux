/* pannello: avvio del pannello LCD, copiato mossa per mossa dal bootloader originale (vedi strumenti/emula_pannello.py).
 * GPIO via sysfs: enable 5 (attivo basso), reset 112, cs 107, sdi 108, scl 111. La lampada NON si tocca.
 * Uso: pannello            avvia; stampa l'ID letto
 *      pannello traccia ID stampa le mosse (per il confronto sul PC) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include "pannello.h"
enum{EN,RS,CS,SDI,SCL,NL};static const int num[NL]={5,112,107,108,111};static const char*nome[NL]={"enable","reset","cs","sdi","scl"};
static int fv[NL],fd[NL],traccia,finto,letti,errori;static long acc;
static void scarica(void){if(acc){printf("us %ld\n",acc);acc=0;}}
static void us(long n){if(traccia)acc+=n;else usleep(n);}
static void scrivi(int f,const char*s){if(write(f,s,strlen(s))<0)errori++;}
static void metti(int l,int v){if(traccia){scarica();printf("%s %d\n",nome[l],v);return;}scrivi(fv[l],(l==EN?!v:v)?"1":"0");}
static void ingresso(void){if(traccia){scarica();puts("sdi-dir 4");}else scrivi(fd[SDI],"in");}
static void uscita(void){if(traccia){scarica();puts("sdi-dir 2");}else scrivi(fd[SDI],"low");}
static int leggi(void){char c='0';if(traccia){scarica();puts("leggi sdi");return finto>>(15-letti++)&1;}lseek(fv[SDI],0,SEEK_SET);if(read(fv[SDI],&c,1)!=1)errori++;return c=='1';}
static void byte(int b){for(int i=0;i<8;i++,b<<=1){metti(SDI,b>>7&1);metti(SCL,0);us(1);metti(SCL,1);us(1);}}
static void apri(int l){char p[64],s[8];sprintf(s,"%d",num[l]);sprintf(p,"/sys/class/gpio/gpio%d/direction",num[l]);
 if(access(p,F_OK)){int f=open("/sys/class/gpio/export",O_WRONLY);if(f<0||write(f,s,strlen(s))<0){fprintf(stderr,"pannello: piedino %s occupato: %s\n",nome[l],strerror(errno));exit(2);}close(f);}
 fd[l]=open(p,O_WRONLY);sprintf(p,"/sys/class/gpio/gpio%d/value",num[l]);fv[l]=open(p,O_RDWR);if(fd[l]<0||fv[l]<0){perror("pannello");exit(2);}
 scrivi(fd[l],l==EN||l==RS?"low":"high");}
int main(int n,char**a){
 if(n>2&&!strcmp(a[1],"traccia")){traccia=1;finto=strtol(a[2],0,16);}else for(int i=0;i<NL;i++)apri(i);
 /* 26/12: dopo un blocco con lo schermo acceso il pannello puo' restare incantato (ID ffff). Il reset non basta: si toglie enable, tutto basso per 12 s */
 int id=0;for(int giro=0;giro<3;giro++){if(giro){printf("pannello: ID %04x, non risponde: lo spengo 12 s\n",id);fflush(stdout);metti(EN,0);metti(RS,0);metti(CS,0);metti(SDI,0);metti(SCL,0);us(12000000);metti(SCL,1);metti(CS,1);}
 metti(EN,1);us(20000);metti(RS,1);us(10000);metti(RS,0);metti(CS,1);
 metti(SCL,0);us(1);metti(CS,0);byte(0xf2);byte(0x4c);byte(2);byte(4);
 id=0;for(int i=0;i<16;i++){metti(SCL,0);us(1);metti(SCL,1);us(1);ingresso();id=id<<1|leggi();}
 metti(CS,1);us(1);metti(SCL,1);uscita();metti(RS,1);us(10000);metti(RS,0);us(10000);metti(RS,1);us(10000);
 if(traccia||(id!=0xffff&&id))break;}
 int ta=id==0x7003||id==3||(!traccia&&(id==0xffff||!id));   /* muto anche dopo 2 tentativi: questo esemplare e' di tipo A */if(!traccia)printf("pannello: ID %04x, tipo %s\n",id,ta?"A":"B");
 for(const unsigned char*p=ta?tipo_a:tipo_b;*p!=255;){if(!*p){us(p[1]*1000);p+=2;continue;}
  if(ta){metti(SCL,0);us(1);}metti(CS,0);for(int k=1;k<=*p;k++)byte(p[k]);metti(CS,1);p+=*p+1;}
 scarica();if(!traccia)printf("pannello: %s\n",errori?"ERRORI":"fatto");return errori!=0;}
