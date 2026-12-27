/* prova la pagina in un browser vero, senza HTTPS, con foto e video finti. Uso: pagina.js CARTELLA INDIRIZZO (serve playwright) */
const { chromium } = require('playwright'), fs = require('fs'), D = process.argv[2], U = process.argv[3], G = require('../pagina/geometria.js'), assert = require('assert');
const file = n => { try { return fs.readFileSync(D + '/' + n, 'utf8').trim(); } catch (e) { return null; } };
(async () => {
  const b = await chromium.launch({ executablePath: process.env.CHROME || '/usr/bin/google-chrome', args: ['--no-sandbox'] }), c = await b.newContext({ viewport: { width: 390, height: 844 }, deviceScaleFactor: 2, hasTouch: true }), p = await c.newPage(), errori = []; p.on('pageerror', e => errori.push(String(e))); p.on('console', m => m.type() === 'error' && errori.push(m.text()));
  const testo = (s, r) => p.waitForFunction(([s, r]) => new RegExp(r).test(document.querySelector(s).textContent), [s, r], { timeout: 45000 }), foto = async (s, f) => { await p.waitForSelector(s + ':enabled', { state: 'attached' }); await p.setInputFiles(s, D + '/' + f); };
  const scene = JSON.parse(fs.readFileSync(D + '/scene1.json'));
  await p.goto(U + '/#prova'); assert.equal(await p.evaluate(() => isSecureContext), false, 'la prova deve girare senza HTTPS');
  await foto('#v-foto', scene[0].foto[0].nome); await testo('#v-esito', 'FOTO OK'); assert(/84 punti|8\d punti/.test(await p.textContent('#v-esito')));
  await foto('#v-video', 'rumore.mov'); await testo('#v-esito', 'VIDEO OK'); console.log((await p.textContent('#v-esito')).trim()); await p.screenshot({ path: D + '/s-prova.png' });
  /* trapezio su tre scene */
  let peggio = 0;
  for (let z = 0; z < 3; z++) {
    await p.click('#menu [data-k=trapezio]'); await p.click('#t-griglia'); await p.waitForFunction(() => !document.querySelector('#t-scatta').classList.contains('no')); assert.equal(file('run/schermata'), 'griglia');
    for (let k = 0; k < 3; k++) { await foto('#t-scatta input', scene[z].foto[k].nome); await testo('#t-esito', 'Vista|Fatto|serve|Non torna|rifare'); await p.waitForFunction(() => /Fatto/.test(document.querySelector('#t-esito').textContent) || !document.querySelector('#t-scatta').classList.contains('no')); if (await p.isVisible('#t-fine')) break; }
    const e = await p.textContent('#t-esito'); assert(/Fatto/.test(e), e); for (let k = 0; k < 40 && file('run/schermata'); k++) await p.waitForTimeout(50); assert.equal(file('run/schermata'), null, 'la griglia resta accesa');
    const v = file('run/trapezio').split(' ').map(Number), q = [0, 2, 4, 6].map(i => [v[i], v[i + 1]]).map(G.muro({ ...scene[z].ottiche, k1: 0 }, scene[z].n)); for (let i = 0; i < 4; i++) { const a = q[(i + 3) % 4], d = q[(i + 1) % 4], u = [a[0] - q[i][0], a[1] - q[i][1]], w = [d[0] - q[i][0], d[1] - q[i][1]]; peggio = Math.max(peggio, Math.abs(90 - Math.acos((u[0] * w[0] + u[1] * w[1]) / Math.hypot(...u) / Math.hypot(...w)) * 180 / Math.PI)); }
    if (!z) { console.log(e); await p.screenshot({ path: D + '/s-trapezio.png', fullPage: true }); const prima = file('run/trapezio'); await p.fill('#t-zoom', '80'); await p.dispatchEvent('#t-zoom', 'change'); await p.waitForTimeout(300); assert.notEqual(file('run/trapezio'), prima); }
    if (z === 2) { const f = file('run/trapezio'); await p.locator('#t-svg').scrollIntoViewIfNeeded(); const r = await p.locator('#t-svg circle').first().boundingBox(); await p.mouse.move(r.x + r.width / 2, r.y + r.height / 2); await p.mouse.down(); await p.mouse.move(r.x + r.width / 2 + 15, r.y + r.height / 2 + 12, { steps: 3 }); await p.mouse.up(); await p.waitForTimeout(300); assert.notEqual(file('run/trapezio'), f, 'angolo non trascinato'); }
    await p.click('#t-tieni');
  }
  console.log(`trapezio dalla pagina: errore peggiore ${peggio.toFixed(2)} gradi`); assert(peggio < 1.5);
  await p.click('#menu [data-k=colore]'); await p.click('#c-bianco'); await foto('#c-foto', 'muro.jpg'); await testo('#c-esito', 'Tocca il foglio'); const t = await p.locator('#c-tela').boundingBox();
  for (const [x, y] of [[.5, .5], [.36, .5], [.64, .5], [.5, .25]]) await p.locator('#c-tela').click({ position: { x: t.width * x, y: t.height * y } });
  await testo('#c-esito', 'Rosso'); console.log(await p.textContent('#c-esito')); await p.screenshot({ path: D + '/s-colore.png', fullPage: true }); await p.click('#c-applica'); await p.waitForTimeout(300); const g = file('run/colore').split(' ').map(Number); assert(g[0] === 75 && Math.abs(g[1] - 75) < 1 && g[2] >= 99, g.join());
  await p.click('#menu [data-k=suono]'); await p.click('[data-preset=voci]'); await p.waitForTimeout(200); assert(/2800/.test(file('run/suono')));
  const scelta = p.waitForEvent('filechooser'); await p.click('#s-video'); await (await scelta).setFiles(D + '/rumore.mov'); await p.waitForTimeout(200); assert.equal(file('run/hdmi.rumore'), '1');
  await p.waitForFunction(() => !document.querySelector('#s-fine').hidden || /rifare/.test(document.querySelector('#s-esito').textContent), null, { timeout: 60000 }); console.log(await p.textContent('#s-esito')); await p.click('#s-applica'); await p.waitForTimeout(300); const su = file('run/suono'); console.log('  ' + su); assert(/A 1[5-9]\d|A 2\d\d/.test(su)); const picco = su.split(';').filter(q => q[0] === 'P').map(q => q.split(' ').map(Number)); assert(picco.some(q => q[1] > 700 && q[1] < 1150 && q[2] < -4), 'manca il taglio a 900 Hz'); await p.screenshot({ path: D + '/s-suono.png', fullPage: true });
  await p.click('#menu [data-k=posizioni]'); await p.fill('#p-nome', 'Salotto'); await p.click('#p-salva'); await testo('#p-elenco', 'Salotto'); await p.fill('#p-nome', '../x'); await p.click('#p-salva'); await testo('#stato', 'nome non valido'); await p.screenshot({ path: D + '/s-posizioni.png' });
  await p.click('#menu [data-k=trapezio]'); await p.click('#t-zero'); await p.waitForTimeout(300); assert.equal(file('run/trapezio'), null); await p.click('#menu [data-k=posizioni]'); await p.click('#p-elenco .si'); await p.waitForTimeout(300); assert(file('run/trapezio'));
  await p.click('#menu [data-k=fuoco]'); await p.click('#f-mostra'); await p.waitForTimeout(200); assert.equal(file('run/schermata'), 'fuoco'); await p.click('#menu [data-k=suono]'); await p.waitForTimeout(300); assert.equal(file('run/schermata'), null, 'cambiando scheda la schermata si spegne');
  const attesi = errori.filter(e => !/400|404/.test(e)); assert.deepEqual(attesi, []); await b.close(); console.log('OK pagina');
})().catch(e => { console.error('MALE pagina:', e); process.exit(1); });
