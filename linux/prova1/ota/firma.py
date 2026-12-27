#!/usr/bin/env python3
"""firma.py chiave                         crea la coppia di chiavi (una volta sola). La segreta resta sul PC, fuori dal repository
firma.py testa                             scrive sorgenti/chiave.h con la sola parte pubblica
firma.py pacco CARTELLA NOME USCITA        impacchetta il sistema (un albero con /init) e lo firma
La firma e' Ed25519, fatta da openssl. Chiave: $F300_CHIAVE oppure ~/.config/f300/aggiornamenti.pem"""
import sys,os,io,gzip,tarfile,struct,hashlib,subprocess,tempfile,time
Q=os.path.dirname(os.path.abspath(__file__));K=os.environ.get('F300_CHIAVE',os.path.expanduser('~/.config/f300/aggiornamenti.pem'))
MACCHINA=b'F300-863LP3-V10';PIENO=27*2**20-4096;BASE_MIN=1
def ssl(*a): return subprocess.run(['openssl',*a],check=True,capture_output=True).stdout
def pubblica(): d=ssl('pkey','-in',K,'-pubout','-outform','DER'); assert len(d)==44 and d[:12]==bytes.fromhex('302a300506032b6570032100'); return d[12:]
def chiave():
    if os.path.exists(K): sys.exit('esiste gia\': '+K)
    os.makedirs(os.path.dirname(K),mode=0o700,exist_ok=True); d=ssl('genpkey','-algorithm','ed25519')
    with os.fdopen(os.open(K,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600),'wb') as f: f.write(d)
    print('chiave segreta in',K,'- fanne una copia: senza, per aggiornare serve di nuovo il cavo')
def testa(): open(Q+'/sorgenti/chiave.h','w').write('static const uint8_t CHIAVE[32]={'+','.join(map(str,pubblica()))+'};\n')
def corpo(c):   # sempre uguale a parita' di contenuto
    b=io.BytesIO()
    with tarfile.open(fileobj=b,mode='w',format=tarfile.USTAR_FORMAT) as t:
        v=[]
        for r,d,f in os.walk(c): v+=[os.path.join(r,x) for x in d+f]
        for p in sorted(v):
            i=t.gettarinfo(p,os.path.relpath(p,c)); i.uid=i.gid=0; i.uname=i.gname=''; i.mtime=1766620800
            if not(i.isreg() or i.isdir() or i.issym() or i.islnk()): sys.exit('tipo di file non ammesso: '+p)
            if i.isreg():
                with open(p,'rb') as f: t.addfile(i,f)
            else: t.addfile(i)
    return gzip.compress(b.getvalue(),9,mtime=0)
def pacco(c,nome,uscita,versione=None,base=BASE_MIN,macchina=MACCHINA):
    if not os.access(c+'/init',os.X_OK): sys.exit('manca init')
    n=nome.encode('ascii'); assert 0<len(n)<64 and all(32<=x<127 for x in n)
    d=corpo(c); assert len(d)<=PIENO,'troppo grande'
    h=struct.pack('<8sIIIIQ32s64s64s64s',b'F300OTA1',1,len(d),base,0,versione or int(time.time()),macchina,n,hashlib.blake2b(d).digest(),b''); assert len(h)==256
    with tempfile.TemporaryDirectory() as t:
        open(t+'/h','wb').write(h); s=ssl('pkeyutl','-sign','-inkey',K,'-rawin','-in',t+'/h')
    assert len(s)==64; f=(h+s).ljust(4096,b'\0')+d; open(uscita,'wb').write(f); print(uscita,len(f),'byte, sha256',hashlib.sha256(f).hexdigest())
if __name__=='__main__':
    a=sys.argv[1:]
    if a==['chiave']: chiave()
    elif a==['testa']: testa()
    elif len(a)==4 and a[0]=='pacco': pacco(*a[1:])
    else: sys.exit(__doc__)
