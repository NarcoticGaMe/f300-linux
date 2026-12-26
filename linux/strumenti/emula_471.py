# Esegue il controllo iniziale del 471 ufficiale (codice Rockchip): cosa fa con il segno di riavvio e l'origine
import os; F300=os.environ.get('F300',os.path.expanduser('~/f300-linux'))
from unicorn import *; from unicorn.arm_const import *; import struct
d=open(F300+'/linux/prova1/img/471-ddr.bin','rb').read()
for flag in (0,0xef08a53c):
  for src in (2,10):
    u=Uc(UC_ARCH_ARM,UC_MODE_THUMB); u.mem_map(0xff0e0000,0x10000); u.mem_write(0xff0e1000,d); u.mem_write(0xff0e0010,struct.pack('<I',src)); st={}
    w=[]
    u.mmio_map(0xff010000,0x10000,lambda uc,o,s,x: flag if o==0x200 else 0,None,lambda uc,o,s,v,x: w.append((hex(o),hex(v))),None)
    u.reg_write(UC_ARM_REG_SP,0xff0e8000); u.reg_write(UC_ARM_REG_LR,0xff0e9001)
    r={'x':None}
    def h(uc,a,s,x):
        if a==0xff0e11b6: r['x']='CONTINUA con la RAM'; uc.emu_stop()
        if a==0xff0e9000: r['x']='TORNA alla ROM con %d'%(struct.unpack('<i',struct.pack('<I',uc.reg_read(UC_ARM_REG_R0)))[0]); uc.emu_stop()
    u.hook_add(UC_HOOK_CODE,h); u.emu_start(0xff0e11a1,0,count=200)
    print('segno',hex(flag),'origine',src,'->',r['x'],'| segno riscritto:',w)
