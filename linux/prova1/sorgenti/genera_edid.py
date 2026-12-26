#!/usr/bin/env python3
"""EDID per il proiettore: propone alla sorgente solo segnali che questo chip regge (al massimo 1080p60), preferito 720p60, audio stereo 48 kHz.
La EDID di fabbrica dell'RK628F propone per prima 3840x2160 a 60 Hz. Uso: genera_edid.py USCITA [1080]  (1080: preferito 1080p60, resta disponibile il 720p60)"""
import sys
def dtd(clk,ha,hb,hso,hsw,va,vb,vso,vsw,mmw=0x40,mmh=0x84):
    c=clk//10
    return bytes([c&255,c>>8,ha&255,hb&255,(ha>>8)<<4|hb>>8,va&255,vb&255,(va>>8)<<4|vb>>8,hso&255,hsw&255,(vso&15)<<4|vsw&15,(hso>>8)<<6|(hsw>>8)<<4|(vso>>4)<<2|vsw>>4,mmw,mmh,0x63,0,0,0x1e])
P720=dtd(74250,1280,370,110,40,720,30,5,5); P1080=dtd(148500,1920,280,88,44,1080,45,4,5)
def testo(t,s): return bytes([0,0,0,t,0])+(s.encode()+b'\n').ljust(13,b' ')
b=bytearray(128); b[0:8]=b'\0'+b'\xff'*6+b'\0'
b[8:10]=((ord('L')-64)<<10|(ord('N')-64)<<5|ord('X')-64).to_bytes(2,'big'); b[10:12]=(0x0300).to_bytes(2,'little'); b[16]=1; b[17]=36
b[18:20]=b'\1\3'; b[20]=0x80; b[21]=160; b[22]=90; b[23]=120; b[24]=0x0a
b[25:35]=bytes.fromhex('0dc9a05747982712484c')
b[35:38]=b'\x20\0\0'; b[38:54]=b'\1'*16
GRANDE=sys.argv[2:]==['1080']
b[54:72]=P1080 if GRANDE else P720; b[72:90]=P720 if GRANDE else testo(0xfe,'720p'); b[90:108]=testo(0xfc,'Proiettore'); b[108:126]=bytes([0,0,0,0xfd,0,24,61,15,70 if GRANDE else 46,15 if GRANDE else 8,0,0x0a])+b' '*6
b[126]=1; b[127]=-sum(b)&255
v=[0x90,4,19,1] if GRANDE else [0x84,19,1]                         # solo 720p60 (nativo), 720p50 e la 640x480 obbligatoria
bl=bytes([0x40|len(v)]+v)+bytes([0x23,0x09,0x04,0x01])+bytes([0x83,1,0,0])+bytes([0x65,3,0x0c,0,0x10,0,0xe2,0,0x40,0xe3,5,0,0])   # LPCM 2 canali 48 kHz 16 bit; HDMI 1.0.0.0
e=bytearray(128); e[0]=2; e[1]=3; e[2]=4+len(bl); e[3]=0x80|0x40|0x30|1; e[4:4+len(bl)]=bl; e[127]=-sum(e)&255
open(sys.argv[1],'wb').write(b+e)
