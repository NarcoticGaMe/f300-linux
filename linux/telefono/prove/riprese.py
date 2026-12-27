"""riprese.py CARTELLA SEME [piedi]: un video finto girato a mano davanti alla griglia, con la verita' in ripresa<SEME>.json. Con piedi il telefono e' tenuto in verticale.
Ci sono tremolio, passi, mosso, lettura del sensore riga per riga, centro che si sposta per la stabilizzazione, grana, H.264. Serve CARTELLA/griglia.pgm, che scrive prove/moduli."""
import json, subprocess, sys
import numpy as np
D, S = sys.argv[1], int(sys.argv[2]); W, H = (720, 1280) if 'piedi' in sys.argv else (1280, 720); FPS = 15; R = np.random.default_rng(S); r1 = np.pi / 180; L = max(W, H)
g = np.frombuffer(open(D + '/griglia.pgm', 'rb').read()[-1024 * 600:], np.uint8).reshape(600, 1024).astype(np.float32); g = (g - 16) / 219
for ax in (0, 1): g = (np.roll(g, 1, ax) + 2 * g + np.roll(g, -1, ax)) / 4 # proiettore un po' fuori fuoco
fp, cx, cy, fc = 1024 * R.uniform(1.1, 1.4), 512 + R.normal(0, 12), 300 + R.normal(0, 40), R.uniform(.72, .92); n = np.tan(R.uniform(-18, 18, 2) * r1); m = np.array([*n, 1]); d = 1 / np.linalg.norm(m); m = m * d
ax = np.cross([0, 1, 0], m); ax /= np.linalg.norm(ax); ay = np.cross(m, ax); q = np.array([(512 - cx) / fp, (300 - cy) / fp, 1]); c = q / (n @ q[:2] + 1)
def onda(a, f):
    w, p = 2 * np.pi * f * np.array([1, 1.7, 2.9]) * R.uniform(.8, 1.2, 3), R.uniform(0, 7, 3); return lambda t: a * sum(np.sin(w[k] * t + p[k]) / (1, 1.7, 2.9)[k] for k in range(3))
tappe = np.array([[-26, 0], [-13, 2], [0, 0], [13, -2], [26, 0], [12, 10], [0, 20], [4, 6], [2, -14]], float) + R.normal(0, 2, (9, 2)); PASSO, MOSSA = 1.25, .55
tr = [onda(.25, .8), onda(.25, .7), onda(.3, .5), onda(.004, .5), onda(.004, .6), onda(.01, .4), onda(.01, .5)]; dist = R.uniform(1.15, 1.4) * (1.75 if W < H else 1); storto = R.normal(0, 2)
def posa(t): # tanti istanti insieme: uno per riga
    k = np.clip(t / PASSO, 0, len(tappe) - 1.001); i = k.astype(int); f = np.clip((k - i) / MOSSA, 0, 1); f = (f * f * (3 - 2 * f))[:, None]; a = tappe[i] * (1 - f) + tappe[i + 1] * f; o = [x(t) for x in tr]
    y, p, r = (a[:, 0] + o[1]) * r1, (a[:, 1] + o[0]) * r1, (storto + o[2]) * r1; z, u = np.zeros_like(y), np.ones_like(y); M = lambda *v: np.stack(v, -1).reshape(-1, 3, 3)
    return M(np.cos(r), -np.sin(r), z, np.sin(r), np.cos(r), z, z, z, u) @ M(np.cos(y), z, np.sin(y), z, u, z, -np.sin(y), z, np.cos(y)) @ M(u, z, z, z, np.cos(p), -np.sin(p), z, np.sin(p), np.cos(p)), np.stack([o[3], o[4], z + dist], -1), o[5] * L, o[6] * L
def prendi(x, y):
    i = np.clip(x, 0, 1022.9).astype(np.int32); j = np.clip(y, 0, 598.9).astype(np.int32); u = np.clip(x - i, 0, 1); v = np.clip(y - j, 0, 1); return (g[j, i] * (1 - u) + g[j, i + 1] * u) * (1 - v) + (g[j + 1, i] * (1 - u) + g[j + 1, i + 1] * u) * v
quadri = [(R.uniform(-1.3, 1.3), R.choice([-1, 1]) * R.uniform(.5, .8), R.uniform(.05, .3), R.uniform(.05, .2), R.uniform(.05, .8)) for _ in range(5)]; amb = R.uniform(.03, .3); tinta = R.uniform(.7, 1, 3).astype(np.float32); X = (np.arange(W) - W / 2)[None]; Y = np.arange(H) - H / 2
def scatto(t):
    r, tt, sx, sy = posa(t + Y / H * .02); v = np.stack(np.broadcast_arrays((X - sx[:, None]) / (fc * L), ((Y - sy) / (fc * L))[:, None], 1.), -1); V = v @ r; C = c - np.einsum('kji,kj->ki', r, tt)
    P = C[:, None] + V * ((d - C @ m)[:, None] / (V @ m))[..., None]; u = P[..., 0] / P[..., 2] * fp + cx; w = P[..., 1] / P[..., 2] * fp + cy; dentro = (u > -.5) & (w > -.5) & (u < 1023.5) & (w < 599.5); a, b = P @ ax, P @ ay
    muro = np.ones((H, W), np.float32)
    for x0, y0, qa, qb, qc in quadri: muro[(abs(a - x0) < qa) & (abs(b - y0) < qb) & ~dentro] = qc
    return ((prendi(u, w) + .012) * dentro + amb) * muro
durata = PASSO * (len(tappe) - 1); f = subprocess.Popen(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{W}x{H}', '-r', str(FPS), '-i', '-', '-c:v', 'libx264', '-preset', 'veryfast', '-crf', '24', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', f'{D}/ripresa{S}.mp4'], stdin=subprocess.PIPE)
for k in range(int(durata * FPS)):
    t = k / FPS; i = (scatto(t) + scatto(t + .008)) / 2; i = np.clip(i[..., None] * tinta / (1.05 + amb) * .95, 0, 1) ** (1 / 2.2) * 255 + R.normal(0, 3, (H, W, 1)); f.stdin.write(np.clip(i, 0, 255).astype(np.uint8).tobytes())
f.stdin.close(); assert f.wait() == 0; json.dump(dict(ottiche=dict(fp=fp, cx=cx, cy=cy, fc=fc), n=list(n), video=f'ripresa{S}.mp4', durata=durata), open(f'{D}/ripresa{S}.json', 'w'))
