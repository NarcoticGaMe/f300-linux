#!/usr/bin/env python3
"""Da costruisci.sh ai file finali, solo sul PC:
 - img/installata2/prova-n.bin e prova-s.bin: la versione installata, normale e soccorso, da provare in RAM con passo.py (memoria interna in sola lettura)
 - aggiornamento/: SOLO recovery (nuovo e vecchio = quello installato il 26/12) con piano.json"""
import os; F300=os.environ.get('F300',os.path.expanduser('~/f300-linux'))
import sys,os,struct,hashlib,json,re,subprocess
Q=os.path.dirname(os.path.abspath(__file__))+'/'; L=Q+'costruzione/lav/'; P=F300+'/analisi/parti/'; sha=lambda d:hashlib.sha256(d).hexdigest()
# --- pacchetti RAM: stessa forma di sorgenti/unisci.py
src=open(Q+'../sorgenti/unisci.py').read(); a=src.index('K=bytes('); b=src.index('modello='); ns={}; exec('import struct\n'+src[a:b],ns); rc4,crc=ns['rc4'],ns['crc']
mod=open(F300+'/loader-rk3326/pronto/rk3326_loader_v2.07.135.bin','rb').read(); assert crc(mod[:-4])==struct.unpack('<I',mod[-4:])[0]
UR=Q+'costruzione/ub-ram/'; base=open(UR+'u-boot-rockchip-usb472.bin','rb').read(); ddr=open(UR+'u-boot-rockchip-usb471.bin','rb').read(); assert ddr==open(Q+'../img/471-ddr.bin','rb').read(),'primo stadio diverso da quello provato'
os.makedirs(Q+'../img/installata2',exist_ok=True); som=''
pad=lambda d:d+bytes(-len(d)%2048)
for v in 'ns':
    itb=open(L+f'prova-{v}.itb','rb').read(); assert len(base)<0x200000 and 0x200000+len(itb)<0x2000000 and len(itb)<=0x1800000
    d2=base+bytes(0x200000-len(base))+itb; h=bytearray(mod[:102]); h[25]=1; h[26:30]=struct.pack('<I',102); h[31]=1; h[32:36]=struct.pack('<I',159); h[37]=0; h[38:42]=struct.pack('<I',216)
    e=b'';c=b''
    for t,n,d,r in((1,'ddr207',ddr,1),(2,'ram-'+v,d2,0)): d=pad(d); e+=struct.pack('<BI',57,t)+n.encode('utf-16le').ljust(40,b'\0')+struct.pack('<III',216+len(c),len(d),r); c+=rc4(d)
    f=bytes(h)+e+c; f+=struct.pack('<I',crc(f)); n=f'prova-{v}.bin'; open(Q+'../img/installata2/'+n,'wb').write(f); som+=sha(f)+'  '+n+'\n'
    x,l=struct.unpack_from('<II',f,159+45); assert rc4(f[x:x+l])[:len(d2)]==d2; print(n,len(f),sha(f)[:16])
open(Q+'../img/installata2/SOMME','w').write(som)
# --- recovery: scelta + U-Boot + FIT con due sistemi
sc=bytearray(open(Q+'costruzione/scelta-solo-linux.bin','rb').read()); ub=open(Q+'costruzione/ub-src/u-boot.bin','rb').read(); fit=open(L+'inst.itb','rb').read()
i=sc.index(struct.pack('<I',0x5ce17a00)); assert i==0x40; UBA,FITA=0x02800000,0x0a000000
# la lettera di "default" nella FIT: proprieta' (3, lunghezza 2, indice nome) seguita da 'n\0'; deve essere una sola e cambiarla deve scegliere il soccorso
off_str=struct.unpack_from('>I',fit,12)[0]; idx=fit.index(b'\0default\0',off_str)+1-off_str; k=fit.find(struct.pack('>III',3,2,idx)+b'n\0'); assert k>0 and fit.find(struct.pack('>III',3,2,idx),k+1)<0; k+=12
g=bytearray(fit); g[k]=ord('s')
for z,at in((fit,'n'),(bytes(g),'s')):
    open(L+'x.itb','wb').write(z); assert subprocess.run(['fdtget','-t','s',L+'x.itb','/configurations','default'],capture_output=True,text=True).stdout.strip()==at
al=lambda n:(n+4095)&~4095; u=al(len(sc)+4096); f=u+al(len(ub)); fine=al(f+len(fit)); assert 0x280000+fine<UBA,'troppo grande'
assert FITA+len(fit)<0x0c000000
struct.pack_into('<IIQIIQIIQ',sc,i+8,u,len(ub),UBA,f,len(fit),FITA,0,0,FITA+k); struct.pack_into('<Q',sc,16,fine)
K=bytearray(fine); K[:len(sc)]=sc; K[u:u+len(ub)]=ub; K[f:f+len(fit)]=fit
m=open(P+'recovery.img','rb').read(); h=bytearray(m[:2048]); pg=2048; p=lambda n:(n+pg-1)//pg*pg; q=lambda o:struct.unpack_from('<I',m,o)[0]
kv,rv,sec,dl,rd=q(8),q(16),q(24),q(1648),q(1632); ramd=b'NIENTE'.ljust(2048,b'\0'); dt=p(kv)+p(rv)+p(sec)+p(rd)+pg; dtb=m[dt:dt+dl]; assert dtb[:4]==b'\xd0\x0d\xfe\xed'
struct.pack_into('<I',h,8,len(K)); struct.pack_into('<I',h,16,len(ramd)); struct.pack_into('<I',h,24,0); struct.pack_into('<IQ',h,1632,0,0); s=hashlib.sha1()
for x in(bytes(K),ramd,b'',b'',dtb): s.update(x); s.update(struct.pack('<I',len(x)))
h[576:608]=s.digest().ljust(32,b'\0'); rec=bytes(h)+bytes(K).ljust(p(len(K)),b'\0')+ramd+dtb.ljust(p(dl),b'\0')
# --- solo recovery. "Vecchio" = cio' che c'e' adesso nella memoria: la versione installata il 26/12, seguita dai resti dell'originale
part=json.load(open(F300+'/domattina/partizioni.json')); D=Q+'aggiornamento/'; os.makedirs(D,exist_ok=True); V=Q+'../installa/solo-linux/'; pv=[x for x in json.load(open(V+'piano.json'))['pezzi'] if x['parte']=='recovery'][0]
v=open(V+'recovery-nuovo.bin','rb').read(); assert sha(v)==pv['nuovo'] and len(v)==pv['settori']*512; tutto=v+m[len(v):]; assert len(tutto)==part['recovery'][1]*512==len(m)
x=rec.ljust(-(-len(rec)//4096)*4096,b'\0'); n=max(len(x),len(v)); n=-(-n//4096)*4096; assert n<=len(m); x=x+tutto[len(x):n]; v=tutto[:n]
open(D+'recovery-nuovo.bin','wb').write(x); open(D+'recovery-vecchio.bin','wb').write(v); J=[dict(parte='recovery',settore=part['recovery'][0],settori=n//512,nuovo=sha(x),vecchio=sha(v))]; json.dump({'pezzi':J},open(D+'piano.json','w'),indent=1)
print('recovery settori',part['recovery'][0],'-',part['recovery'][0]+n//512-1,'(%d, %d byte)'%(n//512,n),'\nnuovo  ',sha(x),'\nvecchio',sha(v))
