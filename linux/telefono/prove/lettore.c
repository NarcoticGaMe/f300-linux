/* lettore di prova: legge un film come farebbe quello vero e stampa un'impronta di tutto quello che ha decodificato.
 *   lettore [-tempo] [-salti] [-quanti N] FILE|telefono:     -tempo = a velocita' vera, -salti = avanti e indietro, con quello che arriva dopo ogni salto
 * Con "telefono:" il film arriva da ponte; il socket e' nella variabile FILM. Lo stesso film, dal disco o dal telefono, deve dare la stessa impronta. */
#include <libavcodec/avcodec.h>
#include <libavutil/adler32.h>
#include <stdio.h>
#include <stdlib.h>
#include "../proiettore/telefono_io.h"
static volatile sig_atomic_t basta;
static void ferma(int s) { basta = s; }
int main(int c, char **v)
{
	AVFormatContext *f = 0;
	int tempo = 0, salti = 0, e, n = 0, na = 0;
	long quanti = 1L << 40;
	double massima = 0;
	for (int i = 1; i < c - 1; i++) {
		tempo |= !strcmp(v[i], "-tempo");
		salti |= !strcmp(v[i], "-salti");
		if (!strcmp(v[i], "-quanti") && i + 1 < c - 1)
			quanti = atol(v[++i]);
	}
	signal(SIGTERM, ferma);
	if (c < 2)
		return 2;
	if (!strcmp(v[c - 1], "telefono:") && tel_ingresso(&f, getenv("FILM"), &basta))
		return puts("telefono non raggiungibile"), 5;
	if ((e = avformat_open_input(&f, v[c - 1], 0, 0)) < 0 || avformat_find_stream_info(f, 0) < 0)
		return printf("non leggibile %s\n", av_err2str(e)), basta ? 143 : 6;
	const AVCodec *d;
	int s = av_find_best_stream(f, AVMEDIA_TYPE_VIDEO, -1, -1, &d, 0);
	if (s < 0)
		return 7;
	AVCodecContext *x = avcodec_alloc_context3(d);
	avcodec_parameters_to_context(x, f->streams[s]->codecpar);
	if (avcodec_open2(x, d, 0))
		return 8;
	AVPacket *p = av_packet_alloc();
	AVFrame *q = av_frame_alloc();
	unsigned a = 1, b = 1;
	double t0 = tel_ora(), base = -1;
	static const double dove[] = {.5, .1, .95, .3, .31, .8, 0};
	for (int k = 0; k < (salti ? 7 : 1); k++) {
		if (salti && (av_seek_frame(f, -1, dove[k] * f->duration, AVSEEK_FLAG_BACKWARD) < 0))
			return puts("salto rifiutato"), 9;
		avcodec_flush_buffers(x);
		double ts = tel_ora();
		int visti = 0;
		while (!basta && n < quanti && visti < (salti ? 25 : 1 << 30)) {
			double tl = tel_ora();
			e = av_read_frame(f, p);
			if (tel_ora() - tl > massima)
				massima = tel_ora() - tl;
			if (e < 0 && e != AVERROR_EOF)
				return printf("lettura interrotta: %s dopo %d immagini\n", av_err2str(e), n), basta ? 143 : 20;
			if (e == 0 && p->stream_index != s) {
				b = av_adler32_update(b, p->data, p->size);
				na++;
				av_packet_unref(p);
				continue;
			}
			avcodec_send_packet(x, e ? 0 : p);
			while (!avcodec_receive_frame(x, q)) {
				if (!visti++ && salti)
					fprintf(stderr, "salto al %2.0f%%: prima immagine dopo %.0f ms\n", 100 * dove[k], 1000 * (tel_ora() - ts));
				n++;
				for (int j = 0; j < 3; j++)
					for (int y = 0; y < (j ? (q->height + 1) / 2 : q->height); y++)
						a = av_adler32_update(a, q->data[j] + y * q->linesize[j], j ? (q->width + 1) / 2 : q->width);
				if (tempo) {
					double pt = q->best_effort_timestamp * av_q2d(f->streams[s]->time_base), o;
					if (base < 0)
						base = tel_ora() - pt;
					o = pt + base - tel_ora();
					if (o > 0)
						usleep(o * 1e6);
				}
			}
			av_packet_unref(p);
			if (e)
				break;
		}
	}
	if (basta)
		return 143;
	printf("%d immagini %08x, %d pacchetti %08x\n", n, a, na, b);
	fprintf(stderr, "%.1f s, lettura piu' lunga %.0f ms\n", tel_ora() - t0, massima * 1000);
	return 0;
}
