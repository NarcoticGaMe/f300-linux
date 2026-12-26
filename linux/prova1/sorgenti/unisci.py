#!/usr/bin/env python3
"""472 = SPL + U-Boot, riempimento fino a 0x200000, poi linux.itb. Crea anche il pacchetto per rkdeveloptool."""
import os; F300=os.environ.get('F300',os.path.expanduser('~/f300-linux'))
import sys,struct,hashlib,re
U='../../scaricati/uboot/'
cfg=open(U+'.config').read()
g=lambda k:int(re.search(k+r'=(\w+)',cfg)[1],0)
OFF=0x200000; FITRAM=g('CONFIG_SPL_LOAD_FIT_ADDRESS'); UB=g('CONFIG_TEXT_BASE'); COPIA=0x0a000000
base=open(U+'u-boot-rockchip-usb472.bin','rb').read(); ddr=open(U+'u-boot-rockchip-usb471.bin','rb').read()
assert len(base)<OFF and FITRAM==0x2000000 and UB==0x2800000
for v in 'ABCDST':
    base=open('u-boot-T.bin' if v=='T' else U+'u-boot-rockchip-usb472.bin','rb').read()
    itb=open(f'linux-{v}.itb','rb').read()
    fine=OFF+len(itb); assert fine<FITRAM, hex(fine)
    n=re.search(r'cp\.b 0x00200000 0x0a000000 (0x\w+);.*bootm 0x0a000000',cfg); assert n and int(n[1],16)>=len(itb)
    d=base+bytes(OFF-len(base))+itb
    open(f'../img/472-{v}.bin','wb').write(d); print(v,'472:',len(d),'byte')
open('../img/471-ddr.bin','wb').write(ddr)

# --- pacchetto per 'rkdeveloptool db' : stessa forma del loader gia' usato con successo ---
K=bytes([124,78,3,4,85,5,9,7,45,44,123,56,23,13,23,17])
def rc4(d):
    s=list(range(256));j=0
    for i in range(256): j=(j+s[i]+K[i%16])&255;s[i],s[j]=s[j],s[i]
    i=j=0;o=bytearray(len(d))
    for n,c in enumerate(d):
        i=(i+1)&255;a=s[i];j=(j+a)&255;b=s[j];s[i]=b;s[j]=a;o[n]=c^s[(a+b)&255]
    return bytes(o)
def tab():
    r=[]
    for i in range(256):
        c=i<<24
        for _ in range(8): c=((c<<1)^0x04c10db7 if c&0x80000000 else c<<1)&0xffffffff
        r.append(c)
    return r
T=tab()
def crc(d):
    c=0
    for x in d: c=((c<<8)&0xffffffff)^T[(c>>24)^x]
    return c
modello=open(F300+'/loader-rk3326/pronto/rk3326_loader_v2.07.135.bin','rb').read()
assert crc(modello[:-4])==struct.unpack('<I',modello[-4:])[0],'formato CRC non capito'
def pad(d): return d+bytes(-len(d)%2048)
mini=open('mini-a.bin','rb').read(); grande=open('mini-b.bin','rb').read(); g=open('../img/472-B.bin','rb').read()
open('../img/472-mini-a.bin','wb').write(mini); open('../img/472-mini-b.bin','wb').write(grande+g[len(grande):])  # stessa grandezza, resto = dati veri
open('../img/472-mini-c.bin','wb').write(open('mini-c.bin','rb').read())
for q in '07': open(f'../img/472-mini-d{q}.bin','wb').write(open(f'mini-d{q}.bin','rb').read())
open('../img/472-lettore.bin','wb').write(open('lettore.bin','rb').read())
for v in ('A','B','C','D','S','T','mini-a','mini-b','mini-c','mini-d0','mini-d7','lettore'):
    uscita={'A':'linux-ram-A.bin','B':'linux-ram-B.bin','C':'linux-ram-C.bin','D':'linux-ram-D.bin','S':'linux-ram-S.bin','T':'linux-ram-T.bin'}.get(v,v+'.bin')
    parti=[(1,'ddr207',ddr,1),(2,f'ram-{v}',open(f'../img/472-{v}.bin','rb').read(),0)]
    h=bytearray(modello[:102]); h[25]=1; h[26:30]=struct.pack('<I',102); h[31]=1; h[32:36]=struct.pack('<I',159)
    h[37]=0; h[38:42]=struct.pack('<I',216)      # nessuna voce da scrivere in memoria interna: 'ul' non ha nulla da usare
    off=102+57*2; e=b'';corpo=b''
    for t,nome,d,ritardo in parti:
        d=pad(d); e+=struct.pack('<BI',57,t)+nome.encode('utf-16le').ljust(40,b'\0')+struct.pack('<III',off+len(corpo),len(d),ritardo); corpo+=rc4(d)
    f=bytes(h)+e+corpo; f+=struct.pack('<I',crc(f)); open(f'../img/{uscita}','wb').write(f)
    # rilettura di controllo
    a,l=struct.unpack_from('<II',f,159+45); assert rc4(f[a:a+l])[:len(parti[1][2])]==parti[1][2]; print(v,'pacchetto',len(f),hashlib.sha256(f).hexdigest())
