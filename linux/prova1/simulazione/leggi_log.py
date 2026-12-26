import sys,struct
# legge il registro del kernel da un'immagine della RAM: base fisica del kernel come argomento
b=int(sys.argv[2],16); d=open(sys.argv[1],'rb').read(); o=b-0x40000000+(0xffffff8009c549c0-0xffffff8008080000)
n=0
while n<400:
    ts,l,tl,dl,_,_=struct.unpack_from('<QHHHBB',d,o)
    if not l: break
    print(f'[{ts/1e9:9.4f}]',d[o+16:o+16+tl].decode(errors='replace')); o+=l; n+=1
