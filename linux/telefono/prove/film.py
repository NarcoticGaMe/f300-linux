"""film.py [CARTELLA]: prova l'invio dei film senza proiettore. Un telefono finto parla con ponte vero, e il lettore di prova confronta quello che
decodifica con lo stesso film letto dal disco. Servono gcc, ffmpeg e le librerie di sviluppo di FFmpeg."""
import base64, hashlib, json, os, random, re, select, signal, socket, struct, subprocess, sys, tempfile, threading, time
Q = os.path.dirname(os.path.abspath(__file__)); T = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp(prefix='film-'); os.makedirs(T, exist_ok=True)
GRUPPO = int(sys.argv[2]) if len(sys.argv) > 2 else 0 # 0 = prepara tutto e poi lancia insieme gli altri
R = f'{T}/g{GRUPPO}'; os.makedirs(R, exist_ok=True); S = socket; male = 0
def dice(nome, ok, extra=''):
    global male; male += not ok; print(('OK   ' if ok else 'MALE ') + nome + (f': {extra}' if extra else ''), flush=True)
def sh(*a, **k): return subprocess.run(a, check=True, capture_output=True, text=True, **k).stdout

# ---------- film finti ----------
def film(nome, sec, *a, w=1280, h=720):
    p = f'{T}/{nome}'
    if not os.path.exists(p): sh('ffmpeg', '-v', 'error', '-f', 'lavfi', '-i', f'testsrc2=s={w}x{h}:r=25:d={sec}', '-f', 'lavfi', '-i', f'sine=440:r=48000:d={sec}', '-shortest', *a, p)
    return p
AAC = ('-c:a', 'aac'); X = ('-c:v', 'libx264', '-preset', 'ultrafast', '-pix_fmt', 'yuv420p')
FILM = {
    'coda.mp4': film('coda.mp4', 40, *X, '-b:v', '16M', '-minrate', '16M', '-bufsize', '16M', *AAC),  # indice in fondo, come li fanno i telefoni
    'testa.mp4': film('testa.mp4', 20, *X, *AAC, '-movflags', '+faststart'),
    'film.mkv': film('film.mkv', 40, *X, '-b:v', '12M', '-minrate', '12M', '-bufsize', '12M', '-c:a', 'ac3'),
    'hevc.mov': film('hevc.mov', 10, '-c:v', 'libx265', '-preset', 'ultrafast', '-x265-params', 'log-level=error', '-pix_fmt', 'yuv420p', '-tag:v', 'hvc1', *AAC),
}
# un film dal contenuto oltre i 4 GB: buco vuoto in testa al file, indice in fondo
def oltre4giga():
    p = T + '/oltre.mp4'
    if os.path.exists(p): return p
    d = open(FILM['testa.mp4'], 'rb').read(); a = 0; pezzi = {}
    while a < len(d): n = struct.unpack('>I', d[a:a + 4])[0] or len(d) - a; pezzi[d[a + 4:a + 8]] = (a, n); a += n
    G = 5 * 2 ** 30; m0, mn = pezzi[b'mdat']; o0, on = pezzi[b'moov']; moov = bytearray(d[o0:o0 + on])
    ft = d[:pezzi[b'ftyp'][1]]; nuovo = len(ft) + 16 + G; sposta = nuovo - (m0 + 8)
    # stco (32 bit) -> co64, e tutte le scatole che lo contengono si allungano
    def rifai(b):
        o = bytearray(); i = 0
        while i < len(b):
            n = struct.unpack('>I', b[i:i + 4])[0]; k = bytes(b[i + 4:i + 8]); c = b[i + 8:i + n]
            if k in (b'trak', b'mdia', b'minf', b'stbl'): c = rifai(c)
            if k == b'stco': q = struct.unpack('>I', c[4:8])[0]; c = c[:8] + b''.join(struct.pack('>Q', x + sposta) for x in struct.unpack(f'>{q}I', c[8:8 + 4 * q])); k = b'co64'
            o += struct.pack('>I', len(c) + 8) + k + c; i += n
        return o
    c = rifai(moov[8:]); moov = struct.pack('>I', len(c) + 8) + b'moov' + c
    with open(p, 'wb') as f:
        f.write(ft + struct.pack('>I4sQ', 1, b'mdat', 16 + G + mn - 8)); f.seek(nuovo); f.write(d[m0 + 8:m0 + mn]); f.write(moov)
    return p
