/* prova la scelta dei fotogrammi: telefoni in mano che girano davanti al muro, solo punti, niente immagini. Uso: raccolta.js [quanti] [seme]
 * Dentro ci sono tremolio, passi, soste, lettura del sensore riga per riga e centro che si sposta per la stabilizzazione */
const G = require('../pagina/geometria.js'), Raccolta = require('../pagina/raccolta.js'), N = +process.argv[2] || 30, r1 = Math.PI / 180;
let sem = +process.argv[3] || 5; const U = () => { sem = (sem * 1103515245 + 12345) & 0x7fffffff; return sem / 0x7fffffff; }, un = (a, b) => a + (b - a) * U(), no = s => s * Math.sqrt(-2 * Math.log(U() + 1e-12)) * Math.cos(6.283185 * U());
const errore = (o, n, q) => { const p = q.map(G.muro(o, n)); let e = 0; for (let i = 0; i < 4; i++) { const z = p[i], a = p[(i + 3) % 4], c = p[(i + 1) % 4], u = [a[0] - z[0], a[1] - z[1]], v = [c[0] - z[0], c[1] - z[1]]; e = Math.max(e, Math.abs(90 - Math.acos((u[0] * v[0] + u[1] * v[1]) / Math.hypot(...u) / Math.hypot(...v)) / r1)); } return e; };
const TAPPE = [[0, 0], [-10, 0], [-20, 2], [-28, 0], [-12, -2], [2, 0], [14, 0], [27, -2], [10, 6], [0, 18], [2, -14], [20, -10]];
/* somma di onde lente: la mano che trema, con derivata continua */
const onda = (a, f) => { const q = [1, 1.7, 2.9].map(k => [a / k, 2 * Math.PI * f * k * un(.8, 1.2), un(0, 7)]); return t => q.reduce((s, [x, w, p]) => s + x * Math.sin(w * t + p), 0); };
function ripresa(o, n, stab, soste) {
  const passo = soste ? 1.6 : 1, mos = soste ? .5 : 1, tappe = TAPPE.map(q => [q[0] + no(3), q[1] + no(2)]), dist = un(1.15, 1.5), rx = onda(.25, .8), ry = onda(.25, .7), rz = onda(.3, .5), px = onda(.004, .5), py = onda(.004, .6), sx = onda(stab, .4), sy = onda(stab, .5), c = G.sulMuro(o, n, [512, 300]), storto = no(2);
  const stato = t => { const k = Math.max(0, Math.min(tappe.length - 1.001, t / passo)), i = Math.floor(k), f = Math.min(1, (k - i) / mos), s = f * f * (3 - 2 * f), a = tappe[i], b = tappe[i + 1], yaw = a[0] + (b[0] - a[0]) * s, pit = a[1] + (b[1] - a[1]) * s; return { R: G.rot([(pit + rx(t)) * r1, (yaw + ry(t)) * r1, (storto + rz(t)) * r1]), t: [px(t), py(t), dist], s: [sx(t), sy(t)] }; };
  return { durata: passo * (tappe.length - 1), foto(t) { const w = 1280, h = 720, P = [], RIGHE = .02; for (let i = 0; i < 12; i++) for (let j = 0; j < 7; j++) { const X = G.sulMuro(o, n, G.punto(i, j)).map((x, k) => x - c[k]); let y = h / 2, x; for (let k = 0; k < 2; k++) { const s = stato(t + (y / h - .5) * RIGHE), p = s.R.map((r, k) => r[0] * X[0] + r[1] * X[1] + r[2] * X[2] + s.t[k]); x = o.fc * w * p[0] / p[2] + w * (.5 + s.s[0]); y = o.fc * w * p[1] / p[2] + h / 2 + w * s.s[1]; } P.push([i, j, x + no(.15), y + no(.15)]); } return { punti: P, w, h, H: G.omografia(P.map(q => G.punto(q[0], q[1])), P.map(q => [q[2], q[3]])) }; } };
}
let male = 0; const q = (v, p) => (v.slice().sort((a, b) => a - b)[Math.floor((v.length - 1) * p)] ?? NaN).toFixed(2);
for (const [nome, stab, soste] of [['con soste, senza stabilizzazione', 0, 1], ['con soste, stabilizzazione 1%', .01, 1], ['con soste, stabilizzazione 2%', .02, 1], ['senza mai fermarsi, stabilizzazione 1%', .01, 0]]) {
  const E = [], T = [], S = []; let no_ = 0, ms = 0; for (let z = 0; z < N; z++) {
    const o = { fp: 1024 * un(1.1, 1.4), cx: 512 + no(12), cy: 300 + no(40), fc: un(.7, .95), k1: 0 }, n = [Math.tan(un(-20, 20) * r1), Math.tan(un(-20, 20) * r1)], v = ripresa(o, n, stab, soste), R = Raccolta(); let r = {}, t = 0, u = Date.now();
    for (; t < v.durata && !r.pronto; t += .12) { const f = v.foto(t); if (R.aggiungi(f, f.w, f.h, t).presa) r = R.calcola(); } if (!r.pronto) r = R.calcola(true); ms += Date.now() - u;
    if (!r.pronto) { no_++; if (process.env.V) console.log(R.viste, r.motivo, r.ambigua, r.gradi, R.consiglio()); continue; } E.push(errore(o, n, G.rettangolo(r.ottiche, r.n, 16 / 9))); T.push(t); S.push(r.gradi);
  }
  console.log(`${nome.padEnd(42)} errore ${q(E, .5)} / 90% ${q(E, .9)} / peggiore ${q(E, 1)} gradi, stimato ${q(S, .5)} | pronto dopo ${q(T, .5)} s, 90% ${q(T, .9)} | non basta ${no_} su ${N} | ${(ms / N).toFixed(0)} ms`); if (soste && (no_ > N * .2 || +q(E, .9) > 1)) male = 1;
}
console.log(male ? 'MALE raccolta' : 'OK raccolta'); process.exit(male);
