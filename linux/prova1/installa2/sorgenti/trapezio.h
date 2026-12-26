/* trapezio.h: raddrizza l'immagine quando il proiettore non e' perpendicolare al muro. NV12 -> NV12, interpolazione bilineare, 3 fili.
 * FILE: due numeri "O V" (-40..40: O>0 rimpicciolisce il lato sinistro, O<0 il destro; V>0 il lato alto, V<0 il basso)
 *       oppure otto numeri: angoli x y in punti del pannello, da alto-sinistra in senso orario. Si rilegge da solo quando cambia. */
#include <pthread.h>
#include <sys/stat.h>
#define TF 3
typedef struct{int W,H,sp,w,h,dp;const uint8_t*src;uint8_t*dst,*cop;double m[9];}trap_t;
static trap_t tr;static pthread_barrier_t tb1,tb2,tb3;static int tr_vivi;static pthread_t tr_f[TF];static volatile int tr_fine;
/* matrice che porta un punto del pannello nel punto dell'immagine: 8 equazioni, Gauss con perno */
static int trap_matrice(const double*q,int W,int H,double*m){double a[8][9]={{0}};double s[8]={0,0,W-1,0,W-1,H-1,0,H-1};
 for(int i=0;i<4;i++){double x=q[2*i],y=q[2*i+1],u=s[2*i],v=s[2*i+1];double r1[9]={x,y,1,0,0,0,-u*x,-u*y,u},r2[9]={0,0,0,x,y,1,-v*x,-v*y,v};memcpy(a[2*i],r1,sizeof r1);memcpy(a[2*i+1],r2,sizeof r2);}
 for(int c=0;c<8;c++){int p=c;for(int r=c+1;r<8;r++)if(fabs(a[r][c])>fabs(a[p][c]))p=r;if(fabs(a[p][c])<1e-9)return -1;if(p!=c)for(int k=0;k<9;k++){double t=a[p][k];a[p][k]=a[c][k];a[c][k]=t;}
  for(int r=0;r<8;r++)if(r!=c){double f=a[r][c]/a[c][c];for(int k=c;k<9;k++)a[r][k]-=f*a[c][k];}}
 for(int i=0;i<8;i++)m[i]=a[i][8]/a[i][i];m[8]=1;return 0;}
/* quadrilatero convesso, dentro il pannello, non troppo piccolo */
static int trap_valido(const double*q,int w,int h){for(int i=0;i<4;i++){const double*a=q+2*i,*b=q+2*((i+1)&3),*c=q+2*((i+2)&3);if(a[0]<0||a[1]<0||a[0]>w-1||a[1]>h-1)return 0;if((b[0]-a[0])*(c[1]-b[1])-(b[1]-a[1])*(c[0]-b[0])<w*h*.05)return 0;}return 1;}
static int trap_num;   /* terzo numero facoltativo dopo O V: cifra 0-9 grande al centro, per scegliere a occhio */
static int trap_leggi(const char*f,int W,int H,int w,int h,double*q){FILE*e=fopen(f,"r");if(!e)return -1;double n[8];int k=0;while(k<8&&fscanf(e,"%lf",n+k)==1)k++;fclose(e);
 trap_num=k==3?(int)n[2]+1:0;if(trap_num<0||trap_num>10)trap_num=0;
 if(k==2||k==3){double o=n[0],v=n[1];if(!(fabs(o)<=40&&fabs(v)<=40))return -2;if(o==0&&v==0&&k==2)return 1;double iw=w,ih=(double)w*H/W;if(ih>h){ih=h;iw=(double)h*W/H;}double x0=(w-iw)/2,x1=x0+iw-1,y0=(h-ih)/2,y1=y0+ih-1;
  double al=v>0?iw*v/200:0,ba=v<0?-iw*v/200:0,si=o>0?ih*o/200:0,de=o<0?-ih*o/200:0;double r[8]={x0+al,y0+si,x1-al,y0+de,x1-ba,y1-de,x0+ba,y1-si};memcpy(q,r,sizeof r);}
 else if(k==8)memcpy(q,n,sizeof n);else return -2;return trap_valido(q,w,h)?0:-2;}
#include "trap_neon.h"
static inline int bil(const uint8_t*p,int sp,int c,int fu,int fv){int a=p[0]*(256-fu)+p[c]*fu,b=p[sp]*(256-fu)+p[sp+c]*fu;return (a*(256-fv)+b*fv+32768)>>16;}
/* c=1 luminosita', c=2 colore (coppie UV, meta' risoluzione).
 * Il limite e' la memoria, non il calcolo. Quindi: geometria calcolata una volta sola (un tratto = 16 punti, 16 byte) e, per ogni filo, un anello di poche righe sorgente che resta in cache. */
