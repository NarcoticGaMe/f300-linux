/* ponte: il telefono fa da disco. Il film resta nel telefono; il lettore chiede un punto del file e ponte se lo fa mandare dalla pagina.
 *
 *   ponte [-web /run/video.sock] [-film /run/film.sock] [-chiavetta /run/chiavetta] -- PROGRAMMA [ARGOMENTI]
 *
 * Non apre porte di rete. Il servizio web gli passa le connessioni a /video attraverso il socket "web" (vedi consegna.h), il lettore legge
 * dal socket "film" (vedi telefono_io.h). PROGRAMMA e' fisso: parte quando la pagina offre o sceglie un film e viene fermato quando dice basta.
 * In fondo agli argomenti ponte aggiunge il film: "telefono:" oppure il percorso di un file della chiavetta (la monta lo script "chiavetta").
 * In memoria tiene al massimo 32 MB, vicino al punto che si sta guardando. Sul disco non scrive niente. Non comanda la lampada.
 *
 * Con la pagina parla WebSocket. Dal telefono: "apri BYTE GETTONE" e poi i pezzi (8 byte di posizione, poi i dati); "elenco" per i film della
 * chiavetta, "disco PERCORSO" per sceglierne uno, "guarda" per ritrovare quello gia' partito; "ferma".
 * Verso il telefono: "pezzo DA QUANTI", "stato va|attesa SCORTA", "occupato", "aspetta", "fine CODICE", "film BYTE PERCORSO", "elenco STATO". */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#define B (256 * 1024)      /* un pezzo */
#define POSTI 128           /* pezzi in memoria: 32 MB */
#define AVANTI 88           /* quanti tenerne pronti davanti al lettore */
#define INSIEME 4           /* quanti chiederne in una volta */
#define CLIENTI 8
#define LETTORI 4
#define TESTA 4096          /* richiesta HTTP piu' lunga accettata */
#define PERCORSO 400        /* nome piu' lungo di un film sulla chiavetta, cartelle comprese */
#define ELENCO 300          /* quanti film elencare */
#define MASSIMO (1LL << 40) /* film piu' grande accettato */
#ifndef PERSO
#define PERSO 120 /* secondi senza telefono prima di chiudere il film */
#endif
#ifndef MUTO
#define MUTO 20 /* secondi di silenzio prima di considerarlo staccato */
#endif

