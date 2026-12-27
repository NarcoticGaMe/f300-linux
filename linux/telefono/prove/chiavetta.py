"""chiavetta.py KERNEL BUSYBOX_ARM64 MODULI: infila e toglie chiavette USB finte in una macchina emulata e guarda cosa fa lo script "chiavetta".
MODULI = cartella dove cercare usb-storage, xhci-pci, exfat e nls_iso8859-1 (.ko o .ko.zst) dello stesso kernel. Il kernel non e' quello del proiettore."""
import glob, os, re, shutil, socket, subprocess, sys, tempfile, time
Q = os.path.dirname(os.path.abspath(__file__)); K, BB, MO = map(os.path.abspath, sys.argv[1:4]); W = tempfile.mkdtemp(); male = 0
def sh(*a, **k): return subprocess.run(a, check=True, capture_output=True, **k)
def dice(n, ok, x=''):
    global male; male += not ok; print(('OK   ' if ok else 'MALE ') + n + (f': {x}' if x else ''), flush=True)
r = W + '/r'; [os.makedirs(f'{r}/{x}') for x in ('bin', 'proc', 'sys', 'dev', 'run', 'mod', 'finta/run', 'finta/dev', 'finta/sys/class/udc/x', 'finta/sys/devices/platform/ff2c0000.syscon/usb2-phy', 'finta/sys/kernel/config/usb_gadget/g')]
shutil.copy(BB, r + '/bin/busybox'); shutil.copy(Q + '/../proiettore/chiavetta', r + '/bin/chiavetta'); os.symlink('busybox', r + '/bin/sh')
for m in ('nls_iso8859-1', 'exfat', 'xhci-pci-renesas', 'xhci-pci', 'usb-storage'):
    f = (glob.glob(f'{MO}/**/{m}.ko*', recursive=True) or sys.exit(f'manca {m}'))[0]
    if f.endswith('.zst'): sh('zstd', '-qdf', f, '-o', f'{r}/mod/{m}.ko')
    else: shutil.copy(f, r + '/mod')
