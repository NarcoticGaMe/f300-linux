#!/usr/bin/env python3
"""impacchetta.py CARTELLA_VERSIONE PACCO   (chiamato da costruisci.sh). Solo file sul PC.
Fa aggiornamento/recovery-nuovo.bin (base + stato vuoto + primo pacco nel posto A), recovery-vecchio.bin e piano.json, nella forma
che vuole installa2/aggiorna.sh. "Vecchio" = la versione installata adesso ($ATTUALE, un recovery-nuovo.bin) seguita dai resti dell'originale."""
import os,sys,json,struct,hashlib,subprocess
Q=os.path.dirname(os.path.abspath(__file__))+'/';F300=os.environ.get('F300',os.path.expanduser('~/f300-linux'));M=2**20;sha=lambda d:hashlib.sha256(d).hexdigest()
UBA,FITA,CARICO=0x02800000,0x0a000000,0x280000;STATO,POSTO_A,POSTO=40*M,41*M,27*M
def default_fit(fit):   # posizione della lettera di "default": una sola, e cambiarla deve scegliere il soccorso
    s=struct.unpack_from('>I',fit,12)[0];i=fit.index(b'\0default\0',s)+1-s;c=struct.pack('>III',3,2,i);k=fit.find(c+b'n\0');assert k>0 and fit.find(c,k+1)<0;return k+12
def nocciolo(scelta,ub,fit):   # come installa2/impacchetta.py
    sc=bytearray(scelta);i=sc.index(struct.pack('<I',0x5ce17a00));assert i==0x40;al=lambda n:(n+4095)&~4095;u=al(len(sc)+4096);f=u+al(len(ub));fine=al(f+len(fit));assert CARICO+fine<UBA,'base troppo grande';assert FITA+len(fit)<0x0c000000
    struct.pack_into('<IIQIIQIIQ',sc,i+8,u,len(ub),UBA,f,len(fit),FITA,0,0,FITA+default_fit(fit));struct.pack_into('<Q',sc,16,fine);K=bytearray(fine);K[:len(sc)]=sc;K[u:u+len(ub)]=ub;K[f:f+len(fit)]=fit;return bytes(K)
def immagine(m,K):   # intestazione Android: quella originale, con le grandezze e l'impronta nuove
    h=bytearray(m[:2048]);pg=2048;p=lambda n:(n+pg-1)//pg*pg;q=lambda o:struct.unpack_from('<I',m,o)[0];kv,rv,sec,dl,rd=q(8),q(16),q(24),q(1648),q(1632);r=b'NIENTE'.ljust(2048,b'\0');dt=p(kv)+p(rv)+p(sec)+p(rd)+pg;dtb=m[dt:dt+dl];assert dtb[:4]==b'\xd0\x0d\xfe\xed'
    struct.pack_into('<I',h,8,len(K));struct.pack_into('<I',h,16,len(r));struct.pack_into('<I',h,24,0);struct.pack_into('<IQ',h,1632,0,0);s=hashlib.sha1()
    for x in(K,r,b'',b'',dtb): s.update(x);s.update(struct.pack('<I',len(x)))
    h[576:608]=s.digest().ljust(32,b'\0');return bytes(h)+K.ljust(p(len(K)),b'\0')+r+dtb.ljust(p(dl),b'\0')
def recovery(base,pacco):
    assert len(base)<=STATO,'la base invade lo stato';assert len(pacco)<=POSTO,'pacco troppo grande'
    return (base.ljust(POSTO_A,b'\0')+pacco).ljust(-(-(POSTO_A+len(pacco))//4096)*4096,b'\0')
def principale(V,pacco):
    leggi=lambda p:open(p,'rb').read();D=Q+'costruzione/';C=V+'/costruzione/';m=leggi(F300+'/analisi/parti/recovery.img');fit=leggi(D+'base.itb');k=default_fit(fit);x=bytearray(fit);x[k]=ord('s')
    for z,a in((fit,'n'),(bytes(x),'s')): open(D+'x.itb','wb').write(z);assert subprocess.run(['fdtget','-t','s',D+'x.itb','/configurations','default'],capture_output=True,text=True).stdout.strip()==a
    n=recovery(immagine(m,nocciolo(leggi(C+'scelta-solo-linux.bin'),leggi(C+'ub-src/u-boot.bin'),fit)),leggi(pacco))
    ini,sett=json.load(open(F300+'/domattina/partizioni.json'))['recovery'];assert (ini,sett)==(152651,196608) and len(m)==sett*512;att=leggi(os.environ.get('ATTUALE',V+'/aggiornamento/recovery-nuovo.bin'));v=(att+m[len(att):])[:len(n)]
    A=Q+'aggiornamento/';os.makedirs(A,exist_ok=True);open(A+'recovery-nuovo.bin','wb').write(n);open(A+'recovery-vecchio.bin','wb').write(v);json.dump({'pezzi':[dict(parte='recovery',settore=ini,settori=len(n)//512,nuovo=sha(n),vecchio=sha(v))]},open(A+'piano.json','w'),indent=1)
    print('recovery settori',ini,'-',ini+len(n)//512-1,'(%d byte)'%len(n),'\nnuovo  ',sha(n),'\nvecchio',sha(v),'\nPrima di chiedere l\'ok: aggiorna.sh controlla, e la prova in RAM')
if __name__=='__main__': principale(os.path.abspath(sys.argv[1]),sys.argv[2])
