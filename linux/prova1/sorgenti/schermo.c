/* Disegna sul proiettore il testo contenuto in un file, via DRM/KMS.
 * Nessuna libreria: solo chiamate di sistema. Uso: schermo /run/testo [secondi]
 * Righe che cominciano con '#': grandi. Rilegge il file due volte al secondo. */
#include <stddef.h>
#include <stdint.h>
#include <drm/drm.h>
#include <drm/drm_mode.h>
#include "video_font_8x16.h"
static long sc(long n,long a,long b,long c,long d,long e,long f){
 register long x8 __asm__("x8")=n,x0 __asm__("x0")=a,x1 __asm__("x1")=b,x2 __asm__("x2")=c,x3 __asm__("x3")=d,x4 __asm__("x4")=e,x5 __asm__("x5")=f;
 __asm__ volatile("svc 0":"+r"(x0):"r"(x8),"r"(x1),"r"(x2),"r"(x3),"r"(x4),"r"(x5):"memory","cc");return x0;}
#define openr(p,fl) sc(56,-100,(long)(p),fl,0,0,0)
#define ioctl(fd,r,p) sc(29,fd,r,(long)(p),0,0,0)
void *memset(void*d,int c,size_t n){char*p=d;while(n--)*p++=c;return d;}
void *memcpy(void*d,const void*s,size_t n){char*p=d;const char*q=s;while(n--)*p++=*q++;return d;}
static void msg(const char*s){int n=0;while(s[n])n++;sc(64,1,(long)s,n,0,0,0);}
static void fine(int c){sc(94,c,0,0,0,0,0);for(;;);}
static void dormi(long ms){struct{long s,n;}t={ms/1000,(ms%1000)*1000000};sc(101,(long)&t,0,0,0,0,0);}
static uint32_t conns[16],crtcs[16],encs[16],fbs[16];
static struct drm_mode_modeinfo modi[64];
static uint32_t *px;static uint32_t W,H,passo;
static void punto(uint32_t x,uint32_t y,uint32_t c){if(x<W&&y<H)px[y*passo+x]=c;}
static uint32_t sfondo=0x101830;
static void lettera(int x,int y,unsigned char ch,int s,uint32_t c){
 for(int r=0;r<16;r++)for(int b=0;b<8;b++){uint32_t k=(video_fontdata_8x16[ch*16+r]>>(7-b))&1?c:sfondo;
  for(int i=0;i<s;i++)for(int j=0;j<s;j++)punto(x+b*s+i,y+r*s+j,k);}}
static void riga(int x,int y,const char*t,int s,uint32_t c){for(;*t;t++,x+=8*s)lettera(x,y,*t,s,c);}
static char testo[4096];
static void pulisci(void){for(uint32_t y=0;y<H;y++)for(uint32_t x=0;x<W;x++)px[y*passo+x]=0x101830;}
static void cornice(void){
 static const uint32_t col[8]={0xffffff,0xffff00,0x00ffff,0x00ff00,0xff00ff,0xff0000,0x0000ff,0x000000};
 for(uint32_t x=0;x<W;x++){for(uint32_t y=0;y<3;y++){punto(x,y,0xffffff);punto(x,H-1-y,0xffffff);}
  for(uint32_t y=H-64;y<H-40;y++)if(x>=48&&x<W-48)punto(x,y,col[(x-48)*8/(W-96)]);}
 for(uint32_t y=0;y<H;y++)for(uint32_t x=0;x<3;x++){punto(x,y,0xffffff);punto(W-1-x,y,0xffffff);}
 riga(8,6,"ALTO-SIN",1,0xffff00);riga(W-8-64,6,"ALTO-DES",1,0xffff00);
 riga(8,H-22,"BASSO-SIN",1,0xffff00);riga(W-8-72,H-22,"BASSO-DES",1,0xffff00);}
