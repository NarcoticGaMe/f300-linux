"""ubdis.py INIZIO FINE (indirizzi) | xref TESTO...: bootloader originale, sola lettura. File 0x800 = 0x200000"""
import os; F300=os.environ.get('F300',os.path.expanduser('~/f300-linux'))
import sys,bisect
from capstone import *
d=open(F300+'/analisi/parti/uboot.img','rb').read()[0x800:0xfd000];B=0x200000
def st(a):
    b=d[a-B:a-B+100].split(b'\0')[0] if B<=a<B+len(d) else b''
    return repr(b.decode()) if len(b)>1 and all(31<c<127 or c==10 for c in b) else ''
m=Cs(CS_ARCH_ARM64,CS_MODE_ARM);m.skipdata=True
def dis(a,e):
    pg={}
    for i in m.disasm(d[a-B:e-B],a):
        o=i.op_str;x=''
        try:
            if i.mnemonic in('adrp','adr'): r,v=o.split(', ');pg[r]=int(v[1:],16);x='=%x %s'%(pg[r],st(pg[r]) if i.mnemonic=='adr' else '')
            elif i.mnemonic=='add' and '#' in o and 'sp' not in o and 'lsl' not in o:
                r,s,v=o.split(', ')[:3]
                if s in pg: t=pg[s]+int(v[1:],0);x='%x %s'%(t,st(t));pg[r]=t
        except ValueError: pass
        yield i.address,i.mnemonic,o,x
if sys.argv[1]=='xref':
    for a,mn,o,x in dis(B,B+0xa8000):
        if any(t in x for t in sys.argv[2:]): print(hex(a),mn,o,x)
else:
    for a,mn,o,x in dis(int(sys.argv[1],16),int(sys.argv[2],16)): print('%x %-6s %-32s %s'%(a,mn,o,x))
