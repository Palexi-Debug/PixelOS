/* Dekodiertes Foto (NV21, V vor U) in Pixel fuers Display umrechnen. Keine Hardware, am PC testbar. */
#ifndef PX_NV_H
#define PX_NV_H
#include "app.h"

static uint8_t px_clamp8(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

/* Ganzes Bild PX_W x PX_FULL_H. Zwei Nachbarn teilen sich die Farbe, die wird nur einmal gerechnet. */
static void px_nv_full(const uint8_t *nv, int pitch, uint16_t *out) {
    for (int y = 0; y < PX_FULL_H; ++y) {
        const uint8_t *l = nv + y * pitch, *vu = nv + (PX_FULL_H + y / 2) * pitch;
        for (int x = 0; x < PX_W; x += 2, l += 2, vu += 2, out += 2) {
            int v = vu[0] - 128, u = vu[1] - 128, r = 359 * v >> 8, g = (88 * u + 183 * v) >> 8, b = 454 * u >> 8;
            out[0] = PX_RGB(px_clamp8(l[0] + r), px_clamp8(l[0] - g), px_clamp8(l[0] + b));
            out[1] = PX_RGB(px_clamp8(l[1] + r), px_clamp8(l[1] - g), px_clamp8(l[1] + b));
        }
    }
}

/* Vorschaubild direkt aus NV21, Helligkeit als Mittel aus 3x3 Punkten. */
static void px_nv_thumb(const uint8_t *nv, int pitch, uint16_t *out) {
    for (int y = 0; y < PX_THUMB_H; ++y)
        for (int x = 0; x < PX_THUMB_W; ++x) {
            int x0 = x * PX_W / PX_THUMB_W, y0 = y * PX_FULL_H / PX_THUMB_H;
            const uint8_t *p = nv + y0 * pitch + x0, *q = p + pitch, *s = q + pitch, *vu = nv + (PX_FULL_H + (y0 + 1) / 2) * pitch + ((x0 + 1) & ~1);
            int l = (p[0] + p[1] + p[2] + q[0] + q[1] + q[2] + s[0] + s[1] + s[2]) * 57 >> 9, v = vu[0] - 128, u = vu[1] - 128;
            *out++ = PX_RGB(px_clamp8(l + (359 * v >> 8)), px_clamp8(l - ((88 * u + 183 * v) >> 8)), px_clamp8(l + (454 * u >> 8)));
        }
}

/* Kartenbild fuer Memory: mittlerer Ausschnitt (sonst waere es gestaucht), auch hier gemittelt. */
static void px_nv_card(const uint8_t *nv, int pitch, uint16_t *out) {
    const int wide = PX_FULL_H * PX_ME_W / PX_ME_H, left = (PX_W - wide) / 2;
    for (int y = 0; y < PX_ME_H; ++y)
        for (int x = 0; x < PX_ME_W; ++x) {
            int x0 = left + x * wide / PX_ME_W, y0 = y * PX_FULL_H / PX_ME_H;
            const uint8_t *p = nv + y0 * pitch + x0, *q = p + pitch, *s = q + pitch, *vu = nv + (PX_FULL_H + (y0 + 1) / 2) * pitch + ((x0 + 1) & ~1);
            int l = (p[0] + p[1] + p[2] + q[0] + q[1] + q[2] + s[0] + s[1] + s[2]) * 57 >> 9, v = vu[0] - 128, u = vu[1] - 128;
            *out++ = PX_RGB(px_clamp8(l + (359 * v >> 8)), px_clamp8(l - ((88 * u + 183 * v) >> 8)), px_clamp8(l + (454 * u >> 8)));
        }
}
#endif
