/* cinema: lettore video minimo per il proiettore. FFmpeg + DRM/KMS + ALSA grezzo, tutto statico.
 * Uso: cinema FILE [-t SECONDI] [-sw] [-muto] [-vol 0..100] [-a SCHEDA] [-stat]
 * Video: decodifica del chip (rkmpp) con immagine passata direttamente al pannello, oppure software. Audio 48 kHz stereo; l'audio fa da orologio. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <time.h>
#include <pthread.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sound/asound.h>
#include <xf86drm.h>
#include <xf86drmMode.h>
#include <drm_fourcc.h>
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/hwcontext.h>
#include <libavutil/hwcontext_drm.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#define DICO(...) do{fprintf(stderr,"cinema: " __VA_ARGS__);fputc('\n',stderr);}while(0)
static volatile sig_atomic_t basta; static void ferma(int s){(void)s;basta=1;}
static double adesso(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static void dormi(double s){if(s<=0)return;struct timespec t={(time_t)s,(long)((s-(time_t)s)*1e9)};nanosleep(&t,NULL);}

/* ---------- schermo ---------- */
static int dfd=-1;static uint32_t crtc,conn,piano,crtc_i;static drmModeModeInfo modo;
static struct{uint32_t h,fb,passo;uint8_t*p;size_t n;}tela[2];static int quale;
static int fai_tela(int i){struct drm_mode_create_dumb c={.width=modo.hdisplay,.height=modo.vdisplay,.bpp=32};if(drmIoctl(dfd,DRM_IOCTL_MODE_CREATE_DUMB,&c))return -1;
 struct drm_mode_map_dumb m={.handle=c.handle};if(drmModeAddFB(dfd,c.width,c.height,24,32,c.pitch,c.handle,&tela[i].fb)||drmIoctl(dfd,DRM_IOCTL_MODE_MAP_DUMB,&m))return -1;
 tela[i].p=mmap(0,c.size,PROT_READ|PROT_WRITE,MAP_SHARED,dfd,m.offset);if(tela[i].p==MAP_FAILED)return -1;tela[i].h=c.handle;tela[i].passo=c.pitch;tela[i].n=c.size;memset(tela[i].p,0,c.size);return 0;}
static int apri_schermo(void){for(int k=0;k<2;k++){char n[32];snprintf(n,32,"/dev/dri/card%d",k);dfd=open(n,O_RDWR|O_CLOEXEC);if(dfd<0)continue;
  drmModeRes*r=drmModeGetResources(dfd);if(!r){close(dfd);continue;}
  for(int i=0;i<r->count_connectors;i++){drmModeConnector*c=drmModeGetConnector(dfd,r->connectors[i]);if(c&&c->connection==DRM_MODE_CONNECTED&&c->count_modes){
    for(int e=0;e<c->count_encoders;e++){drmModeEncoder*en=drmModeGetEncoder(dfd,c->encoders[e]);if(!en)continue;for(int j=0;j<r->count_crtcs;j++)if(en->possible_crtcs>>j&1){crtc=r->crtcs[j];crtc_i=j;conn=c->connector_id;modo=c->modes[0];drmModeFreeEncoder(en);drmModeFreeConnector(c);goto trovato;}drmModeFreeEncoder(en);}}
   if(c)drmModeFreeConnector(c);}
  drmModeFreeResources(r);close(dfd);dfd=-1;continue;
trovato:drmModeFreeResources(r);
  if(fai_tela(0)||fai_tela(1)||drmModeSetCrtc(dfd,crtc,tela[0].fb,0,0,&conn,1,&modo)){DICO("schermo rifiutato: %s",strerror(errno));return -1;}
  DICO("schermo %s",modo.name);return 0;}
 DICO("nessuno schermo");return -1;}
static int cerca_piano(uint32_t fmt){drmModePlaneRes*r=drmModeGetPlaneResources(dfd);if(!r)return -1;piano=0;for(uint32_t i=0;i<r->count_planes&&!piano;i++){drmModePlane*p=drmModeGetPlane(dfd,r->planes[i]);if(!p)continue;
  if((p->possible_crtcs>>crtc_i&1)&&!p->fb_id)for(uint32_t f=0;f<p->count_formats;f++)if(p->formats[f]==fmt){piano=p->plane_id;break;}drmModeFreePlane(p);}drmModeFreePlaneResources(r);return piano?0:-1;}
