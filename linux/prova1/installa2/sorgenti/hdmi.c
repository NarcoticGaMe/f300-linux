/* hdmi: mostra sul pannello quello che arriva dall'ingresso HDMI, con audio. V4L2 (RK628 -> ISP) + DRM + ALSA grezzo, statico.
 * Uso: hdmi [-t S] [-vol 0..100] [-muto] [-pieno] [-edid FILE] [-info] [-novideo]
 * -stato FILE: ogni mezzo secondo scrive 'attesa N' o 'vivo N' (N = immagini mostrate). -toni FILE: suona quello che ci trova
 *   (cifra = beep acuti, 'b' = tono basso lungo) e lo cancella: serve alla prova senza cavo, dove nessuno legge lo schermo.
 * -isp: l'immagine viene rimpicciolita dall'ISP invece che dal pannello. -trapezio FILE: vedi trapezio.h (di solito insieme a -isp).
 * Senza copie: la memoria riempita dall'ISP viene mostrata direttamente. La EDID va solo nella RAM del ricevitore: sparisce allo spegnimento.
 * HDCP: non si tocca. Se la sorgente non manda un contenuto protetto, qui si vede nero o il suo avviso. */
#define _GNU_SOURCE
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <time.h>
#include <poll.h>
#include <dirent.h>
#include <pthread.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/videodev2.h>
#include <linux/v4l2-subdev.h>
#include <linux/media-bus-format.h>
#include <sound/asound.h>
#include <xf86drm.h>
#include <xf86drmMode.h>
#include <drm_fourcc.h>
#include <linux/dma-buf.h>
#ifdef FINTO
int finto_ioctl(int,unsigned long,...);int finto_open(const char*,int,...);int finto_poll(struct pollfd*,nfds_t,int);
#define ioctl finto_ioctl
#define open finto_open
#define poll finto_poll
#define drmIoctl finto_ioctl
#endif
#define DICO(...) do{fprintf(stderr,"hdmi: " __VA_ARGS__);fputc('\n',stderr);}while(0)
#define ZERO(x) memset(&(x),0,sizeof(x))
#define N 6
static volatile sig_atomic_t basta;static void ferma(int s){(void)s;basta=1;}
static double adesso(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static void dormi(double s){struct timespec t={(time_t)s,(long)((s-(time_t)s)*1e9)};nanosleep(&t,NULL);}

/* ---------- trovare i pezzi per nome ---------- */
static int cerca(const char*chiave,const char*prefisso){DIR*d=opendir("/sys/class/video4linux");struct dirent*e;int f=-1;if(!d)return -1;
 while(f<0&&(e=readdir(d))){if(strncmp(e->d_name,prefisso,strlen(prefisso)))continue;char p[300],n[80]="";snprintf(p,300,"/sys/class/video4linux/%s/name",e->d_name);FILE*q=fopen(p,"r");if(!q)continue;if(!fgets(n,80,q))n[0]=0;fclose(q);
  if(strstr(n,chiave)){snprintf(p,300,"/dev/%s",e->d_name);f=open(p,O_RDWR|O_CLOEXEC);if(f<0)DICO("%s: %s",p,strerror(errno));}}
 closedir(d);return f;}

/* ---------- pannello ---------- */
static int dfd=-1;static uint32_t crtc,conn,piano,crtc_i,tela;static drmModeModeInfo modo;static int pieno,cornice,isprid;
static int apri_schermo(void){for(int k=0;k<2;k++){char n[32];snprintf(n,32,"/dev/dri/card%d",k);dfd=open(n,O_RDWR|O_CLOEXEC);if(dfd<0)continue;drmModeRes*r=drmModeGetResources(dfd);if(!r){close(dfd);dfd=-1;continue;}
  for(int i=0;i<r->count_connectors&&!crtc;i++){drmModeConnector*c=drmModeGetConnector(dfd,r->connectors[i]);if(!c)continue;if(c->connection==DRM_MODE_CONNECTED&&c->count_modes)for(int e=0;e<c->count_encoders&&!crtc;e++){drmModeEncoder*en=drmModeGetEncoder(dfd,c->encoders[e]);if(!en)continue;
     for(int j=0;j<r->count_crtcs;j++)if(en->possible_crtcs>>j&1){crtc=r->crtcs[j];crtc_i=j;conn=c->connector_id;modo=c->modes[0];break;}drmModeFreeEncoder(en);}drmModeFreeConnector(c);}
  drmModeFreeResources(r);if(crtc)break;close(dfd);dfd=-1;}
 if(dfd<0){DICO("nessuno schermo");return -1;}
 struct drm_mode_create_dumb c={.width=modo.hdisplay,.height=modo.vdisplay,.bpp=32};if(drmIoctl(dfd,DRM_IOCTL_MODE_CREATE_DUMB,&c)||drmModeAddFB(dfd,c.width,c.height,24,32,c.pitch,c.handle,&tela)){DICO("tela nera: %s",strerror(errno));return -1;}
 struct drm_mode_map_dumb m={.handle=c.handle};if(!drmIoctl(dfd,DRM_IOCTL_MODE_MAP_DUMB,&m)){void*p=mmap(0,c.size,PROT_READ|PROT_WRITE,MAP_SHARED,dfd,m.offset);if(p!=MAP_FAILED){memset(p,cornice?255:0,c.size);munmap(p,c.size);}}
 if(drmModeSetCrtc(dfd,crtc,tela,0,0,&conn,1,&modo)){DICO("schermo rifiutato: %s",strerror(errno));return -1;}
 drmModePlaneRes*r=drmModeGetPlaneResources(dfd);for(uint32_t i=0;r&&i<r->count_planes&&!piano;i++){drmModePlane*p=drmModeGetPlane(dfd,r->planes[i]);if(!p)continue;if((p->possible_crtcs>>crtc_i&1)&&!p->fb_id)for(uint32_t f=0;f<p->count_formats;f++)if(p->formats[f]==DRM_FORMAT_NV12){piano=p->plane_id;break;}drmModeFreePlane(p);}
 if(r)drmModeFreePlaneResources(r);if(!piano){DICO("nessun piano NV12 libero");return -1;}DICO("schermo %s",modo.name);return 0;}

/* ---------- audio: ingresso scheda 1 -> altoparlante scheda 0 ---------- */
static int volume=20,muto;static const char*ftoni,*fstato;static volatile int inbeep;static long asalti,adoppi,aerr;static double aritardo;static int aattivo;
#define PER 256
static int apri_pcm(int scheda,int cattura,int periodi){char n[40];snprintf(n,40,"/dev/snd/pcmC%dD0%c",scheda,cattura?'c':'p');int f=open(n,O_RDWR|O_NONBLOCK|O_CLOEXEC);if(f<0){DICO("audio %s: %s",n,strerror(errno));return -1;}
 struct snd_pcm_hw_params h;ZERO(h);for(int i=0;i<=SNDRV_PCM_HW_PARAM_LAST_MASK-SNDRV_PCM_HW_PARAM_FIRST_MASK;i++)memset(h.masks[i].bits,255,32);
 for(int i=0;i<=SNDRV_PCM_HW_PARAM_LAST_INTERVAL-SNDRV_PCM_HW_PARAM_FIRST_INTERVAL;i++)h.intervals[i].max=~0u;h.rmask=h.info=~0u;
#define MA(i,v) do{memset(h.masks[(i)-SNDRV_PCM_HW_PARAM_FIRST_MASK].bits,0,32);h.masks[(i)-SNDRV_PCM_HW_PARAM_FIRST_MASK].bits[0]=1u<<(v);}while(0)
#define IN(i,v) do{struct snd_interval*q=&h.intervals[(i)-SNDRV_PCM_HW_PARAM_FIRST_INTERVAL];q->min=q->max=(v);q->integer=1;}while(0)
 MA(SNDRV_PCM_HW_PARAM_ACCESS,SNDRV_PCM_ACCESS_RW_INTERLEAVED);MA(SNDRV_PCM_HW_PARAM_FORMAT,SNDRV_PCM_FORMAT_S16_LE);MA(SNDRV_PCM_HW_PARAM_SUBFORMAT,0);
 IN(SNDRV_PCM_HW_PARAM_CHANNELS,2);IN(SNDRV_PCM_HW_PARAM_RATE,48000);IN(SNDRV_PCM_HW_PARAM_PERIOD_SIZE,PER);IN(SNDRV_PCM_HW_PARAM_PERIODS,periodi);
 if(ioctl(f,SNDRV_PCM_IOCTL_HW_PARAMS,&h)||ioctl(f,SNDRV_PCM_IOCTL_PREPARE)){DICO("audio %s rifiutato: %s",n,strerror(errno));close(f);return -1;}return f;}
static void scrivi_pcm(int p,int16_t*b,int n){int g=0;while(n>0&&!basta&&g++<400){struct snd_xferi x={0,b,n};if(ioctl(p,SNDRV_PCM_IOCTL_WRITEI_FRAMES,&x)<0){if(errno==EAGAIN)dormi(.003);else ioctl(p,SNDRV_PCM_IOCTL_PREPARE);continue;}b+=2*x.result;n-=x.result;}}
static void tono(int p,int hz,int ms){static int16_t b[2*PER];int tot=48*ms;double f=0,df=2*3.14159265*hz/48000;for(int k=0;k<tot;k+=PER){for(int i=0;i<PER;i++){double e=1;if(!hz||k+i>=tot)e=0;else if(k+i<240)e=(k+i)/240.;else if(tot-k-i<240)e=(tot-k-i)/240.;
   /* seno approssimato: niente libreria matematica */ double x=f/3.14159265;x=x>1?x-2:x;double y=4*x*(1-(x<0?-x:x));f+=df;if(f>=2*3.14159265)f-=2*3.14159265;b[2*i]=b[2*i+1]=(int16_t)(y*e*900);}scrivi_pcm(p,b,PER);}}
static int suona_toni(int p){if(!ftoni)return 0;int f=open(ftoni,O_RDONLY|O_CLOEXEC);if(f<0)return 0;char b[16]={0};int n=read(f,b,15);close(f);unlink(ftoni);if(n<=0)return 0;ioctl(p,SNDRV_PCM_IOCTL_PREPARE);
 for(int i=0;i<n;i++){if(b[i]>='1'&&b[i]<='9')for(int k=0;k<b[i]-'0';k++){tono(p,880,130);tono(p,0,130);}else if(b[i]=='b'){tono(p,330,600);tono(p,0,150);}}DICO("toni: %.15s",b);return 1;}
static float aguad;
/* Livello dell'audio in ingresso (solo numeri, nessun suono salvato). Volume a caldo: numero 0..100 in /run/hdmi.vol, sale di 1 punto ogni ~20 ms. */
static double lsom[2];static long lnum,lzero;static int lpic[2];static uint32_t lbit;static int volora=-1;static uint32_t limp[64];static unsigned lgiro;static long lblo,lrip;static int lpasso;
static void livello(const int16_t*b,int n){for(int i=0;i<n;i++)for(int k=0;k<2;k++){int v=b[2*i+k];lsom[k]+=(double)v*v;if(abs(v)>lpic[k])lpic[k]=abs(v);lbit|=(uint16_t)v;if(!v)lzero++;}lnum+=n;
 {uint32_t h=2166136261u,z=0;for(int i=0;i<2*n;i++){h=(h^(uint16_t)b[i])*16777619u;z|=(uint16_t)b[i];}lblo++;if(z)for(int k=1;k<64;k++)if(limp[(lgiro-k)&63]==h){lrip++;lpasso=k;break;}limp[lgiro++&63]=z?h:0;} /* blocchi identici a uno dei 63 precedenti = memoria vecchia riletta */
 if(lnum>=240000){DICO("livello ingresso: picco %d/%d, RMS %.0f/%.0f su 32767, campioni a zero %ld%%, bit usati %04x, blocchi ripetuti %ld su %ld (distanza %d), volume %d%%, freno %.2f, coda %.0f ms, vuoti %ld, saltati %ld",lpic[0],lpic[1],sqrt(lsom[0]/lnum),sqrt(lsom[1]/lnum),lzero*50/lnum,lbit,lrip,lblo,lpasso,volora,aguad,aritardo,adoppi,asalti);lrip=lblo=0;lpasso=0;lsom[0]=lsom[1]=0;lpic[0]=lpic[1]=0;lnum=lzero=0;lbit=0;}}
static void volume_vivo(void){static int g;if(!(g++&63)){FILE*q=fopen("/run/hdmi.vol","r");int v;if(q){if(fscanf(q,"%d",&v)==1&&v>=0&&v<=100)volume=v;fclose(q);}}
 if(volora<0)volora=0;if(!(g&3)){if(volora<volume)volora++;else if(volora>volume)volora=volume;}}
/* Convertitore: il ritmo in ingresso lo decide la sorgente (44,1 o 48 kHz), quello in uscita e' sempre 48 kHz. Il passo segue anche la coda, cosi' i due orologi non si allontanano. */
#define META (4*PER)
#define TETTOA 16000   /* picco massimo in uscita, meta' scala: niente audio distorto nel piccolo altoparlante (26/12: picchi ~23000) */
static double abase;static float ast[2*(PER+4)];static double afase;static float aguad=1;static double acoda;
static int converti(const int16_t*b,int n,int16_t*u){for(int i=0;i<2*n;i++)ast[6+i]=b[i];double e=(acoda-META)/META*.004;if(e>.004)e=.004;if(e<-.004)e=-.004;double passo=abase/48000*(1+e);int k=0;float g=volora/100.f,pic=0;static float t[2*PER*3];
 for(;afase<n&&k<PER*3;afase+=passo,k++){int i=(int)afase;float f=(float)(afase-i);for(int c=0;c<2;c++){const float*q=ast+2*i+c;float a=q[0],x=q[2],y=q[4],z=q[6];float v=(x+.5f*f*(y-a+f*(2*a-5*x+4*y-z+f*(3*(x-y)+z-a))))*g;t[2*k+c]=v;v=v<0?-v:v;if(v>pic)pic=v;}}
 afase-=n;memmove(ast,ast+2*n,6*sizeof*ast);
 float vuole=pic*1.f>TETTOA?TETTOA/pic:1,da=aguad;if(vuole<aguad)aguad=vuole;else{aguad+=(vuole-aguad)*.01f;}   /* scende subito, risale in circa mezzo secondo */
 for(int i=0;i<k;i++){float h=i<32?da+(aguad-da)*i/32:aguad;for(int c=0;c<2;c++){float v=t[2*i+c]*h;u[2*i+c]=v>TETTOA?TETTOA:v<-TETTOA?-TETTOA:(int16_t)v;}}return k;}
/* Amplificatore dell'altoparlante: piedino 116, ALTO = acceso. Lo alza il kernel quando l'uscita audio riparte (dummy_digital_mute) e lo abbassa quando crede inserite le cuffie (headsetobserve_work):
 * il 26/12, con audio forte, il rilevatore scattava a vuoto e il suono spariva. Ora il rilevatore e' tolto dall'albero dei dispositivi; ma senza di lui il kernel non conosce piu' il piedino e non lo alza: lo alza questo programma, e lo ricontrolla ogni mezzo secondo. */
static void piedino_su(void){FILE*q=fopen("/sys/class/gpio/gpio116/value","r");if(q){fclose(q);return;}q=fopen("/sys/class/gpio/export","w");if(q){fputs("116",q);fclose(q);}}
static void ampli(const char*v){FILE*q=fopen("/sys/class/gpio/gpio116/direction","w");if(q){fputs(v,q);fclose(q);}}
static int acceso(void){char v=0;FILE*q=fopen("/sys/class/gpio/gpio116/value","r");if(!q)return -1;v=fgetc(q);fclose(q);return v=='1'?1:v=='0'?0:-1;}
static void risveglia(int*p,const char*perche){if(*p>=0){ioctl(*p,SNDRV_PCM_IOCTL_DROP);close(*p);dormi(.05);}*p=apri_pcm(0,0,8);ampli("high");acoda=META;DICO("altoparlante acceso (%s), amplificatore %s",perche,acceso()==1?"acceso":acceso()?"?":"SPENTO");}
static void*filo_audio(void*z){(void)z;static int16_t b[2*PER],u[2*PER*3];int c=-1,p=-1;double riprova=0,m0=0;long mn=0;
 int giro=0;double visto=0;piedino_su();risveglia(&p,"avvio");while(!basta){if(p<0)p=apri_pcm(0,0,8);if(p>=0&&!(giro++&31)&&suona_toni(p)&&c>=0){close(c);c=-1;}
  if(adesso()-visto>.5){visto=adesso();const char*m=!unlink("/run/altoparlante")?"a richiesta":!acceso()?"era spento":0;if(m){if(c>=0)close(c);c=-1;riprova=0;risveglia(&p,m);}}
  if(c<0&&!muto&&adesso()>riprova){riprova=adesso()+2;c=apri_pcm(1,1,8);if(c>=0&&ioctl(c,SNDRV_PCM_IOCTL_START)){DICO("audio in ingresso: %s",strerror(errno));close(c);c=-1;}mn=0;m0=adesso();}
  if(c<0||p<0){aattivo=0;giro=0;dormi(muto?.1:.2);continue;}
  struct pollfd q={c,POLLIN|POLLERR,0};int k=poll(&q,1,500);if(k<=0){aattivo=0;giro=0;mn=0;m0=adesso();continue;}
  struct snd_xferi x={0,b,PER};if(ioctl(c,SNDRV_PCM_IOCTL_READI_FRAMES,&x)<0){if(errno==EAGAIN){dormi(.001);continue;}aerr++;close(c);c=-1;riprova=0;dormi(.1);continue;}
  int n=x.result;if(n<=0)continue;double o=adesso();livello(b,n);volume_vivo();
  /* ritmo della sorgente: prima stima dopo mezzo secondo, poi una ogni 4 */
  mn+=n;if(o-m0>(abase?4:.5)){double v=mn/(o-m0),m=v;static double gv;static const int noti[]={32000,44100,48000,88200,96000,176400,192000};for(int i=0;i<7;i++)if(fabs(v-noti[i])<noti[i]*.03)m=noti[i];/* ritmo sconosciuto (per esempio dopo un'interruzione): vale solo se due misure di fila sono d'accordo */if(m==v&&fabs(v-gv)>v*.01){gv=v;m=abase;}if(m>24000&&m<200000&&m!=abase){DICO("audio in ingresso a %.0f Hz (misurati %.0f)",m,v);abase=m;acoda=META;}mn=0;m0=o;}
  
  if(!abase)continue;
  n=converti(b,n,u);
  {static int g,resto;static double f;if(!(g++&63)&&!resto&&!access("/run/hdmi.prova",F_OK)){unlink("/run/hdmi.prova");resto=48000*6;DICO("prova: 3 toni al posto dell'audio in ingresso");}
   if(resto>0)for(int i=0;i<n;i++){int q=(48000*6-resto)%96000;double x=f/3.14159265;x=x>1?x-2:x;int e=q<48000?q<480?q:q>47520?48000-q:480:0;f+=2*3.14159265*660/48000;if(f>=2*3.14159265)f-=2*3.14159265;u[2*i]=u[2*i+1]=(int16_t)(4*x*(1-(x<0?-x:x))*900*e/480);if(resto>0)resto--;}}
  snd_pcm_sframes_t d=0;if(ioctl(p,SNDRV_PCM_IOCTL_DELAY,&d)||d<0)d=0;
  if(!d){static int16_t zero[2*PER];if(aattivo)adoppi++;ioctl(p,SNDRV_PCM_IOCTL_PREPARE);for(int i=0;i<4;i++){struct snd_xferi y={0,zero,PER};ioctl(p,SNDRV_PCM_IOCTL_WRITEI_FRAMES,&y);}d=acoda=META;}
  if(d+n>8*PER){asalti+=n;continue;}                       /* troppo indietro: salta un pezzo */
  acoda=acoda*.98+d*.02;
  x=(struct snd_xferi){0,u,n};if(ioctl(p,SNDRV_PCM_IOCTL_WRITEI_FRAMES,&x)<0&&errno!=EAGAIN){aerr++;ioctl(p,SNDRV_PCM_IOCTL_PREPARE);}
  aritardo=aritardo*.98+(d+n)/48.*.02;aattivo=1;}
 if(p>=0){ioctl(p,SNDRV_PCM_IOCTL_DROP);close(p);}if(c>=0)close(c);return 0;}

/* ---------- trapezio: solo se il file esiste e chiede qualcosa; altrimenti resta la strada senza copie ---------- */
#include "trapezio.h"
static const char*ftrap;static int trap_su,trap_pross;static uint32_t tfb[3];static uint8_t*tmem[3];static uint32_t tpasso;static double tmedia;static struct timespec trap_ora;static double trap_q[8];static uint32_t U,V;
static int trap_memorie(void){if(tfb[0])return 0;for(int i=0;i<3;i++){struct drm_mode_create_dumb c={.width=modo.hdisplay,.height=modo.vdisplay*3/2,.bpp=8};if(drmIoctl(dfd,DRM_IOCTL_MODE_CREATE_DUMB,&c))return -1;struct drm_mode_map_dumb m={.handle=c.handle};if(drmIoctl(dfd,DRM_IOCTL_MODE_MAP_DUMB,&m))return -1;
  tmem[i]=mmap(0,c.size,PROT_READ|PROT_WRITE,MAP_SHARED,dfd,m.offset);if(tmem[i]==MAP_FAILED)return -1;uint32_t h[4]={c.handle,c.handle},q[4]={c.pitch,c.pitch},o[4]={0,c.pitch*modo.vdisplay};tpasso=c.pitch;if(drmModeAddFB2(dfd,modo.hdisplay,modo.vdisplay,DRM_FORMAT_NV12,h,q,o,&tfb[i],0)){tfb[0]=0;return -1;}}return 0;}
/* da chiamare quando la catena parte (forza) e ogni mezzo secondo: rilegge il file se e' cambiato */
static void trap_guarda(uint32_t w,uint32_t h,uint32_t passo,int forza){struct stat z;if(!ftrap||!w)return;if(stat(ftrap,&z)){if(trap_su)DICO("trapezio: tolto");trap_su=0;ZERO(trap_ora);return;}if(!forza&&z.st_mtim.tv_sec==trap_ora.tv_sec&&z.st_mtim.tv_nsec==trap_ora.tv_nsec)return;trap_ora=z.st_mtim;
 double m[9];int k=trap_leggi(ftrap,w,h,modo.hdisplay,modo.vdisplay,trap_q);if(k==1){trap_su=0;DICO("trapezio: nessuna correzione");return;}if(k||trap_matrice(trap_q,w,h,m)){DICO("trapezio: valori non validi, lascio com'era");return;}
 if(trap_memorie()){DICO("trapezio: memorie rifiutate: %s",strerror(errno));trap_su=0;return;}
 
 tr.W=w;tr.H=h;tr.sp=passo;tr.w=modo.hdisplay;tr.h=modo.vdisplay;tr.dp=tpasso;memcpy(tr.m,m,sizeof m);if(trap_tabella()){trap_su=0;return;}trap_su=1;DICO("trapezio: angoli %.0f,%.0f %.0f,%.0f %.0f,%.0f %.0f,%.0f",trap_q[0],trap_q[1],trap_q[2],trap_q[3],trap_q[4],trap_q[5],trap_q[6],trap_q[7]);}

/* ---------- catena video ---------- */
static int sub=-1,isp=-1,vid=-1,girando;static uint32_t W,H;static double fps;static int dma[N];static uint32_t fb[N],ha[N];
static int formato(int f,const char*chi,int pad,uint32_t cod){struct v4l2_subdev_format x;ZERO(x);x.which=V4L2_SUBDEV_FORMAT_ACTIVE;x.pad=pad;x.format.width=W;x.format.height=H;x.format.code=cod;x.format.field=V4L2_FIELD_NONE;
 if(ioctl(f,VIDIOC_SUBDEV_S_FMT,&x)){DICO("%s, porta %d: %s",chi,pad,strerror(errno));return -1;}if(x.format.width!=W||x.format.height!=H||x.format.code!=cod)DICO("%s, porta %d: ottenuto %ux%u codice %x",chi,pad,x.format.width,x.format.height,x.format.code);
 if(f==isp){struct v4l2_subdev_selection s;ZERO(s);s.which=V4L2_SUBDEV_FORMAT_ACTIVE;s.pad=pad;s.target=V4L2_SEL_TGT_CROP;s.r.width=W;s.r.height=H;if(ioctl(f,VIDIOC_SUBDEV_S_SELECTION,&s))DICO("%s, ritaglio porta %d: %s",chi,pad,strerror(errno));}return 0;}
static int segnale(struct v4l2_dv_timings*t){ZERO(*t);{struct v4l2_control p={V4L2_CID_DV_RX_POWER_PRESENT,0};static double u;if(!ioctl(sub,VIDIOC_G_CTRL,&p)&&!p.value){if(adesso()-u<3)return -1;u=adesso();}}   /* senza cavo il ricevitore si interroga ogni 3 s: ogni domanda scrive una riga nel registro */
 if(ioctl(sub,VIDIOC_SUBDEV_QUERY_DV_TIMINGS,t))return -1;int v=0;struct v4l2_control c={V4L2_CID_DV_RX_POWER_PRESENT,0};if(!ioctl(sub,VIDIOC_G_CTRL,&c))v=c.value;if(!v||!t->bt.width||!t->bt.pixelclock)return -1;
 if(t->bt.width<=640){static double d;if(adesso()-d>3){d=adesso();DICO("cavo inserito, il ricevitore sta ancora agganciando (misura provvisoria %ux%u ignorata)",t->bt.width,t->bt.height);}return -1;}return 0;}
static double frequenza(const struct v4l2_bt_timings*b){double tot=(double)(b->width+b->hfrontporch+b->hsync+b->hbackporch)*(b->height+b->vfrontporch+b->vsync+b->vbackporch);return tot>0?b->pixelclock/tot:0;}
static void zitto(void){struct v4l2_subdev_format x;ZERO(x);x.which=V4L2_SUBDEV_FORMAT_ACTIVE;x.format.width=W;x.format.height=H;x.format.code=MEDIA_BUS_FMT_UYVY8_2X8;x.format.field=V4L2_FIELD_NONE;if(ioctl(sub,VIDIOC_SUBDEV_S_FMT,&x))DICO("ricevitore non si ferma: %s",strerror(errno));}
/* Quanta luce c'e' nel fotogramma: 2304 punti di sola luminosita' (16 = nero, 235 = bianco). Nessuna immagine viene salvata. */
static uint32_t vpasso;static uint8_t*vista[N];static size_t vlung;static int lmin,lmed=-1,lmax,lcamb;static uint8_t lprec[64*36];
static void luce(int i){if(!vista[i]||vista[i]==MAP_FAILED)return;struct dma_buf_sync y={DMA_BUF_SYNC_START|DMA_BUF_SYNC_READ};ioctl(dma[i],DMA_BUF_IOCTL_SYNC,&y);long t=0;int a=255,b=0,k=0;
 for(int r=0;r<36;r++)for(int q=0;q<64;q++){int v=vista[i][(V*(2*r+1)/72)*vpasso+U*(2*q+1)/128];t+=v;if(v<a)a=v;if(v>b)b=v;if(abs(v-lprec[r*64+q])>6)k++;lprec[r*64+q]=v;}
 y.flags=DMA_BUF_SYNC_END|DMA_BUF_SYNC_READ;ioctl(dma[i],DMA_BUF_IOCTL_SYNC,&y);lmin=a;lmax=b;lmed=t/2304;lcamb=k*100/2304;}
static void ferma_catena(void){if(girando)zitto();for(int i=0;i<N;i++){if(vista[i]&&vista[i]!=MAP_FAILED)munmap(vista[i],vlung);vista[i]=0;}lmed=-1;if(piano)drmModeSetPlane(dfd,piano,crtc,0,0,0,0,0,0,0,0,0,0);int t=V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;if(girando)ioctl(vid,VIDIOC_STREAMOFF,&t);girando=0;
 for(int i=0;i<N;i++){if(fb[i])drmModeRmFB(dfd,fb[i]);if(ha[i]){struct drm_gem_close g={.handle=ha[i]};drmIoctl(dfd,DRM_IOCTL_GEM_CLOSE,&g);}if(dma[i]>0)close(dma[i]);fb[i]=ha[i]=0;dma[i]=-1;}
 struct v4l2_requestbuffers r;ZERO(r);r.type=t;r.memory=V4L2_MEMORY_MMAP;ioctl(vid,VIDIOC_REQBUFS,&r);}
static int accoda(int i){struct v4l2_buffer b;struct v4l2_plane p[1];ZERO(b);ZERO(p);b.type=V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;b.memory=V4L2_MEMORY_MMAP;b.index=i;b.m.planes=p;b.length=1;return ioctl(vid,VIDIOC_QBUF,&b);}
static const char*nedid;static int ispora;static int carica_edid(const char*);static int avvia_catena(struct v4l2_dv_timings*t){W=t->bt.width;H=t->bt.height;fps=frequenza(&t->bt);if(W>1920||H>1080){DICO("segnale %ux%u troppo grande per questo chip",W,H);if(nedid)carica_edid(nedid);return -1;}
 if(ioctl(sub,VIDIOC_SUBDEV_S_DV_TIMINGS,t))DICO("tempi: %s",strerror(errno));
 if(formato(sub,"ricevitore",0,MEDIA_BUS_FMT_UYVY8_2X8)||formato(isp,"ISP",0,MEDIA_BUS_FMT_UYVY8_2X8)||formato(isp,"ISP",2,MEDIA_BUS_FMT_YUYV8_2X8))return -1;
 int tipo=V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;struct v4l2_selection s;ZERO(s);s.type=V4L2_BUF_TYPE_VIDEO_CAPTURE;s.target=V4L2_SEL_TGT_CROP;s.r.width=W;s.r.height=H;if(ioctl(vid,VIDIOC_S_SELECTION,&s))DICO("ritaglio: %s",strerror(errno));
 ispora=isprid||(ftrap&&!access(ftrap,F_OK));U=W;V=H;if(ispora&&W>modo.hdisplay&&modo.hdisplay){U=modo.hdisplay;V=(H*U/W)&~1u;}   /* -isp: rimpicciolisce l'ISP, il pannello riceve 1 a 1 */
  struct v4l2_format f;ZERO(f);f.type=tipo;f.fmt.pix_mp.width=U;f.fmt.pix_mp.height=V;f.fmt.pix_mp.pixelformat=V4L2_PIX_FMT_NV12;f.fmt.pix_mp.field=V4L2_FIELD_NONE;f.fmt.pix_mp.num_planes=1;
 if(ioctl(vid,VIDIOC_S_FMT,&f)||f.fmt.pix_mp.width!=U||f.fmt.pix_mp.height!=V||f.fmt.pix_mp.pixelformat!=V4L2_PIX_FMT_NV12){DICO("cattura: formato rifiutato (%ux%u)",f.fmt.pix_mp.width,f.fmt.pix_mp.height);return -1;}
 uint32_t passo=f.fmt.pix_mp.plane_fmt[0].bytesperline;struct v4l2_requestbuffers r;ZERO(r);r.count=N;r.type=tipo;r.memory=V4L2_MEMORY_MMAP;if(ioctl(vid,VIDIOC_REQBUFS,&r)||r.count<N){DICO("memorie: %s",strerror(errno));return -1;}
 for(int i=0;i<N;i++){struct v4l2_exportbuffer e;ZERO(e);e.type=tipo;e.index=i;e.flags=O_RDWR|O_CLOEXEC;if(ioctl(vid,VIDIOC_EXPBUF,&e)){DICO("esportazione: %s",strerror(errno));return -1;}dma[i]=e.fd;
  if(drmPrimeFDToHandle(dfd,e.fd,&ha[i])){DICO("importazione: %s",strerror(errno));return -1;}uint32_t h[4]={ha[i],ha[i]},p[4]={passo,passo},o[4]={0,passo*V};
   if(drmModeAddFB2(dfd,U,V,DRM_FORMAT_NV12,h,p,o,&fb[i],0)){DICO("immagine: %s",strerror(errno));return -1;}vlung=passo*V*3/2;vista[i]=lseek(e.fd,0,SEEK_END)>=(off_t)vlung?mmap(0,vlung,PROT_READ,MAP_SHARED,e.fd,0):0;if(accoda(i)){DICO("coda: %s",strerror(errno));return -1;}}
 if(ioctl(vid,VIDIOC_STREAMON,&tipo)){DICO("avvio cattura: %s",strerror(errno));return -1;}girando=1;vpasso=passo;trap_guarda(U,V,passo,1);DICO("segnale %ux%u a %.2f Hz%s, catturato %ux%u, passo %u",W,H,fps,t->bt.interlaced?" INTERLACCIATO":"",U,V,passo);return 0;}

static int carica_edid(const char*n){uint8_t b[256];FILE*q=fopen(n,"rb");if(!q||fread(b,1,256,q)!=256){DICO("EDID %s non leggibile",n);if(q)fclose(q);return -1;}fclose(q);uint8_t s0=0,s1=0;for(int i=0;i<128;i++){s0+=b[i];s1+=b[128+i];}if(s0||s1){DICO("EDID: somma errata");return -1;}
 struct v4l2_edid e;ZERO(e);e.blocks=2;e.edid=b;if(ioctl(sub,VIDIOC_SUBDEV_S_EDID,&e)){DICO("EDID rifiutata: %s",strerror(errno));return -1;}DICO("EDID caricata (solo in RAM del ricevitore)");return 0;}
static void controlli(void){struct v4l2_queryctrl q;ZERO(q);q.id=V4L2_CTRL_FLAG_NEXT_CTRL;while(!ioctl(sub,VIDIOC_QUERYCTRL,&q)){struct v4l2_control c={q.id,0};if(!ioctl(sub,VIDIOC_G_CTRL,&c))DICO("  %s = %d",q.name,c.value);q.id|=V4L2_CTRL_FLAG_NEXT_CTRL;}}

/* come staccare e riattaccare il cavo: riscrivere la EDID fa cadere e risalire l'avviso di presenza, e la sorgente ricomincia da capo */
#define GIRI 4
#define RILANCIA(m) do{DICO("%s: faccio ricominciare la sorgente (%d di %d)",m,serie,GIRI);if(nedid)carica_edid(nedid);sordo=0;da=0;prova=adesso()+2.5;}while(0)
int main(int c,char**v){double limite=0;int info=0,novideo=0;const char*edid=0;for(int i=1;i<c;i++){if(!strcmp(v[i],"-t")&&i+1<c)limite=atof(v[++i]);else if(!strcmp(v[i],"-vol")&&i+1<c){volume=atoi(v[++i]);if(volume<0)volume=0;if(volume>100)volume=100;}
  else if(!strcmp(v[i],"-muto"))muto=1;else if(!strcmp(v[i],"-pieno"))pieno=1;else if(!strcmp(v[i],"-cornice"))cornice=1;else if(!strcmp(v[i],"-isp"))isprid=1;else if(!strcmp(v[i],"-trapezio")&&i+1<c)ftrap=v[++i];else if(!strcmp(v[i],"-info"))info=1;else if(!strcmp(v[i],"-novideo"))novideo=1;else if(!strcmp(v[i],"-stato")&&i+1<c)fstato=v[++i];else if(!strcmp(v[i],"-toni")&&i+1<c)ftoni=v[++i];else if(!strcmp(v[i],"-edid")&&i+1<c)edid=v[++i];else{DICO("uso: hdmi [-t s] [-vol 0..100] [-muto] [-pieno] [-edid file] [-info] [-novideo]");return 1;}}
 signal(SIGINT,ferma);signal(SIGTERM,ferma);for(int i=0;i<N;i++)dma[i]=-1;
 sub=cerca("rk628","v4l-subdev");if(sub<0){DICO("ricevitore HDMI assente");return 2;}nedid=edid;if(edid&&carica_edid(edid))return 2;
 struct v4l2_dv_timings t;
 if(info){double z=adesso()+(limite>0?limite:8);int k;while((k=segnale(&t))&&adesso()<z&&!basta)dormi(.25);if(k)DICO("nessuna sorgente (niente 5 V o segnale assente)");else DICO("sorgente: %ux%u%s a %.2f Hz, %.2f MHz",t.bt.width,t.bt.height,t.bt.interlaced?"i":"p",frequenza(&t.bt),t.bt.pixelclock/1e6);controlli();return k?4:0;}
 isp=cerca("rkisp1-isp-subdev","v4l-subdev");vid=cerca("rkisp1_mainpath","video");if(isp<0||vid<0){DICO("ISP assente");return 2;}if(!novideo&&apri_schermo())return 2;
 struct v4l2_event_subscription es;ZERO(es);es.type=V4L2_EVENT_SOURCE_CHANGE;if(ioctl(sub,VIDIOC_SUBSCRIBE_EVENT,&es))DICO("avvisi di cambio segnale assenti: controllo a tempo");
 pthread_t th;int filo=(!muto||ftoni)&&!pthread_create(&th,0,filo_audio,0);
 double inizio=adesso(),ultimo=0,avviso=0,prova=0,smin=1e9,smax=0,ssom=0,ritmo=inizio,detto=0;long visti=0,saltati=0,persi=0,errori=0,cambi=0,conta=0;uint32_t seq=0;int primo=1,su=-1,giu=-1,falliti=0,vuoti=0,arreso=0,serie=0;double riarmo=0,sordo=0;long corsa=0;double da=0;struct v4l2_dv_timings prec;ZERO(prec);
 while(!basta&&!(limite>0&&adesso()-inizio>limite)){
  if(girando&&ftrap){static double g;if(adesso()-g>.5){g=adesso();int vuole=isprid||!access(ftrap,F_OK);if(vuole!=ispora&&W>modo.hdisplay){DICO("trapezio %s: riavvio la cattura",vuole?"chiesto":"tolto");ferma_catena();trap_su=0;prova=adesso()+.3;continue;}trap_guarda(U,V,vpasso,0);}}
   if(fstato&&adesso()-detto>.5){detto=adesso();char n[200];snprintf(n,200,"%s.t",fstato);FILE*q=fopen(n,"w");if(q){fprintf(q,"%s %ld %s\n",girando&&corsa>=240&&adesso()-ultimo<1?"vivo":arreso?"arreso":"attesa",visti,lmed<0?"-":lmax<30?"nero":"luce");fclose(q);rename(n,fstato);}}
  if(!girando){su=giu=-1;if(adesso()<prova){dormi(.05);continue;}prova=adesso()+.5;if(segnale(&t)){da=0;struct v4l2_control pc={V4L2_CID_DV_RX_POWER_PRESENT,0};if(!ioctl(sub,VIDIOC_G_CTRL,&pc)&&!pc.value){vuoti=arreso=serie=0;sordo=0;}
    else if(!sordo)sordo=adesso();else if(serie<2&&adesso()-sordo>6+4*serie){serie++;RILANCIA("cavo presente ma nessun aggancio");}if(adesso()-avviso>5){avviso=adesso();DICO("aspetto la sorgente");}continue;}
   sordo=0;if(arreso){if(adesso()<riarmo)continue;riarmo=adesso()+60;vuoti=2;}
   if(!da||t.bt.width!=prec.bt.width||t.bt.height!=prec.bt.height||t.bt.pixelclock/1000000!=prec.bt.pixelclock/1000000){da=adesso();prec=t;DICO("segnale in arrivo: %ux%u, %.2f MHz",t.bt.width,t.bt.height,t.bt.pixelclock/1e6);continue;}
   if(adesso()-da<1.4)continue;
   if(avvia_catena(&t)){ferma_catena();prova=adesso()+2;if(++falliti>=(fstato?1000:5)){DICO("troppi tentativi falliti");errori++;break;}continue;}falliti=0;primo=1;corsa=0;ultimo=adesso();}
  struct pollfd q[2]={{vid,POLLIN,0},{sub,POLLPRI,0}};int k=poll(q,2,50);if(k<0&&errno!=EINTR)break;int cambia=0;
  if(k>0&&(q[1].revents&POLLPRI)){struct v4l2_event e;ZERO(e);while(!ioctl(sub,VIDIOC_DQEVENT,&e)){if(e.type==V4L2_EVENT_SOURCE_CHANGE)cambia=1;if(!e.pending)break;}}
  if(k>0&&(q[0].revents&POLLERR))cambia=1;
  if(!cambia&&adesso()-ultimo>(corsa?.3:.4)){DICO("nessuna immagine da %.1f s",adesso()-ultimo);cambia=1;}
  if(cambia){cambi++;ferma_catena();da=0;prova=adesso()+.5;   /* prima si ferma, poi si guarda: l'interrogazione puo' durare secondi */
   if(corsa<60&&++vuoti>=3){vuoti=0;if(serie<GIRI&&nedid){serie++;RILANCIA("3 avvii senza immagini valide");}else{if(!arreso)DICO("%d riagganci non bastati: riprovo una volta al minuto",serie);arreso=1;riarmo=adesso()+60;}}else if(corsa>=60)vuoti=0;DICO("cattura fermata dopo %ld immagini",corsa);continue;}
  if(!(k>0&&(q[0].revents&POLLIN)))continue;
  int nuovo=-1;double ts=0;for(;;){struct v4l2_buffer b;struct v4l2_plane p[1];ZERO(b);ZERO(p);b.type=V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;b.memory=V4L2_MEMORY_MMAP;b.m.planes=p;b.length=1;if(ioctl(vid,VIDIOC_DQBUF,&b))break;
   if(!primo&&b.sequence>seq+1)persi+=b.sequence-seq-1;primo=0;seq=b.sequence;if(b.flags&V4L2_BUF_FLAG_ERROR){errori++;accoda(b.index);continue;}
   if(nuovo>=0){saltati++;accoda(nuovo);}nuovo=b.index;ts=b.timestamp.tv_sec+b.timestamp.tv_usec/1e6;struct pollfd z={vid,POLLIN,0};if(poll(&z,1,0)<=0||!(z.revents&POLLIN))break;}
  if(nuovo<0)continue;ultimo=adesso();
  if(!novideo){int w=modo.hdisplay,h=modo.vdisplay;if(!pieno){if(W*h>H*w)h=w*H/W&~1;else w=h*W/H&~1;}if(cornice){w=w*3/4&~1;h=h*3/4&~1;}
    int esito;if(trap_su&&vista[nuovo]&&vista[nuovo]!=MAP_FAILED){double a=adesso();struct dma_buf_sync y={DMA_BUF_SYNC_START|DMA_BUF_SYNC_READ};ioctl(dma[nuovo],DMA_BUF_IOCTL_SYNC,&y);trap_applica(vista[nuovo],tmem[trap_pross]);y.flags=DMA_BUF_SYNC_END|DMA_BUF_SYNC_READ;ioctl(dma[nuovo],DMA_BUF_IOCTL_SYNC,&y);tmedia=tmedia*.95+(adesso()-a)*50;
     esito=drmModeSetPlane(dfd,piano,crtc,tfb[trap_pross],0,0,0,modo.hdisplay,modo.vdisplay,0,0,modo.hdisplay<<16,modo.vdisplay<<16);trap_pross=(trap_pross+1)%3;}
    else esito=drmModeSetPlane(dfd,piano,crtc,fb[nuovo],0,(modo.hdisplay-w)/2&~1,(modo.vdisplay-h)/2&~1,w,h,0,0,U<<16,V<<16);
    if(esito){if(++errori<4)DICO("mostra: %s",strerror(errno));accoda(nuovo);if(errori>50)break;continue;}}
  double r=(adesso()-ts)*1000;if(r<smin)smin=r;if(r>smax)smax=r;ssom+=r;visti++;conta++;corsa++;if(corsa==240)serie=arreso=0;if(corsa%60==30)luce(nuovo);
  if(giu>=0)accoda(giu);giu=su;su=nuovo;   /* si restituisce solo la penultima: l'ultima puo' essere ancora letta dal pannello */
  if(adesso()-ritmo>=5){DICO("%.1f immagini/s, cattura->pannello media %.1f ms (max %.1f), saltate %ld, perse %ld%s",conta/(adesso()-ritmo),ssom/visti,smax,saltati,persi,aattivo?", audio ok":", audio assente");if(lmed>=0)DICO("luce del fotogramma: min %d media %d max %d (16 = nero), punti cambiati %d%%",lmin,lmed,lmax,lcamb);if(trap_su)DICO("trapezio: %.1f ms per immagine",tmedia);ritmo=adesso();conta=0;}}
 basta=1;if(filo)pthread_join(th,0);trap_chiudi();double d=adesso()-inizio;ferma_catena();
 DICO("FINE: %.1f s, mostrate %ld, saltate %ld, perse %ld, errori %ld, cambi %ld; cattura->pannello min %.1f media %.1f max %.1f ms; audio: coda %.0f ms, tolti %ld, ripetuti %ld, errori %ld",d,visti,saltati,persi,errori,cambi,visti?smin:0,visti?ssom/visti:0,smax,aritardo,asalti,adoppi,aerr);
 return visti?0:4;}
