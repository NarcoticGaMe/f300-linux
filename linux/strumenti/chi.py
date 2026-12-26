"""chi.py FUNZIONE...: chi chiama la funzione (bl/b diretti) nel kernel originale"""
import sys,struct,bisect
from elftools.elf.elffile import ELFFile
f=ELFFile(open('vmlinux.elf','rb'));S=sorted((s['st_value'],s.name) for sec in f.iter_sections() if sec['sh_type']=='SHT_SYMTAB' for s in sec.iter_symbols() if s['st_value']);V=[x[0] for x in S]
import array
for fn in sys.argv[1:]:
    for t in [v for v,n in S if n==fn]:
        for sec in f.iter_sections():
            if sec['sh_flags']&4 and sec['sh_type']=='SHT_PROGBITS':
                d=sec.data(); b=sec['sh_addr']; w=array.array('I',d[:len(d)//4*4])
                for i,x in enumerate(w):
                    if x>>26 in(0x25,5):
                        o=x&0x3ffffff; o-=(o>>25)<<26
                        if b+4*i+4*o==t: print(fn,'<-',S[bisect.bisect_right(V,b+4*i)-1][1])
