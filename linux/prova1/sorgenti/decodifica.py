#!/usr/bin/env python3
"""decodifica.py ASCOLTO.txt [ZERO UNO INIZIO in us]: ricompone il testo trasmesso con gli stacchi della USB."""
import sys
Z,U,I=[float(x) for x in (sys.argv[2:5] or (3000,7000,14000))]
C=[tuple(map(int,l.split())) for l in open(sys.argv[1]) if l.strip()]
su=[d for u,d in C if u]; print('cambi',len(C),'attacchi',len(su),'primi 20:',su[:20])
import statistics as s
corti=[d for d in su if d<(Z+U)/2]; lunghi=[d for d in su if (Z+U)/2<=d<(U+I)/2]
if corti and lunghi: print('zero %.0f±%.0f  uno %.0f±%.0f us'%(s.mean(corti),s.pstdev(corti),s.mean(lunghi),s.pstdev(lunghi)))
def crc(b):
    c=0
    for x in b:
        c^=x
        for _ in range(8): c=((c<<1)^7)&255 if c&128 else (c<<1)&255
    return c
B={}; brutti=0; i=0; dopo=C[36:] if 0 else C
bl=[]; 
for u,d in C:
    if not u: continue
    if (U+I)/2<=d<I*1.6: bl.append([]); continue
    if bl: bl[-1].append(1 if d>=(Z+U)/2 else 0)
for b in bl:
    if len(b)<34*8: brutti+=len(b)>50; continue
    y=[int(''.join(map(str,b[k*8:k*8+8])),2) for k in range(34)]
    if crc(y[:33])==y[33]: B[y[0]]=bytes(y[1:33])
    else: brutti+=1
print('blocchi buoni',len(B),'errati',brutti,'mancanti',[k for k in range(max(B,default=0)) if k not in B]); print('-'*60)
print(b''.join(B.get(k,b'~'*32) for k in range(max(B,default=-1)+1)).rstrip(b'\0').decode(errors='replace'))
