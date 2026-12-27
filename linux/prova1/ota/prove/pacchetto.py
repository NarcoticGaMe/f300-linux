#!/usr/bin/env python3
"""Costruzione completa con pezzi finti (kernel, U-Boot, sistema) e `scelta` vera, poi il comando dell'Arch su una partizione finta. Nessun dispositivo.
Servono: gcc e binutils aarch64, mkimage, dtc."""
import os,sys,subprocess,tempfile,shutil,json,random,struct
Q=os.path.dirname(os.path.abspath(__file__))+'/../';W=tempfile.mkdtemp();M=2**20;no=0
def ok(c,n):
    global no;print('OK ' if c else 'NO ',n);no+=not c
def sh(c,**k): return subprocess.run(c,shell=True,check=k.pop('check',True),capture_output=True,text=True,**k)
R=random.Random(5);F=W+'/f300-linux';P1=F+'/linux/prova1';shutil.copytree(Q+'../..',F+'/linux',ignore=shutil.ignore_patterns('costruzione','aggiornamento','chiave.h'));O=P1+'/ota';V=P1+'/installa2';L=V+'/costruzione/lav'
os.makedirs(L);os.makedirs(F+'/analisi/parti');os.makedirs(F+'/domattina');shutil.copy(Q+'../../../domattina/partizioni.json',F+'/domattina/')
os.environ.update(HOME=W,F300=F,F300_CHIAVE=W+'/k.pem',GCC_MUSL='aarch64-linux-gnu-gcc',MKIMAGE='mkimage')
for r in('r-n','r-s'):
    for x in('bin','lib'): os.makedirs(L+'/'+r+'/'+x)
    shutil.copy(V+'/sorgenti/init-installato',L+'/'+r+'/init');os.chmod(L+'/'+r+'/init',0o755);shutil.copy(V+'/sorgenti/servizi',L+'/'+r+'/bin/');open(L+'/'+r+'/lib/peso','wb').write(R.randbytes(5*M))
open(L+'/r-s/soccorso','w');open(L+'/kernel.lzma','wb').write(R.randbytes(9*M));sh(f"echo '/dts-v1/; / {{ chosen {{ bootargs = \"loglevel=4 lampmax=10800\"; }}; }};' | dtc -o {L}/inst.dtb")
os.makedirs(V+'/costruzione/ub-src');open(V+'/costruzione/ub-src/u-boot.bin','wb').write(R.randbytes(700000))
sh(f"aarch64-linux-gnu-gcc -Os -ffreestanding -fno-builtin -nostdlib -static -mgeneral-regs-only -mstrict-align -fno-stack-protector -fno-pic -T {V}/scelta.ld -Wl,--build-id=none -o {W}/s.elf {V}/sorgenti/scelta-solo-linux.c; aarch64-linux-gnu-objcopy -O binary {W}/s.elf {V}/costruzione/scelta-solo-linux.bin")
dtb=open(L+'/inst.dtb','rb').read();h=bytearray(2048);h[:8]=b'ANDROID!';struct.pack_into('<II',h,8,2048,0);struct.pack_into('<I',h,1648,len(dtb));orig=(bytes(h)+R.randbytes(2048)+dtb).ljust(96*M,b'\x11');open(F+'/analisi/parti/recovery.img','wb').write(orig)
att=R.randbytes(65696*512);os.makedirs(V+'/aggiornamento');open(V+'/aggiornamento/recovery-nuovo.bin','wb').write(att)
r=sh(f'NOME=prima bash {O}/costruisci.sh',check=False);ok(r.returncode==0,'costruzione completa');print(r.stdout[-420:],r.stderr[-900:] if r.returncode else '')
n=open(O+'/aggiornamento/recovery-nuovo.bin','rb').read();v=open(O+'/aggiornamento/recovery-vecchio.bin','rb').read();ok(v==(att+orig[len(att):])[:len(n)] and len(n)==len(v)<=96*M,'copia di ritorno: versione installata piu\' resti')
K=n[2048:2048+struct.unpack_from('<I',n,8)[0]];u,ul,ua,f,fl,fa,_,_,let=struct.unpack_from('<IIQIIQIIQ',K,0x48);fit=bytearray(K[f:f+fl]);ok((ua,fa)==(0x2800000,0xa000000) and K[u:u+ul]==open(V+'/costruzione/ub-src/u-boot.bin','rb').read(),'tabella di scelta')
for c,a,s in(('n','',False),('s','s',True)):
    if a: fit[let-fa]=ord(a)
    open(W+'/x.itb','wb').write(fit);d=sh(f'fdtget -t s {W}/x.itb /configurations default').stdout.strip();fd=sh(f'fdtget -t s {W}/x.itb /configurations/{d} fdt').stdout.strip();sh(f'fdtget -t r {W}/x.itb /images/{fd} data > {W}/x.dtb');b=sh(f'fdtget -t s {W}/x.dtb /chosen bootargs').stdout
    ok(d==c and ('soccorso=1' in b)==s,'avvio %s: soccorso %s'%(c,'si' if s else 'no'))
