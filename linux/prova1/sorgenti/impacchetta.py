"""impacchetta.py 472.bin USCITA.bin: pacchetto per rkdeveloptool db, solo RAM."""
import os; F300=os.environ.get('F300',os.path.expanduser('~/f300-linux'))
import sys,struct,hashlib
qui=sys.path[0]+"/../"
ddr=open(qui+"img/471-ddr.bin","rb").read()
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

parti=[(1,'ddr207',ddr,1),(2,'ram-x',open(sys.argv[1],'rb').read(),0)]
h=bytearray(modello[:102]); h[25]=1; h[26:30]=struct.pack('<I',102); h[31]=1; h[32:36]=struct.pack('<I',159); h[37]=0; h[38:42]=struct.pack('<I',216)
off=102+57*2; e=b'';corpo=b''
for t,nome,d,r in parti:
    d=pad(d); e+=struct.pack('<BI',57,t)+nome.encode('utf-16le').ljust(40,b'\0')+struct.pack('<III',off+len(corpo),len(d),r); corpo+=rc4(d)
f=bytes(h)+e+corpo; f+=struct.pack('<I',crc(f)); open(sys.argv[2],'wb').write(f); print(len(f),hashlib.sha256(f).hexdigest())
