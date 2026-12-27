/* gira FILE.nv12 W H GIRO N [PASSO]: gira un'immagine e la scrive su stdout, con lo stesso codice del lettore. PASSO = byte per riga, se piu' di W */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "../proiettore/gira.h"
int main(int c, char **v)
{
	if (c < 6)
		return 2;
	int W = atoi(v[2]), H = atoi(v[3]), sp = c > 6 ? atoi(v[6]) : W;
	/* con N = 2 si chiede un pannello minuscolo, con 1 uno enorme: cosi' gira_prepara sceglie quello che serve alla prova */
	int e = atoi(v[5]) == 2 ? 2 : 1 << 14;
	gira_t t = gira_prepara(W, H, atoi(v[4]), e, e);
	uint8_t *s = malloc((size_t)sp * H * 3 / 2), *d = malloc((size_t)t.w * t.h * 3 / 2);
	FILE *f = fopen(v[1], "rb");
	for (int y = 0; y < H * 3 / 2; y++)
		if (fread(s + (size_t)y * sp, 1, W, f) != (size_t)W)
			return 3;
	for (int k = 0; k < 3; k++)
		gira_parte(&t, s, s + (size_t)sp * H, sp, d, t.w, k, 3);
	fprintf(stderr, "%d %d %d\n", t.w, t.h, t.n);
	fwrite(d, 1, (size_t)t.w * t.h * 3 / 2, stdout);
	free(s);
	free(d);
	return 0;
}
