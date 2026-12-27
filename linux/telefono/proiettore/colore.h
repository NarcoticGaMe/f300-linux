/* colore.h: compensa il colore del muro e regola contrasto e saturazione. NV12 -> NV12, conti interi, adatto alla vettorizzazione automatica.
 * FILE: sei interi "R G B CONTRASTO SATURAZIONE LUMINOSITA": R G B sono la LUCE lasciata passare, 50..100 %; contrasto e saturazione 50..150 %; luminosita' -20..20.
 * Prima scelta: farlo fare allo schermo, se il kernel espone le proprieta' (vedi proprieta-schermo.c). Questo e' il ripiego, e scalda. */
#ifndef COLORE_H
#define COLORE_H
#include <math.h>
#include <stdint.h>
#include <stdio.h>
typedef struct { int16_t m[3][3]; int32_t o[3]; } colore_t; /* 1.12; uscita Y U V */

static int colore_valido(const int *v)
{
	for (int i = 0; i < 3; i++)
		if (v[i] < 50 || v[i] > 100)
			return 0;
	return v[3] >= 50 && v[3] <= 150 && v[4] >= 50 && v[4] <= 150 && v[5] >= -20 && v[5] <= 20;
}
static int colore_neutro(const int *v)
{
	return v[0] == 100 && v[1] == 100 && v[2] == 100 && v[3] == 100 && v[4] == 100 && !v[5];
}
/* matrice BT.709, gamma limitata; la luce va portata in valori video con esponente 1/2.2 */
static void colore_prepara(const int *v, colore_t *c)
{
	const double kr = .2126, kg = .7152, kb = .0722, a = 255 / 219., b = 255 / 224.;
	const double Y2R[3][3] = {{a, 0, 2 * (1 - kr) * b}, {a, -2 * kb * (1 - kb) / kg * b, -2 * kr * (1 - kr) / kg * b}, {a, 2 * (1 - kb) * b, 0}};
	const double R2Y[3][3] = {{kr / a, kg / a, kb / a}, {-kr / (2 * (1 - kb)) / b, -kg / (2 * (1 - kb)) / b, .5 / b}, {.5 / b, -kg / (2 * (1 - kr)) / b, -kb / (2 * (1 - kr)) / b}};
	double co = v[3] / 100., sa = v[4] / 100.;
	for (int i = 0; i < 3; i++) {
		double r[3];
		for (int j = 0; j < 3; j++) {
			r[j] = 0;
			for (int k = 0; k < 3; k++)
				r[j] += R2Y[i][k] * pow(v[k] / 100., 1 / 2.2) * Y2R[k][j];
			r[j] *= co * (j ? sa : 1);
			c->m[i][j] = (int16_t)lrint(r[j] * 4096);
		}
		double fuori = i ? 128 : 16 + v[5] * 2.19; /* il nero resta nero, salvo luminosita' */
		c->o[i] = (int32_t)lrint(fuori * 4096) - 16 * c->m[i][0] - 128 * (c->m[i][1] + c->m[i][2]) + 2048;
	}
}
static inline uint8_t col_taglia(int32_t v)
{
	v >>= 12;
	return v < 0 ? 0 : v > 255 ? 255 : (uint8_t)v;
}
/* righe y0..y1 (pari). src e dst: luminosita' e, a h righe di distanza, coppie UV. Il colore si calcola sulla media di 4 punti */
static void colore_righe(const colore_t *c, const uint8_t *restrict s, int sp, uint8_t *restrict d, int dp, int w, int h, int y0, int y1)
{
	const int32_t a = c->m[0][0], b = c->m[0][1], e = c->m[0][2], o = c->o[0];
	const int32_t ua = c->m[1][0], ub = c->m[1][1], ue = c->m[1][2], uo = c->o[1], va = c->m[2][0], vb = c->m[2][1], ve = c->m[2][2], vo = c->o[2];
	for (int y = y0; y < y1; y += 2) {
		const uint8_t *restrict p = s + (size_t)y * sp, *restrict q = p + sp, *restrict t = s + (size_t)(h + y / 2) * sp;
		uint8_t *restrict P = d + (size_t)y * dp, *restrict Q = P + dp, *restrict T = d + (size_t)(h + y / 2) * dp;
		for (int x = 0; x < w / 2; x++) {
			int32_t U = t[2 * x], V = t[2 * x + 1], k = b * U + e * V + o, m = (p[2 * x] + p[2 * x + 1] + q[2 * x] + q[2 * x + 1] + 2) >> 2;
			P[2 * x] = col_taglia(a * p[2 * x] + k);
			P[2 * x + 1] = col_taglia(a * p[2 * x + 1] + k);
			Q[2 * x] = col_taglia(a * q[2 * x] + k);
			Q[2 * x + 1] = col_taglia(a * q[2 * x + 1] + k);
			T[2 * x] = col_taglia(ua * m + ub * U + ue * V + uo);
			T[2 * x + 1] = col_taglia(va * m + vb * U + ve * V + vo);
		}
	}
}
#endif