static double adesso(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

/* ---------- SHA-1 e base64: servono solo alla stretta di mano di WebSocket ---------- */
static void sha1(const uint8_t *m, size_t n, uint8_t o[20])
{
	uint32_t h[5] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0}, w[80];
	uint8_t t[192] = {0};
	size_t tot = (n + 9 + 63) / 64 * 64;
	if (tot > sizeof t)
		abort();
	memcpy(t, m, n);
	t[n] = 0x80;
	for (int i = 0; i < 8; i++)
		t[tot - 1 - i] = (uint64_t)n * 8 >> 8 * i;
	for (size_t p = 0; p < tot; p += 64) {
		for (int i = 0; i < 16; i++)
			w[i] = (uint32_t)t[p + 4 * i] << 24 | t[p + 4 * i + 1] << 16 | t[p + 4 * i + 2] << 8 | t[p + 4 * i + 3];
#define R(x, k) ((x) << (k) | (x) >> (32 - (k)))
		for (int i = 16; i < 80; i++)
			w[i] = R(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
		uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
		for (int i = 0; i < 80; i++) {
			uint32_t f = i < 20 ? (b & c) | (~b & d) : i < 40 ? b ^ c ^ d : i < 60 ? (b & c) | (b & d) | (c & d) : b ^ c ^ d;
			uint32_t x = R(a, 5) + f + e + w[i] + (i < 20 ? 0x5a827999 : i < 40 ? 0x6ed9eba1 : i < 60 ? 0x8f1bbcdc : 0xca62c1d6);
			e = d, d = c, c = R(b, 30), b = a, a = x;
		}
		h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e;
	}
	for (int i = 0; i < 20; i++)
		o[i] = h[i / 4] >> (24 - 8 * (i % 4));
}
static void base64(const uint8_t *d, int n, char *o)
{
	static const char a[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	for (; n > 0; n -= 3, d += 3) {
		uint32_t v = d[0] << 16 | (n > 1 ? d[1] << 8 : 0) | (n > 2 ? d[2] : 0);
		*o++ = a[v >> 18];
		*o++ = a[v >> 12 & 63];
		*o++ = n > 1 ? a[v >> 6 & 63] : '=';
		*o++ = n > 2 ? a[v & 63] : '=';
	}
	*o = 0;
}

/* ---------- pezzi in memoria ---------- */
enum { LIBERO, CHIESTO, PIENO };
static struct { int64_t b; int stato; uint64_t uso; } posto[POSTI];
static uint8_t *mem;
static uint64_t giro;

/* ---------- film in corso ---------- */
static int64_t grande;   /* byte del film; 0 = nessun film. Se viene dalla chiavetta mem e' vuota e ponte fa solo da telecomando */
static char gettone[33]; /* riconosce lo stesso telefono quando si riattacca */
static int64_t punto;    /* dove sta leggendo il lettore */
static double sparito, detto;
static pid_t figlio;
static double uccidi;
static char **programma;
static int argomenti, elenchi, sweb = -1, sfilm = -1;
static const char *chiavetta = "/run/chiavetta";

static struct cliente {
	int fd, ws; /* fd -1 = libero; ws 0 = sta ancora chiedendo, 1 = aperto, 2 = salutato: si butta quello che arriva ancora */
	double nato, sentito, ping;
	char testa[TESTA + 1];
	int nt;
	uint8_t h[14]; /* intestazione del pacchetto WebSocket */
	int nh;
	uint64_t resta, gira; /* dati ancora da leggere, posizione nella maschera */
	int tipo, fin, op;    /* tipo = messaggio in corso, anche a frammenti */
	uint64_t pos;
	uint8_t da[8], ctl[126];
	int nctl, dove; /* dove = posto che si sta riempiendo */
	char txt[PERCORSO + 32];
} cli[CLIENTI];
static struct cliente *tel; /* il telefono che manda il film */
static struct { int fd, aspetta; double da; struct { uint64_t da; uint32_t n; } c; int nc; } let[LETTORI];

static int64_t lungo(int64_t b) { return grande - b * B < B ? grande - b * B : B; }
static int cerca(int64_t b)
{
	for (int i = 0; i < POSTI; i++)
		if (posto[i].stato != LIBERO && posto[i].b == b)
			return i;
	return -1;
}
static void lascia(struct cliente *c);
static void stacca(struct cliente *c)
{
	if (c->fd < 0)
		return;
	close(c->fd);
	c->fd = -1;
	lascia(c);
}
static void lascia(struct cliente *c)
{
	if (c == tel) {
		tel = 0;
		sparito = adesso();
		for (int i = 0; i < POSTI; i++)
			if (posto[i].stato == CHIESTO)
				posto[i].stato = LIBERO;
	}
}
static int incarta(uint8_t *o, int op, const void *d, int n)
{
	int t = n < 126 ? 2 : 4;
	o[0] = 0x80 | op;
	o[1] = n < 126 ? n : 126;
	if (t == 4)
		o[2] = n >> 8, o[3] = n;
	memcpy(o + t, d, n);
	return n + t;
}
static int manda_op(struct cliente *c, int op, const void *d, int n)
{
	uint8_t o[PERCORSO + 64];
	if (c->fd < 0 || n > PERCORSO + 60)
		return -1;
	n = incarta(o, op, d, n);
	if (send(c->fd, o, n, MSG_DONTWAIT | MSG_NOSIGNAL) == n)
		return 0;
	stacca(c); /* se non passa nemmeno questo il telefono non legge piu' */
	return -1;
}
#define DI(c, ...) do { char s_[100]; manda_op(c, 1, s_, snprintf(s_, sizeof s_, __VA_ARGS__)); } while (0)

/* Chiudere di colpo mentre il telefono sta ancora mandando fa perdere anche l'ultimo messaggio: prima si saluta, poi si aspetta che chiuda lui */
static void saluta(struct cliente *c)
{
	if (c->fd < 0)
		return;
	if (manda_op(c, 8, "\x03\xe8", 2))
		return;
	lascia(c); /* non e' piu' il telefono del film */
	shutdown(c->fd, SHUT_WR);
	c->ws = 2;
	c->nato = adesso();
}
static void via_lettore(int i)
{
	if (let[i].fd >= 0)
		close(let[i].fd);
	let[i].fd = -1;
}
/* chiude il film: codice >= 0 e' l'uscita del lettore, -1 fermato dalla pagina, -2 telefono sparito */
static void finito(int codice)
{
	if (!grande)
		return;
	fprintf(stderr, "ponte: fine %d\n", codice);
	if (tel) {
		struct cliente *t = tel;
		DI(t, "fine %d", codice);
		saluta(t);
	}
	for (int i = 0; i < LETTORI; i++)
		via_lettore(i);
	if (figlio > 0) {
		kill(-figlio, SIGTERM);
		uccidi = adesso() + 5;
	}
	if (mem)
		munmap(mem, (size_t)B * POSTI);
	mem = 0;
	grande = 0;
	memset(posto, 0, sizeof posto);
}
static int lancia(const char *film)
{
	char *a[argomenti + 2];
	memcpy(a, programma, argomenti * sizeof *a);
	a[argomenti] = (char *)film;
	a[argomenti + 1] = 0;
	figlio = fork();
	if (figlio < 0)
		return -1;
	if (!figlio) {
		setpgid(0, 0);
		prctl(PR_SET_PDEATHSIG, SIGTERM);
		sigset_t v;
		sigemptyset(&v);
		sigprocmask(SIG_SETMASK, &v, 0);
		signal(SIGPIPE, SIG_DFL);
		execvp(a[0], a);
		_exit(127);
	}
	setpgid(figlio, figlio);
	return 0;
}
static void apri(struct cliente *c, const char *t)
{
	long long n;
	char g[33];
	int fine = 0;
	if (sscanf(t, "apri %lld %32[0-9a-f]%n", &n, g, &fine) != 2 || t[fine] || strlen(g) != 32 || n < 1 || n > MASSIMO) {
		stacca(c);
		return;
	}
	if (c == tel) { /* un film per connessione */
		stacca(c);
		return;
	}
	if (grande && n == grande && !strcmp(g, gettone)) { /* lo stesso telefono che torna */
		if (tel)
			stacca(tel);
		tel = c;
		detto = 0;
		return;
	}
	if (tel && mem) {
		DI(c, "occupato");
		saluta(c);
		return;
	}
	if (grande)
		finito(mem ? -2 : -1);
	if (figlio > 0) { /* il lettore di prima sta ancora chiudendo */
		DI(c, "aspetta");
		saluta(c);
		return;
	}
	mem = mmap(0, (size_t)B * POSTI, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (mem == MAP_FAILED) {
		mem = 0;
		DI(c, "fine 126");
		saluta(c);
		return;
	}
	grande = n;
	strcpy(gettone, g);
	punto = 0;
	detto = 0;
	tel = c;
	fprintf(stderr, "ponte: film di %lld byte\n", n);
	if (lancia("telefono:"))
		finito(126);
}

/* ---------- chiavetta ---------- */
static int scrivi_tutto(int f, const void *d, int n)
{
	for (int k = 0; k < n;) {
		struct pollfd p = {f, POLLOUT, 0};
		if (poll(&p, 1, 3000) <= 0)
			return -1;
		int r = send(f, (const char *)d + k, n - k, MSG_DONTWAIT | MSG_NOSIGNAL);
		if (r < 0 && errno != EAGAIN && errno != EINTR)
			return -1;
		k += r > 0 ? r : 0;
	}
	return 0;
}
static int testo_buono(const char *s) /* UTF-8 giusto e senza caratteri di controllo: un nome strano non deve far cadere la pagina */
{
	const uint8_t *p = (const uint8_t *)s;
	while (*p) {
		int n = *p < 0x80 ? 0 : *p >= 0xc2 && *p < 0xe0 ? 1 : (*p & 0xf0) == 0xe0 ? 2 : *p >= 0xf0 && *p < 0xf5 ? 3 : -1;
		if (n < 0 || *p < 32 || *p == 127)
			return 0;
		if ((*p == 0xe0 && p[1] < 0xa0) || (*p == 0xed && p[1] > 0x9f) || (*p == 0xf0 && p[1] < 0x90) || (*p == 0xf4 && p[1] > 0x8f))
			return 0;
		for (p++; n; n--, p++)
			if ((*p & 0xc0) != 0x80)
				return 0;
	}
	return 1;
}
static int e_film(const char *n)
{
	static const char *const e[] = {".mp4", ".m4v", ".mov", ".mkv", ".webm", ".ts", ".avi"};
	const char *p = strrchr(n, '.');
	for (unsigned i = 0; p && i < sizeof e / sizeof *e; i++)
		if (!strcasecmp(p, e[i]))
			return 1;
	return 0;
}
static int visti, trovati;
static int fruga(int f, const char *rel, int piani)
{
	char d[PATH_MAX], r[PERCORSO + 1];
	uint8_t o[PERCORSO + 64];
	struct dirent **e = 0;
	struct stat z;
	int male = 0;
	snprintf(d, sizeof d, "%s/%s", chiavetta, rel);
	int n = scandir(d, &e, 0, alphasort);
	for (int giro = 0; giro < 2; giro++) /* prima i film di questa cartella, poi le cartelle dentro */
		for (int i = 0; i < n; i++) {
			const char *q = e[i]->d_name;
			if (male || trovati >= ELENCO || *q == '.' || ++visti > 40000 || snprintf(r, sizeof r, "%s%s%s", rel, *rel ? "/" : "", q) >= (int)sizeof r || !testo_buono(r) ||
			    snprintf(d, sizeof d, "%s/%s", chiavetta, r) >= (int)sizeof d || lstat(d, &z))
				continue;
			if (giro && S_ISDIR(z.st_mode) && piani)
				male = fruga(f, r, piani - 1);
			if (!giro && S_ISREG(z.st_mode) && e_film(q)) {
				char s[PERCORSO + 32];
				int k = snprintf(s, sizeof s, "film %lld %s", (long long)z.st_size, r);
				male = scrivi_tutto(f, o, incarta(o, 1, s, k));
				trovati++;
			}
		}
	for (int i = 0; i < n; i++)
		free(e[i]);
	free(e);
	return male;
}
/* Una chiavetta lenta o rotta puo' bloccare chi la legge: l'elenco lo fa un processo a parte, che poi chiude la connessione da solo */
static void elenca(struct cliente *c)
{
	char p[PATH_MAX], stato[64] = "assente";
	snprintf(p, sizeof p, "%s.chiesta", chiavetta); /* dice allo script che adesso la presa USB serve per una chiavetta */
	int f = open(p, O_WRONLY | O_CREAT | O_CLOEXEC, 0600);
	if (f >= 0)
		close(f);
	pid_t x = elenchi < 2 ? fork() : -1;
	if (x) {
		elenchi += x > 0;
		stacca(c);
		return;
	}
	signal(SIGTERM, SIG_DFL);
	alarm(30);
	for (int i = 0; i < CLIENTI; i++)
		if (&cli[i] != c && cli[i].fd >= 0)
			close(cli[i].fd);
	for (int i = 0; i < LETTORI; i++)
		if (let[i].fd >= 0)
			close(let[i].fd);
	close(sweb);
	close(sfilm);
	snprintf(p, sizeof p, "%s.stato", chiavetta);
	f = open(p, O_RDONLY);
	int n = f < 0 ? 0 : read(f, stato, sizeof stato - 1);
	if (n > 0)
		stato[n] = 0;
	stato[strspn(stato, "abcdefghijklmnopqrstuvwxyz")] = 0;
	if (!strcmp(stato, "pronta") && fruga(c->fd, "", 4))
		_exit(0);
	uint8_t o[128];
	char s[80];
	n = incarta(o, 1, s, snprintf(s, sizeof s, "elenco %s", stato));
	n += incarta(o + n, 8, "\x03\xe8", 2);
	if (!scrivi_tutto(c->fd, o, n) && !shutdown(c->fd, SHUT_WR)) {
		struct pollfd q = {c->fd, POLLIN, 0};
		while (poll(&q, 1, 3000) > 0 && recv(c->fd, o, sizeof o, 0) > 0)
			;
	}
	_exit(0);
}
static void disco(struct cliente *c, const char *nome)
{
	char p[PATH_MAX], v[PATH_MAX], base[PATH_MAX];
	struct stat z;
	int n;
	if (tel && mem) {
		DI(c, "occupato");
		saluta(c);
		return;
	}
	/* il percorso arriva da fuori: deve restare dentro la chiavetta anche passando per i collegamenti */
	snprintf(p, sizeof p, "%s/%s", chiavetta, nome);
	if (!*nome || strlen(nome) > PERCORSO || !testo_buono(nome) || !e_film(nome) || !realpath(chiavetta, base) || !realpath(p, v) || strncmp(v, base, n = strlen(base)) || v[n] != '/' || stat(v, &z) ||
	    !S_ISREG(z.st_mode)) {
		DI(c, "fine 12");
		saluta(c);
		return;
	}
	if (grande)
		finito(mem ? -2 : -1);
	if (figlio > 0) {
		DI(c, "aspetta");
		saluta(c);
		return;
	}
	grande = 1;
	*gettone = 0;
	detto = 0;
	tel = c;
	fprintf(stderr, "ponte: film dalla chiavetta\n");
	if (lancia(v))
		finito(126);
}
static void guarda(struct cliente *c)
{
	if (grande && !mem && !tel) {
		tel = c;
		detto = 0;
		return;
	}
	if (tel)
		DI(c, "occupato");
	else
		DI(c, "fine -3");
	saluta(c);
}

/* ---------- lettore ---------- */
static void servi(int i)
{
	if (let[i].fd < 0 || !let[i].aspetta)
		return;
	uint64_t da = let[i].c.da;
	uint32_t n = let[i].c.n;
	int32_t r = 0;
	int k = 0;
	if (da < (uint64_t)grande) {
		k = cerca(da / B);
		if (k < 0 || posto[k].stato != PIENO)
			return;
		r = lungo(da / B) - da % B;
		if ((uint32_t)r > n)
			r = n;
		posto[k].uso = ++giro;
	}
	struct iovec v[2] = {{&r, 4}, {mem + (size_t)k * B + da % B, r}};
	struct msghdr m = {.msg_iov = v, .msg_iovlen = 2};
	let[i].aspetta = 0;
	if (sendmsg(let[i].fd, &m, MSG_DONTWAIT | MSG_NOSIGNAL) != 4 + r)
		via_lettore(i);
}
static void chiede(int i)
{
	int n = recv(let[i].fd, (char *)&let[i].c + let[i].nc, 12 - let[i].nc, MSG_DONTWAIT);
	if (n < 0 && (errno == EAGAIN || errno == EINTR))
		return;
	if (n <= 0 || let[i].aspetta) {
		via_lettore(i);
		return;
	}
	if ((let[i].nc += n) < 12)
		return;
	let[i].nc = 0;
	if (!let[i].c.n || let[i].c.n > 65536) {
		via_lettore(i);
		return;
	}
	let[i].aspetta = 1;
	let[i].da = adesso();
	if (let[i].c.da < (uint64_t)grande)
		punto = let[i].c.da;
	servi(i);
}
static void nuovo_lettore(int s)
{
	int f = accept4(s, 0, 0, SOCK_CLOEXEC | SOCK_NONBLOCK), i, g = 512 * 1024;
	if (f < 0)
		return;
	for (i = 0; i < LETTORI && let[i].fd >= 0; i++)
		;
	uint64_t n = grande;
	setsockopt(f, SOL_SOCKET, SO_SNDBUF, &g, sizeof g);
	if (i == LETTORI || !mem || send(f, &n, 8, MSG_DONTWAIT | MSG_NOSIGNAL) != 8) {
		close(f);
		return;
	}
	memset(&let[i], 0, sizeof let[i]);
	let[i].fd = f;
}

/* ---------- quali pezzi chiedere al telefono ---------- */
static int posto_per(int64_t b, int64_t da, int serve)
{
	int m = -1;
	for (int i = 0; i < POSTI; i++) {
		if (posto[i].stato == LIBERO)
			return i;
		int64_t q = posto[i].b;
		if (posto[i].stato == CHIESTO || (!serve && q >= da && q < b))
			continue;
		if (m < 0 || posto[i].uso < posto[m].uso)
			m = i;
	}
	return m;
}
static void chiedi(void)
{
	int volo = 0;
	int64_t p = punto / B, fine = (grande + B - 1) / B, v[LETTORI + AVANTI];
	int nv = 0, urgenti = 0;
	if (!tel || !mem)
		return;
	for (int i = 0; i < POSTI; i++)
		volo += posto[i].stato == CHIESTO;
	for (int i = 0; i < LETTORI; i++) /* prima chi sta aspettando, poi la scorta */
		if (let[i].fd >= 0 && let[i].aspetta)
			v[nv++] = let[i].c.da / B;
	urgenti = nv;
	for (int64_t b = p; b < p + AVANTI && b < fine; b++)
		v[nv++] = b;
	for (int i = 0; i < nv && volo < INSIEME && tel; i++) {
		if (cerca(v[i]) >= 0)
			continue;
		int k = posto_per(v[i], p, i < urgenti);
		if (k < 0)
			return;
		posto[k].stato = CHIESTO;
		posto[k].b = v[i];
		posto[k].uso = ++giro;
		volo++;
		DI(tel, "pezzo %" PRId64 " %" PRId64, v[i] * B, lungo(v[i]));
	}
}
static void racconta(void)
{
	double o = adesso();
	if (!tel || o - detto < .5)
		return;
	detto = o;
	int64_t p = punto / B, b = p, s = 0;
	int a = 0, k;
	for (; mem && b * B < grande && (k = cerca(b)) >= 0 && posto[k].stato == PIENO; b++)
		s += lungo(b);
	for (int i = 0; i < LETTORI; i++)
		a |= let[i].fd >= 0 && let[i].aspetta && o - let[i].da > .7;
	DI(tel, "stato %s %" PRId64, a ? "attesa" : "va", s);
}

/* ---------- WebSocket ---------- */
static int messaggio(struct cliente *c) /* -1 = chiudi */
{
	if (c->tipo == 1) {
		c->txt[c->pos] = 0;
		if (strlen(c->txt) != c->pos)
			return -1;
		if (!strncmp(c->txt, "apri ", 5))
			apri(c, c->txt);
		else if (!strcmp(c->txt, "ferma") && c == tel)
			finito(-1);
		else if (c == tel)
			return -1; /* un telefono, un film */
		else if (!strncmp(c->txt, "disco ", 6))
			disco(c, c->txt + 6);
		else if (!strcmp(c->txt, "guarda"))
			guarda(c);
		else if (!strcmp(c->txt, "elenco"))
			elenca(c);
		else
			return -1;
		return 0;
	}
	if (c->dove < 0 || (int64_t)c->pos - 8 != lungo(posto[c->dove].b))
		return -1;
	posto[c->dove].stato = PIENO;
	posto[c->dove].uso = ++giro;
	c->dove = -1;
	for (int i = 0; i < LETTORI; i++)
		servi(i);
	return 0;
}
static int dati(struct cliente *c, uint8_t *d, size_t n) /* dati gia' senza maschera */
{
	if (c->op & 8) {
		memcpy(c->ctl + c->nctl, d, n);
		c->nctl += n;
		return 0;
	}
	if (c->tipo == 1) {
		if (c->pos + n >= sizeof c->txt)
			return -1;
		memcpy(c->txt + c->pos, d, n);
		c->pos += n;
		return 0;
	}
	if (c != tel || !mem)
		return -1;
	while (n && c->pos < 8) {
		c->da[c->pos++] = *d++;
		n--;
	}
	if (c->pos == 8 && c->dove < 0) {
		uint64_t a = 0;
		for (int i = 0; i < 8; i++)
			a = a << 8 | c->da[i];
		if (a % B || a >= (uint64_t)grande || (c->dove = cerca(a / B)) < 0 || posto[c->dove].stato != CHIESTO) {
			c->dove = -1;
			return -1; /* un pezzo che nessuno ha chiesto */
		}
	}
	if (n) {
		if (c->pos - 8 + n > (uint64_t)lungo(posto[c->dove].b))
			return -1;
		memcpy(mem + (size_t)c->dove * B + c->pos - 8, d, n);
		c->pos += n;
	}
	return 0;
}
static int pacchetti(struct cliente *c, uint8_t *d, size_t n)
{
	while (n) {
		if (c->nh >= 0) { /* intestazione */
			c->h[c->nh++] = *d++;
			n--;
			if (c->nh < 2)
				continue;
			int l = c->h[1] & 127, e = l == 126 ? 2 : l == 127 ? 8 : 0;
			if ((c->h[0] & 0x70) || !(c->h[1] & 128))
				return -1;
			if (c->nh < 6 + e)
				continue;
			c->resta = e ? 0 : l;
			for (int i = 0; i < e; i++)
				c->resta = c->resta << 8 | c->h[2 + i];
			memmove(c->h + 2, c->h + 2 + e, 4); /* maschera */
			c->fin = c->h[0] >> 7;
			c->op = c->h[0] & 15;
			c->gira = 0;
			if (c->op & 8) {
				if (!c->fin || c->resta > 125 || c->op > 10)
					return -1;
				c->nctl = 0;
			} else {
				if (c->op > 2 || (c->op == 0) != (c->tipo != 0) || c->resta > B + 8)
					return -1;
				if (c->op) {
					c->tipo = c->op;
					c->pos = 0;
					c->dove = -1;
				}
			}
			c->nh = -1;
		}
		size_t q = n < c->resta ? n : c->resta;
		if (q) {
			for (size_t i = 0; i < q; i++)
				d[i] ^= c->h[2 + (c->gira++ & 3)];
			if (dati(c, d, q))
				return -1;
			d += q;
			n -= q;
			c->resta -= q;
		}
		if (c->resta)
			continue;
		c->nh = 0;
		if (c->op == 8)
			return -1;
		if (c->op == 9 && manda_op(c, 10, c->ctl, c->nctl))
			return 0;
		if (!(c->op & 8) && c->fin) {
			if (messaggio(c))
				return -1;
			if (c->fd < 0 || c->ws == 2)
				return 0;
			c->tipo = 0;
		}
	}
	return 0;
}
/* valore di un'intestazione; -1 se manca o compare due volte */
static int campo(const char *t, const char *nome, char *o, int n)
{
	int l = strlen(nome), v = 0;
	for (const char *r = strstr(t, "\r\n"); r && r[2] != '\r'; r = strstr(r + 2, "\r\n")) {
		if (strncasecmp(r + 2, nome, l) || r[2 + l] != ':')
			continue;
		const char *a = r + 3 + l, *z = strstr(a, "\r\n");
		while (*a == ' ')
			a++;
		while (z > a && z[-1] == ' ')
			z--;
		if (v++ || z - a >= n)
			return -1;
		memcpy(o, a, z - a);
		o[z - a] = 0;
	}
	return v ? 0 : -1;
}
static void rifiuta(struct cliente *c, const char *che)
{
	char s[160];
	int n = snprintf(s, sizeof s, "HTTP/1.1 %s\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", che);
	if (send(c->fd, s, n, MSG_DONTWAIT | MSG_NOSIGNAL) < 0) { /* pazienza */
	}
	stacca(c);
}
static void stretta(struct cliente *c)
{
	char host[64], ip[64], orig[80], up[32], ver[8], k[40], x[100];
	struct in_addr a;
	c->testa[c->nt] = 0;
	char *f = strstr(c->testa, "\r\n\r\n");
	if (!f) {
		if (c->nt == TESTA || strlen(c->testa) != (size_t)c->nt)
			rifiuta(c, "400 Bad Request");
		return;
	}
	/* Host deve essere un indirizzo, non un nome: cosi' un sito esterno non puo' farsi passare per il proiettore */
	if (strncmp(c->testa, "GET /video HTTP/1.1\r\n", 21) || campo(c->testa, "Host", host, sizeof host) || campo(c->testa, "Origin", orig, sizeof orig)) {
		rifiuta(c, "403 Forbidden");
		return;
	}
	strcpy(ip, host);
	ip[strcspn(ip, ":")] = 0;
	snprintf(x, sizeof x, "http://%s", host);
	if (inet_pton(AF_INET, ip, &a) != 1 || strcmp(x, orig)) {
		rifiuta(c, "403 Forbidden");
		return;
	}
	if (campo(c->testa, "Upgrade", up, sizeof up) || strcasecmp(up, "websocket") || campo(c->testa, "Sec-WebSocket-Version", ver, sizeof ver) || strcmp(ver, "13") ||
	    campo(c->testa, "Sec-WebSocket-Key", k, sizeof k) || strlen(k) != 24) {
		rifiuta(c, "400 Bad Request");
		return;
	}
	uint8_t s[20];
	char b[32], r[200];
	int n = snprintf(x, sizeof x, "%s258EAFA5-E914-47DA-95CA-C5AB0DC85B11", k);
	sha1((uint8_t *)x, n, s);
	base64(s, 20, b);
	n = snprintf(r, sizeof r, "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n", b);
	if (send(c->fd, r, n, MSG_DONTWAIT | MSG_NOSIGNAL) != n) {
		stacca(c);
		return;
	}
	c->ws = 1;
	c->dove = -1;
	c->sentito = c->ping = adesso();
	int gia = c->nt - (f + 4 - c->testa);
	if (gia && pacchetti(c, (uint8_t *)f + 4, gia))
		stacca(c);
}
static void ascolta(struct cliente *c)
{
	static uint8_t b[65536];
	int n = c->ws ? recv(c->fd, b, sizeof b, MSG_DONTWAIT) : recv(c->fd, c->testa + c->nt, TESTA - c->nt, MSG_DONTWAIT);
	if (n < 0 && (errno == EAGAIN || errno == EINTR))
		return;
	if (n <= 0) {
		stacca(c);
		return;
	}
	if (c->ws == 2)
		return;
	c->sentito = adesso();
	if (!c->ws) {
		c->nt += n;
		stretta(c);
	} else if (pacchetti(c, b, n))
		stacca(c);
}
/* una connessione dal servizio web: il descrittore e quello che aveva gia' letto */
static void nuovo_cliente(int s)
{
	int w = accept4(s, 0, 0, SOCK_CLOEXEC), f = -1, i;
	if (w < 0)
		return;
	struct timeval tv = {1, 0};
	setsockopt(w, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
	char b[TESTA];
	union { struct cmsghdr h; char c[CMSG_SPACE(sizeof(int))]; } u;
	struct iovec v = {b, sizeof b};
	struct msghdr m = {.msg_iov = &v, .msg_iovlen = 1, .msg_control = &u, .msg_controllen = sizeof u};
	int n = recvmsg(w, &m, MSG_CMSG_CLOEXEC);
	close(w);
	struct cmsghdr *h = n >= 0 ? CMSG_FIRSTHDR(&m) : 0;
	if (h && h->cmsg_level == SOL_SOCKET && h->cmsg_type == SCM_RIGHTS)
		memcpy(&f, CMSG_DATA(h), sizeof f);
	if (f < 0)
		return;
	for (i = 0; i < CLIENTI && cli[i].fd >= 0; i++)
		;
	if (i == CLIENTI || (m.msg_flags & (MSG_TRUNC | MSG_CTRUNC))) {
		close(f);
		return;
	}
	memset(&cli[i], 0, sizeof cli[i]);
	cli[i].fd = f;
	cli[i].nato = cli[i].sentito = adesso();
	memcpy(cli[i].testa, b, n);
	cli[i].nt = n;
	if (n)
		stretta(&cli[i]);
}
static int porta(const char *p, int tipo)
{
	struct sockaddr_un a = {.sun_family = AF_UNIX};
	int s = socket(AF_UNIX, tipo | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
	if (s < 0 || strlen(p) >= sizeof a.sun_path)
		return -1;
	strcpy(a.sun_path, p);
	unlink(p);
	umask(077);
	if (bind(s, (void *)&a, sizeof a) || listen(s, 8))
		return -1;
	return s;
}
static volatile sig_atomic_t basta;
static void segnale(int s) { basta = s; }

int main(int c, char **v)
{
	const char *pw = "/run/video.sock", *pf = "/run/film.sock";
	int i = 1;
	for (; i + 1 < c && strcmp(v[i], "--"); i += 2) {
		if (!strcmp(v[i], "-web"))
			pw = v[i + 1];
		else if (!strcmp(v[i], "-film"))
			pf = v[i + 1];
		else if (!strcmp(v[i], "-chiavetta"))
			chiavetta = v[i + 1];
		else
			break;
	}
	if (i + 1 >= c || strcmp(v[i], "--"))
		return fprintf(stderr, "Uso: ponte [-web SOCKET] [-film SOCKET] [-chiavetta CARTELLA] -- PROGRAMMA [ARGOMENTI]\n"), 2;
	programma = v + i + 1;
	argomenti = c - i - 1;
	struct sigaction sa = {.sa_handler = segnale};
	sigaction(SIGTERM, &sa, 0);
	sigaction(SIGINT, &sa, 0);
	signal(SIGPIPE, SIG_IGN);
	for (i = 0; i < CLIENTI; i++)
		cli[i].fd = -1;
	for (i = 0; i < LETTORI; i++)
		let[i].fd = -1;
	int web = sweb = porta(pw, SOCK_SEQPACKET), film = sfilm = porta(pf, SOCK_STREAM);
	if (web < 0 || film < 0)
		return perror("ponte"), 1;
	while (!basta) {
		struct pollfd p[2 + CLIENTI + LETTORI] = {{web, POLLIN, 0}, {film, POLLIN, 0}};
		for (i = 0; i < CLIENTI; i++)
			p[2 + i] = (struct pollfd){cli[i].fd, POLLIN, 0};
		for (i = 0; i < LETTORI; i++)
			p[2 + CLIENTI + i] = (struct pollfd){let[i].fd, POLLIN, 0};
		int fermo = !grande && figlio <= 0 && !elenchi;
		for (i = 0; i < CLIENTI; i++)
			fermo &= cli[i].fd < 0;
		if (poll(p, 2 + CLIENTI + LETTORI, fermo ? -1 : 250) < 0)
			continue;
		for (i = 0; i < CLIENTI; i++)
			if (p[2 + i].revents && cli[i].fd == p[2 + i].fd)
				ascolta(&cli[i]);
		for (i = 0; i < LETTORI; i++)
			if (p[2 + CLIENTI + i].revents && let[i].fd == p[2 + CLIENTI + i].fd)
				chiede(i);
		if (p[0].revents)
			nuovo_cliente(web);
		if (p[1].revents)
			nuovo_lettore(film);
		double o = adesso();
		for (i = 0; i < CLIENTI; i++) {
			if (cli[i].fd < 0)
				continue;
			if ((!cli[i].ws || &cli[i] != tel) && o - cli[i].nato > 5)
				stacca(&cli[i]);
			else if (o - cli[i].sentito > MUTO)
				stacca(&cli[i]);
			else if (cli[i].ws == 1 && o - cli[i].ping > MUTO / 4.) {
				cli[i].ping = o;
				manda_op(&cli[i], 9, "", 0);
			}
		}
		int e;
		pid_t x;
		while ((x = waitpid(-1, &e, WNOHANG)) > 0) {
			if (x != figlio) {
				elenchi--;
				continue;
			}
			figlio = 0;
			uccidi = 0;
			finito(WIFEXITED(e) ? WEXITSTATUS(e) : 128 + WTERMSIG(e));
		}
		if (figlio > 0 && uccidi && o > uccidi) {
			kill(-figlio, SIGKILL);
			uccidi = 0;
		}
		if (mem && !tel && o - sparito > PERSO)
			finito(-2);
		chiedi();
		racconta();
	}
	finito(-1);
	if (figlio > 0) {
		for (i = 0; i < 50 && waitpid(figlio, 0, WNOHANG) == 0; i++)
			usleep(100000);
		if (i == 50)
			kill(-figlio, SIGKILL);
	}
	unlink(pw);
	unlink(pf);
	return 0;
}