static void adatta(int w,int h,AVRational sar,int*x,int*y,int*W,int*H){double a=(double)w/h*(sar.num>0&&sar.den>0?av_q2d(sar):1),b=(double)modo.hdisplay/modo.vdisplay;
 if(a>b){*W=modo.hdisplay;*H=modo.hdisplay/a;}else{*H=modo.vdisplay;*W=modo.vdisplay*a;}*W&=~1;*H&=~1;*x=(modo.hdisplay-*W)/2&~1;*y=(modo.vdisplay-*H)/2&~1;}
static AVFrame*tenuto;static uint32_t fb_prima,h_prima[4];
static int mostra_drm(AVFrame*f){const AVDRMFrameDescriptor*d=(void*)f->data[0];const AVDRMLayerDescriptor*l=&d->layers[0];uint32_t H[4]={0},P[4]={0},O[4]={0},ho[4]={0},fb;uint64_t mod[4]={0};
 for(int i=0;i<d->nb_objects&&i<4;i++)if(drmPrimeFDToHandle(dfd,d->objects[i].fd,&ho[i])){DICO("importazione: %s",strerror(errno));return -1;}
 for(int i=0;i<l->nb_planes&&i<4;i++){H[i]=ho[l->planes[i].object_index];P[i]=l->planes[i].pitch;O[i]=l->planes[i].offset;mod[i]=d->objects[l->planes[i].object_index].format_modifier;}
 int m=mod[0]&&mod[0]!=DRM_FORMAT_MOD_INVALID;
 if(!piano&&cerca_piano(l->format)){DICO("nessun piano per il formato %.4s",(char*)&l->format);return -1;}
 if(drmModeAddFB2WithModifiers(dfd,f->width,f->height,l->format,H,P,O,m?mod:NULL,&fb,m?DRM_MODE_FB_MODIFIERS:0)){DICO("AddFB2: %s",strerror(errno));return -1;}
 int x,y,w,h;adatta(f->width,f->height,f->sample_aspect_ratio,&x,&y,&w,&h);
 if(drmModeSetPlane(dfd,piano,crtc,fb,0,x,y,w,h,0,0,f->width<<16,f->height<<16)){DICO("SetPlane: %s",strerror(errno));drmModeRmFB(dfd,fb);return -1;}
 if(fb_prima)drmModeRmFB(dfd,fb_prima);
 for(int i=0;i<4;i++)if(h_prima[i]){int usato=0;for(int j=0;j<4;j++)usato|=ho[j]==h_prima[i];if(!usato){struct drm_gem_close g={.handle=h_prima[i]};drmIoctl(dfd,DRM_IOCTL_GEM_CLOSE,&g);}}
 fb_prima=fb;memcpy(h_prima,ho,sizeof ho);av_frame_free(&tenuto);tenuto=av_frame_clone(f);return 0;}
static struct SwsContext*sws;
static int mostra_sw(AVFrame*f){int x,y,w,h;adatta(f->width,f->height,f->sample_aspect_ratio,&x,&y,&w,&h);sws=sws_getCachedContext(sws,f->width,f->height,f->format,w,h,AV_PIX_FMT_BGR0,SWS_FAST_BILINEAR,0,0,0);if(!sws)return -1;
 quale^=1;uint8_t*d[4]={tela[quale].p+y*tela[quale].passo+x*4};int s[4]={tela[quale].passo};sws_scale(sws,(const uint8_t*const*)f->data,f->linesize,0,f->height,d,s);return drmModeSetCrtc(dfd,crtc,tela[quale].fb,0,0,&conn,1,&modo);}

