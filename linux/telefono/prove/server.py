"""server.py [porta] [--rete]: prova la pagina senza proiettore. Senza --rete risponde solo a questo PC; con --rete anche ai telefoni sul Wi-Fi di casa.
/ = la pagina, /griglia = la griglia da mostrare a schermo intero sul monitor e fotografare. I valori finiscono in una cartella temporanea. Ctrl+C per chiudere."""
import http.server, ipaddress, os, subprocess, sys, tempfile
Q = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, Q + '/../pagina'); sys.dont_write_bytecode = True
import costruisci
rete = '--rete' in sys.argv; porta = next((int(a) for a in sys.argv[1:] if a.isdigit()), 8080)
T = os.environ.get('CARTELLA') or tempfile.mkdtemp(prefix='telefono-'); [os.makedirs(T + d, exist_ok=True) for d in ('/run', '/dati')]
subprocess.run(['gcc', '-O2', '-w', f'-DTEL_RUN="{T}/run"', f'-DTEL_DATI="{T}/dati"', '-o', T + '/telefono', Q + '/../proiettore/telefono.c', '-lm'], check=True)
punti = ''.join(f'<circle cx="{50 + 84 * i}" cy="{48 + 84 * j}" r="{24 if (i, j) in ((5, 3), (7, 3), (5, 2)) else 13}"/>' for i in range(12) for j in range(7))
GRIGLIA = f'<!doctype html><title>Griglia</title><style>body{{margin:0;background:#fff}}svg{{width:100vw;height:100vh}}</style><svg viewBox="0 0 1024 600">{punti}</svg>'.encode()
class S(http.server.BaseHTTPRequestHandler):
    timeout = 10
    def ok(s):
        ip = ipaddress.ip_address(s.client_address[0]); h = s.headers.get('Host', ''); o = s.headers.get('Origin')
        nome = h.rsplit(':', 1)[0]
        try: giusto = ipaddress.ip_address(nome).is_private
        except ValueError: giusto = nome == 'localhost'
        return ip.is_private and giusto and (o is None or o == 'http://' + h)
    def manda(s, k, b, t='text/plain; charset=utf-8'):
        s.send_response(k); s.send_header('Content-Type', t); s.send_header('Content-Length', str(len(b))); s.send_header('Cache-Control', 'no-store'); s.send_header('X-Frame-Options', 'DENY'); s.end_headers(); s.wfile.write(b)
    def do_GET(s):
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
if __name__ == '__main__':
    v = http.server.ThreadingHTTPServer(('0.0.0.0' if rete else '127.0.0.1', porta), S)
    print(f'Apri http://{"INDIRIZZO-DI-QUESTO-PC" if rete else "127.0.0.1"}:{porta}/#prova   griglia: http://127.0.0.1:{porta}/griglia', flush=True)
    try: v.serve_forever()
    except KeyboardInterrupt: pass
