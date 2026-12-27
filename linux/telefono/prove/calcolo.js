/* prova del calcolo con proiettori, telefoni e muri simulati: solo punti, niente immagini */
const G = require('../pagina/geometria.js');
let sem = 7; const U = () => { sem = (sem * 1103515245 + 12345) & 0x7fffffff; return sem / 0x7fffffff; }, un = (a, b) => a + (b - a) * U(), no = s => s * Math.sqrt(-2 * Math.log(U() + 1e-12)) * Math.cos(6.283185 * U());
function scena(o, n, foto) { return foto.map(([yaw, pit, g]) => { /* telefono che guarda il centro da un lato */
  const c = G.sulMuro(o, n[g], [512, 300]), r = Math.PI / 180, R = G.rot([pit * r, yaw * r, no(.03)]), d = un(1.1, 1.5), q = [0, 1, 2].map(i => R[i][0] * c[0] + R[i][1] * c[1] + R[i][2] * c[2]), t = [un(-.05, .05) - q[0], un(-.05, .05) - q[1], d - q[2]], w = 2000, h = 1500, P = [];
  for (let i = 0; i < 12; i++) for (let j = 0; j < 7; j++) { const X = G.sulMuro(o, n[g], G.punto(i, j)), p = [0, 1, 2].map(k => R[k][0] * X[0] + R[k][1] * X[1] + R[k][2] * X[2] + t[k]), x = p[0] / p[2], y = p[1] / p[2], k = 1 + o.k1 * 4 * (x * x + y * y); P.push([i, j, o.fc * w * x * k + w / 2 + no(.35), o.fc * w * y * k + h / 2 + no(.35)]); }
  return { punti: P, w, h, g }; }); }
function errore(o, n, q) { const p = q.map(G.muro(o, n)); let e = 0; for (let i = 0; i < 4; i++) { const z = p[i], a = p[(i + 3) % 4], c = p[(i + 1) % 4], u = [a[0] - z[0], a[1] - z[1]], v = [c[0] - z[0], c[1] - z[1]]; e = Math.max(e, Math.abs(90 - Math.acos((u[0] * v[0] + u[1] * v[1]) / Math.hypot(...u) / Math.hypot(...v)) * 180 / Math.PI)); } const l = (a, b) => Math.hypot(p[a][0] - p[b][0], p[a][1] - p[b][1]); return [e, Math.abs((l(0, 1) + l(2, 3)) / (l(1, 2) + l(3, 0)) / (16 / 9) - 1) * 100]; }
const pct = (v, p) => v.slice().sort((a, b) => a - b)[Math.min(v.length - 1, Math.floor(v.length * p))], LATI = [[-22, 3], [22, -3], [2, 14], [-14, -12], [18, 12], [0, 0]];
const N = +process.argv[2] || 60; let male = 0;
for (const [nome, k, tarato, gruppi] of [['1 foto', 1, 0, 1], ['2 foto', 2, 0, 1], ['3 foto', 3, 0, 1], ['5 foto', 5, 0, 1], ['taratura: 3 posizioni del proiettore, 2 foto l\'una', 2, 0, 3], ['2 foto dopo la taratura', 2, 1, 1]]) {
  const A = [], B = [], D = []; let amb = 0, fal = 0, t0 = Date.now(), sigma = [];
  for (let z = 0; z < N; z++) {
    const o = { fp: 1024 * un(1.1, 1.4), cx: 512 + no(12), cy: 300 + no(40), fc: un(.67, .77), k1: no(.004) }, nn = () => [Math.tan(un(-22, 22) / 57.3), Math.tan(un(-22, 22) / 57.3)];
    let base; if (tarato) { const n = [nn(), nn(), nn()], r = G.calcola(scena(o, n, [0, 1, 2].flatMap(g => LATI.slice(0, 2).map(l => [...l, g])))); if (r.motivo) { fal++; continue; } base = r.ottiche; }
    const n = Array.from({ length: gruppi }, nn), r = G.calcola(scena(o, n, Array.from({ length: gruppi }, (_, g) => LATI.slice(0, k).map(l => [l[0] + no(3), l[1] + no(3), g])).flat()), base);
    if (r.motivo) { fal++; if (process.env.V) console.log(r.motivo); continue; } if (r.ambigua) amb++; const q = G.rettangolo(r.ottiche, r.n, 16 / 9); if (!q) { fal++; continue; } const e = errore(o, n[0], q); if (!r.ambigua) { A.push(e[0]); B.push(e[1]); sigma.push(r.gradi); D.push(e[0] > 3 * r.gradi + .1 ? 1 : 0); }
  }
  console.log(`${nome.padEnd(52)} angolo ${pct(A, .5)?.toFixed(2)} / 95% ${pct(A, .95)?.toFixed(2)} | proporzioni ${pct(B, .5)?.toFixed(2)}% / ${pct(B, .95)?.toFixed(2)}% | stimato ${pct(sigma, .5)?.toFixed(2)}, fuori 3 sigma ${D.reduce((a, b) => a + b, 0)} | ambigue ${amb} falliti ${fal} su ${N} | ${((Date.now() - t0) / N).toFixed(0)} ms`);
  if (tarato && (pct(A, .95) > 1 || fal)) male = 1;
}
/* ottiche salvate non piu' valide: devono essere scartate, non dare un errore silenzioso */
for (const [nome, f] of [['giuste', o => o], ['zoom del telefono diverso del 5%', o => ({ ...o, fc: o.fc * 1.05 })], ['zoom diverso del 15%', o => ({ ...o, fc: o.fc * 1.15 })]]) {
  let usate = 0; const e = []; for (let z = 0; z < 2 * N; z++) { const o = { fp: 1024 * un(1.1, 1.4), cx: 512 + no(12), cy: 300 + no(40), fc: un(.67, .77), k1: no(.004) }, n = [[Math.tan(un(-22, 22) / 57.3), Math.tan(un(-22, 22) / 57.3)]], r = G.calcolaCon(scena(o, n, [[-22 + no(3), 3 + no(3), 0], [22 + no(3), -3 + no(3), 0]]), f(o)); if (r.motivo) continue; if (r.salvate) usate++; if (!r.ambigua && r.gradi <= .6) e.push(errore(o, n[0], G.rettangolo(r.ottiche, r.n, 16 / 9))[0]); }
  const p = pct(e, 1) || 0; console.log(`2 foto, ottiche salvate ${nome}: usate ${usate} su ${2 * N}, accettate ${e.length}, errore peggiore ${p.toFixed(2)}`); if (p > 2 || nome === 'giuste' && usate < 1.8 * N) male = 1;
}
process.exit(male);
