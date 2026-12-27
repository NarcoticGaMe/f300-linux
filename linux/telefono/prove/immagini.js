/* prova completa sulle foto finte: riconoscimento, calcolo, errore sul muro. Uso: immagini.js CARTELLA */
const G = require('../pagina/geometria.js'), fs = require('fs'), { execFileSync } = require('child_process'), D = process.argv[2];
let foto = 0, perse = 0, scambi = 0, male = 0; const E = [], A2 = [], A3 = [], T = [], altre = [];
const errore = (s, q) => { const p = q.map(G.muro({ ...s.ottiche, k1: 0 }, s.n)); let e = 0; for (let i = 0; i < 4; i++) { const z = p[i], a = p[(i + 3) % 4], c = p[(i + 1) % 4], u = [a[0] - z[0], a[1] - z[1]], v = [c[0] - z[0], c[1] - z[1]]; e = Math.max(e, Math.abs(90 - Math.acos((u[0] * v[0] + u[1] * v[1]) / Math.hypot(...u) / Math.hypot(...v)) * 180 / Math.PI)); } return e; };
for (const f of fs.readdirSync(D).filter(f => /^scene\d+\.json$/.test(f))) for (const s of JSON.parse(fs.readFileSync(D + '/' + f))) {
  const V = [];
  for (const p of s.foto) {
    foto++; const g = execFileSync('ffmpeg', ['-v', 'error', '-i', D + '/' + p.nome, '-f', 'rawvideo', '-pix_fmt', 'gray', '-'], { maxBuffer: 1e8 }), t = Date.now(), r = G.trovaGriglia(g, p.w, p.h); T.push(Date.now() - t);
    if (r.motivo) { perse++; altre.push(p.nome + ': ' + r.motivo + ', luce ' + s.ambiente.toFixed(2)); continue; }
    const vero = new Map(p.vero.map(q => [q[0] + ',' + q[1], q])); for (const q of r.punti) { const v = vero.get(q[0] + ',' + q[1]), e = Math.hypot(v[2] - q[2], v[3] - q[3]); if (e > 5) scambi++; else E.push(e); } V.push({ punti: r.punti, w: p.w, h: p.h });
  }
  for (const [k, A] of [[2, A2], [3, A3]]) if (V.length >= k) { const r = G.calcola(V.slice(0, k)); if (r.motivo) { male++; altre.push(r.motivo); continue; } if (r.ambigua || r.gradi > .8) { A.push(NaN); continue; } A.push(errore(s, G.rettangolo(r.ottiche, r.n, 16 / 9))); }
}
const m = (v, p) => { v = v.filter(x => !isNaN(x)).sort((a, b) => a - b); return (v[Math.min(v.length - 1, Math.floor(v.length * p))] ?? NaN).toFixed(2); }, ch = A => `errore ${m(A, .5)} gradi, peggiore ${m(A, 1)}, chiede un'altra foto ${A.filter(isNaN).length} su ${A.length}`;
console.log(`${foto} foto, non riconosciute ${perse}, punti scambiati ${scambi}; punto: errore ${m(E, .5)} px, 95% ${m(E, .95)}; ${m(T, .5)} ms a foto\n2 foto: ${ch(A2)}\n3 foto: ${ch(A3)}`); altre.forEach(x => console.log('  ' + x));
const ok = !scambi && !male && perse <= foto * .05 && +m(A3, 1) < 1.5; console.log(ok ? 'OK immagini' : 'MALE immagini'); process.exit(ok ? 0 : 1);
