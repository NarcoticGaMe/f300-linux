/* eventi SECONDI: stampa i tasti (telecomando, pulsanti) da tutti gli ingressi. Solo lettura. */
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <poll.h>
#include <time.h>
#include <sys/ioctl.h>
#include <linux/input.h>
int main(int c,char**v){struct pollfd p[16];char n[16][64]={{0}};int k=0;for(int i=0;i<16;i++){char f[32];snprintf(f,32,"/dev/input/event%d",i);int d=open(f,O_RDONLY|O_NONBLOCK);if(d<0)continue;ioctl(d,EVIOCGNAME(63),n[k]);unsigned long t=0;ioctl(d,EVIOCGBIT(0,sizeof t),&t);printf("ascolto %s \"%s\"%s\n",f,n[k],t>>EV_KEY&1?"":" (senza tasti, ignorato)");if(!(t>>EV_KEY&1)){close(d);continue;}p[k].fd=d;p[k++].events=POLLIN;}
 fflush(stdout);time_t e=time(0)+(c>1?atoi(v[1]):20);int q=0;while(time(0)<e){if(poll(p,k,300)<=0)continue;for(int i=0;i<k;i++)if(p[i].revents&POLLIN){struct input_event x;while(read(p[i].fd,&x,sizeof x)==sizeof x)if(x.type==EV_KEY){printf("%s: tasto %d %s\n",n[i],x.code,x.value==1?"premuto":x.value?"ripetuto":"lasciato");q++;}}fflush(stdout);}
 printf("eventi: %d\n",q);return !q;}