ok(sh(f"cd {O}/costruzione/r-b; [ ! -e soccorso ] && [ -x init-soccorso ] && [ -x bin/ota ] && cmp init {Q}sorgenti/init-base; echo $?").stdout.strip()=='0','base');ok('salute' in open(O+'/costruzione/r-n/bin/servizi').read(),'conferma automatica nel sistema');sh(f'sh -n {O}/costruzione/r-n/bin/servizi')
# --- il comando dell'Arch, su una partizione finta che contiene l'immagine appena costruita
T=O+'/terzi/monocypher/';sh(f'gcc -DPROVA -O2 -I{T} -o {W}/ota {O}/sorgenti/ota.c {T}monocypher.c {T}monocypher-ed25519.c');D=W+'/disco';open(D,'wb').write(n+orig[len(n):]);open(W+'/g','w').write('spenta 40 0\n')
E=dict(os.environ,FINTO='1',OTA=W+'/ota',OTA_DEV=D,OTA_GUARDIA=W+'/g',GUARDIA=W+'/g',TMPP=W,RIAVVIO='touch %s/riavviato'%W)
def cmd(a,risp=''): r=subprocess.run(['bash',O+'/aggiorna-wifi.sh',*a],input=risp,env=E,capture_output=True,text=True);return r.returncode,r.stdout+r.stderr
def scegli(): r=subprocess.run([W+'/ota','scegli',W+'/u'],env=E,capture_output=True,text=True);return r.stdout.strip()
ok(scegli()=='A','la base trova il primo pacco nel posto A');ok('A* prima' in cmd(['stato'])[1],'stato')
sh(f'NOME=seconda bash {O}/costruisci.sh --solo-pacco');d0=open(D,'rb').read()
c,t=cmd(['manda'],'NO\n');ok(c==1 and open(D,'rb').read()==d0,'senza SI non scrive')
x=bytearray(open(O+'/costruzione/seconda.f300','rb').read());x[9000]^=1;open(W+'/falso','wb').write(x);c,t=cmd(['manda',W+'/falso'],'SI\nSI\n');ok(c==1 and open(D,'rb').read()==d0,'pacco modificato: rifiutato')
c,t=cmd(['manda'],'SI\nSI\n');ok(c==0 and 'scritto e riletto' in t and not os.path.exists(W+'/pacco'),'manda');import time;time.sleep(1.5);ok(os.path.exists(W+'/riavviato'),'riavvia');ok(open(D,'rb').read()[:40*M]==d0[:40*M],'base intatta');ok(scegli()=='B','parte la seconda');ok(scegli()=='A','non confermata: torna la prima')
c,t=cmd(['torna'],'SI\nNO\n');ok(c==0 and scegli()=='B','torna');shutil.rmtree(W);print('tutto bene' if not no else '%d fallite'%no);sys.exit(no>0)