FILM['oltre.mp4'] = oltre4giga()

f = FILM['coda.mp4']

# ---------- programmi ----------
if not GRUPPO:
  sh('gcc', '-O1', '-g', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined', '-fno-sanitize-recover=undefined', '-DPERSO=6', '-DMUTO=3', '-o', T + '/ponte', Q + '/../proiettore/ponte.c')
  sh('gcc', '-O2', '-Wall', '-o', T + '/lettore', Q + '/lettore.c', *sh('pkg-config', '--cflags', '--libs', 'libavformat', 'libavcodec', 'libavutil').split())
  sh('gcc', '-O2', '-w', '-shared', '-fPIC', '-Dstatic=', '-o', T + '/consegna.so', '-xc', Q + '/../proiettore/consegna.h')
  g = [subprocess.Popen([sys.executable, '-I', os.path.abspath(__file__), T, str(i)]) for i in range(1, 8)]; m = sum(x.wait() != 0 for x in g); print('TUTTO OK' if not m else f'{m} gruppi MALE'); sys.exit(m > 0)
import ctypes; libc = ctypes.CDLL(T + '/consegna.so')
class Ponte:
    def __init__(s, *lettore):
        s.uscita = f'{R}/uscita-{random.random()}'; s.err = open(R + '/ponte.err', 'w+')
        s.p = subprocess.Popen([T + '/ponte', '-web', R + '/video.sock', '-film', R + '/film.sock', '-chiavetta', R + '/usb', '--', 'sh', '-c', f'exec "$@" > {s.uscita} 2> {s.uscita}.err', 'x', *(lettore or (T + '/lettore',))], env={**os.environ, 'FILM': R + '/film.sock'}, stderr=s.err)
        s.ascolta = S.create_server(('127.0.0.1', 0)); s.porta = s.ascolta.getsockname()[1]
        for _ in range(100):
            if os.path.exists(R + '/film.sock'): break
            time.sleep(.02)
    def attacca(s, testa=None, spezza=0):
        """connessione TCP vera, consegnata a ponte come fara' il servizio web"""
        c = S.create_connection(('127.0.0.1', s.porta)); d, _ = s.ascolta.accept(); h = f'127.0.0.1:{s.porta}'
        r = (testa or 'GET /video HTTP/1.1\r\nHost: {h}\r\nOrigin: http://{h}\r\nConnection: Upgrade\r\nUpgrade: websocket\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n').replace('{h}', h).encode('latin1')
        n = spezza or len(r); assert libc.consegna((R + '/video.sock').encode(), d.fileno(), r[:n], ctypes.c_size_t(n)) == 0; d.close()
        if spezza: time.sleep(.1); c.sendall(r[n:])
        c.settimeout(10); return c
    def memoria(s): return int(re.search(r'VmRSS:\s+(\d+)', open(f'/proc/{s.p.pid}/status').read())[1]) / 1024
    def letto(s): return open(s.uscita).read().strip()
    def chiudi(s):
        s.p.terminate(); r = s.p.wait(15); s.ascolta.close(); s.err.seek(0); e = s.err.read()
        return r == 0 and 'ERROR' not in e and 'runtime error' not in e and not os.path.exists(R + '/video.sock'), e[-1500:]
def risposta(c):
    b = b''
    try:
        while b'\r\n\r\n' not in b:
            x = c.recv(1)
            if not x: break
            b += x
    except OSError: pass
    return b.decode('latin1')
def quadro(op, d, fin=1, masc=True, rsv=0):
    n = len(d); h = bytes([fin << 7 | rsv << 4 | op]); m = 128 if masc else 0
    h += bytes([m | n]) if n < 126 else bytes([m | 126]) + struct.pack('>H', n) if n < 65536 else bytes([m | 127]) + struct.pack('>Q', n)
    if not masc: return h + d
    k = random.randbytes(4); z = (k * (n // 4 + 1))[:n]
    return h + k + (int.from_bytes(d, 'big') ^ int.from_bytes(z, 'big')).to_bytes(n, 'big')
def esatti(c, n):
    b = b''
    while len(b) < n:
        x = c.recv(n - len(b))
        if not x: raise EOFError
        b += x
    return b
def arriva(c):
    a, b = esatti(c, 2); return a & 15, esatti(c, b & 127)
class Telefono(threading.Thread):
    """la pagina, ridotta all'osso: manda i pezzi chiesti. banda in byte al secondo; a pezzetti = frammenti e pacchetti spezzati"""
    def __init__(s, ponte, file, banda=0, gettone=None, frammenti=False, via=None):
        super().__init__(daemon=True); s.p = ponte; s.f = open(file, 'rb'); s.n = os.path.getsize(file); s.banda = banda; s.g = gettone or random.randbytes(16).hex(); s.fr = frammenti; s.via = via
        s.fine = None; s.mandati = 0; s.stati = []; s.chiesti = []; s.fermo = threading.Event(); s.c = ponte.attacca(); assert '101' in risposta(s.c); s.c.sendall(quadro(1, f'apri {s.n} {s.g}'.encode())); s.start()
    def run(s):
        try:
            while True:
                op, d = arriva(s.c)
                if op == 9: s.c.sendall(quadro(10, d)); continue
                if op == 8: break
                k, *a = d.decode().split()
                if k == 'stato': s.stati.append((time.time(), a[0], int(a[1])))
                elif k == 'pezzo':
                    da, n = map(int, a); s.chiesti.append(da)
                    if s.via and s.mandati >= s.via: s.c.close(); s.fine = 'sparito'; return
                    s.f.seek(da); m = struct.pack('>Q', da) + s.f.read(n); assert len(m) == n + 8
                    if s.fermo.is_set(): s.fine = 'muto'; return
                    if s.fr: q = quadro(2, m[:3], 0) + quadro(9, b'ciao') + quadro(0, m[3:70000], 0) + quadro(0, b'', 0) + quadro(0, m[70000:])
                    else: q = quadro(2, m)
                    if s.banda:
                        for i in range(0, len(q), 16384): t = time.time(); s.c.sendall(q[i:i + 16384]); time.sleep(max(0, 16384 / s.banda - (time.time() - t)))
                    else: s.c.sendall(q)
                    s.mandati += n
                else: s.fine = ' '.join([k] + a)
        except (OSError, EOFError, ValueError) as e: s.fine = s.fine or f'caduto {type(e).__name__}'
    def aspetta(s, n=90): s.join(n); return s.fine
def impronta(f, *a): return sh(T + '/lettore', *a, f).strip()

# ---------- 1. il film che arriva e' identico ----------
if GRUPPO in (1, 6):
    for n, f in list(FILM.items())[GRUPPO == 6::2]:
        for a in ((), ('-salti',)):
            p = Ponte(T + '/lettore', *a); t = Telefono(p, f, frammenti=n == 'testa.mp4'); e = t.aspetta(); m = p.memoria() if p.p.poll() is None else 0; atteso = impronta(f, *a); q, err = p.chiudi()
            salti = re.findall(r'dopo (\d+) ms', open(p.uscita + '.err').read())
            dice(f'{n} {"con salti" if a else "intero"}', e == 'fine 0' and p.letto() == atteso and q, f'{p.letto()}, mandati {t.mandati / 1e6:.0f} di {t.n / 1e6:.0f} MB' + (f', salto peggiore {max(map(int, salti))} ms' if salti else '') + ('' if e == 'fine 0' and q else f' {e} atteso {atteso} {err}'))

# ---------- 2. Wi-Fi lento: 4 MB/s, il film ne chiede 2 ----------
if GRUPPO == 2:
    p = Ponte(T + '/lettore', '-tempo', '-quanti', '500'); t = Telefono(p, f, banda=4e6); time.sleep(12); mem = p.memoria(); e = t.aspetta(); r = open(p.uscita + '.err').read(); q, _ = p.chiudi()
    lunga = int(re.search(r'lunga (\d+)', r)[1]); dice('Wi-Fi a 4 MB/s, film da 2 MB/s', e == 'fine 0' and q and lunga < 1500 and max(s[2] for s in t.stati) > 5e6, f'attesa piu\' lunga {lunga} ms, scorta fino a {max(s[2] for s in t.stati) / 1e6:.0f} MB')
    p = Ponte(T + '/lettore', '-tempo', '-quanti', '250'); t = Telefono(p, f, banda=1e6); e = t.aspetta(); q, _ = p.chiudi(); dice('Wi-Fi piu\' lento del film: lo dice e arriva in fondo', e == 'fine 0' and q and any(s[1] == 'attesa' for s in t.stati))
    p = Ponte(R + '/../lettore', '-salti'); t = Telefono(p, f, banda=4e6); e = t.aspetta(); q, _ = p.chiudi(); v = re.findall(r'dopo (\d+) ms', open(p.uscita + '.err').read()); dice('salti con il Wi-Fi a 4 MB/s', e == 'fine 0' and q and p.letto() == impronta(f, '-salti'), 'prima immagine dopo ' + ', '.join(v) + ' ms')

# ---------- 3. il telefono sparisce e torna ----------
if GRUPPO == 3:
    p = Ponte(); t = Telefono(p, f, via=20e6); t.aspetta(); time.sleep(2); u = Telefono(p, f, gettone=t.g); e = u.aspetta(); q, _ = p.chiudi(); dice('connessione caduta e ripresa', t.fine == 'sparito' and e == 'fine 0' and p.letto() == impronta(f) and q, p.letto())
    p = Ponte(T + '/lettore', '-tempo'); t = Telefono(p, f); time.sleep(1.5); t.fermo.set(); t.aspetta(); time.sleep(4); u = Telefono(p, f); u2 = Telefono(p, f, gettone=t.g) if u.aspetta(3) == 'occupato' else None; q = p.p.poll() is None; time.sleep(1); p.chiudi()
    dice('telefono addormentato (nessuna chiusura): dopo il silenzio il posto e\' libero', t.fine == 'muto' and u.fine != 'occupato' and q, u.fine or '')
    p = Ponte(T + '/lettore', '-tempo'); t = Telefono(p, f, via=5e6); t.aspetta(); a = time.time()
    while p.letto() == '' and time.time() - a < 60 and subprocess.run(['pgrep', '-P', str(p.p.pid)], capture_output=True).stdout: time.sleep(.2)
    s = time.time() - a; q, _ = p.chiudi(); dice('telefono sparito per sempre: il film si chiude', q and 4 < s < 14, f'dopo {s:.0f} s (nella prova il limite e\' 6)')

# ---------- 4. fermare, due telefoni, lettore che muore ----------
if GRUPPO == 4:
    def figli(p): return subprocess.run(['pgrep', '-P', str(p.p.pid)], capture_output=True).stdout
    p = Ponte(T + '/lettore', '-tempo'); t = Telefono(p, f); time.sleep(1); u = Telefono(p, f); u.aspetta(5); t.c.sendall(quadro(1, b'ferma')); e = t.aspetta(5); time.sleep(1); q = figli(p) == b''; m = p.memoria()
    dice('due telefoni e pulsante Ferma', u.fine == 'occupato' and e == 'fine -1' and q, f'{u.fine}, {e}, memoria dopo {m:.0f} MB (con i controlli della prova)')
    u = Telefono(p, FILM['testa.mp4']); time.sleep(1); u.c.sendall(quadro(1, b'ferma')); dice('subito un altro film', u.aspetta(5) == 'fine -1'); q, err = p.chiudi(); dice('chiusura pulita', q, '' if q else err)
    for cod, cmd in ((10, 'exit 10'), (127, 'exec /non/esiste'), (139, 'kill -SEGV $$')): p = Ponte('sh', '-c', cmd); t = Telefono(p, f); e = t.aspetta(5); q, _ = p.chiudi(); dice(f'il lettore esce con {cod}', e == f'fine {cod}' and q, e)
    p = Ponte('sh', '-c', 'trap "" TERM; while :; do sleep 1; done'); t = Telefono(p, f); time.sleep(.5); t.c.sendall(quadro(1, b'ferma')); t.aspetta(5); u = Telefono(p, f); a = u.aspetta(5); time.sleep(6); q = figli(p) == b''; p.chiudi(); dice('lettore che non vuole chiudersi', a == 'aspetta' and q, a)

# ---------- 5. ospiti maleducati ----------
if GRUPPO == 5:
    p = Ponte(T + '/lettore', '-tempo'); buono = 'GET /video HTTP/1.1\r\nHost: {h}\r\nOrigin: http://{h}\r\nUpgrade: websocket\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n'
    c = p.attacca(spezza=40); r = risposta(c); dice('stretta di mano dell\'esempio della RFC 6455, spezzata', '101' in r and 's3pPLMBiTxaQ9kYGzzhZRbK+xOo=' in r); c.close()
    no = {'altro sito': buono.replace('http://{h}', 'http://cattivo.example'), 'nome al posto dell\'indirizzo': buono.replace('{h}', 'cattivo.example'), 'senza Origin': buono.replace('Origin: http://{h}\r\n', ''), 'Origin doppio': buono.replace('Origin', 'Origin: http://{h}\r\nOrigin', 1), 'Host doppio': buono.replace('Host', 'Host: a\r\nHost', 1),
          'altro percorso': buono.replace('/video', '/altro'), 'POST': buono.replace('GET', 'POST'), 'senza Upgrade': buono.replace('Upgrade: websocket\r\n', ''), 'chiave corta': buono.replace('dGhlIHNhbXBsZSBub25jZQ==', 'abc'), 'intestazione enorme': buono.replace('\r\n\r\n', '\r\nX: ' + 'a' * 3900 + '\r\n\r\n').replace('X: ', 'X: ' + 'b' * 100), 'zero in mezzo': buono.replace('Upgrade: ', '\0Upgrade: ')}
    r = {k: (risposta(p.attacca(v)) or ' vuota').split(' ')[1] for k, v in no.items()}; dice('richieste rifiutate', all(v in ('400', '403', 'vuota') for v in r.values()), ' '.join(f'{k}={v}' for k, v in r.items()))
    def dopo(*q):
        c = p.attacca(); risposta(c); c.settimeout(8)
        try:
            for x in q: c.sendall(x)
            while c.recv(4096): pass
            return True
        except (ConnectionResetError, BrokenPipeError): return True
        except S.timeout: return False
    G = 'ab' * 16; A = quadro(1, f'apri 1000000 {G}'.encode()); brutti = [
        [quadro(1, b'apri 10 ab', masc=False)], [quadro(1, b'x', rsv=4)], [quadro(3, b'x')], [quadro(9, b'x' * 126)], [quadro(9, b'x', fin=0)], [quadro(0, b'x')], [quadro(1, b'apri', fin=0), quadro(1, b'x')], [quadro(1, b'a' * 127)], [quadro(1, b'boh')],
        [quadro(1, b'apri 0 ' + G.encode())], [quadro(1, b'apri -5 ' + G.encode())], [quadro(1, b'apri 99999999999999999999 ' + G.encode())], [quadro(1, b'apri 10 ' + G.encode()[:31])], [quadro(1, b'apri 10 ' + G.encode() + b' x')], [quadro(1, b'apri 10\0 ' + G.encode())], [quadro(2, b'\0' * 8 + b'x')], [b'\x82\xff' + b'\xff' * 8 + b'abcd'],
        [A, A], [A, quadro(2, b'\0' * 7)], [A, quadro(2, struct.pack('>Q', 1) + b'x' * 10)], [A, quadro(2, struct.pack('>Q', 2 ** 63) + b'x')], [A, quadro(2, struct.pack('>Q', 0) + b'x' * 10)], [A, quadro(2, struct.pack('>Q', 0) + b'x' * 262145)], [A, quadro(2, struct.pack('>Q', 786432) + b'x' * 262144)], [A, quadro(8, b'')], [quadro(8, b'')]]
    r = [dopo(*q) for q in brutti]; dice(f'{len(brutti)} messaggi sbagliati, tutti chiusi', all(r) and p.p.poll() is None, str([i for i, x in enumerate(r) if not x] or ''))
    rnd = random.Random(7)
    for i in range(300):
        c = p.attacca(); risposta(c); b = A + b''.join(quadro(rnd.choice([0, 1, 2, 2, 8, 9, 10, 5]), rnd.randbytes(rnd.choice([0, 1, 7, 8, 9, 125, 126, 3000])), rnd.randint(0, 1)) for _ in range(6)); b = bytearray(b)
        for _ in range(rnd.randint(0, 5)): b[rnd.randrange(len(b))] = rnd.randrange(256)
        try: c.sendall(b)
        except OSError: pass
        c.close()
    for i in range(100): # chi si finge lettore
        c = S.socket(S.AF_UNIX); c.connect(R + '/film.sock')
        try: c.sendall(rnd.randbytes(rnd.choice([3, 12, 40])))
        except OSError: pass
        c.close()
    tanti = [p.attacca('GET /vi') for _ in range(30)]; time.sleep(6); [c.close() for c in tanti]; time.sleep(1)
    for _ in range(20):
        t = Telefono(p, FILM['testa.mp4']); time.sleep(.6)
        if t.fine is None: break
    v = t.fine is None and t.mandati > 0; t.c.sendall(quadro(1, b'ferma')); t.aspetta(5); q, err = p.chiudi(); dice('300 messaggi a caso, 30 connessioni appese, poi un film normale', v and q, '' if v and q else f'{t.fine} {err}')

# ---------- 7. chiavetta ----------
if GRUPPO == 7:
    U = R + '/usb'; import shutil; shutil.rmtree(U, ignore_errors=True); [os.path.exists(U + x) and os.unlink(U + x) for x in ('.stato', '.chiesta')]; os.makedirs(U + '/Serie/Stagione 1/a/b/c/d')
    def metti(n, da=FILM['testa.mp4']): os.path.exists(U + '/' + n) or os.link(da, U + '/' + n)
    for n in ('Perché no? "già".mp4', 'Serie/Stagione 1/01.MKV', 'Serie/Stagione 1/a/b/03.mp4', 'Serie/Stagione 1/a/b/c/d/troppo sotto.mp4', '.nascosto.mp4', 'note.txt', 'a\ncapo.mp4', 'fine 0.mov'): metti(n)
    open(U.encode() + b'/latin\xe9.mp4', 'w').close(); os.symlink('/etc/passwd', U + '/fuori.mp4'); os.symlink('/etc', U + '/etc'); os.path.exists(R + '/usb-altra') or os.mkdir(R + '/usb-altra'); open(R + '/usb-altra/x.mp4', 'w').close()
    lungo = U + '/' + 'x' * 240; os.mkdir(lungo); open(lungo + '/' + 'y' * 200 + '.mp4', 'w').close()
    def chiede(p, m, n=6): # una domanda, tutte le risposte fino alla chiusura
        c = p.attacca(); risposta(c); c.settimeout(n); c.sendall(quadro(1, m.encode() if isinstance(m, str) else m)); o = []
        try:
            while True:
                a, l = esatti(c, 2); l = struct.unpack('>H', esatti(c, 2))[0] if l == 126 else l; d = esatti(c, l)
                if a & 15 == 1: o.append(d.decode())
                if a & 15 == 8: break
        except (OSError, EOFError): pass
        return o, c
    p = Ponte(T + '/lettore', '-tempo'); r, _ = chiede(p, 'elenco'); dice('senza chiavetta', r == ['elenco assente'] and os.path.exists(U + '.chiesta'), str(r))
    open(U + '.stato', 'w').write('pronta\n'); r, _ = chiede(p, 'elenco'); nomi = [x.split(' ', 2)[2] for x in r[:-1]]
    dice('elenco dei film', nomi == ['Perché no? "già".mp4', 'fine 0.mov', 'Serie/Stagione 1/01.MKV', 'Serie/Stagione 1/a/b/03.mp4'] and r[-1] == 'elenco pronta', str(nomi))
    r = {x: chiede(p, 'disco ' + x)[0] for x in ('', '../usb-altra/x.mp4', '/etc/passwd', 'fuori.mp4', 'etc/passwd', 'Serie/../../usb-altra/x.mp4', 'note.txt', 'Serie', 'manca.mp4', '..', './../usb.stato', 'a\ncapo.mp4', 'z' * 401 + '.mp4')}; dice('percorsi fuori dalla chiavetta', all(v in (['fine 12'], []) for v in r.values()) and p.letto() == '' if os.path.exists(p.uscita) else all(v in (['fine 12'], []) for v in r.values()), str(set(map(tuple, r.values()))))
    def apre(m): c = p.attacca(); risposta(c); c.sendall(quadro(1, m.encode())); return c
    c = apre('disco Perché no? "già".mp4'); x = arriva(c); c.close(); time.sleep(1.2); g = apre('guarda'); y = arriva(g); z, _ = chiede(p, 'guarda'); g.sendall(quadro(1, b'ferma'))
    w = b''
    while not w.startswith(b'fine'): w = arriva(g)[1]
    dice('film scelto, pagina chiusa e riaperta, fermato', x[1] == b'stato va 0' == y[1] and z == ['occupato'] and w == b'fine -1', f'{x[1]} {y[1]} {z} {w}'); time.sleep(.3)
    c = apre('disco fine 0.mov'); arriva(c); t = Telefono(p, FILM['testa.mp4']); a = t.aspetta(3); time.sleep(1); t = Telefono(p, FILM['testa.mp4']); time.sleep(1); b = t.fine; r, _ = chiede(p, 'disco fine 0.mov'); t.c.sendall(quadro(1, b'ferma')); t.aspetta(5); dice('dal film della chiavetta a quello del telefono', a == 'aspetta' and b is None and r == ['occupato'], f'{a} {b} {r}')
    time.sleep(.5); q, err = p.chiudi(); dice('chiusura pulita', q, '' if q else err)
    p = Ponte(); a = apre('disco Serie/Stagione 1/01.MKV'); w = b''
    while not w.startswith(b'fine'): w = arriva(a)[1]
    q, err = p.chiudi(); dice('film della chiavetta intero', w == b'fine 0' and p.letto() == impronta(FILM['testa.mp4']) and q, p.letto())
    for i in range(400): metti(f'tanti {i:03}.mp4')
    p = Ponte(); r, _ = chiede(p, 'elenco'); t = [apre('elenco') for _ in range(6)]; [x.close() for x in t]; time.sleep(1); v, _ = chiede(p, 'elenco'); q, err = p.chiudi(); dice('400 film e pagine che si chiudono a meta\'', len(r) == 301 and len(v) == 301 and q, f'elencati {len(r) - 1}')
sys.exit(male > 0)
