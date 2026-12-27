/* audio.js: dalla registrazione del rumore rosa ai filtri per l'altoparlante. Gira nel telefono; le prove lo usano con node. */
(function (G) {
'use strict';
function fft(re, im) { /* potenza di 2, sul posto */
  const n = re.length; for (let i = 1, j = 0; i < n; i++) { let b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; } }
  for (let l = 2; l <= n; l <<= 1) { const h = l >> 1, a = -2 * Math.PI / l; for (let k = 0; k < h; k++) { const c = Math.cos(a * k), s = Math.sin(a * k); for (let i = k; i < n; i += l) { const x = re[i + h] * c - im[i + h] * s, y = re[i + h] * s + im[i + h] * c; re[i + h] = re[i] - x; im[i + h] = im[i] - y; re[i] += x; im[i] += y; } } }
}
const BANDE = []; for (let k = -10; k <= 12; k++) BANDE.push(1000 * Math.pow(2, k / 3)); /* terzi d'ottava, 100 Hz - 16 kHz */
function spettro(x, sr, da, a) { /* energia per banda; il rumore rosa ne ha la stessa in ognuna */
  const N = 8192, P = new Float64Array(N / 2), re = new Float64Array(N), im = new Float64Array(N); let n = 0;
  for (let i = da; i + N <= a; i += N / 2) { for (let k = 0; k < N; k++) { re[k] = x[i + k] * (.5 - .5 * Math.cos(2 * Math.PI * k / N)); im[k] = 0; } fft(re, im); for (let k = 0; k < N / 2; k++) P[k] += re[k] * re[k] + im[k] * im[k]; n++; }
  if (!n) return null; const L = Math.pow(2, 1 / 6), d = sr / N;
  return BANDE.map(f => { let s = 0; const u = f / L / d, v = f * L / d; for (let k = Math.floor(u); k <= Math.ceil(v) && k < N / 2; k++) s += P[k] * Math.max(0, Math.min(k + .5, v) - Math.max(k - .5, u)); return s / n; });
}
/* registrazione: Float32Array mono. Ritorna {db (terzi d'ottava, 0 = media 400-4000), certe[]} o {motivo} */
function misura(x, sr) {
  const B = Math.round(sr / 10), E = []; for (let i = 0; i + B <= x.length; i += B) { let s = 0; for (let k = i; k < i + B; k++) s += x[k] * x[k]; E.push(10 * Math.log10(s / B + 1e-12)); }
  if (E.length < 40) return { motivo: 'registrazione troppo corta: servono almeno 6 secondi' };
  let sa = 0; for (let i = 0; i < x.length; i++) if (Math.abs(x[i]) > .985) sa++; if (sa > x.length / 2000) return { motivo: 'audio troppo forte: allontana il telefono o abbassa il volume' };
  /* il tratto con il rumore: il piu' lungo entro 6 dB dal livello alto */
  const alto = E.slice().sort((a, b) => a - b)[Math.floor(E.length * .75)]; let da = 0, a = 0; for (let i = 0; i < E.length; i++) if (E[i] > alto - 6) { let j = i; while (j < E.length && E[j] > alto - 6) j++; if (j - i > a - da) { da = i; a = j; } i = j; }
  if (a - da < 30) return { motivo: 'non sento il rumore di prova: riprova piu\' vicino' };
  const quieti = E.map((e, i) => [e, i]).filter(q => q[1] < da - 1 || q[1] > a + 1), S = spettro(x, sr, (da + 5) * B, (a - 3) * B); if (!S) return { motivo: 'non sento il rumore di prova: riprova piu\' vicino' };
  let F = null, inizio = 0, c = 0; for (let i = 0; i <= E.length; i++) { const q = i < E.length && (i < da - 1 || i > a + 1) && E[i] < alto - 6; if (q) c++; else { if (c >= 5 && c > inizio) { inizio = c; F = spettro(x, sr, (i - c) * B, i * B); } c = 0; } }
  if (quieti.length < 5 || !F) return { motivo: 'fai partire il video prima del rumore di prova' };
  const certe = S.map((s, i) => s > 4 * F[i]), db = S.map((s, i) => 10 * Math.log10(Math.max(s - F[i], s * .05) + 1e-20)), m = db.filter((_, i) => BANDE[i] > 390 && BANDE[i] < 4100), z = m.reduce((s, y) => s + y, 0) / m.length;
  if (certe.filter((q, i) => q && BANDE[i] > 390 && BANDE[i] < 4100).length < m.length) return { motivo: 'stanza troppo rumorosa: riprova in silenzio' };
  return { db: db.map(y => y - z), certe, secondi: (a - da) / 10 };
}
function risposta(t, f, db, q, x) { /* modulo in dB di un filtro a x Hz, stesse formule del proiettore */
  const A = Math.pow(10, db / 40), w = 2 * Math.PI * f / 48000, c = Math.cos(w), al = Math.sin(w) / 2 / q; let b, a;
  if (t === 'A') { b = [(1 + c) / 2, -1 - c, (1 + c) / 2]; a = [1 + al, -2 * c, 1 - al]; } else { b = [1 + al * A, -2 * c, 1 - al * A]; a = [1 + al / A, -2 * c, 1 - al / A]; }
  const v = 2 * Math.PI * x / 48000, m = p => (p[0] + p[1] * Math.cos(v) + p[2] * Math.cos(2 * v)) ** 2 + (p[1] * Math.sin(v) + p[2] * Math.sin(2 * v)) ** 2; return 10 * Math.log10(m(b) / m(a));
}
/* filtri prudenti: tagli fino a 9 dB, aumenti fino a 3; niente sotto dove l'altoparlante non arriva */
function filtri(mis) {
  const { db, certe } = mis; let lo = 0; for (let i = 0; i < BANDE.length && BANDE[i] < 500; i++) if (db[i] < -12 || !certe[i]) lo = i + 1;
  const taglio = Math.round(Math.min(400, Math.max(60, BANDE[lo] * .8))), liscia = db.map((d, i) => { const v = [i - 1, i, i, i + 1].filter(k => k >= lo && k < db.length); return v.length ? v.reduce((s, k) => s + db[k], 0) / v.length : d; });
  const meta = BANDE.map(f => f > 2000 ? -1.5 * Math.log2(f / 2000) : 0), usa = BANDE.map((f, i) => i >= lo && f < 12500 && certe[i]); /* gli acuti un po' piu' dolci, come in una stanza */
  const F = [], err = () => BANDE.map((f, i) => usa[i] ? liscia[i] - meta[i] + F.reduce((s, q) => s + risposta('P', q.f, q.db, q.q, f), 0) : 0), costo = () => err().reduce((s, e) => s + (e > 0 ? e * e : .6 * e * e), 0);
  for (let n = 0; n < 6; n++) {
    const e = err(); let k = -1; for (let i = 0; i < e.length; i++) if (usa[i] && (k < 0 || Math.abs(e[i]) * (e[i] < 0 ? .7 : 1) > Math.abs(e[k]) * (e[k] < 0 ? .7 : 1))) k = i; if (k < 0 || Math.abs(e[k]) < 1.5) break;
    F.push({ f: BANDE[k], db: Math.max(-9, Math.min(3, -e[k])), q: 1.4 });
    for (let g = 0; g < 3; g++) for (const q of F) for (const [c, passi, lo, hi] of [['f', [.84, .92, 1.09, 1.19], 100, 12000], ['q', [.7, .85, 1.18, 1.4], .5, 4], ['db', [-1.5, -.5, .5, 1.5], -9, 3]]) for (const p of passi) { const v = q[c], z = costo(); q[c] = Math.max(lo, Math.min(hi, c === 'db' ? v + p : v * p)); if (costo() >= z) q[c] = v; }
  }
  const T = F.filter(q => Math.abs(q.db) >= .8).map(q => ({ f: Math.round(q.f), db: +q.db.toFixed(1), q: +q.q.toFixed(2) })), somma = BANDE.map(f => T.reduce((s, q) => s + risposta('P', q.f, q.db, q.q, f), 0)), su = Math.max(0, ...somma);
  const testo = [su > .2 ? 'G ' + (-Math.min(6, su)).toFixed(1) : '', 'A ' + taglio, ...T.map(q => `P ${q.f} ${q.db} ${q.q}`)].filter(Boolean).join(';');
  return { testo, taglio, filtri: T, dopo: BANDE.map((f, i) => db[i] + somma[i] + risposta('A', taglio, 0, .7071, f)) };
}
const PRESET = { normale: '', voci: 'G -3;A 150;P 250 -3 0.8;P 2800 3 0.8;C -24 2', notte: 'G -6;A 180;P 2800 2 0.8;C -36 4' };
const Audio_ = { BANDE, misura, filtri, risposta, PRESET };
if (typeof module !== 'undefined') module.exports = Audio_; else G.Suono = Audio_;
})(typeof self !== 'undefined' ? self : this);
