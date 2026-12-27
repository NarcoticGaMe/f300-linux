/* la scheda Film in un browser vero, senza HTTPS, con ponte e il lettore di prova. Uso: film-pagina.js CARTELLA-FILM CARTELLA-FORMATI INDIRIZZO (serve playwright) */
const { chromium } = require('playwright'), assert = require('assert'), [, , D, F, U] = process.argv;
(async () => {
  const b = await chromium.launch({ executablePath: process.env.CHROME || '/usr/bin/google-chrome', args: ['--no-sandbox', '--no-proxy-server'] }), nuova = async () => { const c = await b.newContext({ viewport: { width: 390, height: 844 }, deviceScaleFactor: 2, hasTouch: true, isMobile: true }), p = await c.newPage(); p.on('pageerror', e => errori.push(String(e))); await p.goto(U + '/#film'); return p; }, errori = [];
  const p = await nuova(), testo = (q, s, r) => q.waitForFunction(([s, r]) => new RegExp(r).test(document.querySelector(s).textContent), [s, r], { timeout: 20000 });
  assert.equal(await p.evaluate(() => isSecureContext), false, 'la prova deve girare senza HTTPS');
  for (const [f, r] of [['c.mov', '10 bit'], ['g.mp4', '3840×2160'], ['m.webm', 'VP9']]) { await p.setInputFiles('#g-file', F + '/' + f); await testo(p, '#g-esame', r); assert(await p.isHidden('#g-via')); }
  await p.screenshot({ path: D + '/s-no.png' });
  await p.setInputFiles('#g-file', D + '/coda.mp4'); await testo(p, '#g-esame', 'H.264 1280×720, 40 secondi'); await p.tap('#g-via'); await testo(p, '#g-esito', 'Il film va'); assert(await p.evaluate(() => [...document.querySelectorAll('video')].some(v => !v.paused)), 'il filmino che tiene sveglio non va');
  await p.waitForTimeout(1500); console.log('  ' + await p.textContent('#g-numeri')); await p.screenshot({ path: D + '/s-va.png' });
  /* un secondo telefono */
  const q = await nuova(); await q.setInputFiles('#g-file', D + '/testa.mp4'); await q.waitForSelector('#g-via:not([hidden])'); await q.tap('#g-via'); await testo(q, '#g-esito', 'Un altro telefono');
  /* cambiare scheda della pagina non ferma il film */
  await p.tap('#menu [data-k=suono]'); await p.waitForTimeout(500); await p.tap('#menu [data-k=film]'); await testo(p, '#g-esito', 'Il film va');
  await p.tap('#g-ferma'); await testo(p, '#g-esito', 'Film fermato'); assert.equal(await p.evaluate(() => document.querySelectorAll('video').length), 0);
  /* ora il secondo puo' */
  await q.tap('#g-via'); await testo(q, '#g-esito', 'Il film va'); await q.close(); /* chiude la pagina: il posto si libera */
  await p.waitForSelector('#g-via:not([hidden])'); await p.setInputFiles('#g-file', F + '/a.mp4'); await testo(p, '#g-esame', '1 secondi'); await p.tap('#g-via'); await testo(p, '#g-esito', 'Film finito');
  assert.deepEqual(errori, []); await b.close(); console.log('OK pagina dei film');
})().catch(e => { console.error('MALE pagina dei film:', e); process.exit(1); });
