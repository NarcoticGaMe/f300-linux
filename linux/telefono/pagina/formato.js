/* formato.js: guarda dentro un film (MP4, MOV, MKV, WebM) senza leggerlo tutto e dice se il chip del proiettore lo regge.
 * Formato.esamina(file) -> { no: motivo o '', avvisi: [], video, audio: [], secondi, contenitore }. Legge solo l'indice. */
const Formato = (() => {
  'use strict';
  const L = 64e6; /* indice piu' grande accettato */
  const pezzo = async (f, a, n) => new DataView(await f.slice(a, Math.min(f.size, a + n)).arrayBuffer());
  const testo = (d, o, n) => { let s = ''; for (let i = 0; i < n && o + i < d.byteLength; i++) s += String.fromCharCode(d.getUint8(o + i)); return s; };
  const grande = (d, o) => d.getUint32(o) * 4294967296 + d.getUint32(o + 4);

  /* i due riassunti del codec, uguali in MP4 e in MKV */
  const avcC = (d, o) => { const p = d.getUint8(o + 1); return { codec: 'H.264', bit: p === 110 || p === 122 || p === 244 ? 10 : 8, croma: p === 122 ? 2 : p === 244 ? 3 : 1 }; };
  const hvcC = (d, o) => ({ codec: 'HEVC', bit: 8 + (d.getUint8(o + 17) & 7), croma: d.getUint8(o + 16) & 3 });

  /* ---------- MP4 e MOV: scatole dentro scatole ---------- */
  function* scatole(d, a, z) {
    while (a + 8 <= z) {
      let n = d.getUint32(a), t = 8; const k = testo(d, a + 4, 4);
      if (n === 1) { if (a + 16 > z) return; n = grande(d, a + 8); t = 16; } else if (n === 0) n = z - a;
      if (n < t || a + n > z) return;
      yield { k, a: a + t, z: a + n }; a += n;
    }
  }
  const dentro = (d, s, ...via) => { for (const k of via) { let t = null; if (s) for (const x of scatole(d, s.a, s.z)) if (x.k === k) { t = x; break; } s = t; } return s; };
  async function mp4(f) {
    let a = 0, moov = null, giri = 0;
    while (a + 8 <= f.size && giri++ < 10000) {
      const d = await pezzo(f, a, 16); if (d.byteLength < 8) break; let n = d.getUint32(0); const k = testo(d, 4, 4);
      if (n === 1 && d.byteLength >= 16) n = grande(d, 8); else if (n === 0) n = f.size - a;
      if (n < 8) break; if (k === 'moov') { moov = [a, n]; break; } a += n;
    }
    if (!moov || moov[0] + moov[1] > f.size) return { no: 'il file è incompleto o rovinato' };
    if (moov[1] > L) return { no: 'l\'indice del film è troppo grande' };
    const d = await pezzo(f, moov[0], moov[1]), m = { ...scatole(d, 0, d.byteLength).next().value }, o = { contenitore: 'MP4', audio: [], secondi: 0 };
    const mv = dentro(d, m, 'mvhd'); if (mv) { const v = d.getUint8(mv.a), s = d.getUint32(mv.a + (v ? 20 : 12)); if (s) o.secondi = (v ? grande(d, mv.a + 24) : d.getUint32(mv.a + 16)) / s; }
    for (const t of scatole(d, m.a, m.z)) {
      if (t.k === 'mvex') o.frammenti = true;
      if (t.k !== 'trak') continue; const md = dentro(d, t, 'mdia'), h = dentro(d, md, 'hdlr'), sb = dentro(d, md, 'minf', 'stbl'), sd = dentro(d, sb, 'stsd'); if (!h || !sd) continue;
      const tipo = testo(d, h.a + 8, 4), e = scatole(d, sd.a + 8, sd.z).next().value; if (!e) continue;
      if (e.k === 'encv' || e.k === 'enca') return { no: 'il film è protetto (DRM)' };
      if (tipo === 'soun') o.audio.push(e.k);
      if (tipo !== 'vide' || o.video) continue;
      let v = { codec: e.k, bit: 8, croma: 1 }; for (const x of scatole(d, e.a + 78, e.z)) { if (x.k === 'avcC') v = { ...v, ...avcC(d, x.a) }; if (x.k === 'hvcC') v = { ...v, ...hvcC(d, x.a) }; }
      v.w = d.getUint16(e.a + 24); v.h = d.getUint16(e.a + 26);
      const tk = dentro(d, t, 'tkhd'); if (tk) { const q = tk.a + (d.getUint8(tk.a) ? 52 : 40), A = d.getInt32(q), C = d.getInt32(q + 4); v.gira = Math.abs(C) > Math.abs(A) ? (C > 0 ? 90 : 270) : A < 0 ? 180 : 0; }
      const mh = dentro(d, md, 'mdhd'), st = dentro(d, sb, 'stts'); if (mh && st) { const u = d.getUint8(mh.a), s = d.getUint32(mh.a + (u ? 20 : 12)); let n = 0, k = 0; const righe = Math.min(d.getUint32(st.a + 4), (st.z - st.a - 8) / 8); for (let i = 0; i < righe; i++) { const c = d.getUint32(st.a + 8 + 8 * i); n += c; k += c * d.getUint32(st.a + 12 + 8 * i); } if (k) v.ips = n * s / k; }
      o.video = v;
    }
    return o;
  }

  /* ---------- MKV e WebM: numeri a lunghezza variabile ---------- */
  function vint(d, o, id) { if (o >= d.byteLength) return null; const p = d.getUint8(o); let n = 1; while (n <= 8 && !(p & 256 >> n)) n++; if (n > 8 || o + n > d.byteLength) return null; let v = id ? p : p & (255 >> n), tutti = (p & (255 >> n)) === (255 >> n); for (let i = 1; i < n; i++) { const b = d.getUint8(o + i); v = v * 256 + b; tutti = tutti && b === 255; } return { v: !id && tutti ? Infinity : v, n }; }
  function* elementi(d, a, z) { while (a < z) { const i = vint(d, a, true); if (!i) return; const l = vint(d, a + i.n); if (!l) return; const s = a + i.n + l.n, e = Math.min(z, s + l.v); yield { k: i.v, a: s, z: e, intero: s + l.v <= z, n: l.v }; a = e; } }
  const intero = (d, e) => { let v = 0; for (let i = e.a; i < e.z; i++) v = v * 256 + d.getUint8(i); return v; };
  const reale = (d, e) => e.z - e.a === 4 ? d.getFloat32(e.a) : e.z - e.a === 8 ? d.getFloat64(e.a) : 0;
  async function mkv(f) {
    const t = await pezzo(f, 0, 4096); let a = -1; for (const e of elementi(t, 0, t.byteLength)) if (e.k === 0x18538067) { a = e.a; break; }
    if (a < 0) return { no: 'il file è incompleto o rovinato' }; const o = { contenitore: 'MKV', audio: [], secondi: 0 }; let tracce = false;
    for (let g = 0; g < 200 && a < f.size; g++) {
      const h = await pezzo(f, a, 12), i = vint(h, 0, true), l = i && vint(h, i.n); if (!l) break; const s = a + i.n + l.n;
      if (i.v === 0x1F43B675) break; /* cominciano le immagini */
      if (i.v === 0x1549A966 || i.v === 0x1654AE6B) {
        if (l.v > L) return { no: 'l\'indice del film è troppo grande' }; const d = await pezzo(f, s, l.v);
        if (i.v === 0x1549A966) { let scala = 1e6, dur = 0; for (const e of elementi(d, 0, d.byteLength)) { if (e.k === 0x2AD7B1) scala = intero(d, e); if (e.k === 0x4489) dur = reale(d, e); } o.secondi = dur * scala / 1e9; }
        else { tracce = true; for (const e of elementi(d, 0, d.byteLength)) if (e.k === 0xAE) {
          let tipo = 0, nome = '', priv = null, v = { bit: 8, croma: 1, gira: 0 };
          for (const x of elementi(d, e.a, e.z)) { if (x.k === 0x83) tipo = intero(d, x); if (x.k === 0x86) nome = testo(d, x.a, x.z - x.a).replace(/\0+$/, ''); if (x.k === 0x63A2) priv = x; if (x.k === 0x23E383) v.ips = 1e9 / intero(d, x); if (x.k === 0xE0) for (const y of elementi(d, x.a, x.z)) { if (y.k === 0xB0) v.w = intero(d, y); if (y.k === 0xBA) v.h = intero(d, y); } }
          if (tipo === 2) o.audio.push(nome); if (tipo === 1 && !o.video) { v.codec = nome; if (priv && nome === 'V_MPEG4/ISO/AVC' && priv.z - priv.a > 4) v = { ...v, ...avcC(d, priv.a) }; if (priv && nome === 'V_MPEGH/ISO/HEVC' && priv.z - priv.a > 18) v = { ...v, ...hvcC(d, priv.a) }; o.video = v; }
        } }
      }
      if (tracce && o.secondi || l.v === Infinity) break; a = s + l.v;
    }
    return tracce ? o : { no: 'non trovo le tracce del film' };
  }

  const NOMI = { 'dvh1': 'Dolby Vision', 'dvhe': 'Dolby Vision', 'av01': 'AV1', 'V_AV1': 'AV1', 'vp09': 'VP9', 'V_VP9': 'VP9', 'V_VP8': 'VP8', 'apcn': 'ProRes', 'apch': 'ProRes', 'apcs': 'ProRes', 'apco': 'ProRes' };
  const SI = /^(mp4a|\.mp3|ac-3|ec-3|alac|sowt|twos|lpcm|ipcm|Opus|fLaC|A_AAC.*|A_AC3|A_EAC3|A_OPUS|A_VORBIS|A_FLAC|A_MPEG\/L[23]|A_DTS|A_PCM\/INT\/LIT)$/;
  function giudica(o) {
    o.avvisi = []; const v = o.video; if (o.no) return o; o.no = '';
    if (!v) o.no = 'dentro non c\'è un video';
    else if (v.codec !== 'H.264' && v.codec !== 'HEVC') o.no = `è in ${NOMI[v.codec] || v.codec}, che il chip non legge. Servono H.264 o HEVC`;
    else if (v.bit > 8) o.no = `è a ${v.bit} bit (di solito vuol dire HDR) e il chip legge solo 8 bit. Su iPhone prova a sceglierlo di nuovo da Foto, con Opzioni e poi il formato più compatibile`;
    else if (v.croma !== 1) o.no = 'ha un formato dei colori che il chip non legge';
    else if (Math.max(v.w, v.h) > 1920 || Math.min(v.w, v.h) > 1088) o.no = `è ${v.w}×${v.h}: il chip arriva a 1920×1080`;
    if (o.no) return o;
    if (v.ips > 31) o.avvisi.push(`Ha ${Math.round(v.ips)} immagini al secondo: potrebbe andare a scatti.`);
    if (v.gira) o.avvisi.push('È un video girato: per ora sul muro esce ' + (v.gira === 180 ? 'capovolto.' : 'sdraiato.'));
    if (!o.audio.length) o.avvisi.push('È senza audio.'); else if (!o.audio.some(a => SI.test(a))) o.avvisi.push('L\'audio è in un formato che potrebbe restare muto.');
    return o;
  }
  async function esamina(f) {
    try { const d = await pezzo(f, 0, 12); if (d.byteLength < 12) return giudica({ no: 'il file è vuoto o rovinato' });
      if (d.getUint32(0) === 0x1A45DFA3) return giudica(await mkv(f));
      return giudica(/^(ftyp|moov|mdat|wide|free|skip|pnot)$/.test(testo(d, 4, 4)) ? await mp4(f) : { no: 'non è un MP4, MOV o MKV' });
    } catch (e) { if (e instanceof RangeError) return giudica({ no: 'il file è incompleto o rovinato' }); throw e; }
  }
  return { esamina };
})();
if (typeof module !== 'undefined') module.exports = Formato;
