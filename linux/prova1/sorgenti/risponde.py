import fcntl,ctypes,os,glob,subprocess,time
o=subprocess.run("lsusb",capture_output=True,text=True).stdout
l=[x for x in o.split("\n") if "2207:" in x]
if not l: print("nessun dispositivo"); raise SystemExit
p="/dev/bus/usb/%s/%s"%(l[0][4:7],l[0][15:18]); f=os.open(p,os.O_RDWR)
class C(ctypes.Structure): _fields_=[("a",ctypes.c_uint8),("b",ctypes.c_uint8),("c",ctypes.c_uint16),("d",ctypes.c_uint16),("e",ctypes.c_uint16),("t",ctypes.c_uint32),("p",ctypes.c_void_p)]
b=ctypes.create_string_buffer(18); c=C(0x80,6,0x100,0,18,2000,ctypes.addressof(b))
try: fcntl.ioctl(f,(3<<30)|(ctypes.sizeof(C)<<16)|(0x55<<8),c); print("RISPONDE",b.raw.hex())
except OSError as e: print("non risponde",e)
