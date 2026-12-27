/* raccolta.js: sceglie da solo i fotogrammi utili mentre il telefono gira davanti al muro, da un video o dalla fotocamera in diretta, e dice quando bastano.
 * Tiene solo viste diverse fra loro e prese a telefono quasi fermo: muovendosi, il sensore legge le righe una dopo l'altra e la griglia si storce. */
(function (G) {
'use strict';
const Geo = typeof module !== 'undefined' ? require('./geometria.js') : G.Geometria;
const FERMO = .07, /* velocita' massima, in larghezze del fotogramma al secondo */ DIVERSA = .06, MASSIMO = 10, LARGO = .45, ALTO = .2;
/* da dove si guarda: quanto cambia la distanza lungo il pannello. [0] cresce andando a sinistra, [1] andando in alto */
function verso(H) { const z = H[2][0] * Geo.PW / 2 + H[2][1] * Geo.PH / 2 + H[2][2]; return [H[2][0] * Geo.PW / z, H[2][1] * Geo.PW / z]; }
const lontano = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1]);
function Raccolta() {
  let viste = [], prima = null, nuova = false, ris = null;
  const giro = k => { const v = viste.map(q => q.d[k]); return v.length ? Math.max(...v) - Math.min(...v) : 0; };
  /* r: risultato di trovaGriglia; t in secondi. Ritorna {presa, motivo, velocita} */
  function aggiungi(r, w, h, t) {
    if (r.motivo) { prima = null; return { presa: false, motivo: r.motivo }; }
    const L = Math.max(w, h), pos = new Map(r.punti.map(p => [p[0] * 16 + p[1], p])); let vel = null;
    if (prima && t > prima.t && t - prima.t < .6 && prima.w === w) { const D = []; for (const [k, p] of pos) { const q = prima.pos.get(k); if (q) D.push(Math.hypot(p[2] - q[2], p[3] - q[3])); } if (D.length > 20) vel = D.sort((a, b) => a - b)[D.length >> 1] / L / (t - prima.t); }
    prima = { pos, t, w }; if (vel === null) return { presa: false, motivo: 'fermo un attimo', velocita: null };
    if (vel > FERMO) return { presa: false, motivo: 'troppo veloce', velocita: vel };
    const v = { punti: r.punti, w, h, video: true, d: verso(r.H), vel }; let m = null; for (const q of viste) if (!m || lontano(q.d, v.d) < lontano(m.d, v.d)) m = q;
    if (m && lontano(m.d, v.d) < DIVERSA) { if (vel < m.vel * .6) { viste[viste.indexOf(m)] = v; nuova = true; } return { presa: false, velocita: vel }; }
    viste.push(v); nuova = true;
    if (viste.length > MASSIMO) { let k = 0, min = Infinity; viste.forEach((a, i) => { const s = viste.reduce((x, b) => a === b ? x : Math.min(x, lontano(a.d, b.d)), Infinity); if (s < min) { min = s; k = i; } }); viste.splice(k, 1); }
    return { presa: viste.includes(v), velocita: vel };
  }
  /* ricalcola se c'e' qualcosa di nuovo. pronto: preciso abbastanza da fermarsi; fine = true quando il video e' finito e ci si accontenta di un po' meno */
  function calcola(fine) {
    if (viste.length < 3 || giro(0) < .25) return { pronto: false };
    if (nuova) { ris = Geo.calcola(viste); nuova = false; }
    const buona = !ris.motivo && !ris.ambigua; return { ...ris, pronto: buona && (viste.length >= 4 && ris.gradi <= .5 && giro(1) > ALTO / 2 || (fine || viste.length === MASSIMO) && ris.gradi <= 1) };
  }
  function consiglio() {
    if (!viste.length) return 'Inquadra tutta la griglia e fermati un attimo'; if (giro(0) < LARGO) return 'Spostati piano di lato, fermandoti ogni passo';
    if (giro(1) < ALTO) return 'Ora alza il telefono sopra la testa'; if (giro(1) < 2 * ALTO) return 'Ora abbassa il telefono, più in basso del muro'; return 'Vai più di lato, dalla parte opposta';
  }
  return { aggiungi, calcola, consiglio, get viste() { return viste.length; }, daCapo() { viste = []; prima = null; ris = null; nuova = false; } };
}
Raccolta.verso = verso;
if (typeof module !== 'undefined') module.exports = Raccolta; else G.Raccolta = Raccolta;
})(typeof self !== 'undefined' ? self : this);
