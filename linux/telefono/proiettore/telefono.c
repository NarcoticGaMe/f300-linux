/* telefono: gli stessi comandi della pagina, da terminale o dal servizio web.
 *   telefono stato | telefono schermata griglia | telefono trapezio "8 numeri" | telefono suono "A 150;P 2800 3 0.8" | telefono posizione "salva Salotto" */
#include "comandi.h"
int main(int c, char **v)
{
	char r[8192];
	if (c < 2 || c > 3)
		return fprintf(stderr, "Uso: telefono stato|schermata|trapezio|colore|suono|rumore|posizione [VALORE]\n"), 2;
	int k = tel_comando(v[1], c > 2 ? v[2] : "", r, sizeof r);
	puts(r);
	return k == 200 ? 0 : k == 400 ? 1 : 3;
}
