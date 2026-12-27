"""gira.py CARTELLA: controlla gira.h contro numpy e contro il raddrizzamento automatico di ffmpeg, su PC e (con qemu) sul codice NEON del proiettore."""
import os, shutil, subprocess, sys, numpy as np
Q = os.path.dirname(os.path.abspath(__file__)); T = sys.argv[1]; os.makedirs(T, exist_ok=True); male = 0
def sh(*a): return subprocess.run(a, check=True, capture_output=True)
sh('gcc', '-O1', '-g', '-Wall', '-Wextra', '-fsanitize=address,undefined', '-o', T + '/gira', Q + '/gira.c'); prog = {'PC': [T + '/gira']}
if shutil.which('aarch64-linux-gnu-gcc') and shutil.which('qemu-aarch64'): sh('aarch64-linux-gnu-gcc', '-O3', '-mcpu=cortex-a35', '-static', '-Wall', '-o', T + '/gira.arm', Q + '/gira.c'); prog['ARM'] = ['qemu-aarch64', T + '/gira.arm']
def atteso(a, W, H, g, n):
    y = a[:W * H].reshape(H, W); c = a[W * H:].reshape(H // 2, W // 2, 2); k = {0: 0, 90: 3, 180: 2, 270: 1}[g]
    w, h = (H // n & ~1, W // n & ~1) if g in (90, 270) else (W // n & ~1, H // n & ~1); o = []
    for p, z in ((y, 1), (c, 2)):
        hh, ww = ((w, h) if g in (90, 270) else (h, w)); hh //= z; ww //= z; p = p[:hh * n, :ww * n].astype(np.uint16)
        if n == 2: p = (p[::2, ::2] + p[1::2, ::2] + p[::2, 1::2] + p[1::2, 1::2] + 2) >> 2
        o.append(np.rot90(p, k).astype(np.uint8).tobytes())
    return b''.join(o)
r = np.random.default_rng(1); prove = 0
for W, H, passo in ((1920, 1080, 1920), (1920, 1088, 1984), (1280, 720, 1280), (854, 480, 864), (640, 360, 640), (176, 144, 176), (50, 34, 64)):
    a = r.integers(0, 256, W * H * 3 // 2, np.uint8); a.tofile(T + '/a.nv12')
    for g in (0, 90, 180, 270):
        for n in (1, 2):
            v = atteso(a, W, H, g, n)
            for nome, p in prog.items():
                e = sh(*p, T + '/a.nv12', str(W), str(H), str(g), str(n), str(passo)); prove += 1
                if e.stdout != v: male += 1; print('MALE', nome, W, H, g, n, e.stderr.decode().strip())
# angolo: il file girato, raddrizzato da noi, deve essere uguale a quello che raddrizza ffmpeg da solo
if subprocess.run(['pkg-config', '--exists', 'libavformat']).returncode == 0:
    open(T + '/angolo.c', 'w').write('#include <libavformat/avformat.h>\n#include <stdio.h>\n#include "gira.h"\nint main(int c,char**v){AVFormatContext*f=0;if(avformat_open_input(&f,v[1],0,0))return 1;printf("%d\\n",gira_angolo(f->streams[0]));return c-c;}\n')
    sh('gcc', '-w', '-I' + Q + '/../proiettore', '-o', T + '/angolo', T + '/angolo.c', *sh('pkg-config', '--libs', 'libavformat', 'libavcodec', 'libavutil').stdout.decode().split(), '-lm')
    sh('ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'testsrc2=s=640x360:d=0.2', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', T + '/d.mp4'); visti = set()
    for g in (0, 90, 180, 270):
        sh('ffmpeg', '-v', 'error', '-y', '-display_rotation', str(g), '-i', T + '/d.mp4', '-c', 'copy', T + '/g.mp4'); q = sh(T + '/angolo', T + '/g.mp4').stdout.decode().strip(); visti.add(q)
        sh('ffmpeg', '-v', 'error', '-y', '-noautorotate', '-i', T + '/g.mp4', '-frames:v', '1', '-pix_fmt', 'nv12', '-f', 'rawvideo', T + '/s.nv12')
        v = sh('ffmpeg', '-v', 'error', '-i', T + '/g.mp4', '-frames:v', '1', '-pix_fmt', 'nv12', '-f', 'rawvideo', '-').stdout; m = sh(T + '/gira', T + '/s.nv12', '640', '360', q, '1').stdout; prove += 1
        if m != v: male += 1; print('MALE angolo', g, q)
    if len(visti) != 4: male += 1; print('MALE angoli', visti)
print(('OK' if not male else 'MALE') + f' video girati: {prove} prove ({", ".join(prog)})'); sys.exit(male > 0)