/* ---------- suono ---------- */
#define CODA (48000*2)   /* 2 s di campioni stereo */
static int afd=-1,volume=20;static int16_t coda[CODA*2];static size_t cin,cout;static double cpts=NAN,cpts_ora;static int afine;
static pthread_mutex_t lk=PTHREAD_MUTEX_INITIALIZER;static pthread_cond_t cv=PTHREAD_COND_INITIALIZER;
static double aclock=NAN,aclock_t;
static int apri_audio(int c){char n[40];snprintf(n,40,"/dev/snd/pcmC%dD0p",c);afd=open(n,O_RDWR|O_NONBLOCK|O_CLOEXEC);if(afd<0){DICO("audio %s: %s",n,strerror(errno));return -1;}fcntl(afd,F_SETFL,0);
 struct snd_pcm_hw_params h;memset(&h,0,sizeof h);for(int i=0;i<=SNDRV_PCM_HW_PARAM_LAST_MASK-SNDRV_PCM_HW_PARAM_FIRST_MASK;i++)memset(h.masks[i].bits,255,32);
 for(int i=0;i<=SNDRV_PCM_HW_PARAM_LAST_INTERVAL-SNDRV_PCM_HW_PARAM_FIRST_INTERVAL;i++)h.intervals[i].max=~0u;h.rmask=h.info=~0u;
#define MA(i,v) do{memset(h.masks[(i)-SNDRV_PCM_HW_PARAM_FIRST_MASK].bits,0,32);h.masks[(i)-SNDRV_PCM_HW_PARAM_FIRST_MASK].bits[0]=1u<<(v);}while(0)
#define IN(i,v) do{struct snd_interval*q=&h.intervals[(i)-SNDRV_PCM_HW_PARAM_FIRST_INTERVAL];q->min=q->max=(v);q->integer=1;}while(0)
 MA(SNDRV_PCM_HW_PARAM_ACCESS,SNDRV_PCM_ACCESS_RW_INTERLEAVED);MA(SNDRV_PCM_HW_PARAM_FORMAT,SNDRV_PCM_FORMAT_S16_LE);MA(SNDRV_PCM_HW_PARAM_SUBFORMAT,0);
 IN(SNDRV_PCM_HW_PARAM_CHANNELS,2);IN(SNDRV_PCM_HW_PARAM_RATE,48000);IN(SNDRV_PCM_HW_PARAM_PERIOD_SIZE,1024);IN(SNDRV_PCM_HW_PARAM_PERIODS,4);
 if(ioctl(afd,SNDRV_PCM_IOCTL_HW_PARAMS,&h)||ioctl(afd,SNDRV_PCM_IOCTL_PREPARE)){DICO("audio rifiutato: %s",strerror(errno));close(afd);afd=-1;return -1;}DICO("audio scheda %d, volume %d%%",c,volume);return 0;}
static void*filo_audio(void*z){(void)z;static int16_t b[2048];for(;;){pthread_mutex_lock(&lk);while(cin-cout<1024&&!afine&&!basta)pthread_cond_wait(&cv,&lk);size_t n=cin-cout;if(!n||basta){pthread_mutex_unlock(&lk);break;}if(n>1024)n=1024;
  for(size_t i=0;i<n;i++){size_t k=(cout+i)%CODA;b[2*i]=coda[2*k]*volume/100;b[2*i+1]=coda[2*k+1]*volume/100;}cout+=n;double p=cpts_ora;cpts_ora+=n/48000.;pthread_cond_broadcast(&cv);pthread_mutex_unlock(&lk);
  struct snd_xferi x={0,b,n};if(ioctl(afd,SNDRV_PCM_IOCTL_WRITEI_FRAMES,&x)<0){if(errno==EPIPE)ioctl(afd,SNDRV_PCM_IOCTL_PREPARE);continue;}
  snd_pcm_sframes_t d=0;ioctl(afd,SNDRV_PCM_IOCTL_DELAY,&d);pthread_mutex_lock(&lk);aclock=p+(n-(double)d)/48000.;aclock_t=adesso();pthread_mutex_unlock(&lk);}
 ioctl(afd,basta?SNDRV_PCM_IOCTL_DROP:SNDRV_PCM_IOCTL_DRAIN);return 0;}