static int prova;
__attribute__((used)) static volatile long pieno=1; /* .data non vuota: con filesz 0 il kernel 4.19 fallisce la execve (padzero EFAULT) */
static void rett(int x,int y,int w,int h,uint32_t c){for(int j=0;j<h;j++)for(int i=0;i<w;i++)if(x+i>=0&&y+j>=0)punto(x+i,y+j,c);}
static void freccia(int x,int y,int v,uint32_t c){ /* v: 0 su, 1 giu', 2 sinistra, 3 destra; x,y = punta */
 for(int i=0;i<30;i++)for(int j=-i;j<=i;j++){int a=v==0?i:v==1?-i:j,b=v==2?i:v==3?-i:j;if(v<2)punto(x+j,y+a,c);else punto(x+b,y+j,c);}
 if(v<2)rett(x-8,v==0?y+30:y-50,16,20,c);else rett(v==2?x+30:x-50,y-8,20,16,c);}
static int lungo(const char*s){int n=0;while(s[n])n++;return n;}
static void centro(int y,const char*t,int s,uint32_t c){riga(((int)W-lungo(t)*8*s)/2,y,t,s,c);}
static void immagine(void){
 static const uint32_t col[8]={0xffffff,0xffff00,0x00ffff,0x00ff00,0xff00ff,0xff0000,0x0000ff,0x000000};
 int w=W,h=H;pulisci();
 rett(0,0,w,3,0xffffff);rett(0,h-3,w,3,0xffffff);rett(0,0,3,h,0xffffff);rett(w-3,0,3,h,0xffffff);
 freccia(w/2,10,0,0xffff00);riga(w/2+44,20,"ALTO",2,0xffff00);
 freccia(w/2,h-11,1,0xffff00);riga(w/2+44,h-52,"BASSO",2,0xffff00);
 freccia(10,h/2,2,0xffff00);riga(12,h/2+38,"SINISTRA",1,0xffff00);
 freccia(w-11,h/2,3,0xffff00);riga(w-62,h/2+38,"DESTRA",1,0xffff00);
 riga(12,10,"1",3,0x80ff80);riga(w-36,10,"2",3,0x80ff80);riga(12,h-58,"3",3,0x80ff80);riga(w-36,h-58,"4",3,0x80ff80);
 centro(72,"LINUX",11,0xffffff);centro(250,"Ciao!",4,0x80ff80);
 for(int i=0;i<8;i++){rett(112+i*100,430,100,56,col[i]);int g=i*255/7;rett(112+i*100,490,100,34,g<<16|g<<8|g);}}
static int bianco; /* prova di luce: 15 s bianco pieno, 15 s LINUX gigante nero su bianco */
static void luce(long g){rett(0,0,W,H,0xffffff);if(g&1){riga(((int)W-5*8*24)/2,((int)H-16*24)/2,"LINUX",24,0x000000);}}
static void scrivi(void){if(bianco)return;if(prova){int y=326,i=0;
  for(int r=0;r<2;r++){char l[45];int n=0;while(testo[i]&&testo[i]!='\n'){if(n<44)l[n++]=testo[i];i++;}if(testo[i])i++;l[n]=0;rett(112,y,800,32,0x101830);centro(y,l,2,0xffffff);y+=44;}return;}
 int y=28,i=0,n=0;
 while(testo[i]&&y<(int)H-90){int s=2;if(testo[i]=='#'){s=4;i++;}n=0;
  for(;testo[i]&&testo[i]!='\n';i++,n++)lettera(40+n*8*s,y,testo[i],s,s==4?0x80ff80:0xffffff);
  for(;40+(n+1)*8*s<(int)W-8;n++)lettera(40+n*8*s,y,' ',s,0);
  if(testo[i])i++;
  y+=16*s+4;}
 for(;y<(int)H-66;y++)for(uint32_t x=8;x<W-8;x++)punto(x,y,0x101830);}
