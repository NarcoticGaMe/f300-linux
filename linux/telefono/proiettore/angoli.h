/* angoli.h: i quattro angoli trovati con le foto valgono per un'immagine 16:9. Se la sorgente ha un'altra forma (4:3, 16:10) si ricava il quadrilatero interno,
 * cosi' un cerchio resta un cerchio. q: 8 numeri, punti del pannello, da alto-sinistra in senso orario. */
#ifndef ANGOLI_H
#define ANGOLI_H
static void angoli_adatta(double *q, int W, int H)
{
	double f = (double)W / H * 9 / 16, u = f < 1 ? (1 - f) / 2 : 0, v = f > 1 ? (1 - 1 / f) / 2 : 0;
	if (u < .002 && v < .002)
		return;
	/* omografia dal quadrato unitario al quadrilatero (Heckbert) */
	double x0 = q[0], y0 = q[1], x1 = q[2], y1 = q[3], x2 = q[4], y2 = q[5], x3 = q[6], y3 = q[7];
	double sx = x0 - x1 + x2 - x3, sy = y0 - y1 + y2 - y3, ax = x1 - x2, ay = y1 - y2, bx = x3 - x2, by = y3 - y2, d = ax * by - bx * ay;
	if (d == 0)
		return;
	double g = (sx * by - bx * sy) / d, h = (ax * sy - sx * ay) / d;
	double a = x1 - x0 + g * x1, b = x3 - x0 + h * x3, c = y1 - y0 + g * y1, e = y3 - y0 + h * y3;
	const double p[4][2] = {{u, v}, {1 - u, v}, {1 - u, 1 - v}, {u, 1 - v}};
	for (int i = 0; i < 4; i++) {
		double s = p[i][0], t = p[i][1], z = g * s + h * t + 1;
		q[2 * i] = (a * s + b * t + x0) / z;
		q[2 * i + 1] = (c * s + e * t + y0) / z;
	}
}
#endif
