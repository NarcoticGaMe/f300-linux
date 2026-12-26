"""Esegue sul PC il primo stadio (472) con periferiche finte. Uso: emula_spl.py 472.bin SORGENTE [secondi]"""
import os; F300=os.environ.get('F300',os.path.expanduser('~/f300-linux'))
import sys,struct,subprocess,time,os
from unicorn import *; from unicorn.arm64_const import *
f=sys.argv[1]; src=int(sys.argv[2],0); T=float(sys.argv[3]) if len(sys.argv)>3 else 30
u=Uc(UC_ARCH_ARM64,UC_MODE_ARM); 
try: u.ctl_set_cpu_model(UC_CPU_ARM64_A53)
except Exception as e: print('cpu',e)
u.mem_map(0,0x40000000); u.mem_write(0,open(f,'rb').read())
regs={}; out=[]; acc={}
# valori finti minimi
def rd(uc,off,size,base):
    a=base+off
    if a==0xff160014: return 0x60            # UART libera
    if a==0xff16007c: return 0x06
    if a==0xff010208: return int(OSREG,0)    # dimensione RAM lasciata dal blob DDR
    v=regs.get(a&~3,0)
    if a==0xff1e0008: return (0x7fffffff-int(cnt()/24*WMHZ))&0xffffffff if regs.get(0xff1e0000,0)&1 else 0
    if 0xff2b0000<=a<0xff2b0100 or 0xff2bc000<=a<0xff2bc100: v|=1<<10   # PLL agganciati
    if a not in acc: acc[a]=('r',uc.reg_read(UC_ARM64_REG_PC))
    return v
WMHZ=float(os.environ.get('WMHZ','0')); T0=time.time(); cane=[0]
def cnt(): return (time.time()-T0)*24e6
def evento(x): out.append('\n%7.2f %s\n'%(time.time()-T0,x))
def wr(uc,off,size,val,base):
    a=base+off
    if a==0xff300804: evento('USB '+('staccata' if val&2 else 'ATTACCATA'))
    if a==0xff040000: evento('ventola %d lampada %d'%(val>>17&1,val>>4&1))
    if a in(0xff1e000c,): cane[0]=time.time()+(2**(16+(regs.get(0xff1e0004,0)&15)))/(WMHZ*1e6) if WMHZ else 0
    if a==0xff160000: out.append(chr(val&255)); return
    if a in (0xff300804,0xff1e0000,0xff040000,0xff040004): out.append('\n<<scrittura %x = %x>>\n'%(a,val))
    if a in (0xff010200,0xff2b00c0): out.append('\n<<scrittura %x = %x>>\n'%(a,val))
    if a==0xff2b00bc and val==0xeca8: out.append('\n<<RIAVVIO software, segno=%x>>\n'%regs.get(0xff010200,0)); uc.emu_stop()
    if base==0xff000000 and ((0xff2b0000<=a<0xff2bd000) or 0xff140000<=a<0xff150000 or 0xff010000<=a<0xff020000) and not (0xff2b0000<=a<0xff2b0100 and False):
        m=val>>16; old=regs.get(a,0); regs[a]=(old&~m)|(val&m) if m else val
    else: regs[a]=val
    acc.setdefault(('w',a),(hex(val),uc.reg_read(UC_ARM64_REG_PC)))
import os; OSREG=os.environ.get('OSREG','0x16a9')
regs[0xff010200]=int(os.environ.get('SEGNO','0xef08a53c'),0)   # segno lasciato da 'rd 3': il 471 NON lo cancella
u.mmio_map(0xff000000,0xe0000,rd,0xff000000,wr,0xff000000)
u.mem_map(0xff0e0000,0x10000); u.mem_write(0xff0e0010,struct.pack('<I',src))
u.mmio_map(0xff0f0000,0xf00000,rd,0xff0f0000,wr,0xff0f0000)
u.reg_write(UC_ARM64_REG_SP,0xff0ed000)
# La ROM chiama il 472 come una funzione: se ritorna, siamo di nuovo nella ROM
u.mem_map(0xffff0000,0x1000); u.reg_write(UC_ARM64_REG_LR,0xffff0000)
def rom(uc,a,s,d): print('TORNATO ALLA ROM con valore',uc.reg_read(UC_ARM64_REG_X0),'| ventola toccata:',0xff040000 in regs); uc.emu_stop()
u.hook_add(UC_HOOK_CODE,rom,None,0xffff0000,0xffff0004)
try: u.reg_write(UC_ARM64_REG_PSTATE,0x3cd)
except Exception as e: print('pstate',e)
syms=[]
E=F300+'/linux/scaricati/uboot/spl/u-boot-spl'
for l in subprocess.run([F300+'/linux/scaricati/gcc/bin/aarch64-linux-nm','-n',E],capture_output=True,text=True).stdout.split('\n'):
    p=l.split()
    if len(p)==3 and p[1] in 'tTwW': syms.append((int(p[0],16),p[2]))
