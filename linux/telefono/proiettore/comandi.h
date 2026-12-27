/* comandi.h: l'unica porta tra la pagina del telefono e i file che hdmi.c rilegge da solo. Nessuna shell, nessun percorso scelto da fuori:
 * ogni valore viene letto, controllato e riscritto da qui. Il servizio web chiama tel_comando(); da terminale c'e' il programma "telefono".
 * NON esiste e non va aggiunto un comando per accendere la lampada. */
#ifndef COMANDI_H
#define COMANDI_H
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include "colore.h"
#include "equalizzatore.h"
#ifndef TEL_RUN
#define TEL_RUN "/run"
#endif
#ifndef TEL_DATI
#define TEL_DATI "/dati"
#endif
#define TEL_MAX 600       /* corpo piu' lungo accettato */
#define TEL_POSIZIONI 12  /* quante se ne possono salvare */

/* scrive in un file accanto e poi lo rinomina: chi legge vede il vecchio o il nuovo, mai mezzo. Testo vuoto = togli il file */
static int tel_scrivi(const char *dir, const char *nome, const char *testo)
{
	char a[300], b[310];
	snprintf(a, sizeof a, "%s/%s", dir, nome);
	if (!*testo)
		return unlink(a) && errno != ENOENT ? -1 : 0;
	snprintf(b, sizeof b, "%s.t", a);
	int f = open(b, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644), n = strlen(testo);
	if (f < 0)
		return -1;
	int male = write(f, testo, n) != n || write(f, "\n", 1) != 1 || fsync(f);
	male |= close(f);
	if (male || rename(b, a)) {
		unlink(b);
		return -1;
	}
	return 0;
}
static void tel_leggi(const char *dir, const char *nome, char *s, int n)
{
	char a[300];
	snprintf(a, sizeof a, "%s/%s", dir, nome);
	int f = open(a, O_RDONLY | O_CLOEXEC), k = f < 0 ? 0 : read(f, s, n - 1);
	if (f >= 0)
		close(f);
	if (k < 0)
		k = 0;
	s[k] = 0;
	s[strcspn(s, "\r\n")] = 0;
}
/* numeri separati da spazi, niente altro; ritorna quanti, -1 se c'e' dell'altro */
static int tel_numeri(const char *s, double *v, int max)
{
	int n = 0;
	for (;;) {
		while (*s == ' ')
			s++;
		if (!*s)
			return n;
		if (n == max || strspn(s, "0123456789.-") == 0)
			return -1;
		char *e;
		v[n] = strtod(s, &e);
		if (e == s || (*e && *e != ' ') || e - s > 9 || strspn(s, "0123456789.-") != (size_t)(e - s))
			return -1;
		n++;
		s = e;
	}
}
/* da testo libero a valore pulito. 1 = valido (o testo vuoto = niente), 0 = rifiutato */
static int tel_trapezio(const char *s, char *o, int n)
{
	double v[8];
	int k = tel_numeri(s, v, 8);
	*o = 0;
	if (!strcmp(s, "via") || k == 0)
		return 1;
	if (k == 2) {
		if (v[0] != (int)v[0] || v[1] != (int)v[1] || fabs(v[0]) > 40 || fabs(v[1]) > 40)
			return 0;
		if (v[0] || v[1])
			snprintf(o, n, "%d %d", (int)v[0], (int)v[1]);
		return 1;
	}
	if (k != 8)
		return 0;
	for (int i = 0; i < 4; i++) { /* stesso controllo di trap_valido */
		const double *a = v + 2 * i, *b = v + 2 * ((i + 1) & 3), *c = v + 2 * ((i + 2) & 3);
		if (a[0] < 0 || a[1] < 0 || a[0] > 1023 || a[1] > 599 || (b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0]) < 1024 * 600 * .06)
			return 0;
	}
	snprintf(o, n, "%.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f", v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
	return 1;
}
static int tel_colore(const char *s, char *o, int n)
{
	double v[6];
	int k = tel_numeri(s, v, 6), c[6];
	*o = 0;
	if (!strcmp(s, "via") || k == 0)
		return 1;
	if (k != 6)
		return 0;
	for (int i = 0; i < 6; i++)
		if ((c[i] = (int)v[i]) != v[i])
			return 0;
	if (!colore_valido(c))
		return 0;
	if (!colore_neutro(c))
		snprintf(o, n, "%d %d %d %d %d %d", c[0], c[1], c[2], c[3], c[4], c[5]);
	return 1;
}
static int tel_suono(const char *s, char *o, int n)
{
	eq_conf c;
	*o = 0;
	if (!strcmp(s, "via") || !*s)
		return 1;
	if ((int)strlen(s) >= n || strspn(s, "GAPBSC0123456789.-; ") != strlen(s) || eq_leggi(s, &c))
		return 0;
	strcpy(o, s);
	return 1;
}
static int tel_nome(const char *s)
{
	int n = strlen(s);
	if (n < 1 || n > 20 || s[0] == ' ' || s[n - 1] == ' ')
		return 0;
	for (; *s; s++)
		if (!isascii((unsigned char)*s) || !(isalnum((unsigned char)*s) || *s == ' ' || *s == '-' || *s == '_'))
			return 0;
	return 1;
}
static int tel_applica(const char *cosa, const char *v)
{
	int a = tel_scrivi(TEL_RUN, cosa, v), b = tel_scrivi(TEL_DATI, cosa, v);
	return a || b;
}
static int tel_filtro(const struct dirent *d) { return tel_nome(d->d_name); }

