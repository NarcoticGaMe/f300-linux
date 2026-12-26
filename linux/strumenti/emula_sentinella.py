"""Prova la sentinella sul PC con periferiche e tempo finti. Ogni scena: funzione(t)->stato di Linux."""
import sys,struct
from unicorn import *; from unicorn.arm64_const import *
COD=open(sys.argv[1],'rb').read(); TETTO=float(sys.argv[2]) if len(sys.argv)>2 else 125; F=100e6
def scena(nome,evento,T,motivo,entro,torr=lambda t:0xff if t<3 else 0xdd,fermo=0,gradi=lambda t:440):
    u=Uc(UC_ARCH_ARM64,UC_MODE_ARM); u.ctl_set_cpu_model(UC_CPU_ARM64_A53); u.mem_map(0x30100000,0x10000); u.mem_write(0x30100000,COD)
    s=dict(t=0.,pasto=0.,lamp=0,vent=1,buio=None,reset=None,acc=None)
    def rd(uc,o,z,b):
        a=b+o;t=s['t']
        if a==0xff040000: return s['lamp']<<4|s['vent']<<17
        if a==0xff040004: return 0x20010
        if a==0xff1e0004: return torr(t)
        if a==0xff1e0008:
            P=2**(16+(torr(s['pasto'])&15)); return 12345678 if fermo else int(P-((t-s['pasto'])*F)%P)
        if a==0xff280020: s['letture']=s.get('letture',0)+1; return gradi(t)
        if a==0xff280024: return 430
        return 0
    def wr(uc,o,z,v,b):
        a=b+o
        if a==0xff040000:
            if s['lamp'] and not v>>4&1: s['buio']=s['t']
            s['lamp']=v>>4&1
        if a==0xff2b00b8 and v==0xfdb9: s['reset']=s['t']; uc.emu_stop()
    u.mmio_map(0xff000000,0xf00000,rd,0xff000000,wr,0xff000000)
    def cod(uc,a,z,d):
        w=struct.unpack('<I',uc.mem_read(a,4))[0]
        if w&0xffffffe0==0xd53be020:
            s['t']+=50e-6; evento(s); uc.reg_write(UC_ARM64_REG_X0+(w&31),int(s['t']*24e6)); uc.reg_write(UC_ARM64_REG_PC,a+4)
            if s['t']>T: uc.emu_stop()
    u.hook_add(UC_HOOK_CODE,cod,None,0x30100000,0x30101000); u.reg_write(UC_ARM64_REG_PSTATE,0x3c9)
    u.emu_start(0x30100000,0,timeout=300*10**6)
    e=struct.unpack('<9I',u.mem_read(0x30101000,36)); r=s['reset']
    ok=(r is None and motivo==0 and s['t']>=T) if not motivo else (r is not None and e[1]==motivo and entro[0]<=r<=entro[1] and s['lamp']==0)
    print('OK ' if ok else 'NO ',nome,'| riavvio a',r and round(r,2),'| lampada spenta a',s['buio'] and round(s['buio'],2),'| motivo',e[1],'pasti',e[3],'intervallo max',e[4],'ms',flush=True); return ok
def vivo(fino=1e9,lamp=(1e9,1e9),vent=1e9,ogni=.5):
    st=dict(n=1.,f=0)
    def ev(s):
        t=s['t']
        if t<fino and t>=st['n']: s['pasto']=t; st['n']=t+ogni
        if st['f']==0 and t>=lamp[0]: s['lamp']=1; st['f']=1
        if st['f']==1 and t>=lamp[1]: s['lamp']=0; st['f']=2
        if t>=vent: s['vent']=0
    return ev
r=[scena('tutto regolare, lampada 20 s',vivo(lamp=(5,25)),30,0,0),
 scena('Linux bloccato con lampada accesa',vivo(fino=10,lamp=(5,99)),30,1,(12.5,13.2)),
 scena('Linux bloccato durante l avvio',vivo(fino=0),40,5,(21,22),torr=lambda t:0xff),
 scena('ventola spenta con lampada accesa',vivo(lamp=(5,99),vent=9),30,4,(9.9,10.3)),
 scena('lampada oltre il tetto',vivo(lamp=(5,99999)),TETTO+15,3,(TETTO+4.9,TETTO+5.3)),
 scena('chip a 75 gradi con lampada accesa',vivo(lamp=(5,99)),30,6,(9.9,11.3),gradi=lambda t:440 if t<9 else 533),
 scena('chip a 74 gradi con lampada accesa',vivo(lamp=(5,25)),30,0,0,gradi=lambda t:530),
 scena('chip caldo per un attimo',vivo(lamp=(5,25)),30,0,0,gradi=lambda t:600 if 9<t<9.5 else 440),
 scena('pasti lenti ma sani (2 s)',vivo(ogni=2),30,0,0),
 scena('contatore del guardiano fermo',vivo(fino=0),40,2,(26,26.2),torr=lambda t:0xff,fermo=1),
 scena('Linux bloccato, guardiano fermo',vivo(fino=0,lamp=(1,99)),40,1,(3,3.2),torr=lambda t:0xdd,fermo=1)] 
print('TUTTO OK' if all(r) else 'ERRORI')
