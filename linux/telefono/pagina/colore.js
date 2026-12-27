/* colore.js: quanto rosso, verde e blu togliere perche' un muro colorato sembri bianco. Il confronto e' con un foglio bianco NELLA STESSA FOTO,
 * cosi' il bilanciamento automatico del telefono vale per tutti e due e si annulla. */
(function (G) {
'use strict';
const lin = v => { v /= 255; return v <= .04045 ? v / 12.92 : Math.pow((v + .055) / 1.055, 2.4); };
/* media di un quadretto (RGBA, come da canvas), scartando i valori estremi; ritorna luce lineare */
function campione(d, w, h, x, y, r) {
  const C = [[], [], []]; for (let b = Math.max(0, y - r); b <= Math.min(h - 1, y + r); b++) for (let a = Math.max(0, x - r); a <= Math.min(w - 1, x + r); a++) for (let k = 0; k < 3; k++) C[k].push(d[4 * (b * w + a) + k]);
  return C.map(v => { v.sort((p, q) => p - q); const t = v.slice(Math.floor(v.length * .2), Math.ceil(v.length * .8)); return { v: t.reduce((s, p) => s + lin(p), 0) / t.length, max: v[Math.floor(v.length * .95)], min: v[Math.floor(v.length * .05)] }; });
}
/* foglio e muro: elenchi di campioni. tetto: luce minima lasciata a ogni colore */
function guadagni(foglio, muro, tetto) {
  const tutti = [...foglio, ...muro].flat(); if (tutti.some(c => c.max >= 251)) return { motivo: 'foto troppo chiara: abbassa l\'esposizione e riprova' }; if (tutti.some(c => c.v < .02)) return { motivo: 'foto troppo scura' };
  const m = (S, k) => S.reduce((s, c) => s + c[k].v, 0) / S.length, r = [0, 1, 2].map(k => m(muro, k) / m(foglio, k)), basso = Math.min(...r); if (basso < .1) return { motivo: 'muro troppo scuro per correggerlo' };
  const voluti = r.map(x => basso / x), g = voluti.map(x => Math.round(100 * Math.max(tetto || .75, x)));
  return { g, muro: r, completo: voluti.every(x => x >= (tetto || .75) - .005), luce: .2126 * g[0] + .7152 * g[1] + .0722 * g[2] };
}
const Colore = { campione, guadagni, lin };
if (typeof module !== 'undefined') module.exports = Colore; else G.Colore = Colore;
})(typeof self !== 'undefined' ? self : this);
