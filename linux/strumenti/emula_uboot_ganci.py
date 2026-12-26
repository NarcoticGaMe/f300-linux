# Funzioni sostituite: disco (copia in sola lettura), scritture rifiutate, attese. Eseguito da emula_uboot.py
DESC=0x3e000000; u.mem_write(DESC,bytes(0x400)); u.mem_write(DESC,struct.pack('<II',6,0)); u.mem_write(DESC+0x18,struct.pack('<Q',512)); u.mem_write(DESC+0x10,struct.pack('<Q',0xe90000))
@hook(0x202cd8)
def _(): torna(DESC)
@hook(0x22ac80)
def _():
    n=cs(R(1)); d=R(2)
    if n not in P or n in('system','vendor','product','odm','system_ext'): torna(-1); return
    if V: print('  partizione',n)
    u.mem_write(d,struct.pack('<QQQ',P[n][0],P[n][1],512)); u.mem_write(d+24,n.encode().ljust(32,b'\0')); torna(1)
@hook(0x23e534)
def _():
    s,n,b=R(1),R(2),R(3); part=next((k for k,(a,l) in P.items() if a<=s<a+l),'?')
    if V or n>2000: print('  leggo disco',part,'+',s-P[part][0] if part in P else s,'per',n,'->',hex(b))
    u.mem_write(b,disco(s,n)); S['t']+=n*512/50e6; torna(n)
import hashlib
@hook(0x202b3c)
def _():
    a,d,n,o=R(0),R(1),R(2)&0xffffffff,R(3); h={2:hashlib.sha1,4:hashlib.sha256}.get(a&0xff)
    if V or not h: print('  impronta tipo',a,'di',n,'byte')
    u.mem_write(o,h(bytes(u.mem_read(d,n))).digest()); torna(0)
@hook(0x22a2b8)
def _(): torna(DESC)
for a in (0x28e8d4,0x28f3d0):
    def g(): torna(0)
    H[a]=g
@hook(0x28f40c)      # segno di avvio protetto nella zona sicura: questo proiettore non lo ha
def _(): u.mem_write(R(0),b'\0'); torna(0)
_esci=esci
def esci(s):
    _esci(s)
    if 'Starting kernel' in s:
        _esci('\n')
        if 'catena' in A and 'visto' not in S: S['visto']=S['su']=1
        else: S['fine']='parte il kernel'; u.emu_stop()
@hook(0x28f20c)          # contatore anti-ritorno della zona sicura: zero (mai usato)
def _(): u.mem_write(R(1),bytes(8)); torna(0)
@hook(0x28f320)          # stato di blocco: 1 = sbloccato, come dichiara il proiettore ("orange")
def _(): u.mem_write(R(0),b'\1'); torna(0)
