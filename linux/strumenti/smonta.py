"""dis.py FUNZIONE...: disassembla con nomi delle funzioni chiamate, stringhe e gpio"""
import sys,re,bisect
from elftools.elf.elffile import ELFFile
from capstone import *
f=ELFFile(open('vmlinux.elf','rb'));S=[(s['st_value'],s.name) for sec in f.iter_sections() if sec['sh_type']=='SHT_SYMTAB' for s in sec.iter_symbols() if s['st_value']];S.sort();V=[x[0] for x in S];N={n:v for v,n in S}
seg=[(s['p_vaddr'],s['p_filesz'],s.data()) for s in f.iter_segments() if s['p_type']=='PT_LOAD']
if not seg: seg=[(s['sh_addr'],s['sh_size'],s.data()) for s in f.iter_sections() if s['sh_addr'] and s['sh_type']=='SHT_PROGBITS']
def rd(a,n):
    for v,z,d in seg:
        if v<=a<v+z: return d[a-v:a-v+n]
    return b''
def st(a):
    b=rd(a,90).split(b'\0')[0]
    return repr(b.decode()) if len(b)>3 and all(31<c<127 or c in(1,10,9) for c in b) else ''
def nm(a):
    i=bisect.bisect_right(V,a)-1;return S[i][1]+('+%d'%(a-S[i][0]) if a!=S[i][0] else '')
m=Cs(CS_ARCH_ARM64,CS_MODE_ARM)
for fn in sys.argv[1:]:
    a=N[fn];e=V[bisect.bisect_right(V,a)];print('=====',fn,e-a);pg={}
    for i in m.disasm(rd(a,e-a),a):
        o=i.op_str;x=''
        if i.mnemonic=='adrp': r,v=o.split(', ');pg[r]=int(v[1:],16);continue
        if i.mnemonic in('bl','b') or i.mnemonic.startswith(('b.','cb','tb')):
            t=int(o.split('#')[-1],16);x=nm(t) if not a<=t<e else '+%d'%(t-a)
        else:
            q=re.match(r'(\w+), (\w+), #(0x[0-9a-f]+|\d+)$',o) or re.match(r'(\w+), \[(\w+), #(0x[0-9a-f]+|\d+)\]',o)
            if q and q[2] in pg: t=pg[q[2]]+int(q[3],0);x=st(t) or nm(t)
        if i.mnemonic in('stp','ldp','nop') and 'sp' in o: continue
        print('%5d %-6s %-34s %s'%(i.address-a,i.mnemonic,o,x))
