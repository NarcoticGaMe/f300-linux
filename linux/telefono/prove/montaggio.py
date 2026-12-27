"""montaggio.py [KERNEL BUSYBOX_ARM64]: monta tutto in un sistema finto, lo impacchetta come aggiornamento Wi-Fi e, se c'e' il kernel, prova ponte e avvia-film
in una macchina emulata con lo stesso `servizi` modificato. Servono gcc aarch64, openssl e, per la seconda parte, qemu."""
import os, re, shutil, subprocess, sys, tempfile, time
Q = os.path.dirname(os.path.abspath(__file__)) + '/..'; W = tempfile.mkdtemp(); male = 0; F = W + '/linux'; V = F + '/prova1/installa2'; L = V + '/costruzione/lav'
def dice(n, ok, x=''):
    global male; male += not ok; print(('OK   ' if ok else 'MALE ') + n + (f': {x}' if x else ''), flush=True)
def sh(c): return subprocess.run(c, shell=True, capture_output=True, text=True, env={**os.environ, 'HOME': W, 'GCC_MUSL': 'aarch64-linux-gnu-gcc', 'F300_CHIAVE': W + '/k.pem', 'NOME': 'prova'})
shutil.copytree(Q + '/..', F, ignore=shutil.ignore_patterns('costruzione', 'aggiornamento', 'chiave.h')); r = L + '/r-n'
for k in ('r-n', 'r-s'): os.makedirs(f'{L}/{k}/bin'); shutil.copy(V + '/sorgenti/init-installato', f'{L}/{k}/init'); os.chmod(f'{L}/{k}/init', 0o755); shutil.copy(V + '/sorgenti/servizi', f'{L}/{k}/bin/')
open(L + '/r-s/soccorso', 'w').close(); M = F + '/telefono/monta.sh'
x = sh(f'{M} {L}/r-s'); dice('il soccorso non si tocca', x.returncode == 1 and os.listdir(L + '/r-s/bin') == ['servizi'])
v = open(r + '/bin/servizi').read(); open(r + '/bin/servizi', 'w').write(v.replace('SSH avviato', 'SSH partito')); x = sh(f'{M} {r}'); dice('servizi diverso: si ferma senza cambiare', x.returncode == 1 and os.listdir(r + '/bin') == ['servizi']); open(r + '/bin/servizi', 'w').write(v)
x = sh(f'{M} {r}'); dice('montaggio', x.returncode == 0, (x.stdout + x.stderr).strip().replace(W, '')); x = sh(f'{M} {r}'); dice('due volte: rifiutato', x.returncode == 1)
s = open(r + '/bin/servizi').read(); dice('firewall invariato', [l for l in s.splitlines() if 'iptables' in l] == [l for l in v.splitlines() if 'iptables' in l])
x = sh(f'bash {F}/prova1/ota/costruisci.sh --solo-pacco'); p = F + '/prova1/ota/costruzione/'; dice('pacco firmato per il Wi-Fi', x.returncode == 0 and os.path.exists(p + 'prova.f300'), x.stderr[-300:] if x.returncode else f'{os.path.getsize(p + "prova.f300")} byte')
t = open(p + 'r-n/bin/servizi').read(); dice('conferma automatica e ponte insieme', 'salute &' in t and 'ponte --' in t and sh(f'sh -n {p}r-n/bin/servizi').returncode == 0)
if len(sys.argv) > 2 and shutil.which('qemu-system-aarch64'):
    i = W + '/i'; [os.makedirs(f'{i}/{d}') for d in ('bin', 'proc', 'sys', 'dev', 'run', 'dati', 'opt')]; shutil.copy(sys.argv[2], i + '/bin/busybox')
    for f in ('ponte', 'chiavetta', 'avvia-film', 'servizi'): shutil.copy(p + 'r-n/bin/' + f, i + '/bin/'); os.chmod(i + '/bin/' + f, 0o755)
    os.symlink('busybox', i + '/bin/sh')
    open(i + '/opt/lettore', 'w').write('#!/bin/sh\necho "LETTORE $1" > /dev/kmsg; sleep 1; exit 0\n'); os.chmod(i + '/opt/lettore', 0o755)
    # programmi che qui non servono: finti e vuoti
    for f in ('iptables-legacy', 'ip6tables-legacy', 'dropbear', 'dropbearkey', 'salute', 'sveglia-wifi'): open(f'{i}/bin/{f}', 'w').write('#!/bin/sh\nexit 0\n'); os.chmod(f'{i}/bin/{f}', 0o755)
    open(i + '/init', 'w').write('''#!/bin/sh
/bin/busybox --install -s /bin; export PATH=/bin
mount -t proc p /proc; mount -t sysfs s /sys; mount -t devtmpfs d /dev; mount -t tmpfs r /run; ip link set lo up
echo "spenta 40 0" > /run/guardia; echo prova > /posto; servizi > /run/s.log 2>&1 &
i=0; while [ ! -S /run/film.sock ] && [ $i -lt 60 ]; do sleep .5; i=$((i+1)); done
cat /run/s.log /run/ponte.log; echo "SOCKET $(ls /run/*.sock | tr '\\n' ' ') TCP $(grep -c ' 0A ' /proc/net/tcp)" > /dev/kmsg
avvia-film telefono:; echo "SPENTA esce $?" > /dev/kmsg; echo "accesa 40 99" > /run/guardia; avvia-film "/run/chiavetta/un film.mp4"; echo "ACCESA esce $?" > /dev/kmsg
sleep 3; echo "CHIAVETTA stato $(cat /run/chiavetta.stato)" > /dev/kmsg; killall ponte; sleep 4; echo "RIPARTITO $(pidof ponte | wc -w)" > /dev/kmsg; poweroff -f
'''); os.chmod(i + '/init', 0o755); subprocess.run('find . | cpio -o -H newc -R 0:0 --quiet | gzip -1 > ../i.gz', shell=True, cwd=i, check=True)
    try: o = subprocess.run(['qemu-system-aarch64', '-M', 'virt', '-cpu', 'cortex-a53', '-m', '512', '-display', 'none', '-nic', 'none', '-monitor', 'none', '-serial', 'stdio', '-kernel', sys.argv[1], '-initrd', W + '/i.gz', '-append', 'console=ttyAMA0 loglevel=7 panic=1'], stdin=subprocess.DEVNULL, capture_output=True, text=True, errors='replace', timeout=70).stdout
    except subprocess.TimeoutExpired as e: o = (e.stdout or b'').decode(errors='replace')
    for n, q in (('ponte parte da servizi, nessuna porta di rete', r'SOCKET /run/film.sock /run/video.sock  TCP 0'), ('lampada spenta: esce con 10', 'SPENTA esce 10'), ('lampada accesa: parte il lettore', r'LETTORE /run/chiavetta/un film.mp4[^]*?ACCESA esce 0'.replace('[^]', r'[\s\S]')), ('chiavetta in attesa', 'CHIAVETTA stato assente'), ('ponte ucciso: riparte da solo', 'RIPARTITO 1')): dice(n, re.search(q, o) is not None)
    if male: print(o[-2500:])
shutil.rmtree(W); sys.exit(male > 0)
