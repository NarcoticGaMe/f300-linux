"""Esegue nell'emulatore il 'prepare' del pannello del bootloader originale (copia) e annota ogni mossa dei piedini.
Uso: emula_pannello.py ID_LETTO(hex) -> tracce; 'tabella' -> stampa i comandi come C. Nessun dispositivo."""
import os; F300=os.environ.get('F300',os.path.expanduser('~/f300-linux'))
import sys,struct
from unicorn import *
from unicorn.arm64_const import *
d=open(F300+'/analisi/parti/uboot.img','rb').read()[0x800:0xfd000];B=0x200000
idl=int(sys.argv[1],16)
u=Uc(UC_ARCH_ARM64,UC_MODE_ARM);u.mem_map(B,0x200000);u.mem_write(B,d)
u.mem_map(0x10000000,0x100000);PRIV,PLAT,DEV,SP=0x10001000,0x10002000,0x10003000,0x100f0000
u.mem_write(0x350b90,struct.pack('<Q',PRIV));u.mem_write(PRIV,bytes(0x100));u.mem_write(PLAT,bytes(0x60))
for o in(0x18,0x30,0x48,0x60,0x78,0x90,0xb0,0xc8,0xe0):u.mem_write(PRIV+o,struct.pack('<Q',1))
for o,v in((0xc,20),(0x10,20),(0x14,20),(0x18,20),(0x1c,10),(0x20,0)):u.mem_write(PLAT+o,struct.pack('<I',v))
u.mem_write(DEV,struct.pack('<Q',DEV));N={0x18:'enable',0x30:'reset',0x48:'bl',0x60:'red',0x78:'blue',0x90:'fan',0xb0:'sdi',0xc8:'scl',0xe0:'cs'}
T=[];rd=[0]
def ev(s):
    if s[0]=='us' and T and T[-1][0]=='us':T[-1]=('us',T[-1][1]+s[1])
    else:T.append(s)
def h(u,a,n,_):
    x0,x1=u.reg_read(UC_ARM64_REG_X0),u.reg_read(UC_ARM64_REG_X1);r=None
    if a==0x26c0c8:ev((N[x0-PRIV],x1&1));r=0
    elif a==0x26c134:ev((N[x0-PRIV]+'-dir',x1));r=0
    elif a==0x26c074:r=(idl>>(15-rd[0]))&1;rd[0]+=1;ev(('leggi',N[x0-PRIV]))
    elif a==0x2a18d8:ev(('us',x0));r=0
    elif a==0x2311f4:r=PLAT
    elif a in(0x231290,):r=PRIV
    elif a in(0x231228,0x270050,0x258a24,0x2a2e1c):r=0
    if r is not None:u.reg_write(UC_ARM64_REG_X0,r);u.reg_write(UC_ARM64_REG_PC,u.reg_read(UC_ARM64_REG_LR))
u.hook_add(UC_HOOK_CODE,h)
u.reg_write(UC_ARM64_REG_SP,SP);u.reg_write(UC_ARM64_REG_X0,DEV);u.reg_write(UC_ARM64_REG_LR,0x10000000)
u.emu_start(0x26b264,0x10000000,count=5000000)
for t in T:print(*t)