#define TR_P 16
typedef struct{int32_t fu,fv,du,dv;}tratto;   /* 16.16; du,dv per un punto, con altri 8 bit di resto */
static tratto*tr_t[2];static size_t tr_c;static int tr_righe[2];static uint8_t*tr_an[TF];
static int trap_tabella(void){int w=(tr.w+TR_P-1)/TR_P,w2=(tr.w/2+TR_P-1)/TR_P;size_t n=(size_t)w*tr.h+(size_t)w2*(tr.h/2);if(n>tr_c){free(tr_t[0]);tr_t[0]=malloc(n*sizeof(tratto));tr_c=tr_t[0]?n:0;if(!tr_c)return -1;}tr_t[1]=tr_t[0]+(size_t)w*tr.h;const double*m=tr.m;
 for(int c=1;c<3;c++){int L=c==1?w:w2,h=tr.h/c,H=tr.H/c,alto=0;double ku=c==2?.5:1,off=c==2?-.25:0,dx=TR_P*c,X=c==2?.5:0;for(int y=0;y<h;y++){double Y=c==2?2*y+.5:y;tratto*t=tr_t[c-1]+(size_t)L*y;int lo=H,hi=-1;for(int x=0;x<L;x++){double a=X+x*dx,b=a+dx,z=m[6]*a+m[7]*Y+m[8],z2=m[6]*b+m[7]*Y+m[8];double u=((m[0]*a+m[1]*Y+m[2])/z)*ku+off,v=((m[3]*a+m[4]*Y+m[5])/z)*ku+off,u2=((m[0]*b+m[1]*Y+m[2])/z2)*ku+off,v2=((m[3]*b+m[4]*Y+m[5])/z2)*ku+off;int W=tr.W/c;
   if((u<-2&&u2<-2)||(v<-2&&v2<-2)||(u>W+2&&u2>W+2)||(v>H+2&&v2>H+2)){t[x].fu=INT32_MIN;continue;}
   t[x]=(tratto){(int)lrint(u*65536),(int)lrint(v*65536),(int)lrint((u2-u)/TR_P*(1<<24)),(int)lrint((v2-v)/TR_P*(1<<24))};int p=(int)floor(v<v2?v:v2),q=(int)floor(v<v2?v2:v)+1;if(p<0)p=0;if(q>H-1)q=H-1;if(p<lo)lo=p;if(q>hi)hi=q;}
   if(hi-lo+1>alto)alto=hi-lo+1;}
  int r=16;while(r<alto+4)r*=2;tr_righe[c-1]=r;}
 int r=tr_righe[0]>tr_righe[1]?tr_righe[0]:tr_righe[1];for(int i=0;i<TF;i++){free(tr_an[i]);tr_an[i]=malloc((size_t)(r+16)*tr.sp+64);if(!tr_an[i])return -1;}return 0;}
