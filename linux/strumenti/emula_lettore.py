"""Prova il lettore sul PC: RAM finta con un registro del kernel; scrive i cambi della USB come li vedrebbe il Pi."""
import sys,struct
from unicorn import *; from unicorn.arm64_const import *
u=Uc(UC_ARCH_ARM64,UC_MODE_ARM); u.ctl_set_cpu_model(UC_CPU_ARM64_A53); u.mem_map(0,0x40000000); u.mem_write(0,open(sys.argv[1],'rb').read())
righe=['riga %d: prova di messaggio del kernel'%i for i in range(200)]+['Unable to handle kernel paging request at ffffff80']
if sys.argv[3]=='ram':
    t='\n'.join(righe).encode(); u.mem_write(0x30030000,struct.pack('<III',0x43474244,len(t),len(t))+t)
elif sys.argv[3]=='log':
    o=0x1e549c0
    for r in righe:
        r=r.encode(); l=(16+len(r)+3)&~3; u.mem_write(o,struct.pack('<QHHHBB',1,l,len(r),0,0,6)+r); o+=l
reg={}; C=[]; st=[None,0]; tempo=[0]
def rd(uc,o,s,b): return reg.get(b+(o&~3),0)
def wr(uc,o,s,v,b):
    a=b+o; reg[a]=v
    if a==0xff300804:
        c=0 if v&2 else 1
        if c!=st[0]:
            if st[0] is not None: C.append((st[0],(tempo[0]-st[1])//24))
            st[0]=c; st[1]=tempo[0]
    if a==0xff2b00b8: print('riavvio, segno',hex(reg.get(0xff010200,0)),'lampada',reg[0xff040000]>>4&1,'ventola',reg[0xff040000]>>17&1); uc.emu_stop()
u.mmio_map(0xff000000,0x1000000,rd,0,wr,0) if 0 else u.mmio_map(0xff000000,0xf00000,rd,0xff000000,wr,0xff000000)
def cod(uc,a,s,d):
    w=struct.unpack('<I',uc.mem_read(a,4))[0]
    if w&0xffffffe0==0xd53be020: tempo[0]+=2400; uc.reg_write(UC_ARM64_REG_X0+(w&31),tempo[0]); uc.reg_write(UC_ARM64_REG_PC,a+4)
u.hook_add(UC_HOOK_CODE,cod,None,0,0x1000); u.reg_write(UC_ARM64_REG_PSTATE,0x3cd); u.reg_write(UC_ARM64_REG_SP,0x70000)
def intr(uc,n,d): uc.reg_write(UC_ARM64_REG_PC,uc.reg_read(UC_ARM64_REG_PC)+4)
u.hook_add(UC_HOOK_INTR,intr)
u.emu_start(0,0xfffffff0,timeout=400*10**6); open(sys.argv[2],'w').write('\n'.join('%d %d'%x for x in C)); print('durata simulata %.0f s'%(tempo[0]/24e6))
