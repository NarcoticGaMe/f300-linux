#!/usr/bin/env python3
"""Prova dell'intero giro in QEMU: base vera (init-base + ota) e sistemi finti, su un disco con la stessa tabella di `recovery`.
Uso: sistema.py KERNEL BUSYBOX_ARM64 [TAGLI]   (kernel arm64 con virtio e devtmpfs; busybox statico)
Il kernel e l'hardware NON sono quelli del proiettore: qui si provano solo base, scelta della versione e aggiornamento."""
import os,sys,subprocess,tempfile,shutil,time,random,re,hashlib
from concurrent.futures import ThreadPoolExecutor
Q=os.path.dirname(os.path.abspath(__file__))+'/../';KE,BB=map(os.path.abspath,sys.argv[1:3]);TAGLI=int(sys.argv[3]) if len(sys.argv)>3 else 8
W=tempfile.mkdtemp(dir='/dev/shm' if os.path.isdir('/dev/shm') else None);os.environ['F300_CHIAVE']=W+'/k.pem';sys.path.insert(0,Q);import firma
M=2**20;INI=152651*512;no=0;T=Q+'terzi/monocypher/'
def ok(c,n):
    global no;print('OK ' if c else 'NO ',n,flush=True);no+=not c
def sh(*a,**k): return subprocess.run(a,check=True,**k)
firma.chiave();S=W+'/s';shutil.copytree(Q+'sorgenti',S);open(S+'/chiave.h','w').write('static const uint8_t CHIAVE[32]={'+','.join(map(str,firma.pubblica()))+'};\n')
sh('aarch64-linux-gnu-gcc','-Os','-static','-s','-Wall','-Wno-misleading-indentation','-I',T,'-o',W+'/ota',S+'/ota.c',T+'monocypher.c',T+'monocypher-ed25519.c')
def bb(d):
    for x in('bin','proc','sys','dev','run','tmp'): os.makedirs(d+'/'+x,exist_ok=True)
    shutil.copy(BB,d+'/bin/busybox');os.chmod(d+'/bin/busybox',0o755)
    for x in('sh','mount','umount','sleep','cat','echo','kill','cut','tar','dd','reboot','poweroff','sync','grep'): os.symlink('busybox',d+'/bin/'+x)
def scrivi(p,t): open(p,'w').write(t);os.chmod(p,0o755)
# base
b=W+'/base';bb(b)
for x in os.listdir(b+'/bin'):
    if x!='busybox': os.unlink(b+'/bin/'+x)     # li crea init-base, come sul proiettore
shutil.copy(W+'/ota',b+'/bin/ota');scrivi(b+'/init',open(Q+'sorgenti/init-base').read())
scrivi(b+'/init-soccorso','#!/bin/busybox sh\nexport PATH=/bin\nmount -t proc p /proc; mount -t devtmpfs d /dev\n[ -e /soccorso ] && echo "FINTO: soccorso" > /dev/kmsg; sleep 1; reboot -f\n')
subprocess.run('find . | sort | cpio -o -H newc -R 0:0 --quiet | gzip -1 > ../base.gz',shell=True,cwd=b,check=True)
# sistemi finti: usano il `salute` vero. "mosse" si legge dal secondo disco
def sistema(nome,tipo):
    d=W+'/'+nome;bb(d);shutil.copy(S+'/salute',d+'/bin/salute');open(d+'/peso','wb').write(random.Random(nome).randbytes(6*M))
    vivo={'sano':'sleep 9999 & echo $! > /run/ssh.pid; echo $! > /run/autonomo.d/pid','muto':':','rotto':'exit 1'}[tipo]
    scrivi(d+'/init',f'''#!/bin/sh
export PATH=/bin
mount -t proc p /proc; mount -t sysfs s /sys; mount -t devtmpfs d /dev; mount -t tmpfs r /run; mkdir -p /run/autonomo.d 2>/dev/null || busybox mkdir -p /run/autonomo.d
d(){{ echo "FINTO: $*" > /dev/kmsg; }}
d "sistema {nome} dal posto $(cat /posto)"
( while :; do echo "spenta 40 0 " > /run/g; busybox mv /run/g /run/guardia; sleep .3; done ) &
{vivo}
QUANTO=3 busybox sh /bin/salute
d "salute finita"
tar xf /dev/vdb -C /tmp 2>/dev/null; [ -f /tmp/mosse ] && . /tmp/mosse
d "fine"; sync; reboot -f
''');firma.pacco(d,nome,W+'/'+nome+'.f300');return W+'/'+nome+'.f300'
P={n:sistema(n,t) for n,t in(('uno','sano'),('due','sano'),('muto','muto'),('rotto','rotto'))}
def disco(p):
    with open(p,'wb') as f: f.truncate(190*M)
    sh('sgdisk','-a','1','-n','1:32768:40959','-c','1:misc','-n','2:152651:349258','-c','2:recovery',p,stdout=subprocess.DEVNULL)
    with open(p,'r+b') as f: f.seek(INI);f.write(random.Random(3).randbytes(M));f.seek(INI+41*M);f.write(open(P['uno'],'rb').read())
def mosse(testo,*pacchi):
    f=tempfile.mktemp(dir=W);d=tempfile.mkdtemp(dir=W);open(d+'/mosse','w').write(testo)
    for p in pacchi: shutil.copy(P[p],d+'/'+p)
    sh('tar','cf',f,'-C',d,*os.listdir(d));
    with open(f,'ab') as x: x.write(bytes(-os.path.getsize(f)%M))
    shutil.rmtree(d);return f
