/* consegna.h: per il servizio web. Quando arriva "GET /video", gli basta passare la connessione a ponte e chiudere la propria copia:
 *
 *   if (!strncmp(richiesta, "GET /video ", 11)) { if (consegna("/run/video.sock", fd, richiesta, letti)) rispondi(503); close(fd); }
 *
 * "richiesta" e' tutto quello che si e' gia' letto, cosi' com'e'. Host e Origin li controlla ponte. 0 = consegnata, -1 = ponte non c'e'.
 * Dopo la consegna si fa solo close(), mai shutdown(): chiuderebbe anche la copia di ponte. */
#ifndef CONSEGNA_H
#define CONSEGNA_H
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
static int consegna(const char *dove, int fd, const void *letto, size_t n)
{
	struct sockaddr_un a = {.sun_family = AF_UNIX};
	union { struct cmsghdr h; char c[CMSG_SPACE(sizeof(int))]; } u;
	struct iovec v = {(void *)letto, n};
	struct msghdr m = {.msg_iov = &v, .msg_iovlen = 1, .msg_control = &u, .msg_controllen = sizeof u};
	struct cmsghdr *h = CMSG_FIRSTHDR(&m);
	int s = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0), r = -1;
	if (s < 0)
		return -1;
	strncpy(a.sun_path, dove, sizeof a.sun_path - 1);
	memset(&u, 0, sizeof u);
	h->cmsg_level = SOL_SOCKET;
	h->cmsg_type = SCM_RIGHTS;
	h->cmsg_len = CMSG_LEN(sizeof fd);
	memcpy(CMSG_DATA(h), &fd, sizeof fd);
	if (!connect(s, (void *)&a, sizeof a) && sendmsg(s, &m, MSG_NOSIGNAL) == (ssize_t)n)
		r = 0;
	close(s);
	return r;
}
#endif