static void accoda(int16_t*s,size_t n,double pts){pthread_mutex_lock(&lk);if(isnan(cpts)){cpts=pts;cpts_ora=pts;}while(n&&!basta){while(CODA-(cin-cout)==0&&!basta){struct timespec t;clock_gettime(CLOCK_REALTIME,&t);t.tv_sec++;pthread_cond_timedwait(&cv,&lk,&t);}size_t l=CODA-(cin-cout);if(l>n)l=n;for(size_t i=0;i<l;i++){size_t k=(cin+i)%CODA;coda[2*k]=s[2*i];coda[2*k+1]=s[2*i+1];}cin+=l;s+=2*l;n-=l;pthread_cond_broadcast(&cv);}pthread_mutex_unlock(&lk);}

/* Lettura anticipata: tiene 1 s di suono in coda, cosi' l'audio (che fa da orologio) non resta mai a secco */
static AVFormatContext*Lf;static AVCodecContext*La;static struct SwrContext*Lr;static int Lv,Lai,Lfine;static AVPacket*fila[600];static unsigned fi,fo;static AVFrame*Lfr;
static int prossimo(AVPacket*p){for(;;){pthread_mutex_lock(&lk);size_t q=cin-cout;pthread_mutex_unlock(&lk);
  if(fi!=fo&&(!La||q>=48000||Lfine||fi-fo>=590)){av_packet_move_ref(p,fila[fo%600]);av_packet_free(&fila[fo%600]);fo++;return 0;}
  if(Lfine||basta)return -1;AVPacket*t=av_packet_alloc();if(av_read_frame(Lf,t)<0){Lfine=1;av_packet_free(&t);continue;}
  if(t->stream_index==Lv){fila[fi++%600]=t;continue;}
  if(La&&t->stream_index==Lai&&avcodec_send_packet(La,t)>=0)while(avcodec_receive_frame(La,Lfr)>=0){static int16_t b[2*48000];uint8_t*o[1]={(void*)b};int n=swr_convert(Lr,o,48000,(const uint8_t**)Lfr->extended_data,Lfr->nb_samples);if(n>0)accoda(b,n,Lfr->best_effort_timestamp*av_q2d(La->pkt_timebase));av_frame_unref(Lfr);}
  av_packet_free(&t);}}

