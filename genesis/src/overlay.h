/* Oberflaeche ueber dem Livebild: einmal in die Farben des Kamerabilds umrechnen, dann je Bild nur noch kopieren.
 * Keine Hardware, am PC testbar. */
#ifndef PX_OVERLAY_H
#define PX_OVERLAY_H
#include <stdint.h>
#include "gfx.h"
#ifndef PX_OV_BUF
#define PX_OV_BUF
#endif

static uint8_t px_ov_luma[PX_W * PX_H] PX_OV_BUF, px_ov_vu[PX_W * PX_H / 2] PX_OV_BUF, px_ov_mask[PX_W * PX_H] PX_OV_BUF;
static uint8_t px_ov_from[PX_H] PX_OV_BUF, px_ov_to[PX_H] PX_OV_BUF; /* benutzter Bereich je Zeile, from >= to = leer */

/* ov: RGB565, PX_KEY = durchsichtig (BT.601, voller Bereich). */
static void px_ov_set(const uint16_t *ov) {
    uint16_t last = PX_KEY;
    uint8_t ly = 0, lu = 128, lv = 128;
    for (int y = 0; y < PX_H; ++y) {
        int from = PX_W, to = 0;
        const uint16_t *row = ov + y * PX_W;
        uint8_t *mask = px_ov_mask + y * PX_W, *luma = px_ov_luma + y * PX_W, *vu = px_ov_vu + y / 2 * PX_W;
        for (int x = 0; x < PX_W; ++x) {
            uint16_t c = row[x];
            mask[x] = c != PX_KEY;
            if (c == PX_KEY) continue;
            if (from == PX_W) from = x;
            to = x + 1;
            if (c != last) { /* meist grosse einfarbige Flaechen */
                int r = (c >> 11) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3;
                int u = 128 + ((-43 * r - 85 * g + 128 * b) >> 8), v = 128 + ((128 * r - 107 * g - 21 * b) >> 8);
                ly = (uint8_t)((77 * r + 150 * g + 29 * b) >> 8);
                lu = (uint8_t)(u < 0 ? 0 : u > 255 ? 255 : u);
                lv = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
                last = c;
            }
            luma[x] = ly;
            if (!((x | y) & 1)) { vu[x] = lv; vu[x + 1] = lu; }
        }
        px_ov_from[y] = (uint8_t)from;
        px_ov_to[y] = (uint8_t)to;
    }
}

/* In ein Vorschaubild (NV21) zeichnen. */
static void px_ov_apply(uint8_t *luma, uint8_t *vu, unsigned pitch) {
    for (unsigned y = 0; y < PX_H; ++y) {
        const uint8_t *mask = px_ov_mask + y * PX_W, *from = px_ov_luma + y * PX_W, *color = px_ov_vu + y / 2 * PX_W;
        uint8_t *to = luma + y * pitch, *chroma = vu + y / 2 * pitch;
        unsigned x = px_ov_from[y], end = px_ov_to[y];
        for (unsigned i = x; i < end; ++i) if (mask[i]) to[i] = from[i];
        if (y & 1) continue;
        for (unsigned i = (x + 1) & ~1u; i < end; i += 2) if (mask[i]) { chroma[i] = color[i]; chroma[i + 1] = color[i + 1]; }
    }
}
#endif
