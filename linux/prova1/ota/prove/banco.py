#!/usr/bin/env python3
"""Prove di `ota` su una partizione finta (un file). Nessun dispositivo. Il taglio della corrente viene provato in OGNI punto di scrittura."""
import os,sys,subprocess,tempfile,shutil,struct,hashlib,random
Q=os.path.dirname(os.path.abspath(__file__))+'/../';W=tempfile.mkdtemp(dir='/dev/shm' if os.path.isdir('/dev/shm') else None);os.environ['F300_CHIAVE']=W+'/k.pem';sys.path.insert(0,Q);import firma
M=2**20;ST=(40*M,40*M+M//2);PO=(41*M,68*M);fatti=falliti=0
def ok(c,n):
    global fatti,falliti;fatti+=1
    if not c: falliti+=1;print('NO ',n)
def gruppo(n): print('%4d prove, %d fallite: %s'%(fatti,falliti,n),flush=True)
firma.chiave();S=W+'/s';shutil.copytree(Q+'sorgenti',S);open(S+'/chiave.h','w').write('static const uint8_t CHIAVE[32]={'+','.join(map(str,firma.pubblica()))+'};\n')
T=Q+'terzi/monocypher/';OTA=W+'/ota'
subprocess.run(['gcc','-O2','-g','-Wall','-Wextra','-Wno-misleading-indentation','-Wno-parentheses','-fsanitize=address,undefined','-DPROVA','-I',T,'-o',OTA,S+'/ota.c',T+'monocypher.c',T+'monocypher-ed25519.c'],check=True)
D=W+'/disco';G=W+'/guardia';os.environ.update(OTA_DEV=D,OTA_GUARDIA=G,ASAN_OPTIONS='detect_leaks=0:exitcode=77');open(G,'w').write('spenta 40 0 \n')
def ota(*a,taglio=None):
    e=dict(os.environ)
    if taglio is not None: e['OTA_TAGLIO']=str(taglio)
    r=subprocess.run([OTA,*a],env=e,capture_output=True,text=True);assert r.returncode!=77 and 'runtime error' not in r.stderr,r.stderr;return r
def albero(t,grande=0):
    d=tempfile.mkdtemp(dir=W);open(d+'/init','w').write('#!/bin/sh\necho '+t);os.chmod(d+'/init',0o755)
    if grande: open(d+'/dati','wb').write(random.Random(t).randbytes(grande))
    return d
def pacco(t,**k): p=W+'/'+t+'.f300';g=k.pop('grande',0);firma.pacco(albero(t,g),t,p,**k);return p
def leggi(o,n):
    with open(D,'rb') as f: f.seek(o);return f.read(n)
def metti(o,d):
    with open(D,'r+b') as f: f.seek(o);f.write(d)
def corpo(p): return open(p,'rb').read()[4096:]
def vuoto():
    with open(D,'wb') as f: f.truncate(96*M);f.write(random.Random(1).randbytes(64*1024));f.seek(40*M-65536);f.write(random.Random(2).randbytes(65536));f.seek(95*M);f.write(b'z'*M)
def base(): return hashlib.sha256(leggi(0,40*M)+leggi(95*M,M)).digest()
def avvio(): r=ota('scegli',W+'/u');return (r.stdout.strip(),open(W+'/u','rb').read()) if r.returncode==0 else (None,r.returncode)
def copia(): shutil.copy(D,W+'/salva')
def rimetti(): shutil.copy(W+'/salva',D)
sys.stdout,o=open(os.devnull,'w'),sys.stdout
p1,p2,p3,g1=pacco('uno'),pacco('due'),pacco('tre'),pacco('grande',grande=3*M+777)
sbagliate=[pacco('altra',macchina=b'ALTRO'),pacco('basenuova',base=99)]
k=os.environ['F300_CHIAVE'];firma.K=W+'/k2.pem';firma.chiave();estranea=pacco('estranea');firma.K=k;sys.stdout=o
vuoto();B=base()
# 1. rifiuti
ok(avvio()==(None,3),'vuota: soccorso')
b=open(p1,'rb').read();cattivi=sbagliate+[estranea]
def cattivo(n,d): x=W+'/c-'+n;open(x,'wb').write(d);cattivi.append(x)
cattivo('vuoto',b'');cattivo('corto',b[:4000]);cattivo('tronco',b[:-1]);cattivo('lungo',b+b'x');cattivo('zeri',bytes(len(b)))
for i in list(range(0,320,7))+[4096,len(b)//2+2048,len(b)-1]: x=bytearray(b);x[i]^=1;cattivo('bit%d'%i,bytes(x))
S0=hashlib.sha256(open(D,'rb').read()).digest()
for c in cattivi: ok(ota('installa',c).returncode==1,'rifiuta '+os.path.basename(c));ok(ota('verifica',c).returncode==1,'verifica '+os.path.basename(c))
for g in('accesa 45 100\n','guasto 40 0\n',''): open(G,'w').write(g);ok(ota('installa',p1).returncode==1,'lampada '+repr(g))
os.unlink(G);ok(ota('installa',p1).returncode==1,'senza guardia');open(G,'w').write('spenta 40 0 \n')
ok(hashlib.sha256(open(D,'rb').read()).digest()==S0,'nessun rifiuto ha scritto');gruppo('pacchi falsi, rovinati o lampada accesa: rifiutati senza scrivere')
# 2. vita normale
def conferma(p): return ota('conferma',p).returncode
ok(ota('installa',p1).returncode==0,'prima');r=avvio();ok(r==('B',corpo(p1)),'prima in B');ok(ota('installa',p2).returncode==1,'in prova: non se ne scrive un\'altra');ok(conferma('A')==1,'posto sbagliato');ok(conferma('B')==0,'conferma')
ok(ota('installa',p2).returncode==0,'seconda');ok(conferma('A')==1,'non si conferma prima di averla avviata');ok(avvio()==('A',corpo(p2)),'seconda in A');ok(conferma('A')==0,'conferma 2')
for _ in range(3): ok(avvio()==('A',corpo(p2)),'stabile')
ok(ota('installa',p3).returncode==0,'terza');ok(avvio()==('B',corpo(p3)),'terza al primo avvio');ok(avvio()==('A',corpo(p2)),'non confermata: torna la seconda');ok(avvio()==('A',corpo(p2)),'e ci resta')
ok('non si e\' confermata' in ota('stato').stdout,'lo stato dice perche\'');ok(ota('torna').returncode==0,'torna');ok(avvio()==('B',corpo(p3)),'torna alla terza');ok(conferma('B')==0,'conferma 3');ok(base()==B,'base intatta');gruppo('installa, prova, conferma, ritorno automatico e a mano')
# 3. versione in uso rovinata, stato rovinato
copia();metti(PO[1]+4100,b'\xff'*8);ok(avvio()==('A',corpo(p2)),'in uso rovinata: parte l\'altra');ok(avvio()==('A',corpo(p2)),'e ci resta');metti(PO[0]+4100,b'\xff'*8);ok(avvio()==(None,3),'tutte e due rovinate: soccorso')
rimetti();ok(ota('installa',p1).returncode==0,'i');metti(PO[0]+4100,b'\xff'*8);ok(avvio()==('B',corpo(p3)),'nuova rovinata prima dell\'avvio: resta la vecchia')
for q in((0,),(1,),(0,1)):
    rimetti()
    for z in q: metti(ST[z],os.urandom(4096))
    r=avvio();ok(r[1] in(corpo(p2),corpo(p3)),'stato rovinato %s: parte comunque'%(q,))
gruppo('memoria rovinata: parte la copia buona, o il soccorso')
# 4. corrente tolta in ogni punto della scrittura
for nome,nuovo in(('piccolo',p1),('grande',g1)):
    rimetti();vec=corpo(p3);nu=corpo(nuovo);n=0;visti=set()
    while True:
        rimetti();r=ota('installa',nuovo,taglio=n)
        if r.returncode!=99: ok(r.returncode==0,'senza taglio riesce');break
        a=avvio();ok(a==('B',vec) or a==('A',nu),'taglio %d %s: %s'%(n,nome,a[0]));visti.add(a[0]);ok(base()==B,'base');
        if a[0]=='A': ok(avvio()==('B',vec),'poi torna')
        else: ok(ota('installa',nuovo).returncode==0 and avvio()==('A',nu),'taglio %d: si riprova e riesce'%n)
        n+=1
    print('     %s: %d tagli, avviato dopo: %s'%(nome,n,sorted(visti)))
gruppo('corrente tolta in ogni punto dell\'installazione')
# 5. corrente tolta mentre si scrive lo stato, all'avvio, alla conferma e al ritorno
def tagli(prepara,*c):
    prepara();shutil.copy(D,W+'/q');n=0
    while True:
        shutil.copy(W+'/q',D);r=ota(*c,taglio=n)
        if r.returncode!=99: return n
        for _ in range(3): ok(avvio()[1] in(corpo(p1),corpo(p3)),'%s taglio %d'%(c[0],n))
        ok(base()==B,'base');n+=1
def in_prova(): rimetti();ota('installa',p1)
def avviata(): in_prova();avvio()
t=[tagli(in_prova,'scegli',W+'/u'),tagli(avviata,'scegli',W+'/u'),tagli(avviata,'conferma','A'),tagli(lambda:(avviata(),conferma('A')),'torna')];ok(min(t)>0,'tagli provati');gruppo('corrente tolta durante avvio, conferma e ritorno')
# 6. a caso: 400 mosse, con tagli. Deve partire sempre qualcosa di firmato
R=random.Random(7);rimetti();buoni={corpo(x):x for x in(p1,p2,p3)};
for i in range(400):
    c=R.choice((('installa',p1),('installa',p2),('installa',p3),('torna',),('conferma','A'),('conferma','B'),('scegli',W+'/u'),('scegli',W+'/u')));ota(*c,taglio=R.choice((None,None,R.randrange(6))));
    if R.random()<.5: a=avvio();ok(a[1] in buoni,'mossa %d %s'%(i,c))
ok(base()==B,'base');gruppo('400 mosse a caso con tagli di corrente');shutil.rmtree(W);sys.exit(falliti>0)
