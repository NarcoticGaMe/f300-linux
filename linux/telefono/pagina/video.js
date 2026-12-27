/* video.js: manda al proiettore i pezzi di film che chiede, uno alla volta, leggendoli dal telefono. Il film non viene mai copiato per intero.
 * const v = Video.manda(file, dici, { url }); v.ferma(). dici(stato, dati): collego, parte, va, attesa, staccato, occupato, fine, errore */
const Video = (() => {
  'use strict';
  function manda(file, dici, opz = {}) {
    const g = [...crypto.getRandomValues(new Uint8Array(16))].map(x => x.toString(16).padStart(2, '0')).join('');
    const url = opz.url || 'ws://' + location.host + '/video'; let w = null, chiuso = false, timer = 0, coda = Promise.resolve(), mandati = 0, prove = 0, partito = false;
    const basta = (s, d) => { if (chiuso) return; chiuso = true; clearTimeout(timer); if (typeof document !== 'undefined') document.removeEventListener('visibilitychange', torna); if (w) w.close(); dici(s, d || {}); };
    function collega() {
      if (chiuso) return; clearTimeout(timer); const q = w = new WebSocket(url); q.binaryType = 'arraybuffer'; let aspetta = false; dici(partito ? 'staccato' : 'collego', {});
      const scade = setTimeout(() => q.close(), 6000); /* un telefono appena svegliato puo' restare appeso */
      q.onopen = () => { clearTimeout(scade); prove = 0; q.send(`apri ${file.size} ${g}`); };
      q.onmessage = e => {
        if (q !== w || chiuso || typeof e.data !== 'string') return; const [k, a, b] = e.data.split(' ');
        if (k === 'pezzo') { partito = true; coda = coda.then(() => invia(q, +a, +b)); }
        else if (k === 'stato') dici(a, { scorta: +b, mandati });
        else if (k === 'occupato') basta('occupato'); else if (k === 'aspetta') aspetta = true; else if (k === 'fine') basta('fine', { codice: +a });
      };
      q.onclose = () => { clearTimeout(scade); if (q !== w || chiuso) return; if (!partito && !aspetta && ++prove > 4) return basta('errore', { motivo: 'il proiettore non risponde' }); if (partito) dici('staccato', {}); timer = setTimeout(collega, 1000); };
    }
    async function invia(q, da, n) {
      if (q !== w || q.readyState !== 1 || chiuso) return; let d;
      try { d = await file.slice(da, da + n).arrayBuffer(); if (d.byteLength !== n) throw 0; } catch (e) { return basta('errore', { motivo: 'il telefono non riesce più a leggere il file' }); }
      if (q.readyState !== 1) return; const t = new Uint8Array(8 + n), v = new DataView(t.buffer); v.setUint32(0, Math.floor(da / 4294967296)); v.setUint32(4, da % 4294967296); t.set(new Uint8Array(d), 8); q.send(t); mandati += n;
    }
    const torna = () => { if (document.visibilityState === 'visible' && (!w || w.readyState > 1)) collega(); };
    if (typeof document !== 'undefined') document.addEventListener('visibilitychange', torna);
    collega();
    return { ferma() { if (chiuso) return; if (w && w.readyState === 1) { try { w.send('ferma'); } catch (e) { /* si chiude lo stesso */ } } basta('fine', { codice: -1 }); } };
  }
  /* Senza HTTPS i browser non offrono il blocco dello schermo: un filmino muto in ripetizione di solito lo tiene acceso.
   * 3 secondi, 16x16, neri, fatti con ffmpeg da color=black e anullsrc. Va chiamato dentro un tocco. */
  const FILMINO = 'data:video/mp4;base64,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';
  let e = null;
  function sveglio(si) { if (!si) { if (e) { e.pause(); e.remove(); e = null; } return; } if (e) return; e = document.createElement('video'); e.loop = true; e.playsInline = true; e.setAttribute('playsinline', ''); e.setAttribute('aria-hidden', 'true'); e.src = FILMINO; e.style.cssText = 'position:fixed;left:0;top:0;width:1px;height:1px;opacity:.01;pointer-events:none'; document.body.append(e); e.play().catch(() => {}); }
  return { manda, sveglio };
})();
if (typeof module !== 'undefined') module.exports = Video;
