/* Tono breve e basso: suono SCHEDA DISPOSITIVO [ampiezza 0..3000]. 0,6 s a 440 Hz, 48 kHz stereo 16 bit. Nessuna libreria. */
#include <stddef.h>
#ifdef PC
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <string.h>
#include <stdlib.h>
#define apri(p) open(p,O_RDWR|O_NONBLOCK)
#else
#endif
#include <linux/ioctl.h>
#include <sound/asound.h>
#ifndef PC
static long sc(long n,long a,long b,long c,long d){register long x8 __asm__("x8")=n,x0 __asm__("x0")=a,x1 __asm__("x1")=b,x2 __asm__("x2")=c,x3 __asm__("x3")=d;
 __asm__ volatile("svc 0":"+r"(x0):"r"(x8),"r"(x1),"r"(x2),"r"(x3):"memory","cc");return x0;}
void *memset(void*d,int c,size_t n){char*p=d;while(n--)*p++=c;return d;}
#define apri(p) sc(56,-100,(long)(p),2,0)
#define ioctl(f,r,p) sc(29,f,r,(long)(p),0)
#define write(f,b,n) sc(64,f,(long)(b),n,0)
#endif
static void dico(const char*s){int n=0;while(s[n])n++;(void)!write(1,s,n);}
#define M(p,i) p.masks[(i)-SNDRV_PCM_HW_PARAM_FIRST_MASK].bits[0]
#define I(p,i) p.intervals[(i)-SNDRV_PCM_HW_PARAM_FIRST_INTERVAL]
static short b[2*1024];
__attribute__((used)) static volatile long pieno=1; /* .data non vuota, vedi schermo.c */
static int suona(int c,int d,int amp){
 char p[]="/dev/snd/pcmC0D0p";p[13]='0'+c;p[15]='0'+d;int f=apri(p);if(f<0){dico("suono: scheda non apribile\n");return 1;}
 struct snd_pcm_hw_params h;memset(&h,0,sizeof h);
 for(int i=0;i<=SNDRV_PCM_HW_PARAM_LAST_MASK-SNDRV_PCM_HW_PARAM_FIRST_MASK;i++)for(int k=0;k<8;k++)h.masks[i].bits[k]=~0u;
 for(int i=0;i<=SNDRV_PCM_HW_PARAM_LAST_INTERVAL-SNDRV_PCM_HW_PARAM_FIRST_INTERVAL;i++){h.intervals[i].min=0;h.intervals[i].max=~0u;}
 h.rmask=~0u;h.info=~0u;
 M(h,SNDRV_PCM_HW_PARAM_ACCESS)=1u<<SNDRV_PCM_ACCESS_RW_INTERLEAVED;M(h,SNDRV_PCM_HW_PARAM_FORMAT)=1u<<SNDRV_PCM_FORMAT_S16_LE;M(h,SNDRV_PCM_HW_PARAM_SUBFORMAT)=1;
 h.masks[0].bits[1]=h.masks[1].bits[1]=h.masks[2].bits[1]=0;
#define FISSO(q,v) I(h,q).min=I(h,q).max=v;I(h,q).integer=1
 FISSO(SNDRV_PCM_HW_PARAM_CHANNELS,2);FISSO(SNDRV_PCM_HW_PARAM_RATE,48000);FISSO(SNDRV_PCM_HW_PARAM_PERIOD_SIZE,1024);FISSO(SNDRV_PCM_HW_PARAM_PERIODS,4);
 if(ioctl(f,SNDRV_PCM_IOCTL_HW_PARAMS,&h)<0){dico("suono: formato rifiutato\n");return 2;}
 if(ioctl(f,SNDRV_PCM_IOCTL_PREPARE,0)<0){dico("suono: prepare fallito\n");return 3;}
 int tot=0,fatti=0;long x=0,y=1<<14; /* oscillatore: 2*sin(pi*440/48000)=0.05759 */
 for(int g=0;g<28;g++){for(int i=0;i<1024;i++){x+=y*59/1024;y-=x*59/1024;int e=tot<2400?tot:tot>26272?28672-tot:2400;if(e>2400)e=2400;tot++;b[2*i]=b[2*i+1]=(short)(x*amp/16384*e/2400);}
  struct snd_xferi q={0,b,1024};long r=ioctl(f,SNDRV_PCM_IOCTL_WRITEI_FRAMES,&q);
#ifdef PC
  while(r<0){usleep(5000);r=ioctl(f,SNDRV_PCM_IOCTL_WRITEI_FRAMES,&q);if(g>27)break;}
#endif
  if(r>=0)fatti++;}
 ioctl(f,SNDRV_PCM_IOCTL_DRAIN,0);dico(fatti==28?"suono: riuscito\n":"suono: incompleto\n");return fatti!=28;}
#ifdef PC
int main(int n,char**a){return suona(atoi(a[1]),atoi(a[2]),n>3?atoi(a[3]):0);}
#else
void corpo(long*sp){char**a=(char**)(sp+1);int amp=700;if(sp[0]>3){amp=0;for(char*s=a[3];*s>='0'&&*s<='9';)amp=amp*10+*s++-'0';if(amp>3000)amp=3000;}
 sc(94,sp[0]<3?9:suona(a[1][0]-'0',a[2][0]-'0',amp),0,0,0);for(;;);}
__asm__(".globl _start\n_start: mov x0,sp\n b corpo\n");
#endif
