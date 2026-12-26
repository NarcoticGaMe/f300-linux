"""U-Boot ORIGINALE del proiettore, intero, con periferiche finte e la copia della memoria interna in SOLA LETTURA.
Uso: v/bin/python3 emula_uboot.py [tasto=0|1] [usb=0|1] [misc=FILE] [recovery=FILE] [boot=FILE] [t=SECONDI]
Serve a sapere: quale modo di avvio sceglie, se riconosce il tasto unico, se accetta una nostra immagine."""
import os; F300=os.environ.get('F300',os.path.expanduser('~/f300-linux'))
import sys,struct,json,time
from unicorn import *; from unicorn.arm64_const import *
A=dict(x.split('=',1) for x in sys.argv[1:]); TASTO=int(A.get('tasto',0)); USB=int(A.get('usb',0)); TMAX=float(A.get('t',50)); V='v' in A
P=json.load(open(F300+'/domattina/partizioni.json')); E=open(F300+'/backup-rk/f300-completo/emmc.img','rb')
sost={k:open(A[k],'rb').read() for k in('misc','recovery','boot') if k in A}
def disco(s,n):
    for k,d in sost.items():
        a=P[k][0]
        if a<=s and s+n<=a+P[k][1]: return d[(s-a)*512:(s-a+n)*512].ljust(n*512,b'\0')
    E.seek(s*512); return E.read(n*512)
ub=open(A.get('uboot',F300+'/analisi/parti/uboot.img'),'rb').read()[0x800:0x200000]
u=Uc(UC_ARCH_ARM64,UC_MODE_ARM); u.ctl_set_cpu_model(UC_CPU_ARM64_A53)
u.mem_map(0,0x40000000); u.mem_write(0x200000,ub)
base=0x200000; S=dict(off=0,t=0.0,fine=None,t0=time.time(),mm={}); mm=S['mm']
R=lambda n:u.reg_read(UC_ARM64_REG_X0+n)
def W(n,v): u.reg_write(UC_ARM64_REG_X0+n,v&(1<<64)-1)
def cs(a,n=400):
    b=b''
    while len(b)<n:
        c=bytes(u.mem_read(a+len(b),16)); b+=c
        if 0 in c: break
    return b.split(b'\0')[0].decode('latin1')
def torna(v=None):
    if v is not None: W(0,v)
    u.reg_write(UC_ARM64_REG_PC,u.reg_read(UC_ARM64_REG_X30))
