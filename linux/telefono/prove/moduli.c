/* prove dei moduli in C: moduli CARTELLA. Gira sul PC e, con qemu, compilato per il processore del proiettore. */
#include <time.h>
#include "comandi.h"
#include "angoli.h"
#include "schermate.h"
static int male, fatte;
#define VERO(c, ...) do { fatte++; if (!(c)) { male++; printf("NO %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
static char r[8192];
static int com(const char *a, const char *b) { return tel_comando(a, b, r, sizeof r); }
static int c_e(const char *dir, const char *n, const char *atteso)
{
	char t[TEL_MAX];
	tel_leggi(dir, n, t, sizeof t);
	return !strcmp(t, atteso);
}
/* guadagno misurato con una sinusoide */
static double misura(const char *testo, double f)
{
	static float t[512];
	eq_t e = {.c = {.g = 1, .rapporto = 1}};
	eq_conf c;
	double s = 0, u = 0;
	if (eq_leggi(testo, &c))
		return 999;
	eq_cambia(&e, &c);
	for (int b = 0; b < 750; b++) {
		for (int i = 0; i < 256; i++)
			t[2 * i] = t[2 * i + 1] = 8000 * sin(2 * M_PI * f * (b * 256 + i) / 48000);
		if (b >= 375)
			for (int i = 0; i < 256; i++)
				s += t[2 * i] * t[2 * i];
		eq_applica(&e, t, 256);
		if (b >= 375)
			for (int i = 0; i < 256; i++)
				u += t[2 * i] * t[2 * i];
	}
	return 10 * log10(u / s);
}
int main(int c, char **v)
{
	/* --- equalizzatore */
	VERO(fabs(misura("P 1000 6 1", 1000) - 6) < .05, "picco %f", misura("P 1000 6 1", 1000));
	VERO(fabs(misura("P 1000 6 4", 100)) < .1, "picco lontano");
	VERO(fabs(misura("A 200", 200) + 3.01) < .1 && misura("A 200", 50) < -22, "passa alto");
	VERO(fabs(misura("B 200 -9", 60) + 9) < .5 && fabs(misura("S 4000 4", 15000) - 4) < .3, "scaffali");
	VERO(fabs(misura("G -6", 1000) + 6) < .01, "guadagno");
	VERO(misura("C -40 4", 1000) < -8, "compressore %f", misura("C -40 4", 1000));
	const char *si[] = {"", "G -3;A 150;P 250 -3 0.8;P 2800 3 0.8;C -24 2", "G -6;A 180;P 2800 2 0.8;C -36 4", "A 150\nP 500 1 1"};
	const char *no[] = {"X 1", "P 5 1 1", "P 500 20 1", "P 500 1", "P 500 1 0", "A 9000", "G 3", "P 500 1 1 1", "P nan 1 1", "P inf 1 1", "A 100;A 100;A 100;A 100;A 100;A 100;A 100;A 100;A 100;A 100;A 100", "C -20 0.5"};
	eq_conf k;
	for (unsigned i = 0; i < sizeof si / sizeof *si; i++)
		VERO(!eq_leggi(si[i], &k), "rifiutato: %s", si[i]);
	for (unsigned i = 0; i < sizeof no / sizeof *no; i++)
		VERO(eq_leggi(no[i], &k), "accettato: %s", no[i]);
	{ /* cambio a meta' musica: nessuno scalino, nessun numero impazzito */
		static float t[512];
		eq_t e = {.c = {.g = 1, .rapporto = 1}};
		float prima = 0, salto = 0;
		for (int b = 0; b < 400; b++) {
			for (int i = 0; i < 256; i++)
				t[2 * i] = t[2 * i + 1] = 8000 * sin(2 * M_PI * 220 * (b * 256 + i) / 48000);
			if (b % 40 == 20) {
				eq_leggi(b % 80 == 20 ? si[1] : si[2], &k);
				eq_cambia(&e, &k);
			}
			eq_applica(&e, t, 256);
			for (int i = 0; i < 256; i++) {
				salto = fmaxf(salto, fabsf(t[2 * i] - prima));
				prima = t[2 * i];
			}
		}
		VERO(salto < 500 && isfinite(prima), "scalino %f", salto);
	}
	/* --- colore, contro il conto esatto */
	{
		static uint8_t s[64 * 64 * 3 / 2], d[64 * 64 * 3 / 2];
		const int prove[][6] = {{100, 100, 100, 100, 100, 0}, {100, 90, 75, 100, 100, 0}, {75, 100, 90, 120, 80, 5}, {50, 50, 50, 150, 150, -20}, {100, 100, 100, 100, 50, 0}};
		for (unsigned p = 0; p < 5; p++) {
			colore_t m;
			double peggio = 0;
			srand(3);
			for (int y = 0; y < 64; y += 2)
				for (int x = 0; x < 64; x += 2) { /* blocchi 2x2 uniformi: il colore ha meta' risoluzione */
					double R = rand() % 256, G = rand() % 256, B = rand() % 256, Y = .2126 * R + .7152 * G + .0722 * B;
					s[y * 64 + x] = s[y * 64 + x + 1] = s[y * 64 + 64 + x] = s[y * 64 + 65 + x] = lrint(16 + Y * 219 / 255);
					s[64 * 64 + y * 32 + x] = lrint(128 + (B - Y) / 1.8556 * 224 / 255);
					s[64 * 64 + y * 32 + x + 1] = lrint(128 + (R - Y) / 1.5748 * 224 / 255);
				}
			colore_prepara(prove[p], &m);
			colore_righe(&m, s, 64, d, 64, 64, 64, 0, 64);
			for (int y = 0; y < 64; y += 2)
				for (int x = 0; x < 64; x += 2) {
					double Y = (s[y * 64 + x] - 16) * 255 / 219., U = (s[4096 + y * 32 + x] - 128) * 255 / 224., V = (s[4096 + y * 32 + x + 1] - 128) * 255 / 224.;
					double sa = prove[p][4] / 100., co = prove[p][3] / 100., e[3] = {Y + 1.5748 * V * sa, Y - .1873 * U * sa - .4681 * V * sa, Y + 1.8556 * U * sa};
					for (int i = 0; i < 3; i++)
						e[i] *= pow(prove[p][i] / 100., 1 / 2.2) * co;
					double L = .2126 * e[0] + .7152 * e[1] + .0722 * e[2], z[3] = {16 + prove[p][5] * 2.19 + L * 219 / 255, 128 + (e[2] - L) / 1.8556 * 224 / 255, 128 + (e[0] - L) / 1.5748 * 224 / 255};
					int o[3] = {d[y * 64 + x], d[4096 + y * 32 + x], d[4096 + y * 32 + x + 1]};
					for (int i = 0; i < 3; i++)
						peggio = fmax(peggio, fabs(fmin(255, fmax(0, z[i])) - o[i]));
				}
			VERO(peggio < 1.2, "colore %u: errore %f", p, peggio);
			if (!p)
				VERO(!memcmp(s, d, sizeof s), "neutro non identico");
		}
	}
	/* --- angoli per altre forme: un rettangolo dritto deve dare un rettangolo dritto della forma giusta */
	{
		double q[8] = {0, 12, 1024, 12, 1024, 588, 0, 588}, z[8];
		memcpy(z, q, sizeof q);
		angoli_adatta(z, 1280, 720);
		VERO(!memcmp(z, q, sizeof q), "16:9 cambiato");
		angoli_adatta(z, 1024, 768);
		VERO(fabs((z[2] - z[0]) / (z[5] - z[3]) - 4 / 3.) < 1e-6 && fabs(z[1] - 12) < 1e-6, "4:3");
		memcpy(z, q, sizeof q);
		angoli_adatta(z, 2560, 1080);
		VERO(fabs((z[2] - z[0]) / (z[5] - z[3]) - 2560 / 1080.) < 1e-6 && z[0] == 0, "21:9");
		double s[8] = {100, 50, 900, 20, 1000, 560, 60, 500};
		memcpy(z, s, sizeof s);
		angoli_adatta(z, 1024, 768);
		VERO(tel_trapezio("100 50 900 20 1000 560 60 500", r, 99) && z[0] > 100 && z[2] < 900, "storto");
	}
	/* --- comandi: valori buoni, cattivi e ostili */
	if (mkdir(TEL_RUN, 0755) && errno != EEXIST) return 2;
	if (mkdir(TEL_DATI, 0755) && errno != EEXIST) return 2;
	VERO(com("trapezio", "60 40 960 20 980 560 40 580") == 200 && c_e(TEL_RUN, "trapezio", "60.0 40.0 960.0 20.0 980.0 560.0 40.0 580.0") && c_e(TEL_DATI, "trapezio", "60.0 40.0 960.0 20.0 980.0 560.0 40.0 580.0"), "otto angoli");
	const char *tno[] = {"60 40 960 20 980 560 40", "60 40 960 20 980 560 40 580 1", "960 20 60 40 40 580 980 560", "0 0 2000 0 1000 500 0 500", "41 0", "1.5 2", "nan nan", "1e1 2", "0x10 2", "1;reboot", "$(id) 1", "-1 0 1000 0 1000 500 0 500", "500 300 510 300 510 310 500 310", "1 2 3"};
	for (unsigned i = 0; i < sizeof tno / sizeof *tno; i++)
		VERO(com("trapezio", tno[i]) == 400 && c_e(TEL_RUN, "trapezio", "60.0 40.0 960.0 20.0 980.0 560.0 40.0 580.0"), "accettato: %s", tno[i]);
	VERO(com("colore", "100 90 80 100 100 0") == 200 && com("colore", "100 90 40 100 100 0") == 400 && com("colore", "100 90 80") == 400 && c_e(TEL_RUN, "colore", "100 90 80 100 100 0"), "colore");
	VERO(com("suono", "A 150;P 2800 3 0.8") == 200 && com("suono", "A 150;rm -rf") == 400 && com("suono", "P 500 1 1|") == 400, "suono");
	VERO(com("posizione", "salva Salotto") == 200 && com("trapezio", "via") == 200 && com("colore", "via") == 200 && com("suono", "") == 200 && access(TEL_RUN "/trapezio", F_OK) && access(TEL_DATI "/suono", F_OK), "salva e azzera");
	VERO(com("posizione", "usa Salotto") == 200 && c_e(TEL_RUN, "trapezio", "60.0 40.0 960.0 20.0 980.0 560.0 40.0 580.0") && c_e(TEL_RUN, "colore", "100 90 80 100 100 0") && c_e(TEL_DATI, "suono", "A 150;P 2800 3 0.8"), "usa");
	const char *pno[] = {"salva ../x", "salva a/b", "salva .", "salva", "salva ", "usa Cucina", "usa ../../etc/passwd", "salva 123456789012345678901", "salva a\"b", "cancella Salotto", "salva a\nb"};
	for (unsigned i = 0; i < sizeof pno / sizeof *pno; i++)
		VERO(com("posizione", pno[i]) == 400, "accettato: %s", pno[i]);
	for (int i = 0; i < 15; i++) {
		char n[32];
		snprintf(n, sizeof n, "salva P%d", i);
		VERO(com("posizione", n) == (i < TEL_POSIZIONI - 1 ? 200 : 400), "limite posizioni %d", i);
	}
	VERO(com("posizione", "togli P3") == 200 && com("posizione", "usa P3") == 400, "togli");
	tel_scrivi(TEL_DATI "/posizioni", "Rotta", "1 2|999 1 1 1 1 1|");
	VERO(com("posizione", "usa Rotta") == 400 && c_e(TEL_RUN, "colore", "100 90 80 100 100 0"), "posizione rovinata");
	tel_scrivi(TEL_RUN, "suono", "\"},{");
	VERO(com("stato", "") == 200 && strstr(r, "\"suono\":\"\"") && strstr(r, "\"Salotto\""), "stato %s", r);
	VERO(com("schermata", "griglia") == 200 && com("schermata", "altro") == 400 && com("schermata", "via") == 200 && access(TEL_RUN "/schermata", F_OK), "schermata");
	VERO(com("lampada", "accendi") == 400 && com("", "") == 400, "comandi inesistenti");
	{
		static char lungo[5000];
		memset(lungo, '1', sizeof lungo - 1);
		VERO(com("suono", lungo) == 400 && com("trapezio", lungo) == 400, "lungo");
	}
	/* --- uscite per le prove sulle immagini e sull'audio */
	if (c > 1) {
		static const char *nomi[] = {"griglia", "fuoco", "bianco"};
		char p[300];
		uint8_t *m = malloc(1024 * 900);
		for (int i = 0; i < 3; i++) {
			VERO(!schermata_disegna(nomi[i], m, 1024, 1024, 600), "disegno");
			snprintf(p, sizeof p, "%s/%s.pgm", v[1], nomi[i]);
			FILE *f = fopen(p, "wb");
			fprintf(f, "P5 1024 600 255\n");
			fwrite(m, 1024, 600, f);
			fclose(f);
		}
		VERO(schermata_disegna("boh", m, 1024, 1024, 600), "schermata inventata");
		free(m);
		snprintf(p, sizeof p, "%s/rosa.f32", v[1]);
		FILE *f = fopen(p, "wb");
		float t[512], picco = 0;
		double s = 0;
		for (int b = 0; b < 1875; b++) {
			eq_rosa(t, 256);
			for (int i = 0; i < 256; i++) {
				float x = t[2 * i] / 32768;
				picco = fmaxf(picco, fabsf(x));
				s += x * x;
				fwrite(&x, 4, 1, f);
			}
		}
		fclose(f);
		VERO(picco < .5 && fabs(10 * log10(s / 480000) + 24) < 4, "rumore: picco %f, efficace %f dB", picco, 10 * log10(s / 480000));
	}
	{ /* tempo, solo indicativo */
		uint8_t *a = calloc(1024, 900), *b = calloc(1024, 900);
		colore_t m;
		struct timespec x, y;
		colore_prepara((int[]){100, 90, 80, 100, 100, 0}, &m);
		clock_gettime(CLOCK_MONOTONIC, &x);
		for (int i = 0; i < 20; i++)
			colore_righe(&m, a, 1024, b, 1024, 1024, 600, 0, 600);
		clock_gettime(CLOCK_MONOTONIC, &y);
		printf("colore: %.2f ms per immagine qui, un filo\n", ((y.tv_sec - x.tv_sec) * 1e3 + (y.tv_nsec - x.tv_nsec) / 1e6) / 20);
		free(a);
		free(b);
	}
	(void)schermata_attiva;
	(void)schermata_copia;
	printf("%s: %d prove, %d fallite\n", male ? "MALE" : "OK moduli", fatte, male);
	return !!male;
}
