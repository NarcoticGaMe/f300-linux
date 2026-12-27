/* gira.h: raddrizza i video girati (quelli fatti col telefono in verticale). NV12 -> NV12 piu' piccolo e gia' dritto; da li' in poi
 * trapezio, colore e adattamento allo schermo lavorano come con qualunque altro film, senza sapere che era girato.
 *
 *   int g = gira_angolo(flusso);                          0, 90, 180, 270: di quanto girare in senso orario
 *   gira_t t = gira_prepara(W, H, g, 1024, 600);          t.w, t.h: misure dell'immagine dritta. Memoria: t.w * t.h * 3 / 2
 *   gira_parte(&t, luce, colore, passo, uscita, t.w, k, n)    un filo su n; i pezzi non si toccano tra loro
 *
 * Se il film e' almeno il doppio di quanto serve, intanto lo dimezza facendo la media: meno memoria da muovere e niente righe seghettate. */
#ifndef GIRA_H
#define GIRA_H
#include <stdint.h>
#include <string.h>
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif
typedef struct { int W, H, giro, n, w, h; } gira_t; /* W,H del film; n = 1 o 2, quanto rimpicciolire */

#ifdef AVFORMAT_AVFORMAT_H
#include <libavutil/display.h>
#include <math.h>
static int gira_angolo(const AVStream *s)
{
	const AVPacketSideData *d = av_packet_side_data_get(s->codecpar->coded_side_data, s->codecpar->nb_coded_side_data, AV_PKT_DATA_DISPLAYMATRIX);
	double a = d && d->size >= 36 ? av_display_rotation_get((const int32_t *)d->data) : 0; /* FFmpeg conta in senso antiorario */
	return isnan(a) ? 0 : ((int)lrint(-a / 90) & 3) * 90;
}
#endif
static gira_t gira_prepara(int W, int H, int giro, int pw, int ph)
{
	int storto = giro == 90 || giro == 270, a = storto ? H : W, b = storto ? W : H; /* a x b: misure una volta dritto */
	gira_t t = {W, H, giro, 1, 0, 0};
	/* entra nel pannello in larghezza o in altezza: comanda il lato che stringe di piu' */
	if ((long)a * ph > (long)b * pw ? a >= 2 * pw : b >= 2 * ph)
		t.n = 2;
	t.w = a / t.n & ~1;
	t.h = b / t.n & ~1;
	return t;
}
/* punto (x, y) dell'immagine dritta -> punto (X, Y) del film gia' rimpicciolito, misure w x h dopo il giro */
static inline void gira_dove(int giro, int w, int h, int x, int y, int *X, int *Y)
{
	switch (giro) {
	case 90: *X = y, *Y = w - 1 - x; break;
	case 180: *X = w - 1 - x, *Y = h - 1 - y; break;
	case 270: *X = h - 1 - y, *Y = x; break;
	default: *X = x, *Y = y;
	}
}
/* c = byte per punto: 1 luce, 2 colore (U e V insieme) */
static inline void gira_punto(const uint8_t *s, int sp, int n, int c, int X, int Y, uint8_t *o)
{
	const uint8_t *p = s + (long)Y * n * sp + X * n * c;
	for (int g = 0; g < c; g++, p++)
		o[g] = n == 1 ? p[0] : (p[0] + p[c] + p[sp] + p[sp + c] + 2) >> 2;
}
#ifdef __ARM_NEON
#define GIRA_Q 8 /* quadretti di 8x8 punti: stanno tutti nei registri */
/* otto righe di otto punti da 16 bit, girate. Per la luce si lavora lo stesso a 16 bit e si stringe alla fine */
static inline void gira_otto(uint16x8_t r[8], int giro)
{
	if (giro == 90 || giro == 270) { /* scambia righe e colonne */
		uint16x8_t a[8];
		uint32x4_t b[8];
		for (int i = 0; i < 8; i += 2)
			a[i] = vtrn1q_u16(r[i], r[i + 1]), a[i + 1] = vtrn2q_u16(r[i], r[i + 1]);
#define U32(x) vreinterpretq_u32_u16(x)
		for (int i = 0; i < 8; i += 4)
			for (int j = 0; j < 2; j++)
				b[i + j] = vtrn1q_u32(U32(a[i + j]), U32(a[i + j + 2])), b[i + j + 2] = vtrn2q_u32(U32(a[i + j]), U32(a[i + j + 2]));
		for (int i = 0; i < 4; i++) {
			r[i] = vreinterpretq_u16_u64(vtrn1q_u64(vreinterpretq_u64_u32(b[i]), vreinterpretq_u64_u32(b[i + 4])));
			r[i + 4] = vreinterpretq_u16_u64(vtrn2q_u64(vreinterpretq_u64_u32(b[i]), vreinterpretq_u64_u32(b[i + 4])));
		}
	}
	if (giro == 90 || giro == 180) /* specchia ogni riga */
		for (int i = 0; i < 8; i++)
			r[i] = vextq_u16(vrev64q_u16(r[i]), vrev64q_u16(r[i]), 4);
	if (giro == 180 || giro == 270)
		for (int i = 0; i < 4; i++) {
			uint16x8_t t = r[i];
			r[i] = r[7 - i];
			r[7 - i] = t;
		}
}
static inline void gira_quadretto(const uint8_t *p, int sp, int n, int c, int giro, uint8_t *o, int dp)
{
	uint16x8_t r[8];
	for (int i = 0; i < 8; i++, p += (long)n * sp) {
		if (n == 1)
			r[i] = c == 1 ? vmovl_u8(vld1_u8(p)) : vreinterpretq_u16_u8(vld1q_u8(p));
		else if (c == 1)
			r[i] = vrshrq_n_u16(vpadalq_u8(vpaddlq_u8(vld1q_u8(p)), vld1q_u8(p + sp)), 2);
		else {
			uint8x16x2_t a = vld2q_u8(p), b = vld2q_u8(p + sp);
			uint8x8x2_t z;
			z.val[0] = vrshrn_n_u16(vpadalq_u8(vpaddlq_u8(a.val[0]), b.val[0]), 2);
			z.val[1] = vrshrn_n_u16(vpadalq_u8(vpaddlq_u8(a.val[1]), b.val[1]), 2);
			r[i] = vreinterpretq_u16_u8(vcombine_u8(vzip1_u8(z.val[0], z.val[1]), vzip2_u8(z.val[0], z.val[1])));
		}
	}
	gira_otto(r, giro);
	for (int i = 0; i < 8; i++, o += dp)
		if (c == 1)
			vst1_u8(o, vmovn_u16(r[i]));
		else
			vst1q_u8(o, vreinterpretq_u8_u16(r[i]));
}
#endif
static void gira_piano(const uint8_t *s, int sp, int n, int c, int giro, int w, int h, uint8_t *d, int dp, int y0, int y1)
{
	int X, Y, y = y0;
	(void)h;
#ifdef __ARM_NEON
	for (; y + GIRA_Q <= y1; y += GIRA_Q) {
		int x = 0;
		for (; x + GIRA_Q <= w; x += GIRA_Q) { /* l'angolo in alto a sinistra del quadretto di partenza */
			int A, B, C, D;
			gira_dove(giro, w, h, x, y, &A, &B);
			gira_dove(giro, w, h, x + GIRA_Q - 1, y + GIRA_Q - 1, &C, &D);
			gira_quadretto(s + (long)(B < D ? B : D) * n * sp + (A < C ? A : C) * n * c, sp, n, c, giro, d + (long)y * dp + x * c, dp);
		}
		for (int k = y; k < y + GIRA_Q; k++)
			for (int i = x; i < w; i++) {
				gira_dove(giro, w, h, i, k, &X, &Y);
				gira_punto(s, sp, n, c, X, Y, d + (long)k * dp + i * c);
			}
	}
#endif
	for (; y < y1; y++)
		for (int x = 0; x < w; x++) {
			gira_dove(giro, w, h, x, y, &X, &Y);
			gira_punto(s, sp, n, c, X, Y, d + (long)y * dp + x * c);
		}
}
/* parte k di n fili. Il colore va subito sotto la luce, come vuole trapezio.h */
static void gira_parte(const gira_t *t, const uint8_t *luce, const uint8_t *colore, int sp, uint8_t *d, int dp, int k, int n)
{
	int a = t->h * k / n & ~15, b = k + 1 == n ? t->h : t->h * (k + 1) / n & ~15;
	gira_piano(luce, sp, t->n, 1, t->giro, t->w, t->h, d, dp, a, b);
	gira_piano(colore, sp, t->n, 2, t->giro, t->w / 2, t->h / 2, d + (long)dp * t->h, dp, a / 2, b / 2);
}
#endif
