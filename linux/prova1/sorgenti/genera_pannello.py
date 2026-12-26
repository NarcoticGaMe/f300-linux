"""Dalle tracce emulate del bootloader originale ricava i messaggi SPI (pannello.h). Lettura dell'ID a parte."""
import sys
def msg(f):
    L=[l.split() for l in open(f)];out=[];cs=1;b=[];sdi=0;scl=1;att=None
    for i,(a,v,*_) in enumerate(L):
        if a=='cs':
            if v=='1' and cs==0: out.append(('M',b));b=[]
            cs=int(v)
        elif a=='sdi':sdi=int(v)
        elif a=='scl':
            if v=='1' and scl==0 and cs==0:b.append(sdi)
            scl=int(v)
        elif a in('reset','enable'):out.append((a,int(v)))
        elif a=='us' and int(v)>=1000:out.append(('ms',int(v)//1000))
        elif a=='leggi':out.append(('R',))
    r=[]
    for x in out:
        if x[0]=='M':
            n=len(x[1]);r.append(('M',[int(''.join(map(str,x[1][k:k+8])),2) for k in range(0,n-n%8,8)],n))
        else:r.append(x)
    return r
if __name__=='__main__':
    o=[]
    for nome,f in(('tipo_a',sys.argv[1]),('tipo_b',sys.argv[2])):
        r=msg(f);k=max(i for i,x in enumerate(r) if x[0]=='reset')+2;dopo=r[k:];print('//',nome,'prima:',[x for x in r[:k] if x[0]!='R'],file=sys.stderr)
        t=[]
        for x in dopo:
            if x[0]=='M': assert x[2]%8==0;t+=[len(x[1])]+x[1]
            elif x[0]=='ms':
                assert x[1]<=255*2
                while x[1]>0:
                    p=min(x[1],250);t+=[0,p];x=('ms',x[1]-p)
            else: raise SystemExit(x)
        o.append('static const unsigned char %s[]={%s,255};'%(nome,','.join(map(str,t))))
        print(nome,len([x for x in dopo if x[0]=='M']),'messaggi',file=sys.stderr)
        for x in dopo:print('  ',x[0],bytes(x[1]).hex(' ') if x[0]=='M' else x[1],file=sys.stderr)
    print('\n'.join(o))