LET={}
def rd(uc,o,z,b):
    a=b+o; S['t']+=2e-7; v=mm.get(a,0)
    k=a&~0xfff; LET[a]=LET.get(a,0)+1
    if k==0xff288000:                    # convertitore dei tasti, 10 bit, canale 2
        if o&0xff==0: v=(3 if TASTO else 1023) if True else v
        elif o&0xff==4: v=0
        elif o&0xff==8: v|=0x40
    elif k==0xff160000 and o&0xff==0x14: v=0x60      # seriale: pronta, nessun carattere in arrivo
    elif k==0xff160000 and o&0xff==0x7c: v=6      # seriale: tutto spedito
    elif V and LET[a]<3: print('  leggo',hex(a))
    if a in(0xff2b0004,0xff2b0024,0xff2b0044,0xff2b0064,0xff2bc004): v|=0x400     # orologi agganciati
    if LET[a]>3000 and k!=0xff288000 and a!=0xff160014: v=[0,0xffffffff][LET[a]//64&1]   # attesa infinita: si prova a sbloccarla
    if LET[a]==3000: print('  insiste su',hex(a),'da',hex(u.reg_read(UC_ARM64_REG_PC)-S['off']),'lr',hex(u.reg_read(UC_ARM64_REG_X30)-S['off']))
    if A.get('forza') and hex(a) in A['forza']: v=0xffffffff
    return v
def wr(uc,o,z,v,b):
    a=b+o; S['t']+=2e-7
    if a in(0xff010200,): print('  scrive 0xff010200 =',hex(v))
    if v>>16 and 0xff100000<=a<0xff2d0000 and a>>12 not in(0xff288,): v=(mm.get(a,0)&~(v>>16)|v&(v>>16))&0xffff   # registri con maschera
    mm[a]=v
u.mmio_map(0xff000000,0xfff000,rd,0xff000000,wr,0xff000000)
def smc(uc,n,d):
    f=R(0); 
    if V: print('  smc',hex(f),n)
    W(0,0 if f&0xffff0000 in(0x84000000,) else 0xffffffffffffffff)
u.hook_add(UC_HOOK_INTR,smc)
H={}
def hook(a):
    def d(f): H[a]=f; return f
    return d
testo=['']
def esci(s):
    testo[0]+=s
    while '\n' in testo[0]: l,testo[0]=testo[0].split('\n',1); print('|',l.rstrip(),flush=True)
def formato():
    f=cs(R(0)); i=1; o='';import re
    p=0
    for m in re.finditer(r'%([-0 #+]*)(\d+|\*)?(\.(\d+|\*))?(ll|l|h|hh|z)?([a-zA-Z%])',f):
        o+=f[p:m.start()]; p=m.end()
        if m[6]=='%': o+='%'; continue
        def arg():
            nonlocal i
            sp=u.reg_read(UC_ARM64_REG_SP); v=R(i) if i<8 else struct.unpack('<Q',u.mem_read(sp+8*(i-8),8))[0]; i+=1; return v
        w=m[2]; w=str(arg()) if w=='*' else w or ''; pr=m[4]
        if pr=='*': pr=str(arg())
        v=arg()
        try:
            if m[6]=='s': s=cs(v) if v else '(null)'; s=s[:int(pr)] if pr else s; o+=('%'+(m[1] or '')+w+'s')%s
            elif m[6]=='c': o+=chr(v&255)
            elif m[6]=='p': o+=hex(v)
            else:
                if m[5] not in('ll','l'): v&=0xffffffff; v=v-(1<<32) if m[6] in 'di' and v>>31 else v
                o+=('%'+(m[1] or '')+w+('d' if m[6]=='u' else m[6]))%v
        except Exception as e: o+='<?>'
    return o+f[p:]
@hook(0x2a2e1c)
def _(): esci(formato()); torna()
@hook(0x21e934)
def _(): esci(cs(R(0))); torna()
exec(open(sys.path[0]+'/emula_uboot_ganci.py').read())
def cod(uc,a,z,d):
    f=H.get(a-S['off'])
    if f: f()
MESSI=set()
def metti():
    for a in H:
        if a+S['off'] in MESSI: continue
        MESSI.add(a+S['off']); u.hook_add(UC_HOOK_CODE,cod,None,a+S['off'],a+S['off'])
# contatore: ogni 'mrs xN, cntpct_el0/cntvct_el0'
import re
for i in range(0,len(ub)-3,4):
    w=struct.unpack_from('<I',ub,i)[0]
    if w&0xffffffc0 in(0xd53be020&~0x1f,0xd53be040&~0x1f) :
        def g(r=w&31):
            S['t']+=2e-6; W(r,int(S['t']*24e6)); u.reg_write(UC_ARM64_REG_PC,u.reg_read(UC_ARM64_REG_PC)+4)
        H[0x200000+i]=g
metti()
def fuori(uc,a,z,d):
    if S['off']: return
    p=a&~0xfff
    while bytes(u.mem_read(p,8))!=ub[:8]: p-=0x1000
    S['off']=p-0x200000; print('  [U-Boot si sposta a',hex(p)+']'); metti()
u.hook_add(UC_HOOK_BLOCK,fuori,None,0x8000000,0x3dffffff)
def arrivo(uc,a,z,d):            # catena=1: si segue anche la nostra scelta caricata al posto del kernel
    if a==0x280000 and S.get('su'): print('  [parte il programma in recovery]',bytes(u.mem_read(0x280038,4))); S['su']=0; S['ns']=1
    elif a==0x200000 and S.get('ns'): print('  [la scelta avvia l\'U-Boot originale: ANDROID]'); S['off']=0; S['ns']=0; LET.clear()
    elif a==0x2800000 and S.get('ns'):
        e=open(A['ub'],'rb').read(); f=open(A['fit'],'rb').read(); m=bytes(u.mem_read(0xa000000,len(f))); dv=[i for i in range(len(f)) if m[i]!=f[i]][:9] if m!=f else []; print('  byte diversi nella FIT:',[(hex(i),chr(f[i]),chr(m[i])) for i in dv],'->','SOCCORSO' if dv else 'NORMALE'); print('  [la scelta avvia il nostro U-Boot: LINUX] copie giuste:',bytes(u.mem_read(0x2800000,len(e)))==e,bytes(u.mem_read(0xa000000,len(f)))==f,'| lampada bit',mm.get(0xff040000,0)>>4&1,'ventola bit',mm.get(0xff040000,0)>>17&1,'guardiano',hex(mm.get(0xff1e0000,0)),hex(mm.get(0xff1e0004,0)),'contatore',struct.unpack('<2I',u.mem_read(0x30102000,8))); S['fine']='LINUX'; u.emu_stop()
if 'catena' in A:
    for a in(0x200000,0x280000,0x2800000): u.hook_add(UC_HOOK_CODE,arrivo,None,a,a)
if 'falliti' in A: u.mem_write(0x30102000,struct.pack('<2I',0x5ce17a01,int(A['falliti'])))
def male(uc,t,a,z,v,d): print('  ACCESSO FUORI',t,hex(a),'pc',hex(uc.reg_read(UC_ARM64_REG_PC)-S['off'])); return False
u.hook_add(UC_HOOK_MEM_UNMAPPED,male)
u.reg_write(UC_ARM64_REG_PSTATE,0x3c9); u.reg_write(UC_ARM64_REG_SP,0x1f0000)
def corri():
    try: u.emu_start(0x200000,0,timeout=int(TMAX*1e6))
    except UcError as e: print('  FERMO:',e)
    pc=u.reg_read(UC_ARM64_REG_PC); print('  pc',hex(pc),'->',hex(pc-S['off']),'lr',hex(u.reg_read(UC_ARM64_REG_X30)-S['off']),'tempo finto %.2f s'%S['t'],'| motivo:',S['fine'])
    print('  registri piu letti',sorted(((c,hex(a)) for a,c in LET.items()),reverse=True)[:6])
corri()