int main(int c,char**v){double limite=0;int sw=0,muto=0,scheda=0;const char*f=0;for(int i=1;i<c;i++){if(!strcmp(v[i],"-t")&&i+1<c)limite=atof(v[++i]);else if(!strcmp(v[i],"-sw"))sw=1;else if(!strcmp(v[i],"-muto"))muto=1;else if(!strcmp(v[i],"-vol")&&i+1<c)volume=av_clip(atoi(v[++i]),0,100);else if(!strcmp(v[i],"-a")&&i+1<c)scheda=atoi(v[++i]);else f=v[i];}
 if(!f){DICO("uso: cinema FILE [-t s] [-sw] [-muto] [-vol 0..100] [-a scheda]");return 1;}
 signal(SIGINT,ferma);signal(SIGTERM,ferma);av_log_set_level(AV_LOG_WARNING);
 AVFormatContext*fc=0;if(avformat_open_input(&fc,f,0,0)<0||avformat_find_stream_info(fc,0)<0){DICO("file non leggibile");return 1;}
 const AVCodec*vd=0,*ad=0;int vi=av_find_best_stream(fc,AVMEDIA_TYPE_VIDEO,-1,-1,&vd,0),ai=muto?-1:av_find_best_stream(fc,AVMEDIA_TYPE_AUDIO,-1,vi,&ad,0);
 if(vi<0){DICO("nessun video");return 1;}if(apri_schermo())return 2;
 AVCodecParameters*vp=fc->streams[vi]->codecpar;AVCodecContext*vc=0,*ac=0;int hw=0;
 if(!sw){char n[40];snprintf(n,40,"%s_rkmpp",avcodec_get_name(vp->codec_id));const AVCodec*h=avcodec_find_decoder_by_name(n);AVBufferRef*dev=0;
  if(h&&access("/dev/mpp_service",R_OK|W_OK)==0&&av_hwdevice_ctx_create(&dev,av_hwdevice_find_type_by_name("rkmpp"),0,0,0)>=0){vc=avcodec_alloc_context3(h);avcodec_parameters_to_context(vc,vp);vc->hw_device_ctx=dev;vc->pkt_timebase=fc->streams[vi]->time_base;if(avcodec_open2(vc,h,0)<0){avcodec_free_context(&vc);DICO("%s rifiutato, passo al software",n);}else hw=1;}}
 if(!vc){vc=avcodec_alloc_context3(vd);avcodec_parameters_to_context(vc,vp);vc->pkt_timebase=fc->streams[vi]->time_base;vc->thread_count=0;if(avcodec_open2(vc,vd,0)<0){DICO("video non decodificabile");return 3;}}
 DICO("%s %dx%d, decodifica %s",avcodec_get_name(vp->codec_id),vp->width,vp->height,hw?"DEL CHIP":"software");
 struct SwrContext*sr=0;pthread_t th;int filo=0;AVChannelLayout st=AV_CHANNEL_LAYOUT_STEREO;
 if(ai>=0&&!apri_audio(scheda)){ac=avcodec_alloc_context3(ad);avcodec_parameters_to_context(ac,fc->streams[ai]->codecpar);ac->pkt_timebase=fc->streams[ai]->time_base;
  if(avcodec_open2(ac,ad,0)<0||swr_alloc_set_opts2(&sr,&st,AV_SAMPLE_FMT_S16,48000,&ac->ch_layout,ac->sample_fmt,ac->sample_rate,0,0)<0||swr_init(sr)<0){DICO("audio non decodificabile");ac=0;}else filo=!pthread_create(&th,0,filo_audio,0);}
 AVPacket*p=av_packet_alloc();AVFrame*fr=av_frame_alloc();double t0=adesso(),base=NAN,inizio=t0;int visti=0,persi=0,err=0,fine=0;double peggio=0;
 Lf=fc;La=ac;Lr=sr;Lv=vi;Lai=ai;Lfr=av_frame_alloc();
 while(!basta&&!fine){int r=prossimo(p);if(r<0){avcodec_send_packet(vc,0);fine=1;}
  if(limite>0&&adesso()-inizio>limite)basta=1;
  if(r>=0&&p->stream_index!=vi){av_packet_unref(p);continue;}
  int mandato=r<0;for(;;){if(!mandato){int q=avcodec_send_packet(vc,p);if(q!=AVERROR(EAGAIN))mandato=1;}
   int g=avcodec_receive_frame(vc,fr);if(g==AVERROR(EAGAIN)){if(mandato&&!fine)break;if(fine){dormi(.002);continue;}dormi(.001);continue;}if(g<0)break;
   double pts=fr->best_effort_timestamp*av_q2d(vc->pkt_timebase),o=adesso(),att;pthread_mutex_lock(&lk);double a=aclock,at=aclock_t;pthread_mutex_unlock(&lk);
   if(filo&&!isnan(a))att=pts-(a+(o-at));else{if(isnan(base))base=o-pts;att=pts-(o-base);}
   if(att>1)att=1;if(att>0)dormi(att);if(-att>peggio)peggio=-att;
   if(att<-.08&&persi<100000&&visti){persi++;av_frame_unref(fr);if(basta)break;continue;}
   if((fr->format==AV_PIX_FMT_DRM_PRIME?mostra_drm(fr):mostra_sw(fr))<0){if(++err>5){DICO("troppi errori");basta=1;}}else visti++;
   av_frame_unref(fr);if(basta)break;if(!((visti+persi)%100))DICO("visti %d, saltati %d, %.1f al secondo",visti,persi,visti/(adesso()-inizio));}
  av_packet_unref(p);}
 pthread_mutex_lock(&lk);afine=1;pthread_cond_broadcast(&cv);pthread_mutex_unlock(&lk);if(filo)pthread_join(th,0);
 DICO("FINE: visti %d, saltati %d, errori %d, ritardo massimo %.0f ms, %.1f s, decodifica %s",visti,persi,err,peggio*1000,adesso()-inizio,hw?"DEL CHIP":"software");fflush(0);_exit(err>5?4:0);} /* _exit: i distruttori statici di MPP cadono a finestra ancora aperta */
