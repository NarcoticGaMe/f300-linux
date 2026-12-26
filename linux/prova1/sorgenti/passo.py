#!/usr/bin/env python3
"""Un passo solo, in RAM: passo.py FILE.bin SECONDI. Usa solo 'ld', 'rd 3' (se in Loader) e 'db'.
A invio finito il kernel del Pi smette di occuparsi della porta (authorized=0): niente errori, niente porta spenta.
La linea USB si legge da un solo registro (HPRT0). Riattacco piu' lungo di LUNGO s = qualcosa da riconoscere: il kernel torna attivo."""
import subprocess as sp,time,os,sys,datetime,mmap,glob
assert os.geteuid()==0
D=os.path.dirname(os.path.abspath(__file__)); F,T=sys.argv[1],float(sys.argv[2]); LUNGO=float(sys.argv[3]) if len(sys.argv)>3 else 99
N=datetime.datetime.now(datetime.timezone.utc).strftime('%H%M%S'); L=open(f'{D}/passo-{N}.log','a')
R='/sys/bus/usb/devices/usb1/'
def log(*a):
    r=datetime.datetime.now(datetime.timezone.utc).strftime('%H:%M:%S.%f')[:-3]+' '+' '.join(map(str,a)); L.write(r+'\n'); L.flush(); os.fsync(L.fileno())
    try: print(r,flush=True)
    except OSError: pass
def scrivi(f,v): open(f,'w').write(v)
def rk(*a,t=120):
    p=sp.run(['rkdeveloptool',*a],capture_output=True,text=True,timeout=t); return p.returncode,(p.stdout+p.stderr).replace('\n',' ').strip()
def vivo(): return sp.run(['python3',D+'/risponde.py'],capture_output=True,text=True).stdout.startswith('RISPONDE')
def maskrom(att):
    f=time.time()+att
    while time.time()<f:
        if 'Maskrom' in rk('ld',t=20)[1] and vivo(): return True
        time.sleep(.5)
    return False
M=memoryview(mmap.mmap(os.open('/dev/mem',os.O_RDONLY|os.O_SYNC),4096,mmap.MAP_SHARED,mmap.PROT_READ,offset=0x3f980000)).cast('I')
hprt=lambda: M[0x440//4]
v=open('/sys/firmware/beepy/battery_volts').read().strip(); log('batteria del Pi',v)
if float(v)<3.5: log('ESITO: batteria bassa'); sys.exit(2)
if sp.run(['sha256sum','-c','--quiet','SOMME'],cwd=D).returncode or F not in open(D+'/SOMME').read(): log('ESITO: file alterati'); sys.exit(2)
scrivi(R+'authorized','1'); scrivi(R+'power/control','on'); time.sleep(1.5)
o=rk('ld')[1]; log(o)
if 'Loader' in o: log('rd 3',*rk('rd','3')); time.sleep(1)
elif 'Maskrom' not in o: log('ESITO: proiettore non visto'); sys.exit(2)
if not maskrom(25): log('ESITO: Maskrom non raggiunta'); sys.exit(3)
log('>>> invio',F); r,o=rk('db',f'{D}/{F}'); scrivi(R+'authorized','0'); t=time.time()-1
log('    inviato, uscita',r,o[-22:])
if r: scrivi(R+'authorized','1'); log('ESITO: invio rifiutato'); sys.exit(4)
if os.environ.get('ASCOLTA'):
    # registra ogni cambio della linea (microsecondi) fino a quando resta attaccata 1,5 s
    import gc; gc.disable(); os.sched_setaffinity(0,{3}); os.nice(-15); ns=time.perf_counter_ns; C=[]; k=0x440//4; u=M[k]&1; a=ns(); i0=a; giri=0
    while True:
        c=M[k]&1; giri+=1
        if c!=u: b=ns(); C.append((u,(b-a)//1000)); a=b; u=c
        elif not giri&1023:
            b=ns()
            if (u and b-a>1_500_000_000) or b-i0>T*1e9: break
    g='%s/ascolto-%s.txt'%(D,N); open(g,'w').write('\n'.join('%d %d'%x for x in C)+'\n'); log('ascolto:',len(C),'cambi,',giri//max(1,(ns()-i0)//10**9),'letture al secondo,',g)
    scrivi(R+'authorized','1'); time.sleep(1.5); log('ESITO:',rk('ld')[1]); sys.exit(0)
u=None; su=t; imp=[]; attivo=False
while time.time()<t+T:
    h=hprt(); c=h&1; n=time.time()
    if not h&0x1000: log('   porta del Pi spenta: la riaccendo'); scrivi(R+'authorized','0'); scrivi(R+'authorized','1'); time.sleep(1); scrivi(R+'authorized','0'); time.sleep(.3); continue
    if c!=u:
        if u==1: imp.append((round(su-t,1),round(n-su,1)))
        log(f'   {n-t:6.1f} s linea','ATTACCATA' if c else f'staccata' + (f' (attaccata per {n-su:.1f} s)' if u==1 else '')); u=c; su=n
        if not c and attivo: scrivi(R+'authorized','0'); attivo=False
    if c and not attivo and n-su>LUNGO:
        log('   riattacco stabile: riconosco il dispositivo'); scrivi(R+'authorized','1'); attivo=True; time.sleep(2)
        l=sp.run(['lsusb'],capture_output=True,text=True).stdout.replace('\n',' | '); log('  ',l)
        if '330d' in l and vivo(): log('ESITO: Maskrom, impulsi',imp); sys.exit(0)
        if glob.glob('/dev/ttyACM*'): log('ESITO: SHELL',glob.glob('/dev/ttyACM*'),'impulsi',imp); sys.exit(10)
    time.sleep(.05)
scrivi(R+'authorized','1'); time.sleep(2); log('ESITO: tempo finito, impulsi',imp,'|',rk('ld')[1])
