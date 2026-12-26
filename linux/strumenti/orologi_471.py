# Segue il 471 ufficiale e stampa le scritture ai registri degli orologi (CRU), per sapere a che velocita' va il guardiano
import os; F300=os.environ.get('F300',os.path.expanduser('~/f300-linux'))
from unicorn import *; from unicorn.arm_const import *; import struct,collections
d=open(F300+'/linux/prova1/img/471-ddr.bin','rb').read()
u=Uc(UC_ARCH_ARM,UC_MODE_THUMB); u.mem_map(0xff0e0000,0x10000); u.mem_write(0xff0e1000,d); u.mem_write(0xff0e0010,struct.pack('<I',10))
regs={}; W=[]; last=[None,0]
ram=u.mem_map(0,0x40000000)
def rd(uc,o,s,b):
    a=b+o; v=regs.get(a,0)
    if a==0xff160014: v=0x60
    if a==0xff16007c: v=6
    if 0xff2b0000<=a<0xff2b0100 or 0xff2bc000<=a<0xff2bc040: v|=1<<10
    if a==last[0]:
        last[1]+=1
        if last[1]>40: v=[0xffffffff,0,1,2,3][last[1]//40%5]
    else: last[0]=a; last[1]=0
    return v
def wr(uc,o,s,v,b):
    a=b+o; o_=regs.get(a,0); m=v>>16
    if 0xff2b0000<=a<0xff2be000: W.append((a,v))
    regs[a]=((o_&~m)|(v&m)) if m and (0xff2b0000<=a<0xff2be000) else v
    if a==0xff160000: print(chr(v&255),end='')
for b,l in ((0xff000000,0xe0000),(0xff0f0000,0xf00000)): u.mmio_map(b,l,rd,b,wr,b)
u.reg_write(UC_ARM_REG_SP,0xff0e8000); u.reg_write(UC_ARM_REG_LR,0xff0e9001)
fine=[]
u.hook_add(UC_HOOK_CODE,lambda uc,a,s,x:(fine.append(1),uc.emu_stop()),None,0xff0e9000,0xff0e9002)
try: u.emu_start(0xff0e1001,0,timeout=60_000_000)
except UcError as e: print('errore',e,hex(u.reg_read(UC_ARM_REG_PC)))
print('\ntornato' if fine else '\nfermo a '+hex(u.reg_read(UC_ARM_REG_PC)))
for a,v in W: print(hex(a),hex(v))
