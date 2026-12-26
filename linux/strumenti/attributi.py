"""Elenca gli attributi sysfs vicini a un simbolo e disassembla per indirizzo: attributi.py | attributi.py 0xADDR LUNG"""
import os; F300=os.environ.get('F300',os.path.expanduser('~/f300-linux'))
import sys,struct,bisect
from elftools.elf.elffile import ELFFile
from capstone import *
f=ELFFile(open('vmlinux.elf','rb'));S=sorted((s['st_value'],s.name) for sec in f.iter_sections() if sec['sh_type']=='SHT_SYMTAB' for s in sec.iter_symbols() if s['st_value']);V=[x[0] for x in S];N={n:v for v,n in S}
seg=[(s['sh_addr'],s['sh_size'],s.data()) for s in f.iter_sections() if s['sh_addr'] and s['sh_type']!='SHT_NOBITS'] or [(s['p_vaddr'],s['p_filesz'],s.data()) for s in f.iter_segments() if s['p_type']=='PT_LOAD']
def rd(a,n):
    for v,z,d in seg:
        if v<=a<v+z: return d[a-v:a-v+n]
    return b''
blob=open(F300+'/analisi/boot/kernel','rb').read()
def rel(a):
    p=blob.find(struct.pack('<QQ',a,0x403));return struct.unpack('<Q',blob[p+16:p+24])[0] if p>=0 else 0
def nm(a): i=bisect.bisect_right(V,a)-1;return S[i][1]+'+%d'%(a-S[i][0])
def st(a):
    b=rd(a,80).split(b'\0')[0];return repr(b.decode()) if len(b)>1 and all(31<c<127 or c in(1,10,9) for c in b) else ''
if len(sys.argv)<2:
    for a in range(N['dev_attr_motorMin']-0xe0,N['dev_attr_motorMin']+0xc0,32):
        q=list(struct.unpack('<QQQQ',rd(a,32)));q[0]=rel(a);q[2]=rel(a+16);q[3]=rel(a+24);print(hex(a),st(q[0]),oct(q[1]&0xffff),hex(q[2]),nm(q[2]) if q[2] else '',hex(q[3]),nm(q[3]) if q[3] else '')
else:
    m=Cs(CS_ARCH_ARM64,CS_MODE_ARM);a=int(sys.argv[1],0);pg={}
    for i in m.disasm(rd(a,int(sys.argv[2],0)),a):
        o=i.op_str;x=''
        if i.mnemonic=='adrp': r,v=o.split(', ');pg[r]=int(v[1:],16);continue
        if '#0xffffff' in o: t=int(o.split('#')[-1],16);x=nm(t)
        elif '#' in o:
            p=o.replace('[','').replace(']','').split(', ')
            for r in p[:-1]:
                if r in pg and p[-1].startswith('#'):
                    try:t=pg[r]+int(p[-1].strip('#!'),0);x=nm(t)+' '+st(t)
                    except ValueError:pass
        print('%x %-6s %-32s %s'%(i.address&0xffffff,i.mnemonic,o,x))
