/* telefono_io.h: fa leggere a FFmpeg il film che sta nel telefono, attraverso ponte. Nel lettore bastano due righe prima di avformat_open_input:
 *
 *   if (!strcmp(f, "telefono:") && tel_ingresso(&fc, "/run/film.sock", &basta)) { DICO("telefono non raggiungibile"); return 1; }
 *
 * Una lettura puo' durare a lungo, se il Wi-Fi rallenta: chi legge deve stare in un filo diverso da chi mostra le immagini.
 * tel_aspetta() dice da quanti secondi si aspetta, per fermare l'orologio del film invece di saltare immagini. */
#ifndef TELEFONO_IO_H
#define TELEFONO_IO_H
#include <errno.h>
#include <libavformat/avformat.h>
#include <poll.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>
struct tel_io { int fd; int64_t pos, grande; volatile sig_atomic_t *basta; };
static _Atomic double tel_da; /* 0 = non sta aspettando */
static double tel_ora(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}
static inline double tel_aspetta(void)
{
	double d = tel_da;
	return d ? tel_ora() - d : 0;
}
static int tel_tutti(struct tel_io *t, void *b, int n)
{
	for (int k = 0; k < n;) {
		struct pollfd p = {t->fd, POLLIN, 0};
		if (t->basta && *t->basta)
			return AVERROR_EXIT;
		int r = poll(&p, 1, 200);
		if (r < 0 && errno != EINTR)
			return AVERROR(errno);
		if (r <= 0)
			continue;
		r = recv(t->fd, (char *)b + k, n - k, 0);
		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return AVERROR(EIO); /* ponte ha chiuso: film fermato o telefono sparito */
		k += r;
	}
	return 0;
}
static int tel_leggi_io(void *o, uint8_t *b, int n)
{
	struct tel_io *t = o;
	struct { uint64_t da; uint32_t n; } c = {t->pos, n > 65536 ? 65536 : n};
	int32_t r;
	int e;
	if (t->pos >= t->grande)
		return AVERROR_EOF;
	if (send(t->fd, &c, 12, MSG_NOSIGNAL) != 12)
		return AVERROR(EIO);
	tel_da = tel_ora();
	e = tel_tutti(t, &r, 4);
	if (!e && (r <= 0 || r > (int)c.n))
		e = AVERROR(EIO);
	if (!e)
		e = tel_tutti(t, b, r);
	tel_da = 0;
	if (e)
		return e;
	t->pos += r;
	return r;
}
static int64_t tel_vai(void *o, int64_t p, int da)
{
	struct tel_io *t = o;
	da &= ~AVSEEK_FORCE;
	if (da == AVSEEK_SIZE)
		return t->grande;
	if (da == SEEK_CUR)
		p += t->pos;
	else if (da == SEEK_END)
		p += t->grande;
	else if (da != SEEK_SET)
		return AVERROR(EINVAL);
	return p < 0 ? AVERROR(EINVAL) : (t->pos = p);
}
/* 0 = *f e' pronto per avformat_open_input. Le letture finiscono da sole quando *basta diventa vero */
static int tel_ingresso(AVFormatContext **f, const char *dove, volatile sig_atomic_t *basta)
{
	static struct tel_io t;
	struct sockaddr_un a = {.sun_family = AF_UNIX};
	uint8_t *b;
	strncpy(a.sun_path, dove, sizeof a.sun_path - 1);
	t.basta = basta;
	t.pos = 0;
	t.fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (t.fd < 0 || connect(t.fd, (void *)&a, sizeof a) || tel_tutti(&t, &t.grande, 8) || !(b = av_malloc(65536)))
		return -1;
	*f = avformat_alloc_context();
	if (!*f || !((*f)->pb = avio_alloc_context(b, 65536, 0, &t, tel_leggi_io, 0, tel_vai)))
		return -1;
	return 0;
}
#endif
