/* Kamerabild (NV21) auf dem Display unterbringen: oben 220x164 im Seitenverhaeltnis des Fotos, darunter die Leiste.
 * Keine Hardware, am PC testbar. */
#ifndef PX_VIEWFIT_H
#define PX_VIEWFIT_H
#include <stdint.h>
#include <string.h>
#include "gfx.h"
#define PX_VIEW_H 164 /* 640x480 auf 220 Pixel Breite, wie das Einzelbild der Galerie */

struct px_nv { uint8_t *luma, *vu; unsigned pitch; };

/* Quelle sw x sh nach (x0,y0) in Groesse w x h verkleinern. Alle Masse gerade. */
static void px_view_scale(struct px_nv to, unsigned x0, unsigned y0, unsigned w, unsigned h,
                          const uint8_t *luma, const uint8_t *vu, unsigned pitch, unsigned sw, unsigned sh) {
    uint16_t at[PX_W];
    unsigned wide = sw >= 2 * w; /* stark verkleinert: vier Pixel mitteln, sonst flimmern Kanten */
    for (unsigned x = 0; x < w; ++x) at[x] = (uint16_t)(x * sw / w);
    for (unsigned y = 0; y < h; ++y) {
        const uint8_t *src = luma + y * sh / h * pitch, *next = src + pitch;
        uint8_t *dst = to.luma + (y0 + y) * to.pitch + x0;
        if (wide) for (unsigned x = 0; x < w; ++x) { unsigned i = at[x]; dst[x] = (uint8_t)((src[i] + src[i + 1] + next[i] + next[i + 1] + 2) >> 2); }
        else for (unsigned x = 0; x < w; ++x) dst[x] = src[at[x]];
    }
    for (unsigned y = 0; y < h / 2; ++y) {
        const uint8_t *src = vu + y * sh / h * pitch;
        uint8_t *dst = to.vu + (y0 / 2 + y) * to.pitch + x0;
        for (unsigned x = 0; x < w; x += 2) { unsigned i = at[x] & ~1u; dst[x] = src[i]; dst[x + 1] = src[i + 1]; }
    }
}

/* Die Kamera legt die Farbe direkt hinter ihre 164 Zeilen; das Display erwartet sie hinter 176. Die Leiste wird schwarz. */
static void px_view_open(uint8_t *luma, uint8_t *vu, unsigned pitch) {
    memmove(vu, luma + PX_VIEW_H * pitch, PX_VIEW_H / 2 * pitch);
    memset(luma + PX_VIEW_H * pitch, 0, (PX_H - PX_VIEW_H) * pitch);
    memset(vu + PX_VIEW_H / 2 * pitch, 128, (PX_H - PX_VIEW_H) / 2 * pitch);
}
#endif
