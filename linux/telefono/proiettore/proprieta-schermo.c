/* proprieta-schermo: elenca le regolazioni che il kernel espone per schermo, piani e uscita. SOLA LETTURA.
 * Serve a sapere se luminosita', contrasto, saturazione e tabella colore si possono far fare al chip, senza scaldare. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <xf86drm.h>
#include <xf86drmMode.h>
static void elenca(int f, uint32_t id, uint32_t tipo, const char *che)
{
	drmModeObjectProperties *o = drmModeObjectGetProperties(f, id, tipo);
	printf("%s %u\n", che, id);
	for (uint32_t i = 0; o && i < o->count_props; i++) {
		drmModePropertyRes *p = drmModeGetProperty(f, o->props[i]);
		if (!p)
			continue;
		printf("  %-24s = %llu", p->name, (unsigned long long)o->prop_values[i]);
		if (p->flags & DRM_MODE_PROP_RANGE && p->count_values > 1)
			printf("  (da %llu a %llu)", (unsigned long long)p->values[0], (unsigned long long)p->values[1]);
		if (p->flags & DRM_MODE_PROP_IMMUTABLE)
			printf("  fissa");
		if (strstr(p->name, "GAMMA") || strstr(p->name, "CTM") || strstr(p->name, "bright") || strstr(p->name, "contrast") || strstr(p->name, "satur") || strstr(p->name, "hue"))
			printf("  <-- utile per il colore");
		puts("");
		drmModeFreeProperty(p);
	}
	if (o)
		drmModeFreeObjectProperties(o);
}
int main(void)
{
	int visti = 0;
	for (int k = 0; k < 2; k++) {
		char n[32];
		snprintf(n, sizeof n, "/dev/dri/card%d", k);
		int f = open(n, O_RDWR | O_CLOEXEC);
		if (f < 0) {
			printf("%s: %s\n", n, strerror(errno));
			continue;
		}
		drmSetClientCap(f, DRM_CLIENT_CAP_UNIVERSAL_PLANES, 1);
		drmSetClientCap(f, DRM_CLIENT_CAP_ATOMIC, 1);
		drmModeRes *r = drmModeGetResources(f);
		for (int i = 0; r && i < r->count_crtcs; i++) {
			drmModeCrtc *c = drmModeGetCrtc(f, r->crtcs[i]);
			elenca(f, r->crtcs[i], DRM_MODE_OBJECT_CRTC, "schermo");
			if (c)
				printf("  punti della tabella gamma: %d\n", c->gamma_size), drmModeFreeCrtc(c);
			visti++;
		}
		for (int i = 0; r && i < r->count_connectors; i++)
			elenca(f, r->connectors[i], DRM_MODE_OBJECT_CONNECTOR, "uscita");
		drmModePlaneRes *p = drmModeGetPlaneResources(f);
		for (uint32_t i = 0; p && i < p->count_planes; i++)
			elenca(f, p->planes[i], DRM_MODE_OBJECT_PLANE, "piano");
		close(f);
	}
	return !visti;
}
