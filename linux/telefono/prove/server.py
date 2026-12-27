"""server.py [porta] [--rete] [--https CERTIFICATO.pem]: prova la pagina senza proiettore. Senza --rete risponde solo a questo PC; con --rete anche ai telefoni sul Wi-Fi di casa.
/ = la pagina, /griglia = la griglia da mostrare a schermo intero sul monitor e fotografare. I valori finiscono in una cartella temporanea. Ctrl+C per chiudere.
Con --https (certificato e chiave nello stesso file) la pagina puo' usare la fotocamera in diretta, se il telefono si fida del certificato.
Con LETTORE='programma argomenti' nell'ambiente parte anche ponte, e la scheda Film manda i film a quel programma."""
import ctypes, http.server, ipaddress, os, signal, ssl, subprocess, sys, tempfile
Q = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, Q + '/../pagina'); sys.dont_write_bytecode = True
import costruisci
rete = '--rete' in sys.argv; cert = sys.argv[sys.argv.index('--https') + 1] if '--https' in sys.argv else None; schema = 'https://' if cert else 'http://'; porta = next((int(a) for a in sys.argv[1:] if a.isdigit()), 8080)
T = os.environ.get('CARTELLA') or tempfile.mkdtemp(prefix='telefono-'); [os.makedirs(T + d, exist_ok=True) for d in ('/run', '/dati')]
subprocess.run(['gcc', '-O2', '-w', f'-DTEL_RUN="{T}/run"', f'-DTEL_DATI="{T}/dati"', '-o', T + '/telefono', Q + '/../proiettore/telefono.c', '-lm'], check=True)
punti = ''.join(f'<circle cx="{50 + 84 * i}" cy="{48 + 84 * j}" r="{24 if (i, j) in ((5, 3), (7, 3), (5, 2)) else 13}"/>' for i in range(12) for j in range(7))
GRIGLIA = f'<!doctype html><title>Griglia</title><style>body{{margin:0;background:#fff}}svg{{width:100vw;height:100vh}}</style><svg viewBox="0 0 1024 600">{punti}</svg>'.encode()
LETTORE = os.environ.get('LETTORE'); libc = None
if LETTORE:
    subprocess.run(['gcc', '-O2', '-Wall', *os.environ.get('CPONTE', '').split(), '-o', T + '/ponte', Q + '/../proiettore/ponte.c'], check=True)
    subprocess.run(['gcc', '-O2', '-w', '-shared', '-fPIC', '-Dstatic=', '-o', T + '/consegna.so', '-xc', Q + '/../proiettore/consegna.h'], check=True); libc = ctypes.CDLL(T + '/consegna.so')
class S(http.server.BaseHTTPRequestHandler):
    timeout = 10
    def ok(s):
        ip = ipaddress.ip_address(s.client_address[0]); h = s.headers.get('Host', ''); o = s.headers.get('Origin')
        nome = h.rsplit(':', 1)[0]
        try: giusto = ipaddress.ip_address(nome).is_private
        except ValueError: giusto = nome == 'localhost'
        return ip.is_private and giusto and (o is None or o == schema + h)
    def manda(s, k, b, t='text/plain; charset=utf-8'):
        s.send_response(k); s.send_header('Content-Type', t); s.send_header('Content-Length', str(len(b))); s.send_header('Cache-Control', 'no-store'); s.send_header('X-Frame-Options', 'SAMEORIGIN'); s.end_headers(); s.wfile.write(b)
    def consegna(s): # come fara' il servizio web vero: passa la connessione a ponte e la dimentica
        r = s.raw_requestline + ''.join(f'{k}: {v}\r\n' for k, v in s.headers.items()).encode('latin1') + b'\r\n'
        if not libc or libc.consegna((T + '/video.sock').encode(), s.connection.fileno(), r, ctypes.c_size_t(len(r))): return s.manda(503, b'manca il lettore')
        s.close_connection = True; s.server.date.add(s.connection)
    def do_GET(s):
        if s.path == '/video': return s.consegna()
        if not s.ok(): return s.manda(403, b'no')
        p = {'/': costruisci.pagina, '/griglia': lambda: GRIGLIA}.get(s.path)
        return s.manda(200, p(), 'text/html; charset=utf-8') if p else s.manda(404, b'non trovato')
    def do_POST(s):
        n = s.headers.get('Content-Length', ''); n = int(n) if n.isdigit() else -1
        if not s.ok() or not s.path.startswith('/telefono/') or not 0 <= n <= 600: return s.manda(403, b'no')
        b = s.rfile.read(n)
        if b'\0' in b: return s.manda(400, b'no')
        r = subprocess.run([T + '/telefono', s.path[10:], b.decode('latin1')], capture_output=True); s.manda({0: 200, 1: 400}.get(r.returncode, 500), r.stdout.strip())
    def log_message(s, *a): pass
class V(http.server.ThreadingHTTPServer):
    daemon_threads = True; date = set()
    def shutdown_request(self, r): # una connessione consegnata si chiude soltanto: shutdown la toglierebbe anche a ponte
        if r in self.date: self.date.discard(r); r.close()
        else: super().shutdown_request(r)
if __name__ == '__main__':
    signal.signal(signal.SIGTERM, lambda *a: sys.exit(0))
    ponte = LETTORE and subprocess.Popen([T + '/ponte', '-web', T + '/video.sock', '-film', T + '/film.sock', '-chiavetta', T + '/usb', '--', *LETTORE.split()], env={**os.environ, 'FILM': T + '/film.sock'})
    v = V(('0.0.0.0' if rete else '127.0.0.1', porta), S)
    if cert: x = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER); x.load_cert_chain(cert); v.socket = x.wrap_socket(v.socket, server_side=True, do_handshake_on_connect=False)
    print(f'Apri {schema}{"INDIRIZZO-DI-QUESTO-PC" if rete else "127.0.0.1"}:{porta}/#prova   griglia: {schema}127.0.0.1:{porta}/griglia', flush=True)
    try: v.serve_forever()
    except KeyboardInterrupt: pass
    finally: ponte and ponte.terminate()