VUOTO=mosse('d niente')
def avvio(d,m=VUOTO,extra='',taglia=None,limite=90):
    log=tempfile.mktemp(dir=W);a=['qemu-system-aarch64','-M','virt','-cpu','cortex-a53','-smp','1','-m','768','-display','none','-nic','none','-monitor','none','-serial','file:'+log,'-kernel',KE,'-initrd',W+'/base.gz','-append','console=ttyAMA0 loglevel=5 panic=1 rdinit=/init '+extra,'-no-reboot']
    a+=['-drive','if=virtio,format=raw,cache=writethrough,file='+d,'-drive','if=virtio,format=raw,readonly=on,file='+m]
    p=subprocess.Popen(a,stdin=subprocess.DEVNULL);t=time.time();visto=None
    while p.poll() is None:
        s=open(log,errors='replace').read() if os.path.exists(log) else ''
        if taglia and visto is None and taglia[0] in s: visto=time.time()
        if visto and time.time()-visto>=taglia[1]: p.kill();break
        if time.time()-t>limite: p.kill();break
        time.sleep(.02)
    p.wait();return open(log,errors='replace').read()
def posto(s): r=re.search(r'FINTO: sistema (\w+) dal posto (\w)',s);return r.groups() if r else 'soccorso' if 'FINTO: soccorso' in s else None
def base(d):
    with open(d,'rb') as f: f.seek(INI);x=f.read(40*M);f.seek(0);return hashlib.sha256(x+f.read(INI)).digest()
def inst(n): return mosse(f'ota installa /tmp/{n} > /tmp/r 2>&1; d "esito $? $(cat /tmp/r | busybox tail -n 1)"',n)
def giro():
    d=W+'/d0';disco(d);B=base(d);s=avvio(d);ok(posto(s)==('uno','A') and 'confermata' in s,'primo avvio: parte la versione nel posto A')
    m=re.search(r'passo al posto A, ([\d.]+) s',s);print('    dalla partenza del kernel al sistema:',m and m[1],'s (emulato)')
    s=avvio(d,inst('due'));ok('esito 0' in s,'installa la versione due');s=avvio(d);ok(posto(s)==('due','B') and 'SALUTE: confermata' in s,'due parte e si conferma da sola');s=avvio(d);ok(posto(s)==('due','B') and 'gia\' confermata' in s,'due resta')
    shutil.copy(d,W+'/d1');shutil.copy(d,W+'/d2');shutil.copy(d,W+'/d3');return d,B
def guasto_rotto(B):
    d=W+'/d1';avvio(d,inst('rotto'));s=avvio(d);ok(posto(s)==('rotto','A') and 'panic' in s,'versione che va in crash');s=avvio(d);ok(posto(s)==('due','B'),'  al riavvio torna due');ok(base(d)==B,'  base intatta')
def guasto_muto(B):
    d=W+'/d2';avvio(d,inst('muto'));s=avvio(d,taglia=('sistema muto',8));ok(posto(s)==('muto','A') and 'confermata' not in s,'versione che parte ma senza SSH: non si conferma');s=avvio(d);ok(posto(s)==('due','B'),'  tolta la corrente torna due');ok(base(d)==B,'  base intatta')
def altri(B):
    d=W+'/d3';s=avvio(d,extra='soccorso=1');ok(posto(s)=='soccorso','tasto o due avvii falliti: soccorso')
    s=avvio(d,mosse('ota torna; d "torna $?"'));ok('torna 0' in s,'torna a mano');s=avvio(d);ok(posto(s)==('uno','A'),'  parte uno')
    with open(d,'r+b') as f:
        for x in(41,68): f.seek(INI+x*M+9000);f.write(b'\xff'*64)
    s=avvio(d);ok(posto(s)=='soccorso','tutte e due rovinate: soccorso');ok(base(d)==B,'  base intatta')
def taglio(i,B):
    d=W+'/t%d'%i;shutil.copy(W+'/d0',d);m=mosse('d inizio; ota installa /tmp/uno; d "esito $?"; sleep 30','uno')
    s=avvio(d,m,taglia=('FINTO: inizio',random.Random(i).uniform(.05,TEMPO)));fatto='esito 0' in s;s=avvio(d);r=posto(s)
    ok(r in(('due','B'),('uno','A')) and (not fatto or r[0]=='uno'),'corrente tolta mentre installa (%d): riparte %s%s'%(i,r,', aveva finito' if fatto else ''));ok(base(d)==B,'  base intatta');os.unlink(d)
d0,B=giro();N=max(1,min(3,(os.cpu_count() or 2)-1))
t=W+'/tt';shutil.copy(d0,t);s=avvio(t,mosse('read a z < /proc/uptime; ota installa /tmp/uno; read b z < /proc/uptime; d "durata $a $b"','uno'));m=re.search(r'durata ([\d.]+) ([\d.]+)',s);TEMPO=float(m[2])-float(m[1])+.3;print('    installazione emulata: %.1f s'%TEMPO)
with ThreadPoolExecutor(N) as e:
    for f in [e.submit(x,B) for x in(guasto_rotto,guasto_muto,altri)]+[e.submit(taglio,i,B) for i in range(TAGLI)]: f.result()
shutil.rmtree(W);print('tutto bene' if not no else '%d fallite'%no);sys.exit(no>0)
