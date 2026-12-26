#!/usr/bin/env python3
"""installa.py controlla|installa|ripristina [--parti recovery,backup,misc] [--riprendi] [--si]   (sul Pi, proiettore in Maskrom e loader in RAM gia' caricato)
Tocca SOLO `recovery`, `backup` e `misc`, nei settori del piano. Salva cio' che trova, scrive, rilegge e confronta.
Ordine: installa = recovery, backup, misc (finche' misc non cambia, parte Android come sempre). ripristina = al contrario.
misc si scrive solo se recovery e backup sono gia' a posto. --parti limita a quelle nominate nell'ok del proprietario.
--riprendi: dopo una scrittura interrotta accetta una zona fatta SOLO di pezzi nostri e originali, e scrive soltanto quelli che mancano.
Senza --si non scrive nulla. OGNI scrittura vuole un ok del proprietario che la nomini."""
import sys,os,json,hashlib,subprocess,tempfile,time
Q=os.path.dirname(os.path.abspath(__file__));FINTO='RK_FINTO' in os.environ;TOOL=os.environ.get('RK_FINTO','').split() or ['sudo','-n','rkdeveloptool']
SI='--si' in sys.argv;C=sys.argv[1] if len(sys.argv)>1 else '';T=tempfile.mkdtemp();sha=lambda d:hashlib.sha256(d).hexdigest()
CONSENTITI={'recovery':(152651,196608),'backup':(349259,786432),'misc':(32768,8192)}
def stop(m): sys.exit('STOP: '+m)
def rk(*a):
    r=subprocess.run(TOOL+[str(x) for x in a],capture_output=True,text=True,timeout=300)
    if r.returncode or 'fail' in (r.stdout+r.stderr).lower(): stop('rkdeveloptool %s: %s'%(a[0],(r.stdout+r.stderr)[-200:]))
    return r.stdout
def leggi(s,n):
    d=b''
    while n:
        k=min(n,8192);p=T+'/r.bin';rk('rl',s,k,p)
        if not FINTO: subprocess.run(['sudo','-n','chmod','644',p],check=True)
        x=open(p,'rb').read()
        if not FINTO: subprocess.run(['sudo','-n','rm','-f',p],check=True)
        if len(x)!=k*512: stop('lettura corta al settore %d'%s)
        d+=x;s+=k;n-=k
    return d
PZ=1<<20
def scrivi(s,d,gia=None):
    for i in range(0,len(d),PZ):   # pezzi da 1 MB con una pausa: carico leggero per il Beepberry
        x=d[i:i+PZ]
        if gia is not None and gia[i:i+PZ]==x: continue
        time.sleep(.15);p=T+'/w.bin';open(p,'wb').write(x);rk('wl',s+i//512,p)
        if leggi(s+i//512,len(x)//512)!=x: stop('settore %d riletto diverso: NON spegnere, riferire'%(s+i//512))
if C not in('controlla','installa','ripristina'): sys.exit(__doc__)
J=json.load(open(Q+'/piano.json'));L=J['pezzi'];pz={}
PARTI=sys.argv[sys.argv.index('--parti')+1].split(',') if '--parti' in sys.argv else [x['parte'] for x in L]
if set(PARTI)-{x['parte'] for x in L}: stop('--parti sbagliate')
for x in L:
    a,l=CONSENTITI[x['parte']]
    if x['settore']!=a or x['settori']>l: stop('piano fuori dai settori consentiti')
    for q in('nuovo','vecchio'):
        d=open('%s/%s-%s.bin'%(Q,x['parte'],q),'rb').read()
        if len(d)!=x['settori']*512 or sha(d)!=x[q]: stop('file %s-%s rovinato'%(x['parte'],q))
        pz[x['parte'],q]=d
if not FINTO and float(open('/sys/firmware/beepy/battery_volts').read())<3.5: stop('batteria del Pi sotto 3,50 V')
l=[x for x in rk('ld').splitlines() if 'Vid=' in x]
if len(l)!=1 or '330d' not in l[0] or 'Maskrom' not in l[0]: stop('serve un solo proiettore in Maskrom')
if '15140864' not in rk('rfi'): stop('memoria diversa da quella del backup')
q='vecchio' if C=='ripristina' else 'nuovo';fare=[];stati={};trovato={}
for x in L:
    d=leggi(x['settore'],x['settori']);h=sha(d);st='originale' if h==x['vecchio'] else 'nostro' if h==x['nuovo'] else 'DIVERSO';n0,v0=pz[x['parte'],'nuovo'],pz[x['parte'],'vecchio']
    if st=='DIVERSO' and all(d[i:i+4096] in(n0[i:i+4096],v0[i:i+4096]) for i in range(0,len(d),4096)): st='INTERROTTO';trovato[x['parte']]=d
    print(x['parte'],'settore',x['settore'],'settori',x['settori'],'->',st)
    if st=='DIVERSO' or (st=='INTERROTTO' and '--riprendi' not in sys.argv):
        open('%s/trovato-%s-%s.bin'%(Q,x['parte'],h[:8]),'wb').write(d)
        if C!='ripristina': stop('contenuto inatteso in %s (salvato): non scrivo nulla'%x['parte'])
    if h!=x[q] and x['parte'] in PARTI: fare.append(x)
    stati[x['parte']]=st
if C=='controlla': sys.exit()
if C=='installa' and any(x['parte']=='misc' for x in fare):
    for n in('recovery','backup'):
        if stati.get(n)!='nostro' and n not in PARTI: stop('misc va per ultima: %s non e\' ancora a posto'%n)
for x in(fare[::-1] if C=='ripristina' else fare):
    if SI: scrivi(x['settore'],pz[x['parte'],q],trovato.get(x['parte']));print('scritto e riletto:',x['parte'])
    else: print('scriverei',x['parte'])
if SI:
    for x in [x for x in L if x['parte'] in PARTI]:
        if sha(leggi(x['settore'],x['settori']))!=x[q]: stop('verifica finale '+x['parte'])
    print('COMPLETATO e riletto:',C)