/* ritorna 200, 400 (valori rifiutati, non e' cambiato niente) o 500 (scrittura non riuscita). risp: testo o JSON */
static int tel_comando(const char *az, const char *corpo, char *risp, int n)
{
	static const char *tre[3] = {"trapezio", "colore", "suono"};
	char v[3][TEL_MAX + 8], dir[200];
	const char *no = "valori non validi";
	int k, male = 0;
	snprintf(dir, sizeof dir, "%s/posizioni", TEL_DATI);
	if (strlen(corpo) > TEL_MAX)
		return snprintf(risp, n, "troppo lungo"), 400;
	if (!strcmp(az, "stato")) {
		struct dirent **e = 0;
		int m = scandir(dir, &e, tel_filtro, alphasort), p;
		char sch[TEL_MAX], t[TEL_MAX];
		for (k = 0; k < 3; k++) { /* si ripassa dai controlli: nel JSON entrano solo caratteri sicuri */
			tel_leggi(TEL_RUN, tre[k], t, sizeof t);
			if (!(k == 0 ? tel_trapezio : k == 1 ? tel_colore : tel_suono)(t, v[k], TEL_MAX))
				v[k][0] = 0;
		}
		tel_leggi(TEL_RUN, "schermata", sch, sizeof sch);
		if (!tel_nome(sch))
			sch[0] = 0;
		p = snprintf(risp, n, "{\"trapezio\":\"%s\",\"colore\":\"%s\",\"suono\":\"%s\",\"schermata\":\"%s\",\"posizioni\":[", v[0], v[1], v[2], sch);
		for (k = 0; k < m; k++) {
			if (k < TEL_POSIZIONI && p < n)
				p += snprintf(risp + p, n - p, "%s\"%s\"", k ? "," : "", e[k]->d_name);
			free(e[k]);
		}
		free(e);
		if (p < n)
			p += snprintf(risp + p, n - p, "]}");
		return p < n ? 200 : 500;
	}
	if (!strcmp(az, "schermata")) {
		if (strcmp(corpo, "griglia") && strcmp(corpo, "fuoco") && strcmp(corpo, "bianco") && strcmp(corpo, "via"))
			return snprintf(risp, n, "%s", no), 400;
		male = tel_scrivi(TEL_RUN, "schermata", strcmp(corpo, "via") ? corpo : "");
	} else if (!strcmp(az, "rumore")) {
		male = tel_scrivi(TEL_RUN, "hdmi.rumore", strcmp(corpo, "via") ? "1" : "");
	} else if (!strcmp(az, "trapezio") || !strcmp(az, "colore") || !strcmp(az, "suono")) {
		if (!(*az == 't' ? tel_trapezio : *az == 'c' ? tel_colore : tel_suono)(corpo, v[0], TEL_MAX))
			return snprintf(risp, n, "%s", no), 400;
		male = tel_applica(az, v[0]);
	} else if (!strcmp(az, "posizione")) {
		const char *nome = strchr(corpo, ' ');
		if (!nome || !tel_nome(++nome))
			return snprintf(risp, n, "nome non valido: lettere senza accenti e numeri, massimo 20"), 400;
		char t[3 * TEL_MAX + 40], *r, *q;
		if (!strncmp(corpo, "salva ", 6)) {
			struct dirent **e = 0;
			int m = scandir(dir, &e, tel_filtro, alphasort), c = 0;
			for (k = 0; k < m; k++) {
				c += strcmp(e[k]->d_name, nome) != 0;
				free(e[k]);
			}
			free(e);
			if (c >= TEL_POSIZIONI)
				return snprintf(risp, n, "ce ne sono gia' %d: togline una", TEL_POSIZIONI), 400;
			for (k = 0; k < 3; k++)
				tel_leggi(TEL_RUN, tre[k], v[k], TEL_MAX);
			snprintf(t, sizeof t, "%s|%s|%s", v[0], v[1], v[2]);
			mkdir(dir, 0755);
			male = tel_scrivi(dir, nome, t);
		} else if (!strncmp(corpo, "usa ", 4)) {
			tel_leggi(dir, nome, t, sizeof t);
			if (!(q = strchr(t, '|')) || !(r = strchr(q + 1, '|')))
				return snprintf(risp, n, "posizione non trovata"), 400;
			*q++ = *r++ = 0;
			if (!tel_trapezio(t, v[0], TEL_MAX) || !tel_colore(q, v[1], TEL_MAX) || !tel_suono(r, v[2], TEL_MAX))
				return snprintf(risp, n, "posizione rovinata: risalvala"), 400;
			for (k = 0; k < 3; k++)
				male |= tel_applica(tre[k], v[k]);
		} else if (!strncmp(corpo, "togli ", 6)) {
			male = tel_scrivi(dir, nome, "");
		} else
			return snprintf(risp, n, "%s", no), 400;
	} else
		return snprintf(risp, n, "comando sconosciuto"), 400;
	return snprintf(risp, n, male ? "scrittura non riuscita" : "ok"), male ? 500 : 200;
}
#endif
