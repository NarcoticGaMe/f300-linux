import sys,struct
K=bytes([124,78,3,4,85,5,9,7,45,44,123,56,23,13,23,17])
f=open(sys.argv[1],'rb').read(); o,l=struct.unpack_from('<II',f,159+45); d=f[o:o+l]
s=list(range(256));j=0
for i in range(256): j=(j+s[i]+K[i%16])&255;s[i],s[j]=s[j],s[i]
i=j=0;r=bytearray(l)
for n,c in enumerate(d): i=(i+1)&255;p=s[i];j=(j+p)&255;q=s[j];s[i]=q;s[j]=p;r[n]=c^s[(p+q)&255]
open(sys.argv[2],'wb').write(r)
