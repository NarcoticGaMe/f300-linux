"""costruisci.py USCITA.html [USCITA.h]: mette i moduli dentro la pagina, cosi' il proiettore serve un file solo. Il .h contiene la pagina compressa con gzip."""
import gzip, os, sys
q = os.path.dirname(os.path.abspath(__file__)) + '/'
def pagina():
    js = ''.join('<script>\n' + open(q + f, encoding='utf-8').read().replace('</script', '<\\/script') + '</script>\n' for f in ('geometria.js', 'raccolta.js', 'audio.js', 'colore.js', 'formato.js', 'video.js'))
    h = open(q + 'telefono.html', encoding='utf-8').read()
    assert h.count('<!--SCRIPT-->\n') == 1
    return h.replace('<!--SCRIPT-->\n', js).encode()
if __name__ == '__main__':
    if len(sys.argv) < 2: sys.exit(__doc__)
    p = pagina(); open(sys.argv[1], 'wb').write(p)
    if len(sys.argv) > 2:
        z = gzip.compress(p, 9, mtime=0)
        open(sys.argv[2], 'w').write('/* generato da costruisci.py: Content-Type text/html; charset=utf-8, Content-Encoding gzip */\nstatic const unsigned char pagina_telefono[%d]={%s};\n' % (len(z), ','.join(map(str, z))))
        print(len(p), 'byte,', len(z), 'compressi')
