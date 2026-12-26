/* Ricevitore, ISP, pannello e schede audio finti (LD_PRELOAD) per provare hdmi.c sul PC, senza privilegi.
 * SCENA: normale | assente | cambio (a 3 s diventa 1080p) | stacco (a 3 s sparisce, a 5 s torna) | 4k | muto(nessun audio) | perdita */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <errno.h>
#include <time.h>
#include <poll.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/eventfd.h>
#include <dirent.h>
#include <linux/videodev2.h>
#include <linux/v4l2-subdev.h>
#include <sound/asound.h>
#include <drm.h>
#include <drm_mode.h>
#undef open
#undef ioctl
enum{SUB=1,ISP,VID,DRM,CAP,PLAY};static int tipo[1024];static double t0,ts0;static uint32_t W=1280,H=720,Fw,Fh;static double fps=60;
static int inq[8],nq,stream,seq,evento,fatto;static double prossima;static int out=-1;static long cap0,play,nPer;static double tc,tp;static int reg,mostrati,errati,plinx[16];static int hdl;
static int muto_rx,Rw,streamon;static double avvio;static double ora(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static const char*sc(void){const char*s=getenv("SCENA");return s?s:"normale";}
static int S(const char*x){return !strcmp(sc(),x);}
static int (*ro)(const char*,int,...);
static int presente(void){double t=ora()-t0;if(S("assente"))return 0;if(S("stacco")&&t>3&&t<5)return 0;return 1;}
static void stato(void){double t=ora()-t0;if(S("cambio")&&t>3&&!fatto){W=1920;H=1080;fatto=1;evento=1;}if(S("stacco")&&t>3&&!fatto){fatto=1;evento=1;}}
static int edid_n;static int storto(void){if(S("incantato"))return edid_n<3;if(S("sempre"))return 1;return S("errori")||(S("lento")&&Fw!=W);}   /* misura sbagliata: solo errori, nessuna immagine */
static int aggancio(void){return S("lento")||S("errori");}
/* come il kernel: 50 fotogrammi sbagliati di fila con il ricevitore che trasmette = blocco totale */
static void tempesta(void){if(stream&&!muto_rx&&storto()&&ora()-avvio>.83){fprintf(stderr,"FINTO: BLOCCO DEL KERNEL (50 errori)\n");_exit(99);}}
static int apri(const char*p){int f=memfd_create(p,0);if(!t0)t0=ora();return f;}
int open(const char*p,int fl,...){if(!ro)ro=dlsym(RTLD_NEXT,"open");int t=0;if(!strcmp(p,"/dev/v4l-subdev2"))t=SUB;else if(!strcmp(p,"/dev/v4l-subdev0"))t=ISP;else if(!strcmp(p,"/dev/video0"))t=VID;else if(!strcmp(p,"/dev/dri/card0"))t=DRM;else if(!strcmp(p,"/dev/snd/pcmC1D0c"))t=CAP;else if(!strcmp(p,"/dev/snd/pcmC0D0p"))t=PLAY;
 if(t){if(t==CAP&&S("muto")){errno=ENODEV;return -1;}int f=apri(p);tipo[f]=t;return f;}va_list a;va_start(a,fl);int m=va_arg(a,int);va_end(a);return ro(p,fl,m);}
int open64(const char*p,int fl,...){va_list a;va_start(a,fl);int m=va_arg(a,int);va_end(a);return open(p,fl,m);}
/* /sys finto */
DIR*opendir(const char*n){static DIR*(*r)(const char*);if(!r)r=dlsym(RTLD_NEXT,"opendir");char b[300];if(!strcmp(n,"/sys/class/video4linux")){snprintf(b,300,"%s/v4l",getenv("FINTI"));n=b;}return r(n);}
FILE*fopen(const char*n,const char*m){static FILE*(*r)(const char*,const char*);if(!r)r=dlsym(RTLD_NEXT,"fopen");char b[400];if(!strncmp(n,"/sys/class/video4linux/",23)){snprintf(b,400,"%s/v4l/%s",getenv("FINTI"),n+23);n=b;}if(!strncmp(n,"/sys/class/gpio",15)){fprintf(stderr,"FINTO: %.2f piedino %s\n",ora()-t0,n+15);n="/dev/null";}return r(n,m);}
void*mmap(void*a,size_t l,int p,int fl,int f,off_t o){static void*(*r)(void*,size_t,int,int,int,off_t);if(!r)r=dlsym(RTLD_NEXT,"mmap");if(f>=0&&f<1024&&tipo[f]==DRM)return r(0,l,p,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);return r(a,l,p,fl,f,o);}
static int no(int e,const char*c){fprintf(stderr,"FINTO: rifiuto %s\n",c);errno=e;return -1;}
static int video(unsigned long q,void*a){switch(q){
 case VIDIOC_S_SELECTION:{struct v4l2_selection*s=a;return S("lento")||s->r.width==W&&s->r.height==H?0:no(EINVAL,"ritaglio");}
 case VIDIOC_S_FMT:{struct v4l2_format*f=a;if(f->type!=V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE||stream)return no(EBUSY,"S_FMT");f->fmt.pix_mp.plane_fmt[0].bytesperline=f->fmt.pix_mp.width;return 0;}
 case VIDIOC_REQBUFS:{struct v4l2_requestbuffers*r=a;if(stream)return no(EBUSY,"REQBUFS in corsa");nq=0;return 0;}
 case VIDIOC_EXPBUF:{struct v4l2_exportbuffer*e=a;e->fd=memfd_create("dma",0);if(ftruncate(e->fd,1920*1080*2))return -1;{unsigned char r[1920];for(int q=0;q<1080;q++){memset(r,S("nero")?16:16+q%200,1920);if(pwrite(e->fd,r,W,(off_t)q*W)<0)break;}}tipo[e->fd]=0;return 0;}
 case VIDIOC_QBUF:{struct v4l2_buffer*b=a;for(int i=0;i<nq;i++)if(inq[i]==(int)b->index)return no(EINVAL,"memoria gia' in coda");if((int)b->index==out)errati++,fprintf(stderr,"FINTO: ERRORE, restituita la memoria mostrata\n");inq[nq++]=b->index;return 0;}
 case VIDIOC_STREAMON:if(nq<3||!S("lento")&&(Fw!=W||Fh!=H))return no(EPIPE,"STREAMON");stream=1;muto_rx=0;avvio=ora();streamon++;seq=0;prossima=ora()+.05;return 0;
 case VIDIOC_STREAMOFF:tempesta();if(stream)usleep(900000);tempesta();stream=0;nq=0;return 0;
 case VIDIOC_DQBUF:{struct v4l2_buffer*b=a;double o=ora();if(!stream||o<prossima||!nq||!presente()||storto()||muto_rx){errno=EAGAIN;return -1;}while(prossima+1/fps<=o-1/fps){prossima+=1/fps;seq++;}b->index=inq[0];memmove(inq,inq+1,--nq*sizeof*inq);b->sequence=seq++;b->timestamp.tv_sec=prossima;b->timestamp.tv_usec=(prossima-(long)prossima)*1e6;b->flags=0;prossima+=1/fps;return 0;}}
 return no(ENOTTY,"video");}
static int sotto(int isp,unsigned long q,void*a){stato();switch(q){
 case VIDIOC_SUBDEV_S_FMT:{struct v4l2_subdev_format*f=a;if(!isp){muto_rx=1;Rw=f->format.width;}if(isp){if(f->pad==0){Fw=f->format.width;Fh=f->format.height;}}return 0;}
 case VIDIOC_SUBDEV_S_SELECTION:return isp?0:no(EINVAL,"ritaglio sul ricevitore");
 case VIDIOC_SUBDEV_S_EDID:{edid_n++;struct v4l2_edid*e=a;return e->blocks==2&&!memcmp(e->edid,"\0\xff\xff\xff\xff\xff\xff\0",8)?0:no(E2BIG,"edid");}
 case VIDIOC_SUBDEV_QUERY_DV_TIMINGS:{struct v4l2_dv_timings*t=a;t->type=V4L2_DV_BT_656_1120;t->bt.width=S("4k")?3840:W;t->bt.height=S("4k")?2160:H;if(!presente()||(S("perso")&&edid_n<2)||(aggancio()&&ora()-t0<6)){t->bt.width=640;t->bt.height=480;}t->bt.hfrontporch=W==1280?370:280;t->bt.vfrontporch=W==1280?30:45;t->bt.pixelclock=(uint64_t)((t->bt.width+t->bt.hfrontporch)*(double)(t->bt.height+t->bt.vfrontporch)*60);return 0;}
 case VIDIOC_SUBDEV_S_DV_TIMINGS:case VIDIOC_SUBSCRIBE_EVENT:return 0;
 case VIDIOC_DQEVENT:{struct v4l2_event*e=a;if(!evento){errno=ENOENT;return -1;}evento=0;e->type=V4L2_EVENT_SOURCE_CHANGE;e->pending=0;return 0;}
 case VIDIOC_G_CTRL:{struct v4l2_control*c=a;c->value=c->id==V4L2_CID_DV_RX_POWER_PRESENT?presente():48000;return 0;}
 case VIDIOC_QUERYCTRL:{struct v4l2_queryctrl*k=a;if((k->id&0xfffffff)>=V4L2_CID_DV_RX_POWER_PRESENT)return errno=EINVAL,-1;k->id=V4L2_CID_DV_RX_POWER_PRESENT;strcpy((char*)k->name,"Power Present");return 0;}}
 return no(ENOTTY,"subdev");}
#define CP(d,v,n) do{if((d))memcpy((void*)(uintptr_t)(d),v,sizeof(v));n=sizeof(v)/sizeof(*(v));}while(0)
static int drm(unsigned long q,void*a){uint32_t cr[]={10},co[]={20},en[]={30},pl[]={40,41},pf[]={0x3231564e};switch(q){
 case DRM_IOCTL_MODE_GETRESOURCES:{struct drm_mode_card_res*r=a;if(r->count_crtcs)CP(r->crtc_id_ptr,cr,r->count_crtcs);if(r->count_connectors)CP(r->connector_id_ptr,co,r->count_connectors);if(r->count_encoders)CP(r->encoder_id_ptr,en,r->count_encoders);r->count_crtcs=r->count_connectors=r->count_encoders=1;r->count_fbs=0;return 0;}
 case DRM_IOCTL_MODE_GETCONNECTOR:{struct drm_mode_get_connector*c=a;struct drm_mode_modeinfo m[1]={{.hdisplay=1024,.vdisplay=600,.name="1024x600"}};if(c->count_modes)CP(c->modes_ptr,m,c->count_modes);if(c->count_encoders)CP(c->encoders_ptr,en,c->count_encoders);c->count_modes=c->count_encoders=1;c->count_props=0;c->connection=1;c->connector_id=20;return 0;}
 case DRM_IOCTL_MODE_GETENCODER:{struct drm_mode_get_encoder*e=a;e->possible_crtcs=1;return 0;}
 case DRM_IOCTL_MODE_GETPLANERESOURCES:{struct drm_mode_get_plane_res*r=a;if(r->count_planes)CP(r->plane_id_ptr,pl,r->count_planes);r->count_planes=2;return 0;}
 case DRM_IOCTL_MODE_GETPLANE:{struct drm_mode_get_plane*p=a;p->possible_crtcs=1;p->fb_id=p->plane_id==40?99:0;if(p->count_format_types)CP(p->format_type_ptr,pf,p->count_format_types);p->count_format_types=1;return 0;}
 case DRM_IOCTL_MODE_CREATE_DUMB:{struct drm_mode_create_dumb*c=a;c->handle=1;c->pitch=c->width*4;c->size=c->pitch*c->height;return 0;}
 case DRM_IOCTL_MODE_ADDFB2:{struct drm_mode_fb_cmd2*f=a;static int k;f->fb_id=(f->handles[0]==1?200:100)+(f->handles[0]==1?0:k++);return f->offsets[1]==f->pitches[0]*f->height?0:no(EINVAL,"ADDFB2");}
 case DRM_IOCTL_MODE_ADDFB:((struct drm_mode_fb_cmd*)a)->fb_id=99;return 0;case DRM_IOCTL_PRIME_FD_TO_HANDLE:((struct drm_prime_handle*)a)->handle=50+hdl++;return 0;
 case DRM_IOCTL_MODE_SETPLANE:{struct drm_mode_set_plane*p=a;if(p->fb_id){out=p->fb_id>=200?-1:(p->fb_id-100)%6;mostrati++;if(mostrati==1)fprintf(stderr,"FINTO: mostrata %dx%d a %d,%d\n",p->crtc_w,p->crtc_h,p->crtc_x,p->crtc_y);if(p->crtc_w>1024||p->crtc_h>600)return no(ERANGE,"SETPLANE");double v=1/60.;usleep((v-(ora()-t0)+v*(long)((ora()-t0)/v))*1e6);}else out=-1;return 0;}
 case DRM_IOCTL_MODE_MAP_DUMB:case DRM_IOCTL_MODE_SETCRTC:case DRM_IOCTL_MODE_RMFB:case DRM_IOCTL_GEM_CLOSE:return 0;}
 return 0;}
static double Hz(void){const char*e=getenv("FINTO_HZ");return e?atof(e):48020;}static double forza(void){const char*e=getenv("FINTO_AMP");return e?atof(e):0;}
static double seno(double x){x-=6.283185307*(long)(x/6.283185307);double s=x,t=x;for(int i=1;i<14;i++){t*=-x*x/((2*i)*(2*i+1));s+=t;}return s;}
static int audio(int cattura,unsigned long q,void*a){double o=ora();if(cattura){if(q==SNDRV_PCM_IOCTL_START){tc=o;cap0=0;return 0;}if(q==SNDRV_PCM_IOCTL_READI_FRAMES){struct snd_xferi*x=a;if((o-tc)*Hz()<cap0+256){errno=EAGAIN;return -1;}{int16_t*w=x->buf;double t=ora()-t0;int tace=getenv("FINTO_PAUSA")&&t>5&&t<9.5;for(unsigned long i=0;i<x->frames;i++)w[2*i]=w[2*i+1]=tace?0:forza()*seno(6.283185307*1000*(double)(cap0+i)/Hz());}cap0+=x->frames;x->result=x->frames;return 0;}return 0;}
 long usati=tp?(o-tp)*48000:0;if(usati>play){usati=play;}if(q==SNDRV_PCM_IOCTL_DELAY){*(long*)a=play-usati;return 0;}if(q==SNDRV_PCM_IOCTL_WRITEI_FRAMES){struct snd_xferi*x=a;if(!tp||usati>=play){tp=o;play=0;}if(play-((o-tp)*48000)>2048){errno=EAGAIN;return -1;}play+=x->frames;x->result=x->frames;if(getenv("SCRIVI_WAV")){static FILE*w;static FILE*(*fo)(const char*,const char*);if(!fo)fo=dlsym(RTLD_NEXT,"fopen");if(!w)w=fo(getenv("SCRIVI_WAV"),"wb");fwrite(x->buf,4,x->frames,w);fflush(w);}return 0;}return 0;}
int ioctl(int f,unsigned long q,...){va_list v;va_start(v,q);void*a=va_arg(v,void*);va_end(v);q&=0xffffffff;int t=f>=0&&f<1024?tipo[f]:0;switch(t){case SUB:return sotto(0,q,a);case ISP:return sotto(1,q,a);case VID:return video(q,a);case DRM:return drm(q,a);case CAP:return audio(1,q,a);case PLAY:return audio(0,q,a);}static int(*r)(int,unsigned long,...);if(!r)r=dlsym(RTLD_NEXT,"ioctl");return r(f,q,a);}
int poll(struct pollfd*p,nfds_t n,int ms){double fine=ora()+ms/1000.;for(;;){int k=0;double o=ora();stato();tempesta();for(nfds_t i=0;i<n;i++){p[i].revents=0;int t=p[i].fd>=0&&p[i].fd<1024?tipo[p[i].fd]:0;if(t==VID&&stream&&nq&&!muto_rx&&!storto()&&presente()&&o>=prossima)p[i].revents=POLLIN;if(t==SUB&&evento)p[i].revents=POLLPRI;if(t==CAP&&presente()&&(o-tc)*Hz()>=cap0+256)p[i].revents=POLLIN;k+=!!p[i].revents;}if(k||o>=fine)return k;usleep(300);}}
__attribute__((destructor))static void fine(void){fprintf(stderr,"FINTO: mostrate %d, errori %d, avvii %d\n",mostrati,errati,streamon);}
