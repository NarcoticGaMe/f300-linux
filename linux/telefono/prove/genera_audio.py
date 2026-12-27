"""genera_audio.py CARTELLA: video finto (mov, AAC) del rumore rosa attraverso un altoparlantino colorato, con stanza e volume automatico del telefono. Piu' una foto finta di muro giallo con foglio."""
import subprocess, sys
import numpy as np
D = sys.argv[1]; sr = 48000; R = np.random.default_rng(5); x = np.fromfile(D + '/rosa.f32', np.float32)[:10 * sr]
f = np.fft.rfftfreq(len(x), 1 / sr) + 1e-3; o = np.log2
db = -10 * np.log10(1 + (220 / f) ** 6) + 8 * np.exp(-(o(f / 900) / .35) ** 2) - 5 * np.exp(-(o(f / 3000) / .4) ** 2) - 10 * np.log10(1 + (f / 11000) ** 4)
y = np.fft.irfft(np.fft.rfft(x) * 10 ** (db / 20), len(x)); eco = R.normal(0, 1, sr // 5) * np.exp(-np.arange(sr // 5) / (sr * .04)) * .03; eco[0] = 1
y = np.fft.irfft(np.fft.rfft(y, 2 * len(y)) * np.fft.rfft(eco, 2 * len(y)))[:len(y)]
s = np.concatenate([np.zeros(12 * sr), y / np.sqrt((y ** 2).mean()) * .05, np.zeros(sr)]); s += R.normal(0, .0006, len(s)); t = np.arange(len(s)) / sr; s *= 1 + .5 * np.exp(-np.clip(t - 12, 0, None) / 1.5)
subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'color=black:s=320x240:r=10', '-f', 'f32le', '-ar', str(sr), '-ac', '1', '-i', '-', '-shortest', '-c:v', 'libx264', '-c:a', 'aac', '-b:a', '96k', D + '/rumore.mov'], input=s.astype(np.float32).tobytes(), check=True)
m = np.zeros((900, 1200, 3)); m[:] = [.62, .52, .36]; m[300:600, 500:700] = .62; yy, xx = np.mgrid[:900, :1200]; m *= (1 - .25 * ((xx - 600) / 600) ** 2)[..., None] * [1.0, .92, .8]
im = np.clip(np.where(m <= .0031308, m * 12.92, 1.055 * np.clip(m, 1e-9, 1) ** (1 / 2.4) - .055) * 255 + R.normal(0, 3, m.shape), 0, 255).astype(np.uint8)
subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', '1200x900', '-i', '-', '-q:v', '2', D + '/muro.jpg'], input=im.tobytes(), check=True)
