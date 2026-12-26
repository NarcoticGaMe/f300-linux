"""rif.py SIMBOLO: funzioni che usano quell'indirizzo"""
import sys,struct;sys.argv,a=['x'],sys.argv[1:]
exec(open('smonta.py').read().split("for fn in")[0])
for n in a:
    T=N[n];t0=N['_stext'] if '_stext' in N else V[0];r=set()
    for v,z,d in seg:
        pg={}
        for o in range(0,min(len(d),0xf80000)&~3,4):
            w,=struct.unpack_from('<I',d,o);p=v+o
            if w&0x9f000000==0x90000000:
                im=((w>>5&0x7ffff)<<2|(w>>29&3));im-=(im&0x100000)<<1;pg[w&31]=((p>>12)+im<<12,p)
            elif w&0xffc00000 in(0x91000000,0xb9400000,0xb9000000,0xf9400000,0xf9000000):
                q=pg.get(w>>5&31)
                if q and p-q[1]<400 and q[0]+((w>>10&0xfff)<<{0x91000000:0,0xb9400000:2,0xb9000000:2,0xf9400000:3,0xf9000000:3}[w&0xffc00000])==T: r.add(nm(p).split('+')[0]+(' SCRIVE' if w&0xffc00000 in(0xb9000000,0xf9000000) else ''))
    print(n,sorted(r))