P = r + '/finta/sys/'; open(P + 'class/udc/x/state', 'w').write('configured\n'); open(P + 'devices/platform/ff2c0000.syscon/usb2-phy/otg_mode', 'w').write('otg\n'); open(P + 'kernel/config/usb_gadget/g/UDC', 'w').write('ff300000.usb\n')
open(r + '/init', 'w').write('''#!/bin/sh
/bin/busybox --install -s /bin; export PATH=/bin
mount -t proc p /proc; mount -t sysfs s /sys; mount -t devtmpfs d /dev; mount -t tmpfs r /run; echo 8 > /proc/sys/kernel/printk
for m in nls_iso8859-1 exfat xhci-pci-renesas xhci-pci usb-storage; do insmod /mod/$m.ko; done
# prima la presa: con un computer attaccato non si tocca, dopo si'. Cartelle finte, perche' qui non c'e' una presa doppia
RADICE=/finta OGNI=.2 chiavetta & k=$!; sleep 1; : > /finta/run/chiavetta.chiesta; sleep 1
echo "PRESA1 $(cat /finta/run/chiavetta.stato) $(cat /finta/sys/devices/platform/*/*/otg_mode)" > /dev/kmsg
echo "not attached" > /finta/sys/class/udc/x/state; sleep 1
echo "PRESA2 $(cat /finta/run/chiavetta.stato) $(cat /finta/sys/devices/platform/*/*/otg_mode) [$(cat /finta/sys/kernel/config/usb_gadget/g/UDC)]" > /dev/kmsg; kill $k
OGNI=.3 chiavetta & V=
while :; do S="$(cat /run/chiavetta.stato) $(ls /run/chiavetta | tr '\\n' '|')"
 [ "$S" = "$V" ] || { V=$S; s=no; touch /run/chiavetta/prova 2>/dev/null && [ "${S%% *}" = pronta ] && s=SI; rm -f /run/chiavetta/prova 2>/dev/null
  echo "VEDO $S scrive=$s $(grep -c ' /run/chiavetta ' /proc/mounts) $(cat /run/chiavetta/*.mp4 2>/dev/null | md5sum | cut -c1-32)" > /dev/kmsg; }; sleep .2; done
'''); os.chmod(r + '/init', 0o755)
subprocess.run('find . | cpio -o -H newc -R 0:0 --quiet | gzip -1 > ../i.gz', shell=True, cwd=r, check=True)
# chiavette
dati = os.urandom(3_000_000); import hashlib; giusto = hashlib.md5(dati).hexdigest(); open(W + '/f.mp4', 'wb').write(dati); N = 'Perché no.mp4'
def disco(nome, tabella=True): p = f'{W}/{nome}.img'; open(p, 'wb').truncate(64 << 20); tabella and sh('sgdisk', '-n', '1:2048:', p); return p
e = dict(os.environ, MTOOLS_SKIP_CHECK='1', LC_ALL='C.UTF-8')
def vfat(p, off): open(W + '/v', 'wb').truncate(62 << 20); sh('mkfs.vfat', '-F', '32', W + '/v'); sh('mcopy', '-i', W + '/v', W + '/f.mp4', '::' + N, env=e); sh('dd', f'if={W}/v', f'of={p}', 'bs=1M', f'seek={off}', 'conv=notrunc')
a = disco('fat32'); vfat(a, 1); b = disco('fat32senzatabella', False); vfat(b, 0)
c = disco('ext4'); os.mkdir(W + '/e'); shutil.copy(W + '/f.mp4', f'{W}/e/{N}'); sh('mkfs.ext4', '-q', '-d', W + '/e', '-E', 'offset=1048576', c, '60M')
x = disco('exfat'); open(W + '/x', 'wb').truncate(62 << 20); sh('mkfs.exfat', W + '/x'); sh('dd', f'if={W}/x', f'of={x}', 'bs=1M', 'seek=1', 'conv=notrunc')
z = disco('rovinata'); f = open(z, 'r+b'); f.seek(1 << 20); f.write(os.urandom(1 << 20)); f.close(); prima = {p: hashlib.md5(open(p, 'rb').read()).digest() for p in (a, b, c, x, z)}
log = W + '/log'; q = subprocess.Popen(['qemu-system-aarch64', '-M', 'virt', '-cpu', 'cortex-a53', '-m', '512', '-display', 'none', '-nic', 'none', '-serial', 'file:' + log, '-monitor', f'unix:{W}/m,server,nowait', '-device', 'qemu-xhci,id=u', '-kernel', K, '-initrd', W + '/i.gz', '-append', 'console=ttyAMA0 loglevel=7 panic=1'])
def righe(): return [l.split('] ', 1)[-1] for l in open(log, errors='replace').read().splitlines()] if os.path.exists(log) else []
def aspetta(r, da=0, n=15):
    t = time.time()
    while time.time() - t < n:
        for i, l in enumerate(righe()):
            if i >= da and re.search(r, l): return i, l
        time.sleep(.1)
    return len(righe()), ''
try:
    _, l = aspetta('PRESA1'); dice('un computer attaccato: la presa non cambia', 'occupata otg' in l, l); _, l = aspetta('PRESA2'); dice('computer staccato: presa per chiavette', 'assente host []' in l, l)
    i, l = aspetta('VEDO assente'); m = socket.socket(socket.AF_UNIX); m.connect(W + '/m')
    def dica(s): m.sendall((s + '\n').encode()); time.sleep(.2)
    for k, (n, p, cosa) in enumerate((('FAT32', a, 'pronta'), ('FAT32 senza tabella', b, 'pronta'), ('ext4', c, 'pronta'), ('exFAT vuota', x, 'pronta'), ('rovinata', z, 'illeggibile'), ('di nuovo FAT32', a, 'pronta'))):
        dica(f'drive_add 0 if=none,id=d{k},format=raw,file={p}'); dica(f'device_add usb-storage,id=s{k},drive=d{k},bus=u.0'); i, l = aspetta('VEDO ' + cosa + (r' Perch' if cosa == 'pronta' and n != 'exFAT vuota' else ''), i + 1)
        bene = cosa in l and 'scrive=no' in l and (n in ('exFAT vuota', 'rovinata') or giusto in l and 'Perch?? no.mp4' in l); dica(f'device_del s{k}'); i, y = aspetta('VEDO assente', i + 1); dice(n, bene and ' 0 ' in y, l[:110])
    dica('quit')
finally: q.kill(); q.wait()
s = '\n'.join(righe()); dice('nessun errore del kernel', not re.search('Oops|BUG:|Call trace', s)); dice('le chiavette non sono state modificate', all(hashlib.md5(open(p, 'rb').read()).digest() == v for p, v in prima.items()))
if male: print(s[-3000:])
shutil.rmtree(W); sys.exit(male > 0)
