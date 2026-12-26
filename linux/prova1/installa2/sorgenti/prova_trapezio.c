/* Prova di trapezio.h senza proiettore: prova_trapezio "O V" [USCITA.ppm] [giri]: disegna una scacchiera con testo finto, la raddrizza, misura il tempo e controlla gli angoli */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <time.h>
#include "trapezio.h"
int main(int c,char**v){int W=1024,H=576,w=1024,h=600;uint8_t*s=malloc(W*H*3/2+64),*d=malloc(w*h*3/2);for(int y=0;y<H;y++)for(int x=0;x<W;x++)s[y*W+x]=(x<4||y<4||x>=W-4||y>=H-4)?235:((x/64+y/64)&1)?((x%8<2||y%12<2)?40:200):90;
 for(int y=0;y<H/2;y++)for(int x=0;x<W/2;x++){s[W*H+y*W+2*x]=x<W/4?90:128;s[W*H+y*W+2*x+1]=y<H/4?128:170;}
 FILE*f=fopen("/tmp/trap2.prova","w");fprintf(f,"%s\n",v[1]);fclose(f);double q[8];int r=trap_leggi("/tmp/trap2.prova",W,H,w,h,q);printf("leggi %d\n",r);if(r)return r<0;
 tr=(trap_t){.W=W,.H=H,.sp=W,.w=w,.h=h,.dp=w,.cop=malloc(W*H*3/2+64)};if(trap_matrice(q,W,H,tr.m))return puts("matrice"),1;if(trap_tabella())return 1;
 double peg=0,att[8]={0,0,W-1,0,W-1,H-1,0,H-1};for(int i=0;i<4;i++){double x=q[2*i],y=q[2*i+1],z=tr.m[6]*x+tr.m[7]*y+1;double a=(tr.m[0]*x+tr.m[1]*y+tr.m[2])/z-att[2*i],b=(tr.m[3]*x+tr.m[4]*y+tr.m[5])/z-att[2*i+1];if(hypot(a,b)>peg)peg=hypot(a,b);}
 int G=c>3?atoi(v[3]):100;struct timespec a,b;clock_gettime(CLOCK_MONOTONIC,&a);for(int i=0;i<G;i++)trap_applica(s,d);clock_gettime(CLOCK_MONOTONIC,&b);
 /* confronto con il calcolo esatto punto per punto */ long er=0;int mx=0;for(int y=0;y<h;y++)for(int x=0;x<w;x++){double z=tr.m[6]*x+tr.m[7]*y+1,U=(tr.m[0]*x+tr.m[1]*y+tr.m[2])/z,V=(tr.m[3]*x+tr.m[4]*y+tr.m[5])/z;if(U<1||V<1||U>W-3||V>H-3){if((U<-2||V<-2||U>W+1||V>H+1)&&d[y*w+x]!=16)er+=1000;continue;}int i=U,j=V;double p=U-i,o=V-j;double e=(s[j*W+i]*(1-p)+s[j*W+i+1]*p)*(1-o)+(s[j*W+W+i]*(1-p)+s[j*W+W+i+1]*p)*o;int k=abs((int)(e+.5)-d[y*w+x]);if(k>mx)mx=k;er+=k>12;}
 printf("angoli %.3f punti, errore massimo %d, punti sbagliati %ld, %.2f ms per immagine\n",peg,mx,er,((b.tv_sec-a.tv_sec)+(b.tv_nsec-a.tv_nsec)/1e9)*1000/G);
 if(c>2&&*v[2]){f=fopen(v[2],"wb");fprintf(f,"P6 %d %d 255\n",w,h);for(int y=0;y<h;y++)for(int x=0;x<w;x++){double Y=1.164*(d[y*w+x]-16),U=d[w*h+y/2*w+(x&~1)]-128,V=d[w*h+y/2*w+(x|1)]-128;double k[3]={Y+1.793*V,Y-.213*U-.533*V,Y+2.112*U};for(int i=0;i<3;i++)fputc(k[i]<0?0:k[i]>255?255:k[i],f);}fclose(f);}
 trap_chiudi();return er>200;}
