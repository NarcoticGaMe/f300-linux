"""genera.py CARTELLA QUANTE SEME: foto finte della griglia sul muro (stanza buia o accesa, muro colorato, quadri, sfocatura, grana, JPEG), con la verita' in JSON.
Serve CARTELLA/griglia.pgm, che scrive prove/moduli."""
import json, subprocess, sys, zlib
import numpy as np
D, N, S = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
g = np.frombuffer(open(D + '/griglia.pgm', 'rb').read()[-1024 * 600:], np.uint8).reshape(600, 1024).astype(np.float32)
R = np.random.default_rng(S)
def rot(p, y, r):
    c, s = np.cos, np.sin
    return np.array([[c(r), -s(r), 0], [s(r), c(r), 0], [0, 0, 1]]) @ np.array([[c(y), 0, s(y)], [0, 1, 0], [-s(y), 0, c(y)]]) @ np.array([[1, 0, 0], [0, c(p), -s(p)], [0, s(p), c(p)]])
def sfoca(a, s):
    if s <= 0: return a
    n = int(3 * s + 1); k = np.exp(-np.arange(-n, n + 1) ** 2 / 2 / s / s).astype(np.float32); k /= k.sum()
    for ax in (0, 1): a = np.apply_along_axis(lambda v: np.convolve(np.pad(v, n, 'edge'), k, 'valid'), ax, a) if a.shape[0] < 700 else sum(k[i] * np.roll(a, i - n, ax) for i in range(2 * n + 1))
    return a
def prendi(a, x, y):
    x = np.clip(x, 0, a.shape[1] - 1.001); y = np.clip(y, 0, a.shape[0] - 1.001); i = x.astype(np.int32); j = y.astype(np.int32); u = (x - i).astype(np.float32); v = (y - j).astype(np.float32)
    return (a[j, i] * (1 - u) + a[j, i + 1] * u) * (1 - v) + (a[j + 1, i] * (1 - u) + a[j + 1, i + 1] * u) * v
tutte = []
for z in range(N):
    o = dict(fp=1024 * R.uniform(1.1, 1.4), cx=512 + R.normal(0, 12), cy=300 + R.normal(0, 40), fc=R.uniform(.67, .77)); n = np.tan(np.radians(R.uniform(-20, 20, 2)))
    amb = R.uniform(.01, .35); tinta = R.uniform(.55, 1, 3); fuoco = R.uniform(.3, 2.2); alza = R.uniform(-.25, .1); G = sfoca((g - 16) / 219, fuoco) + .012; foto = []
    m = np.array([*n, 1]); d = 1 / np.linalg.norm(m); m = m * d; ax = np.cross([0, 1, 0], m); ax /= np.linalg.norm(ax); ay = np.cross(m, ax); quadri = [(R.uniform(-1.3, 1.3), R.choice([-1, 1]) * R.uniform(.45, .8), R.uniform(.05, .3), R.uniform(.05, .25), R.uniform(.05, .8)) for _ in range(6)]
    for k, (yaw, pit) in enumerate([(-22, 3), (22, -3), (2, 14)]):
        w, h = (1500, 2000) if R.random() < .15 else (2000, 1500); L = 2000
        r = rot(*np.radians([pit + R.normal(0, 3), yaw + R.normal(0, 3), R.normal(0, 3)])); l = 1 / (n @ [(512 - o['cx']) / o['fp'], (300 - o['cy']) / o['fp']] + 1); c = np.array([(512 - o['cx']) / o['fp'] * l, (300 - o['cy']) / o['fp'] * l, l]); q = R.uniform(1.05, 1.4) * (1.45 if w < h else 1); t = -r @ c + [R.uniform(-.04, .04), R.uniform(-.04, .04), q]
        X, Y = np.meshgrid((np.arange(w, dtype=np.float32) - w / 2) / (o['fc'] * L), (np.arange(h, dtype=np.float32) - h / 2) / (o['fc'] * L)); C = -r.T @ t; V = np.stack([X, Y, np.ones_like(X)], -1) @ r.astype(np.float32); s = (d - C @ m) / (V @ m.astype(np.float32)); P = C + V * s[..., None]
        a, b = P @ ax, P @ ay; u = P[..., 0] / P[..., 2] * o['fp'] + o['cx']; v = P[..., 1] / P[..., 2] * o['fp'] + o['cy']; dentro = (u > -.5) & (v > -.5) & (u < 1023.5) & (v < 599.5)
        E = prendi(G, u, v) * dentro * (1 - .35 * (((u - 512) / 512) ** 2 + ((v - 300) / 300) ** 2) / 2)
        muro = 1 + .04 * np.sin(a * 37) * np.sin(b * 29)
        for (x0, y0, qa, qb, qc) in quadri: muro = np.where((abs(a - x0) < qa) & (abs(b - y0 - alza) < qb) & ~dentro, qc, muro)
        luce = (E + amb) * muro; espo = R.uniform(.8, 1.35) / np.percentile(luce, 97); im = np.stack([sfoca(luce * tinta[i], R.uniform(.4, 1.1)) for i in range(3)], -1) * espo; im = np.clip(im, 0, 1) ** (1 / 2.2) * 255; im += np.repeat(R.normal(0, R.uniform(1, 5), im.shape[:2])[..., None], 3, 2); im = np.clip(im, 0, 255).astype(np.uint8)
        nome = f'f{S}_{z}_{k}.jpg'; subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{w}x{h}', '-i', '-', '-q:v', '4', f'{D}/{nome}'], input=im.tobytes(), check=True)
        vero = []
        for i in range(12):
            for j in range(7):
                x, y = (50 + 84 * i - o['cx']) / o['fp'], (48 + 84 * j - o['cy']) / o['fp']; l = 1 / (n @ [x, y] + 1); p = r @ [x * l, y * l, l] + t; vero.append([i, j, p[0] / p[2] * o['fc'] * L + w / 2, p[1] / p[2] * o['fc'] * L + h / 2])
        foto.append(dict(nome=nome, w=w, h=h, vero=vero))
    tutte.append(dict(ottiche=o, n=list(n), ambiente=float(amb), foto=foto))
json.dump(tutte, open(f'{D}/scene{S}.json', 'w'))