static void trap_righe(const trap_t*t,int c,int y0,int y1,uint8_t*an){int W=t->W/c,H=t->H/c,w=t->w/c,sp=t->sp,L=(w+TR_P-1)/TR_P,Mu=(W-1)<<16,Mv=(H-1)<<16,ma=tr_righe[c-1]-1,pronta=0;const uint8_t*s=t->src+(c==2?(size_t)sp*t->H:0);uint8_t*d=t->dst+(c==2?(size_t)t->dp*t->h:0),riga[4096]__attribute__((aligned(64)));
 for(int y=y0;y<y1;y++){const tratto*q=tr_t[c-1]+(size_t)L*y;memset(riga,c==2?128:16,t->w);
  int lo=H,hi=-1;for(int x=0;x<L;x++)if(q[x].fu!=INT32_MIN){int a=q[x].fv>>16,b=(q[x].fv+(q[x].dv>>8)*TR_P)>>16;if(a>b){int z=a;a=b;b=z;}if(a<lo)lo=a;if(b>hi)hi=b;}
  if(hi>=0){lo=lo<1?0:lo-1;hi+=2;if(hi>H-1)hi=H-1;if(lo>pronta)pronta=lo;for(;pronta<=hi;pronta++){int r=pronta&ma;memcpy(an+(size_t)r*sp,s+(size_t)pronta*sp,W*c);if(r<8)memcpy(an+(size_t)(r+ma+1)*sp,an+(size_t)r*sp,W*c);}}   /* le prime 8 righe dell'anello sono ripetute in fondo: un tratto non si spezza mai */
  for(int x=0;x<w;x+=TR_P,q++){if(q->fu==INT32_MIN)continue;int du=q->du>>8,dv=q->dv>>8;for(int k=0;k<TR_P&&x+k<w;k+=8){int fu=q->fu+(int)(((int64_t)q->du*k)>>8),fv=q->fv+(int)(((int64_t)q->dv*k)>>8),n=w-x-k<8?w-x-k:8;
   int eu=fu+du*7,ev=fv+dv*7;uint8_t*o=riga+(x+k)*c;
   if(fu>=0&&fv>=0&&eu>=0&&ev>=0&&fu<Mu&&eu<Mu&&fv<Mv&&ev<Mv){int b=(fv<ev?fv:ev)>>16;fv-=(b&~ma)<<16;
    if(n==8&&(c==1?tn_otto(an,sp,1,fu,fv,du,dv,o):tn_otto(an,sp,2,fu,fv,du,dv,o)&&tn_otto(an,sp,2,fu+4*du,fv+4*dv,du,dv,o+8)));
    else for(int i=0;i<n;i++,fu+=du,fv+=dv){const uint8_t*p=an+(fv>>16)*sp+(fu>>16)*c;for(int g=0;g<c;g++)o[c*i+g]=bil(p+g,sp,c,fu>>8&255,fv>>8&255);}
   }else for(int i=0;i<n;i++,fu+=du,fv+=dv){if(fu<-32768||fv<-32768||fu>Mu+32768||fv>Mv+32768)continue;int gu=fu<0?0:fu>=Mu?Mu-1:fu,gv=fv<0?0:fv>=Mv?Mv-1:fv;const uint8_t*p=an+((gv>>16)&ma)*sp+(gu>>16)*c;for(int g=0;g<c;g++)o[c*i+g]=bil(p+g,sp,c,gu>>8&255,gv>>8&255);}}}
  memcpy(d+(size_t)y*t->dp,riga,t->w);}}
static void trap_parte(int k){trap_righe(&tr,1,tr.h*k/TF,tr.h*(k+1)/TF,tr_an[k]);trap_righe(&tr,2,tr.h/2*k/TF,tr.h/2*(k+1)/TF,tr_an[k]);}
static void*trap_filo(void*a){int k=(int)(intptr_t)a;for(;;){pthread_barrier_wait(&tb1);if(tr_fine)return 0;trap_parte(k);pthread_barrier_wait(&tb3);}}
/* cifra a 7 segmenti, bianca con bordo nero, 120x200 al centro del pannello */
static void trap_cifra(uint8_t*d,int pd,int w,int h,int n){static const uint8_t S7[10]={0x3f,6,0x5b,0x4f,0x66,0x6d,0x7d,7,0x7f,0x6f};static const short z[7][4]={{0,0,120,24},{96,0,120,112},{96,88,120,200},{0,176,120,200},{0,88,24,200},{0,0,24,112},{0,88,120,112}};int X=(w-120)/2,Y=(h-200)/2;
 for(int y=-16;y<216;y++)memset(d+(size_t)(Y+y)*pd+X-16,16,152);for(int y=-8;y<108;y++)memset(d+(size_t)pd*h+(size_t)(Y/2+y)*pd+((X-16)&~1),128,152);
 for(int k=0;k<7;k++)if(S7[n]>>k&1)for(int y=z[k][1];y<z[k][3];y++)memset(d+(size_t)(Y+y)*pd+X+z[k][0],235,z[k][2]-z[k][0]);}
static void trap_applica(const uint8_t*src,uint8_t*dst){if(!tr_vivi){tr_vivi=1;tr_fine=0;pthread_barrier_init(&tb1,0,TF);pthread_barrier_init(&tb2,0,TF);pthread_barrier_init(&tb3,0,TF);for(int i=1;i<TF;i++)pthread_create(tr_f+i,0,trap_filo,(void*)(intptr_t)i);}
 tr.src=src;tr.dst=dst;pthread_barrier_wait(&tb1);trap_parte(0);pthread_barrier_wait(&tb3);if(trap_num)trap_cifra(dst,tr.dp,tr.w,tr.h,trap_num-1);}
static void trap_chiudi(void){if(!tr_vivi)return;tr_fine=1;pthread_barrier_wait(&tb1);for(int i=1;i<TF;i++)pthread_join(tr_f[i],0);tr_vivi=0;}
