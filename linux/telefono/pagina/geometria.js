/* geometria.js: dalle foto della griglia ai quattro angoli del trapezio. Gira nel telefono, senza librerie; le prove lo usano con node.
 * L'idea: il proiettore e' una macchina fotografica al contrario. Due viste dello stesso muro (proiettore e telefono) bastano per sapere
 * come e' inclinato il muro, senza fogli o righelli. Le ottiche si affinano da sole con piu' foto e si salvano. */
(function (G) {
'use strict';
const PW = 1024, PH = 600;
/* griglia: punti neri su bianco; tre punti grandi a L dicono dove siamo e da che parte e' l'alto. Deve coincidere con proiettore/schermate.h */
const GR = { col: 12, rig: 7, passo: 84, x0: 50, y0: 48, r: 13, R: 24, grandi: [[5, 3], [7, 3], [5, 2]] };
const punto = (i, j) => [GR.x0 + GR.passo * i, GR.y0 + GR.passo * j];

/* ---------- algebra ---------- */
function risolvi(A, b) { /* Gauss con perno; A e b vengono copiati */
  const n = b.length, M = A.map((r, i) => Float64Array.from([...r, b[i]]));
  for (let c = 0; c < n; c++) {
    let p = c; for (let r = c + 1; r < n; r++) if (Math.abs(M[r][c]) > Math.abs(M[p][c])) p = r;
    if (Math.abs(M[p][c]) < 1e-300) return null;
    [M[p], M[c]] = [M[c], M[p]];
    for (let r = 0; r < n; r++) if (r !== c) { const f = M[r][c] / M[c][c]; if (f) for (let k = c; k <= n; k++) M[r][k] -= f * M[c][k]; }
  }
  return M.map((r, i) => r[n] / r[i]);
}
const mul = (A, B) => A.map(r => B[0].map((_, j) => r.reduce((s, x, k) => s + x * B[k][j], 0)));
const applica = (H, [x, y]) => { const z = H[2][0] * x + H[2][1] * y + H[2][2]; return [(H[0][0] * x + H[0][1] * y + H[0][2]) / z, (H[1][0] * x + H[1][1] * y + H[1][2]) / z]; };
function inversa(M) {
  const [[a, b, c], [d, e, f], [g, h, i]] = M, A = e * i - f * h, B = f * g - d * i, C = d * h - e * g, D = a * A + b * B + c * C;
  return [[A, c * h - b * i, b * f - c * e], [B, a * i - c * g, c * d - a * f], [C, b * g - a * h, a * e - b * d]].map(r => r.map(x => x / D));
}
function omografia(da, a) { /* minimi quadrati, coordinate normalizzate */
  const norma = P => { let x = 0, y = 0, s = 0; for (const p of P) { x += p[0]; y += p[1]; } x /= P.length; y /= P.length; for (const p of P) s += Math.hypot(p[0] - x, p[1] - y); s = Math.SQRT2 * P.length / s; return [[s, 0, -s * x], [0, s, -s * y], [0, 0, 1]]; };
  const A = norma(da), B = norma(a), N = Array.from({ length: 8 }, () => new Float64Array(8)), t = new Float64Array(8);
  for (let k = 0; k < da.length; k++) {
    const [x, y] = applica(A, da[k]), [u, v] = applica(B, a[k]);
    for (const [r, z] of [[[x, y, 1, 0, 0, 0, -u * x, -u * y], u], [[0, 0, 0, x, y, 1, -v * x, -v * y], v]])
      for (let i = 0; i < 8; i++) { t[i] += r[i] * z; for (let j = 0; j < 8; j++) N[i][j] += r[i] * r[j]; }
  }
  const h = risolvi(N, t); if (!h) return null;
  const H = mul(inversa(B), mul([[h[0], h[1], h[2]], [h[3], h[4], h[5]], [h[6], h[7], 1]], A)), z = H[2][2];
  return H.map(r => r.map(x => x / z));
}
const pv = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const lun = a => Math.hypot(...a), uno = a => { const l = lun(a); return a.map(x => x / l); };
function rot(w) { /* vettore di rotazione -> matrice */
  const t = lun(w); if (t < 1e-12) return [[1, -w[2], w[1]], [w[2], 1, -w[0]], [-w[1], w[0], 1]];
  const [x, y, z] = w.map(q => q / t), c = Math.cos(t), s = Math.sin(t), k = 1 - c;
  return [[c + x * x * k, x * y * k - z * s, x * z * k + y * s], [y * x * k + z * s, c + y * y * k, y * z * k - x * s], [z * x * k - y * s, z * y * k + x * s, c + z * z * k]];
}
function rotv(R) { /* matrice -> vettore (angoli lontani da 180 gradi) */
  const c = Math.max(-1, Math.min(1, (R[0][0] + R[1][1] + R[2][2] - 1) / 2)), t = Math.acos(c), v = [R[2][1] - R[1][2], R[0][2] - R[2][0], R[1][0] - R[0][1]];
  const k = t < 1e-6 ? .5 : t / (2 * Math.sin(t)); return v.map(x => x * k);
}

/* ---------- riconoscimento della griglia ---------- */
/* grigi: Uint8Array o Float32Array w*h. Ritorna {punti:[[i,j,x,y]...], errore, H} oppure {motivo} */
function trovaGriglia(g, w, h) {
  const S = new Float64Array((w + 1) * (h + 1));
  for (let y = 0; y < h; y++) { let s = 0; for (let x = 0; x < w; x++) { s += g[y * w + x]; S[(y + 1) * (w + 1) + x + 1] = S[y * (w + 1) + x + 1] + s; } }
  const media = (x0, y0, x1, y1) => { x0 = Math.max(0, x0); y0 = Math.max(0, y0); x1 = Math.min(w, x1); y1 = Math.min(h, y1); return (S[y1 * (w + 1) + x1] - S[y0 * (w + 1) + x1] - S[y1 * (w + 1) + x0] + S[y0 * (w + 1) + x0]) / ((x1 - x0) * (y1 - y0)); };
  let meglio = { motivo: 'griglia non trovata' };
  for (const fin of [24, 12, 48]) { /* finestra della soglia locale: secondo quanto e' grande la griglia nella foto */
    const r = tenta(g, w, h, media, Math.max(8, Math.round(w / fin))); if (r.punti && (!meglio.punti || r.punti.length > meglio.punti.length)) meglio = r; if (r.punti && r.punti.length >= 80) break; if (!meglio.punti && r.motivo) meglio = r;
  }
  return meglio;
}
function tenta(g, w, h, media, m) {
  const scuro = new Uint8Array(w * h);
  for (let y = 1; y < h - 1; y++) for (let x = 1; x < w - 1; x++) { const t = media(x - m, y - m, x + m + 1, y + m + 1); if (g[y * w + x] < t * .72 && t > 12) scuro[y * w + x] = 1; }
  const pila = new Int32Array(w * h), B = [], amax = w * h / 300;
  for (let s = 0; s < w * h; s++) if (scuro[s] === 1) {
    let n = 1, a = 0, x0 = w, x1 = 0, y0 = h, y1 = 0; pila[0] = s; scuro[s] = 2;
    while (n) { const p = pila[--n], x = p % w, y = (p - x) / w; a++; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; for (const q of [p - 1, p + 1, p - w, p + w]) if (scuro[q] === 1) { scuro[q] = 2; pila[n++] = q; } }
    const bw = x1 - x0 + 1, bh = y1 - y0 + 1; if (a < 9 || a > amax || bw > 4 * bh || bh > 4 * bw || a < .5 * bw * bh || x0 < 3 || y0 < 3 || x1 > w - 4 || y1 > h - 4) continue;
    /* centro pesato sul buio: precisione sotto il punto */
    const e = 2; let b = 0, k = 0; for (let x = x0 - e; x <= x1 + e; x++) { b += g[(y0 - e) * w + x] + g[(y1 + e) * w + x]; k += 2; } for (let y = y0 - e; y <= y1 + e; y++) { b += g[y * w + x0 - e] + g[y * w + x1 + e]; k += 2; } b = b / k * .93;
    let q = 0, sx = 0, sy = 0; for (let y = y0 - e; y <= y1 + e; y++) for (let x = x0 - e; x <= x1 + e; x++) { const z = b - g[y * w + x]; if (z > 0) { q += z; sx += z * x; sy += z * y; } }
    if (q > 0) B.push({ x: sx / q, y: sy / q, a });
  }
  if (B.length < 30) return { motivo: 'griglia non trovata' };
  if (B.length > 6000) return { motivo: 'troppi disturbi nella foto' };
  /* reticolo: da un punto si cammina verso i vicini, prevedendo dove dev'essere il prossimo */
  const cella = Math.max(16, w / 40), mappa = new Map(), ch = (a, b) => a * 4096 + b;
  B.forEach((p, i) => { const k = ch(Math.floor(p.x / cella), Math.floor(p.y / cella)); (mappa.get(k) || mappa.set(k, []).get(k)).push(i); });
  const vicino = (x, y, r) => { let d = r, m = -1; for (let a = Math.floor((x - r) / cella); a <= Math.floor((x + r) / cella); a++) for (let b = Math.floor((y - r) / cella); b <= Math.floor((y + r) / cella); b++) for (const i of mappa.get(ch(a, b)) || []) { const e = Math.hypot(B[i].x - x, B[i].y - y); if (e < d) { d = e; m = i; } } return m; };
  const area = B.map(p => p.a).sort((a, b) => a - b)[B.length >> 1];
  const semi = B.map((p, i) => i).filter(i => B[i].a > area / 3 && B[i].a < area * 6), prove = []; for (let k = 0; k < 24; k++) prove.push(semi[Math.floor((k * .618034 % 1) * semi.length)]);
  let R = null;
  for (const s of prove) {
    const p = B[s], V = semi.filter(i => i !== s).map(i => [B[i].x - p.x, B[i].y - p.y]).sort((a, b) => Math.hypot(...a) - Math.hypot(...b)).slice(0, 8);
    const u = V.find(v => v[0] > Math.abs(v[1])), v = V.find(v => v[1] >= Math.abs(v[0])); if (!u || !v) continue;
    const T = new Map([['0,0', { i: 0, j: 0, b: s, u, v }]]), presi = new Set([s]), coda = [T.get('0,0')];
    while (coda.length && T.size < 200) {
      const n = coda.shift(), q = B[n.b];
      for (const [di, dj] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
        const k = (n.i + di) + ',' + (n.j + dj); if (T.has(k)) continue;
        const e = di ? n.u : n.v, z = di + dj, m = vicino(q.x + z * e[0], q.y + z * e[1], .28 * Math.hypot(...e)); if (m < 0 || presi.has(m)) continue;
        const f = [(B[m].x - q.x) * z, (B[m].y - q.y) * z], o = { i: n.i + di, j: n.j + dj, b: m, u: di ? f : n.u, v: di ? n.v : f }; T.set(k, o); presi.add(m); coda.push(o);
      }
    }
    if (!R || T.size > R.size) R = T; if (R.size >= GR.col * GR.rig) break;
  }
  if (!R || R.size < 30) return { motivo: 'griglia non trovata' };
  /* i tre punti grandi danno posizione e verso */
  const grandi = []; for (const n of R.values()) { const v = []; for (let a = -1; a < 2; a++) for (let b = -1; b < 2; b++) if (a || b) { const o = R.get((n.i + a) + ',' + (n.j + b)); if (o) v.push(B[o.b].a); } v.sort((a, b) => a - b); if (v.length >= 3 && B[n.b].a > 1.9 * v[Math.floor((v.length - 1) * .4)]) grandi.push(n); }
  if (grandi.length < 3) return { motivo: 'griglia tagliata: inquadra tutta l\'immagine' };
  const giri = [(i, j) => [i, j], (i, j) => [-j, i], (i, j) => [-i, -j], (i, j) => [j, -i]]; let M = null;
  for (const f of giri) for (const n of grandi) {
    const z = f(n.i, n.j), o = [GR.grandi[0][0] - z[0], GR.grandi[0][1] - z[1]], pos = q => { const a = f(q.i, q.j); return [a[0] + o[0], a[1] + o[1]]; };
    const s = new Set(grandi.map(q => pos(q).join())); if (!GR.grandi.every(q => s.has(q.join()))) continue;
    const P = [...R.values()].map(q => [...pos(q), B[q.b].x, B[q.b].y]).filter(q => q[0] >= 0 && q[0] < GR.col && q[1] >= 0 && q[1] < GR.rig); if (!M || P.length > M.length) M = P;
  }
  if (!M || M.length < 30) return { motivo: 'griglia tagliata: inquadra tutta l\'immagine' };
  let H, e = 0; for (let k = 0; k < 4; k++) { /* via i punti che non tornano */
    H = omografia(M.map(q => punto(q[0], q[1])), M.map(q => [q[2], q[3]])); if (!H) return { motivo: 'griglia non trovata' };
    const D = M.map(q => { const z = applica(H, punto(q[0], q[1])); return Math.hypot(z[0] - q[2], z[1] - q[3]); }); e = Math.sqrt(D.reduce((s, d) => s + d * d, 0) / D.length); const t = Math.max(1.5, 2.5 * D.slice().sort((a, b) => a - b)[D.length >> 1]), N = M.filter((q, i) => D[i] < t); if (N.length === M.length) break; M = N; if (M.length < 30) return { motivo: 'griglia non trovata' };
  }
  if (e > w / 700) return { motivo: 'muro non piano o foto mossa' };
  const col = new Set(M.map(q => q[0])).size, rig = new Set(M.map(q => q[1])).size; if (col < 9 || rig < 5) return { motivo: 'griglia tagliata: inquadra tutta l\'immagine' };
  return { punti: M, errore: e, H };
}

/* ---------- calcolo ---------- */
/* ottiche: fp, cx, cy del proiettore in punti del pannello; fc focale del telefono in lati lunghi della foto; k1 distorsione residua */
const OTTICHE = { fp: 1.25 * PW, cx: PW / 2, cy: PH / 2, fc: .72, k1: 0 }, SCARTI = { fp: .15 * PW, cx: .03 * PW, cy: .12 * PH, fc: .06, k1: .01 };
/* nei video il telefono ritaglia il sensore: focale piu' lunga e meno nota. La stabilizzazione sposta il centro da uno scatto all'altro, poco nelle foto (lente mobile)
 * e di piu' nei video: quanto, in lati lunghi */
const VIDEO = { fc: .83, scarto: .1 }, centro = f => f.video ? .012 : .004;
const NOMI = ['fp', 'cx', 'cy', 'fc', 'k1'];
/* punto del pannello -> punto 3D sul muro, visto dal proiettore; muro a*x+b*y+z=1 */
const sulMuro = (o, n, [u, v]) => { const x = (u - o.cx) / o.fp, y = (v - o.cy) / o.fp, l = 1 / (n[0] * x + n[1] * y + 1); return [x * l, y * l, l]; };
/* pannello -> piano del muro in coordinate vere (x orizzontale rispetto al proiettore); giro in gradi */
function muro(o, n, giro) {
  const m = uno([n[0], n[1], 1]); let x = uno(pv([0, 1, 0], m)), y = pv(m, x); const c = Math.cos((giro || 0) * Math.PI / 180), s = Math.sin((giro || 0) * Math.PI / 180);
  [x, y] = [x.map((q, i) => c * q + s * y[i]), y.map((q, i) => c * q - s * x[i])];
  return p => { const P = sulMuro(o, n, p); return [P[0] * x[0] + P[1] * x[1] + P[2] * x[2], P[0] * y[0] + P[1] * y[1] + P[2] * y[2]]; };
}
function posa(o, n, f) { /* da dove e' stata scattata la foto, dato il muro: soluzione diretta */
  const q = muro(o, n), A = [], C = []; for (const p of f.punti) { A.push(q(punto(p[0], p[1]))); C.push([(p[2] - f.w / 2) / (o.fc * f.L), (p[3] - f.h / 2) / (o.fc * f.L)]); }
  const H = omografia(A, C); if (!H) return null; let a = H.map(r => r[0]), b = H.map(r => r[1]), t = H.map(r => r[2]); const l = (lun(a) + lun(b)) / 2, costo = (a[0] * b[0] + a[1] * b[1] + a[2] * b[2]) ** 2 / l ** 4 + ((lun(a) ** 2 - lun(b) ** 2) / 2 / l / l) ** 2;
  const z = t[2] > 0 ? 1 / l : -1 / l; a = a.map(x => x * z); b = b.map(x => x * z); t = t.map(x => x * z);
  const c = uno(pv(a, b)); a = uno(a); b = pv(c, a); const Rm = [0, 1, 2].map(i => [a[i], b[i], c[i]]); /* muro -> telefono */
  /* muro -> proiettore: assi x,y,m e origine */ const m = uno([n[0], n[1], 1]), x = uno(pv([0, 1, 0], m)), y = pv(m, x), d = 1 / lun([n[0], n[1], 1]);
  const R = mul(Rm, [x, y, m]), T = [0, 1, 2].map(i => t[i] - Rm[i][2] * d); return { costo, p: [...rotv(R), ...T] };
}
/* numeri da trovare: 5 ottiche, 2 per muro, poi per ogni foto 6 di posa e 2 di centro */
const QF = 8;
function residui(P, foto, gruppi, base, sc, solo) { /* solo: gli errori della sola foto numero solo */
  const o = {}; NOMI.forEach((k, i) => o[k] = base[k] + P[i] * sc[k]); const out = solo === undefined ? P.slice(0, 5) : []; let c = 5 + 2 * gruppi;
  foto.forEach((f, z) => {
    const c0 = c; c += QF; if (solo !== undefined && z !== solo) return;
    const n = [P[5 + 2 * f.g], P[6 + 2 * f.g]], R = rot(P.slice(c0, c0 + 3)), t = P.slice(c0 + 3, c0 + 6), F = o.fc * f.L, s = f.L / 2000, mx = f.w / 2 + P[c0 + 6] * centro(f) * f.L, my = f.h / 2 + P[c0 + 7] * centro(f) * f.L; out.push(P[c0 + 6], P[c0 + 7]);
    for (const p of f.punti) {
      const X = sulMuro(o, n, punto(p[0], p[1])), q = [0, 1, 2].map(i => R[i][0] * X[0] + R[i][1] * X[1] + R[i][2] * X[2] + t[i]), x = q[0] / q[2], y = q[1] / q[2], k = 1 + o.k1 * (x * x + y * y) * 4;
      out.push((F * x * k + mx - p[2]) / s / .5, (F * y * k + my - p[3]) / s / .5); /* errore atteso: mezzo punto su una foto da 2000 */
    }
  });
  return out;
}
const somma = r => r.reduce((s, x) => s + (Math.abs(x) < 6 ? x * x : 12 * Math.abs(x) - 36), 0); /* gli errori enormi pesano meno */
function normali(P, f) { /* i numeri di una foto toccano solo i suoi errori: il resto della matrice e' zero e non si calcola */
  const r = f(P), n = P.length, d = 1e-5, J = P.map((x, i) => { const Q = P.slice(); Q[i] += d; const [k, da] = f.dove(i), s = k < 0 ? f(Q) : f(Q, k); return { da, v: Float64Array.from(s, (y, j) => (y - r[da + j]) / d) }; });
  const pesi = r.map(x => Math.abs(x) < 6 ? 1 : 6 / Math.abs(x)), N = [], b = [];
  for (let i = 0; i < n; i++) {
    const A = J[i], fA = A.da + A.v.length; N.push(new Float64Array(n)); let s = 0; for (let k = A.da; k < fA; k++) s -= A.v[k - A.da] * r[k] * pesi[k]; b.push(s);
    for (let j = 0; j <= i; j++) { const B = J[j], fine = Math.min(fA, B.da + B.v.length); let t = 0; for (let k = Math.max(A.da, B.da); k < fine; k++) t += A.v[k - A.da] * B.v[k - B.da] * pesi[k]; N[i][j] = N[j][i] = t; }
  }
  return { r, N, b };
}
function affina(P, f) { /* Levenberg-Marquardt */
  let l = 1e-3, c = somma(f(P)); for (let g = 0; g < 40; g++) {
    const { N, b } = normali(P, f); let ok = false, calo = 0;
    for (let k = 0; k < 8 && !ok; k++) { const d = risolvi(N.map((r, i) => r.map((x, j) => i === j ? x * (1 + l) + 1e-9 : x)), b); if (!d) { l *= 10; continue; } const Q = P.map((x, i) => x + d[i]), e = somma(f(Q)); if (e < c) { calo = c - e; P = Q; c = e; l = Math.max(l / 8, 1e-9); ok = true; } else l *= 6; }
    if (!ok || calo < 1e-4) break;
  }
  return { P, c };
}
/* foto: [{punti,w,h,g,video}] dove video dice che sono fotogrammi di una ripresa, g e' la posizione del proiettore (0 = quella attuale); base: ottiche gia' tarate, o niente: allora si parte da valori plausibili */
function calcola(foto, base) {
  foto = foto.map(f => ({ ...f, g: f.g || 0, L: Math.max(f.w, f.h) })); const o = { ...OTTICHE, ...(base || {}) }, sc = {}, gruppi = 1 + Math.max(...foto.map(f => f.g)), ipotesi = []; NOMI.forEach(k => sc[k] = SCARTI[k] * (base ? .08 : 1));
  if (foto[0].video && !base) { o.fc = VIDEO.fc; sc.fc = VIDEO.scarto; }
  for (let g = 0; g < gruppi; g++) {
    const F = foto.filter(f => f.g === g), Q = []; if (!F.length) return { motivo: 'manca una foto' };
    const costo = n => { let s = 0; for (const f of F) { const p = posa(o, n, f); if (!p) return 1e9; s += p.costo; } return s; }, K = 13, val = [];
    for (let i = 0; i < K; i++) for (let j = 0; j < K; j++) val.push(costo([(i - 6) * .13, (j - 6) * .13]));
    for (let i = 0; i < K; i++) for (let j = 0; j < K; j++) { let min = true; for (let a = -1; a < 2; a++) for (let b = -1; b < 2; b++) if ((a || b) && i + a >= 0 && i + a < K && j + b >= 0 && j + b < K && val[(i + a) * K + j + b] < val[i * K + j]) min = false; if (min) Q.push([val[i * K + j], [(i - 6) * .13, (j - 6) * .13]]); }
    ipotesi.push(Q.sort((a, b) => a[0] - b[0]).slice(0, 3).map(q => q[1]));
  }
  const S = [], fr = (P, solo) => residui(P, foto, gruppi, o, sc, solo), righe = [];
  { let da = 5; foto.forEach((f, k) => { for (let i = 0; i < QF; i++) righe.push([k, da]); da += 2 * f.punti.length + 2; }); } fr.dove = i => i < 5 + 2 * gruppi ? [-1, 0] : righe[i - 5 - 2 * gruppi];
  let combi = [[]]; for (const q of ipotesi) combi = combi.flatMap(c => q.map(n => [...c, n])); 
  for (const c of combi.slice(0, 9)) { const P = [0, 0, 0, 0, 0, ...c.flat()]; let ok = true; for (const f of foto) { const p = posa(o, c[f.g], f); if (!p) { ok = false; break; } P.push(...p.p, 0, 0); } if (!ok) continue; const r = affina(P, fr); if (r.P.every(isFinite)) S.push(r); }
  if (!S.length) return { motivo: 'calcolo non riuscito' };
  S.sort((a, b) => a.c - b.c); const scegli = s => { const t = {}; NOMI.forEach((k, i) => t[k] = o[k] + s.P[i] * sc[k]); return { ottiche: t, n: [s.P[5], s.P[6]] }; };
  /* via le soluzioni impossibili (muro a piu' di 40 gradi); se erano le migliori, le foto non bastano ancora */
  const costo0 = S[0].c, buone = S.filter(s => { const a = scegli(s); return Math.hypot(...a.n) < .84 && rettangolo(a.ottiche, a.n, 16 / 9); }); if (!buone.length) return { motivo: 'proiettore troppo storto: raddrizzalo un po\'' };
  const dubbia = buone[0] !== S[0]; S.length = 0; S.push(...buone); const A = scegli(S[0]); if (dubbia && S[0].c - costo0 > 100) return { motivo: 'proiettore troppo storto: raddrizzalo un po\'' };
  const np = foto.reduce((s, f) => s + 2 * f.punti.length, 0), qualita = Math.sqrt(S[0].c / np) * .5;
  if (qualita > 2.5) return { motivo: 'le foto non vanno d\'accordo: il proiettore si e\' mosso?' };
  /* un'altra soluzione quasi altrettanto buona ma diversa: serve una foto da un altro lato */
  const diversa = s => { const b = scegli(s), q = rettangolo(b.ottiche, b.n, 16 / 9), p = rettangolo(A.ottiche, A.n, 16 / 9); return !p || !q || Math.max(...p.map((z, i) => Math.hypot(z[0] - q[i][0], z[1] - q[i][1]))) > 12; };
  const ambigua = dubbia || S.slice(1).some(s => s.c - S[0].c < 25 && diversa(s));
  /* incertezza: quanto cambierebbero gli angoli sul muro */
  const { N } = normali(S[0].P, fr), nq = S[0].P.length, C = []; for (let i = 0; i < 7; i++) C.push(risolvi(N, Array.from({ length: nq }, (_, k) => k === i ? 1 : 0)) || new Array(nq).fill(1));
  let gradi = 0; const Q = rettangolo(A.ottiche, A.n, 16 / 9);
  const ang = P => { const b = scegli({ P }), m = muro(b.ottiche, b.n), p = Q.map(m); return p.map((z, i) => { const a = p[(i + 3) % 4], c = p[(i + 1) % 4], u = [a[0] - z[0], a[1] - z[1]], v = [c[0] - z[0], c[1] - z[1]]; return Math.acos((u[0] * v[0] + u[1] * v[1]) / Math.hypot(...u) / Math.hypot(...v)) * 180 / Math.PI; }); }, a0 = ang(S[0].P), D = []; for (let i = 0; i < 7; i++) { const P = S[0].P.slice(); P[i] += 1e-4; D.push(ang(P).map((x, k) => (x - a0[k]) / 1e-4)); }
  for (let k = 0; k < 4; k++) { let s = 0; for (let i = 0; i < 7; i++) for (let j = 0; j < 7; j++) s += D[i][k] * D[j][k] * C[i][j]; gradi = Math.max(gradi, Math.sqrt(Math.max(0, s))); }
  gradi *= Math.max(1, qualita / .5); /* foto peggiori del previsto: anche la stima lo dice */
  return { ...A, costo: S[0].c, qualita, ambigua, gradi, inclinazione: [Math.atan(A.n[0]) * 180 / Math.PI, Math.atan(A.n[1]) * 180 / Math.PI] };
}
/* con le ottiche salvate bastano meno foto, ma solo se vanno d'accordo con queste: un altro zoom o un altro telefono darebbero un errore silenzioso.
 * Il confronto e' sul costo: se partendo da zero le foto tornano molto meglio, le ottiche salvate non valgono. Con 3 foto o piu' non servono. */
function calcolaCon(foto, salvate) {
  const z = calcola(foto); if (!salvate || foto.length > 2) return z;
  const s = calcola(foto, salvate); return s.motivo || !z.motivo && s.costo - z.costo > 12 ? z : { ...s, salvate: true };
}
/* il rettangolo dritto piu' grande dentro l'immagine proiettata, in punti del pannello: alto-sinistra e poi in senso orario */
function rettangolo(o, n, forma, giro, zoom) {
  const m = muro(o, n, giro), A = [[0, 0], [PW - 1, 0], [PW - 1, PH - 1], [0, PH - 1]], q = A.map(m), L = [], a = forma / 2, b = .5;
  for (const p of A) { const l = n[0] * (p[0] - o.cx) / o.fp + n[1] * (p[1] - o.cy) / o.fp + 1; if (l < .15) return null; }
  const ce = [0, 1].map(k => q.reduce((s, p) => s + p[k], 0) / 4);
  for (let i = 0; i < 4; i++) { const p = q[i], r = q[(i + 1) % 4]; let e = [p[1] - r[1], r[0] - p[0]]; if (e[0] * (ce[0] - p[0]) + e[1] * (ce[1] - p[1]) < 0) e = e.map(x => -x); const l = Math.hypot(...e); e = e.map(x => x / l); L.push([e[0], e[1], -(Math.abs(e[0]) * a + Math.abs(e[1]) * b), e[0] * p[0] + e[1] * p[1]]); }
  let V = []; for (let s = 0; s < 4; s++) { const T = L.filter((_, i) => i !== s), r = risolvi(T.map(t => t.slice(0, 3)), T.map(t => t[3])); if (!r || !(r[2] > 0)) continue; const f = L[s]; if (f[0] * r[0] + f[1] * r[1] + f[2] * r[2] >= f[3] - 1e-9 * (1 + Math.abs(f[3]))) V.push(r); }
  if (!V.length) return null; const M = Math.max(...V.map(v => v[2])); V = V.filter(v => v[2] > M * (1 - 1e-9)); const c = [0, 1].map(k => V.reduce((s, v) => s + v[k], 0) / V.length), s = M * (zoom || 1);
  const inv = omografia(q, A); return [[-1, -1], [1, -1], [1, 1], [-1, 1]].map(([x, y]) => applica(inv, [c[0] + x * a * s, c[1] + y * b * s])).map(p => [Math.min(PW - 1, Math.max(0, p[0])), Math.min(PH - 1, Math.max(0, p[1]))]);
}
const area = q => Math.abs(q.reduce((s, p, i) => { const r = q[(i + 1) % 4]; return s + p[0] * r[1] - r[0] * p[1]; }, 0)) / 2 / PW / PH;
const Geometria = { PW, PH, GR, OTTICHE, punto, omografia, applica, trovaGriglia, calcola, calcolaCon, rettangolo, muro, sulMuro, rot, area, risolvi };
if (typeof module !== 'undefined') module.exports = Geometria; else G.Geometria = Geometria;
})(typeof self !== 'undefined' ? self : this);
