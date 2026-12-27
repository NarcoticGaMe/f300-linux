/* equalizzatore.h: filtri per il piccolo altoparlante. 48 kHz, stereo, float (scala di int16), nessuna memoria dinamica.
 * TESTO, voci separate da ';' :  G dB            guadagno generale, -12..0
 *                                A Hz            taglia sotto (passa alto del 2o ordine), 40..400
 *                                P Hz dB Q       picco o avvallamento, 60..16000, -12..6, 0.3..8
 *                                B Hz dB / S Hz dB   scaffale basso / alto, stessi limiti
 *                                C dB rapporto   compressore: soglia -50..-6, rapporto 1..8 (preset Notte)
 * Va messo in converti() di hdmi.c dopo il volume e prima del limitatore che c'e' gia'. */
#ifndef EQUALIZZATORE_H
#define EQUALIZZATORE_H
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define EQ_MAX 10
typedef struct { float b0, b1, b2, a1, a2; } eq_bi;
typedef struct { int n; eq_bi f[EQ_MAX]; float g, soglia, rapporto; } eq_conf;
typedef struct { float z[EQ_MAX][2][2]; float liv; } eq_stato;

/* formule RBJ, le stesse di pagina/audio.js */
static eq_bi eq_filtro(char t, double f, double db, double q)
{
	double A = pow(10, db / 40), w = 2 * M_PI * f / 48000, c = cos(w), al = sin(w) / 2 / q, r = 2 * sqrt(A) * al, b0, b1, b2, a0, a1, a2;
	switch (t) {
	case 'A': b0 = b2 = (1 + c) / 2; b1 = -1 - c; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
	case 'P': b0 = 1 + al * A; b1 = -2 * c; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * c; a2 = 1 - al / A; break;
	case 'B': b0 = A * (A + 1 - (A - 1) * c + r); b1 = 2 * A * (A - 1 - (A + 1) * c); b2 = A * (A + 1 - (A - 1) * c - r); a0 = A + 1 + (A - 1) * c + r; a1 = -2 * (A - 1 + (A + 1) * c); a2 = A + 1 + (A - 1) * c - r; break;
	default: b0 = A * (A + 1 + (A - 1) * c + r); b1 = -2 * A * (A - 1 + (A + 1) * c); b2 = A * (A + 1 + (A - 1) * c - r); a0 = A + 1 - (A - 1) * c + r; a1 = 2 * (A - 1 - (A + 1) * c); a2 = A + 1 - (A - 1) * c - r;
	}
	return (eq_bi){b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0};
}
static int eq_num(const char **s, double lo, double hi, double *v)
{
	char *e;
	*v = strtod(*s, &e);
	if (e == *s || !(*v >= lo && *v <= hi))
		return 0;
	*s = e;
	return 1;
}
/* 0 = valido. Se non lo e', c non va usato */
static int eq_leggi(const char *s, eq_conf *c)
{
	memset(c, 0, sizeof *c);
	c->g = 1;
	c->rapporto = 1;
	for (;;) {
		while (*s == ' ' || *s == ';' || *s == '\n' || *s == '\r')
			s++;
		if (!*s)
			return 0;
		char t = *s++;
		double f, d = 0, q = .7071;
		if (t == 'G') {
			if (!eq_num(&s, -12, 0, &d))
				return -1;
			c->g = pow(10, d / 20);
		} else if (t == 'C') {
			if (!eq_num(&s, -50, -6, &d) || !eq_num(&s, 1, 8, &f))
				return -1;
			c->soglia = d;
			c->rapporto = f;
		} else if (t == 'A' || t == 'P' || t == 'B' || t == 'S') {
			if (c->n >= EQ_MAX || !eq_num(&s, t == 'A' ? 40 : 60, t == 'A' ? 400 : 16000, &f))
				return -1;
			if (t != 'A' && !eq_num(&s, -12, 6, &d))
				return -1;
			if (t == 'P' && !eq_num(&s, .3, 8, &q))
				return -1;
			c->f[c->n++] = eq_filtro(t, f, d, q);
		} else
			return -1;
		while (*s == ' ')
			s++;
		if (*s && *s != ';' && *s != '\n' && *s != '\r')
			return -1;
	}
}
static void eq_passa(const eq_conf *c, eq_stato *z, float *t, int n)
{
	for (int k = 0; k < c->n; k++)
		for (int ch = 0; ch < 2; ch++) {
			eq_bi f = c->f[k];
			float a = z->z[k][ch][0], b = z->z[k][ch][1];
			for (int i = 0; i < n; i++) {
				float x = t[2 * i + ch], y = f.b0 * x + a;
				a = f.b1 * x - f.a1 * y + b;
				b = f.b2 * x - f.a2 * y;
				t[2 * i + ch] = y;
			}
			z->z[k][ch][0] = fabsf(a) < 1e-15f ? 0 : a; /* niente numeri minuscoli: rallentano */
			z->z[k][ch][1] = fabsf(b) < 1e-15f ? 0 : b;
		}
	if (c->rapporto > 1) { /* inviluppo comune ai due canali: sale in 5 ms, scende in 250 */
		float g0 = 0, g1 = 0, liv = z->liv, lim = pow(10, c->soglia / 20) * 32768, esp = 1 / c->rapporto - 1;
		float su = c->g * pow(10, fmin(12, -c->soglia * (1 - 1 / c->rapporto) / 2) / 20); /* recupera meta' di cio' che toglie, al massimo 12 dB */
		for (int i = 0; i < n; i += 16) {
			int m = n - i < 16 ? n - i : 16;
			float p = 0;
			for (int k = 2 * i; k < 2 * (i + m); k++)
				p = fmaxf(p, fabsf(t[k]));
			liv += (p - liv) * (p > liv ? .065f : .0013f);
			g1 = su * (liv > lim ? powf(liv / lim, esp) : 1);
			if (!i)
				g0 = g1;
			for (int k = 0; k < m; k++) {
				float g = g0 + (g1 - g0) * (k + 1) / m;
				t[2 * (i + k)] *= g;
				t[2 * (i + k) + 1] *= g;
			}
			g0 = g1;
		}
		z->liv = liv;
	} else if (c->g != 1)
		for (int i = 0; i < 2 * n; i++)
			t[i] *= c->g;
}
/* cambio senza schiocchi: per un blocco si mescolano vecchio e nuovo */
#define EQ_BLOCCO 4096
typedef struct { eq_conf c, nuova; eq_stato z; int cambia; } eq_t;
static void eq_cambia(eq_t *e, const eq_conf *c)
{
	e->nuova = *c;
	e->cambia = 1;
}
static void eq_applica(eq_t *e, float *t, int n)
{
	static float v[2 * EQ_BLOCCO];
	if (e->cambia && n > 0 && n <= EQ_BLOCCO) {
		eq_stato z = {0};
		z.liv = e->z.liv;
		memcpy(v, t, 2 * n * sizeof *t);
		eq_passa(&e->nuova, &z, v, n);
		eq_passa(&e->c, &e->z, t, n);
		for (int i = 0; i < n; i++) {
			float k = (i + 1.f) / n;
			t[2 * i] += (v[2 * i] - t[2 * i]) * k;
			t[2 * i + 1] += (v[2 * i + 1] - t[2 * i + 1]) * k;
		}
		e->c = e->nuova;
		e->z = z;
		e->cambia = 0;
		return;
	}
	eq_passa(&e->c, &e->z, t, n);
}
/* rumore rosa per la misura (metodo di Paul Kellet), efficace intorno a -24 dB sotto il massimo; uguale nei due canali */
static void eq_rosa(float *t, int n)
{
	static uint32_t s = 0x1234567;
	static float b[7];
	for (int i = 0; i < n; i++) {
		s ^= s << 13;
		s ^= s >> 17;
		s ^= s << 5;
		float w = (int32_t)s / 2147483648.f;
		b[0] = .99886f * b[0] + w * .0555179f;
		b[1] = .99332f * b[1] + w * .0750759f;
		b[2] = .96900f * b[2] + w * .1538520f;
		b[3] = .86650f * b[3] + w * .3104856f;
		b[4] = .55000f * b[4] + w * .5329522f;
		b[5] = -.7616f * b[5] - w * .0168980f;
		t[2 * i] = t[2 * i + 1] = (b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * .5362f) * 1100;
		b[6] = w * .115926f;
	}
}
#endif