static int prepara(int fd){
 struct drm_mode_card_res r={0};
 r.connector_id_ptr=(long)conns;r.crtc_id_ptr=(long)crtcs;r.encoder_id_ptr=(long)encs;r.fb_id_ptr=(long)fbs;
 r.count_connectors=r.count_crtcs=r.count_encoders=r.count_fbs=16;
 if(ioctl(fd,DRM_IOCTL_MODE_GETRESOURCES,&r)<0)return -1;
 for(int giro=0;giro<2;giro++)for(uint32_t i=0;i<r.count_connectors&&i<16;i++){
  struct drm_mode_get_connector c={0};uint32_t ce[8];uint32_t pr[64];uint64_t pv[64];
  c.connector_id=conns[i];if(ioctl(fd,DRM_IOCTL_MODE_GETCONNECTOR,&c)<0)continue;
  if(!c.count_modes||c.count_modes>64||c.count_encoders>8||c.count_props>64)continue;
  if(giro==0&&c.connection!=1)continue;
  c.modes_ptr=(long)modi;c.encoders_ptr=(long)ce;c.props_ptr=(long)pr;c.prop_values_ptr=(long)pv;
  if(ioctl(fd,DRM_IOCTL_MODE_GETCONNECTOR,&c)<0||!c.count_encoders)continue;
  for(uint32_t e=0;e<c.count_encoders;e++){struct drm_mode_get_encoder en={0};en.encoder_id=ce[e];
   if(ioctl(fd,DRM_IOCTL_MODE_GETENCODER,&en)<0)continue;
   for(uint32_t k=0;k<r.count_crtcs&&k<16;k++){if(!(en.possible_crtcs&(1u<<k)))continue;
    struct drm_mode_create_dumb d={0};d.width=modi[0].hdisplay;d.height=modi[0].vdisplay;d.bpp=32;
    if(ioctl(fd,DRM_IOCTL_MODE_CREATE_DUMB,&d)<0)continue;
    struct drm_mode_fb_cmd f={0};f.width=d.width;f.height=d.height;f.pitch=d.pitch;f.bpp=32;f.depth=24;f.handle=d.handle;
    struct drm_mode_map_dumb m={0};m.handle=d.handle;
    if(ioctl(fd,DRM_IOCTL_MODE_ADDFB,&f)<0||ioctl(fd,DRM_IOCTL_MODE_MAP_DUMB,&m)<0)continue;
    long a=sc(222,0,d.size,3,1,fd,m.offset);if(a<0&&a>-4096)continue;
    px=(void*)a;W=d.width;H=d.height;passo=d.pitch/4;pulisci();
    struct drm_mode_crtc s={0};s.crtc_id=crtcs[k];s.fb_id=f.fb_id;s.set_connectors_ptr=(long)&conns[i];s.count_connectors=1;s.mode=modi[0];s.mode_valid=1;
    if(ioctl(fd,DRM_IOCTL_MODE_SETCRTC,&s)<0){msg("schermo: SETCRTC rifiutato\n");continue;}
    msg("schermo: ACCESO ");msg(modi[0].name);msg("\n");return f.fb_id;}}}
 return -1;}
void corpo(long*sp){char**av=(char**)(sp+1);if(sp[0]<2)fine(2);
 int fd=-1,fb=-1;
 for(int t=0;t<40&&fb<0;t++){if(t)dormi(250);
  for(int k=0;k<2&&fb<0;k++){char p[]="/dev/dri/card0";p[13]='0'+k;fd=openr(p,2);if(fd<0)continue;fb=prepara(fd);if(fb<0)sc(57,fd,0,0,0,0,0);}}
 if(fb<0){msg("schermo: NESSUNO SCHERMO\n");fine(1);}
 prova=sp[0]>2;bianco=prova&&av[2][0]=='b';if(bianco)sfondo=0xffffff;else if(prova)immagine();else cornice();long giri=0;
 for(;;giri++){if(bianco&&giri%30==0)luce(giri/30);int f=openr(av[1],0);if(f>=0){long n=sc(63,f,(long)testo,sizeof testo-1,0,0,0);sc(57,f,0,0,0,0,0);if(n>0){testo[n]=0;scrivi();
   struct drm_mode_fb_dirty_cmd z={0};z.fb_id=fb;ioctl(fd,DRM_IOCTL_MODE_DIRTYFB,&z);}}dormi(500);}}
__asm__(".globl _start\n_start: mov x0,sp\n b corpo\n");
