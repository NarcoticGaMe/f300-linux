"""integra.py ORIGINE DESTINAZIONE: aggiunge gli agganci per griglia, colore e suono a hdmi.c e trapezio.h.
Legge i due file da ORIGINE e scrive le copie modificate in DESTINAZIONE; l'originale non cambia. Se un punto d'aggancio non c'e'
(per esempio perche' hdmi.c e' cambiato) si ferma e dice quale. Per compilare serve anche -I linux/telefono/proiettore."""
import os, sys
if len(sys.argv) != 3 or os.path.realpath(sys.argv[1]) == os.path.realpath(sys.argv[2]): sys.exit(__doc__)
b, dest = (x + '/' for x in sys.argv[1:])
def sost(s,a,c):
    
    if s.count(a) != 1: sys.exit(f'aggancio trovato {s.count(a)} volte invece di 1: {a[:100]!r}')
    return s.replace(a, c)
t=open(b+'trapezio.h').read()
t=sost(t,'#define TF 3\n','#define TF 3\n#include "angoli.h"\n#include "colore.h"\nstatic colore_t tr_col;static int tr_colsu;static uint8_t*tr_colm;static size_t tr_coln;   /* colore: secondo passaggio, da memoria normale a quella dello schermo */\n')
t=sost(t,'else if(k==8)memcpy(q,n,sizeof n);','else if(k==8){memcpy(q,n,sizeof n);angoli_adatta(q,W,H);}')
t=sost(t,'pthread_barrier_wait(&tb1);if(tr_fine)return 0;trap_parte(k);pthread_barrier_wait(&tb3);','pthread_barrier_wait(&tb1);if(tr_fine)return 0;trap_parte(k);if(tr_colsu){pthread_barrier_wait(&tb2);trap_tinta(k);}pthread_barrier_wait(&tb3);')
t=sost(t,'static void*trap_filo','static uint8_t*tr_vero;static int tr_verop;static void trap_tinta(int k){colore_righe(&tr_col,tr.dst,tr.dp,tr_vero,tr_verop,tr.w,tr.h,tr.h*k/TF&~1,tr.h*(k+1)/TF&~1);}\nstatic void*trap_filo')
t=sost(t,'tr.src=src;tr.dst=dst;pthread_barrier_wait(&tb1);trap_parte(0);pthread_barrier_wait(&tb3);','if(tr_colsu){size_t n=(size_t)tr.dp*tr.h*3/2;if(n>tr_coln){free(tr_colm);tr_colm=malloc(n);tr_coln=tr_colm?n:0;if(!tr_colm)tr_colsu=0;}}\n tr.src=src;tr.dst=tr_colsu?tr_colm:dst;tr_vero=dst;tr_verop=tr.dp;pthread_barrier_wait(&tb1);trap_parte(0);if(tr_colsu){pthread_barrier_wait(&tb2);trap_tinta(0);}pthread_barrier_wait(&tb3);')
os.makedirs(dest, exist_ok=True)
open(dest+'trapezio.h','w').write(t)
s=open(b+'hdmi.c').read()
s=sost(s,'#include "trapezio.h"\n','#include "trapezio.h"\n#include "schermate.h"\n')
# audio
s=sost(s,'static int converti(','#include "equalizzatore.h"\n#include <sys/stat.h>\n#ifndef RUN\n#define RUN "/run"\n#endif\n/* filtri da RUN/suono, riletti quando cambiano; RUN/hdmi.rumore = 12 s di silenzio, il tempo di avviare il video sul telefono, e 10 s di rumore rosa senza filtri */\nstatic eq_t aeq={{.g=1,.rapporto=1}};static int arosa;\nstatic void suono_vivo(void){static int g;static struct timespec ora;struct stat z;if(g++&63)return;if(!unlink(RUN "/hdmi.rumore")){arosa=1056000;DICO("rumore di prova: 10 s, dopo 12 di silenzio");}\n if(stat(RUN "/suono",&z))ZERO(z);if(z.st_mtim.tv_sec==ora.tv_sec&&z.st_mtim.tv_nsec==ora.tv_nsec)return;ora=z.st_mtim;char b[700]="";FILE*f=fopen(RUN "/suono","r");if(f){int n=fread(b,1,sizeof b-1,f);b[n>0?n:0]=0;fclose(f);}eq_conf c;if(eq_leggi(b,&c)){DICO("suono: filtri non validi, lascio com\'era");return;}eq_cambia(&aeq,&c);DICO("suono: %d filtri",c.n);}\nstatic int converti(')
s=sost(s,'int k=0;float g=volora/100.f,pic=0;static float t[2*PER*3];','int k=0;float g=volora/100.f,pic=0;static float t[2*PER*3];suono_vivo();')
s=sost(s,'+z-a))))*g;t[2*k+c]=v;v=v<0?-v:v;if(v>pic)pic=v;}}','+z-a))));t[2*k+c]=v;}}\n if(arosa>0){if(arosa>480000)memset(t,0,2*k*sizeof*t);else eq_rosa(t,k);arosa-=k;}else eq_applica(&aeq,t,k);for(int i=0;i<2*k;i++){float v=t[i]*=g;v=v<0?-v:v;if(v>pic)pic=v;}   /* filtri prima del volume: il compressore lavora uguale a ogni volume */')
# colore: rilettura dentro trap_guarda
s=sost(s,'static void trap_guarda(uint32_t w,uint32_t h,uint32_t passo,int forza){struct stat z;if(!ftrap||!w)return;if(stat(ftrap,&z)){','static int colore_guarda(void){static struct timespec ora;struct stat z;if(stat(RUN "/colore",&z))ZERO(z);if(z.st_mtim.tv_sec==ora.tv_sec&&z.st_mtim.tv_nsec==ora.tv_nsec)return 0;ora=z.st_mtim;int v[6],k=0;FILE*f=fopen(RUN "/colore","r");if(f){k=fscanf(f,"%d %d %d %d %d %d",v,v+1,v+2,v+3,v+4,v+5);fclose(f);}\n int su=k==6&&colore_valido(v)&&!colore_neutro(v);if(su)colore_prepara(v,&tr_col);tr_colsu=su;if(su)DICO("colore: luce %d %d %d, contrasto %d, saturazione %d, luminosita\' %d",v[0],v[1],v[2],v[3],v[4],v[5]);else DICO("colore: nessuna correzione");return 1;}\nstatic void trap_guarda(uint32_t w,uint32_t h,uint32_t passo,int forza){struct stat z;if(!ftrap||!w)return;forza|=colore_guarda();int manca=stat(ftrap,&z);if(manca&&tr_colsu){ZERO(z);z.st_mtim.tv_sec=1;manca=0;}if(manca){')
s=sost(s,'trap_q);if(k==1){','trap_q);if(tr_colsu&&(k==1||k==-1)){double a=modo.hdisplay,b=modo.vdisplay,x=a,y=a*h/w;if(y>b){y=b;x=b*w/h;}double x0=(a-x)/2,y0=(b-y)/2,r[8]={x0,y0,x0+x-1,y0,x0+x-1,y0+y-1,x0,y0+y-1};memcpy(trap_q,r,sizeof r);k=0;}   /* solo colore: stessa strada, senza deformare */\n if(k==1){')
s=sost(s,'ispora=isprid||(ftrap&&!access(ftrap,F_OK));','ispora=isprid||(ftrap&&(!access(ftrap,F_OK)||!access(RUN "/colore",F_OK)));')
s=sost(s,'int vuole=isprid||!access(ftrap,F_OK);','int vuole=isprid||!access(ftrap,F_OK)||!access(RUN "/colore",F_OK);')
s=sost(s,'int esito;if(trap_su&&vista','int esito;const uint8_t*fissa=ftrap?schermata_attiva(RUN "/schermata",modo.hdisplay,modo.vdisplay):0;static int era;if(!fissa!=!era){era=!!fissa;if(era)DICO("schermata fissa accesa");else DICO("schermata fissa spenta");}\n    if(fissa&&!trap_memorie()){schermata_copia(fissa,tmem[trap_pross],tpasso,modo.hdisplay,modo.vdisplay);\n     esito=drmModeSetPlane(dfd,piano,crtc,tfb[trap_pross],0,0,0,modo.hdisplay,modo.vdisplay,0,0,modo.hdisplay<<16,modo.vdisplay<<16);trap_pross=(trap_pross+1)%3;}\n    else if(trap_su&&vista')
open(dest+'hdmi.c','w').write(s)