import bisect
def nome(a):
    i=bisect.bisect(syms,(a,'~'))-1; return f'{syms[i][1]}+{a-syms[i][0]:#x}' if 0<=i and a<0x3000000 else hex(a)
def inv(uc,acctype,a,s,v,d): print('ACCESSO NON VALIDO',acctype,hex(a),'pc',nome(uc.reg_read(UC_ARM64_REG_PC))); return False
u.hook_add(UC_HOOK_MEM_INVALID,inv)
def guard(uc,a,s,d):
    if cane[0] and time.time()>cane[0]: evento('GUARDIANO SCATTATO, segno=%x'%regs.get(0xff010200,0)); uc.emu_stop()
u.hook_add(UC_HOOK_BLOCK,guard)
last=[]
finti={}; X=[UC_ARM64_REG_X0+i for i in range(29)]+[UC_ARM64_REG_X29,UC_ARM64_REG_X30]
def intr(uc,n,d):
    pc=uc.reg_read(UC_ARM64_REG_PC); w=struct.unpack('<I',uc.mem_read(pc,4))[0]
    if n==1 and (w&0xffc00000)==0xd5000000:      # registro di sistema che l'emulatore non ha: lo simulo
        k=(w>>5)&0x7fff; r=w&31
        if ('s',k) not in finti: finti[('s',k)]=1; print('registro finto S%d_%d_C%d_C%d_%d'%(2+((w>>19)&1),(w>>16)&7,(w>>12)&15,(w>>8)&15,(w>>5)&7),'pc',nome(pc))
        if w&(1<<21):
            if r<31: uc.reg_write(X[r],finti.get(k,0))
        elif r<31: finti[k]=uc.reg_read(X[r])
        uc.reg_write(UC_ARM64_REG_PC,pc+4); return
    print('ECCEZIONE',n,'istr',hex(w),'pc',hex(pc),nome(pc)); uc.emu_stop()
u.hook_add(UC_HOOK_INTR,intr)
def atf(uc,a,s,d): print('ARRIVATO A BL31',hex(a),'x0',hex(uc.reg_read(UC_ARM64_REG_X0)),'x1',hex(uc.reg_read(UC_ARM64_REG_X1))); uc.emu_stop()
if '-oltre' not in sys.argv: u.hook_add(UC_HOOK_CODE,atf,None,0x40000,0x40004)
try: u.emu_start(0,0x7fffffff,timeout=int(T*1e6))
except UcError as e: print('errore',e)
if '-uboot' in sys.argv and u.reg_read(UC_ARM64_REG_PC)==0x40000:
    print('salto BL31, entro in U-Boot'); 
    E2=F300+'/linux/scaricati/uboot/u-boot'; syms.clear()
    for l in subprocess.run([F300+'/linux/scaricati/gcc/bin/aarch64-linux-nm','-n',E2],capture_output=True,text=True).stdout.split('\n'):
        p=l.split()
        if len(p)==3 and p[1] in 'tTwW': syms.append((int(p[0],16),p[2]))
    u.reg_write(UC_ARM64_REG_X0,0); u.reg_write(UC_ARM64_REG_SCTLR_EL1,0) if hasattr(sys.modules['__main__'],'UC_ARM64_REG_SCTLR_EL1') else u.reg_write(UC_ARM64_REG_CP_REG,(3,0,1,0,0,0x30d00800))
    lim=0x10000000
    def ker(uc,a,s,d): print('ARRIVATO AL KERNEL',hex(a),'fdt',hex(uc.reg_read(UC_ARM64_REG_X0))); uc.emu_stop()
    u.hook_add(UC_HOOK_CODE,ker,None,0x280000,0x280004)
    try: u.emu_start(0x2800000,0x7fffffff,timeout=int(T*1e6))
    except UcError as e: print('errore',e)
    pcx=u.reg_read(UC_ARM64_REG_PC); print('pc',hex(pcx),nome(pcx) if pcx<0x3000000 else nome(pcx-(pcx&~0xfffff)+0x2800000))
pc=u.reg_read(UC_ARM64_REG_PC); print('fermo a',hex(pc),nome(pc),'lr',nome(u.reg_read(UC_ARM64_REG_LR)))
print('--- seriale'); print(''.join(out))
if '-v' in sys.argv:
    for k,v in list(acc.items())[:60]: print(k if isinstance(k,tuple) else hex(k),v[0],nome(v[1]))
