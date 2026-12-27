/* schermate.h: immagini fisse disegnate dal proiettore, in NV12. "griglia" per il trapezio con le foto, "fuoco" per la ghiera, "bianco" per il colore.
 * Si mostrano AL POSTO dell'immagine HDMI viva, quindi le protezioni della lampada non cambiano: senza HDMI non compaiono.
 * La griglia deve coincidere con GR in pagina/geometria.js: lo controlla prove/tutte.sh. */
#ifndef SCHERMATE_H
#define SCHERMATE_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define GR_COL 12
#define GR_RIG 7
#define GR_PASSO 84
#define GR_X0 50
#define GR_Y0 48
#define GR_R 13
#define GR_RG 24
static const int gr_grandi[3][2] = {{5, 3}, {7, 3}, {5, 2}};

/* disco nero con bordo sfumato di un punto */
static void sch_disco(uint8_t *d, int p, int w, int h, int cx, int cy, int r)
{
	for (int y = cy - r - 1; y <= cy + r + 1; y++)
		for (int x = cx - r - 1; x <= cx + r + 1; x++) {
			if (x < 0 || y < 0 || x >= w || y >= h)
				continue;
			int c = 0; /* 16 campioni per punto */
			for (int a = 0; a < 4; a++)
				for (int b = 0; b < 4; b++) {
					int X = 8 * (x - cx) + 2 * a - 3, Y = 8 * (y - cy) + 2 * b - 3;
					c += X * X + Y * Y <= 64 * r * r;
				}
			d[(size_t)y * p + x] = 235 - (235 - 16) * c / 16;
		}
}
static void sch_riquadro(uint8_t *d, int p, int w, int h, int x0, int y0, int x1, int y1, int v)
{
	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 > w) x1 = w;
	if (y1 > h) y1 = h;
	for (int y = y0; y < y1 && x1 > x0; y++)
		memset(d + (size_t)y * p + x0, v, x1 - x0);
}
/* righe sempre piu' fitte, in piedi e sdraiate: a fuoco si distinguono anche quelle da un punto */
static void sch_mira(uint8_t *d, int p, int w, int h, int cx, int cy)
{
	int x = cx - 78;
	sch_riquadro(d, p, w, h, cx - 90, cy - 62, cx + 90, cy + 62, 16);
	for (int s = 1; s <= 4; s++)
		for (int k = 0; k < 5; k++, x += 2 * s)
			sch_riquadro(d, p, w, h, x, cy - 50, x + s, cy - 4, 235);
	x = cy + 6;
	for (int s = 1; s <= 3; s++)
		for (int k = 0; k < 4; k++, x += 2 * s)
			sch_riquadro(d, p, w, h, cx - 78, x, cx - 6, x + s, 235);
	for (int y = 0; y < 48; y++) /* scacchi da 1 e da 2 punti */
		for (int z = 0; z < 72; z++) {
			int s = z < 36 ? 0 : 1, on = ((z >> s) + (y >> s)) & 1, X = cx + 6 + z, Y = cy + 6 + y;
			if (X >= 0 && X < w && Y >= 0 && Y < h)
				d[(size_t)Y * p + X] = on ? 235 : 16;
		}
}
/* 0 = disegnata; -1 = nome sconosciuto */
static int schermata_disegna(const char *nome, uint8_t *d, int p, int w, int h)
{
	int bianco = !strcmp(nome, "griglia") || !strcmp(nome, "bianco");
	if (!bianco && strcmp(nome, "fuoco"))
		return -1;
	for (int y = 0; y < h; y++)
		memset(d + (size_t)y * p, bianco ? 235 : 60, w);
	for (int y = 0; y < h / 2; y++)
		memset(d + (size_t)p * (h + y), 128, w);
	if (!strcmp(nome, "griglia"))
		for (int j = 0; j < GR_RIG; j++)
			for (int i = 0; i < GR_COL; i++) {
				int r = GR_R;
				for (int k = 0; k < 3; k++)
					if (gr_grandi[k][0] == i && gr_grandi[k][1] == j)
						r = GR_RG;
				sch_disco(d, p, w, h, GR_X0 + GR_PASSO * i, GR_Y0 + GR_PASSO * j, r);
			}
	if (!strcmp(nome, "fuoco")) {
		static const int m[5][2] = {{50, 50}, {15, 16}, {85, 16}, {15, 84}, {85, 84}};
		for (int k = 0; k < 5; k++)
			sch_mira(d, p, w, h, w * m[k][0] / 100, h * m[k][1] / 100);
	}
	return 0;
}

/* Aggancio per hdmi.c: si chiama a ogni immagine. Ritorna l'immagine pronta (passo = w) oppure 0 se non c'e' niente da mostrare.
 * Il file si riguarda una volta ogni 16 immagini. */
static const uint8_t *schermata_attiva(const char *file, int w, int h)
{
	static uint8_t *m;
	static char ora[16];
	static int giro, su, mw, mh;
	if (giro++ & 15)
		return su ? m : 0;
	char n[16] = "";
	FILE *f = fopen(file, "r");
	if (!f)
		return su = 0, ora[0] = 0, (const uint8_t *)0;
	if (fscanf(f, "%15s", n) != 1)
		n[0] = 0;
	fclose(f);
	if (su && !strcmp(n, ora) && mw == w && mh == h)
		return m;
	if (mw != w || mh != h) {
		free(m);
		m = malloc((size_t)w * h * 3 / 2);
		mw = m ? w : 0;
		mh = m ? h : 0;
	}
	su = m && !schermata_disegna(n, m, w, w, h);
	strcpy(ora, n);
	return su ? m : 0;
}
static void schermata_copia(const uint8_t *m, uint8_t *d, int p, int w, int h)
{
	for (int y = 0; y < h * 3 / 2; y++)
		memcpy(d + (size_t)y * p, m + (size_t)y * w, w);
}
#endif
