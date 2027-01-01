/* Welche Zeilen haben sich geaendert? Fasst sie zu wenigen Streifen zusammen, damit nur diese uebertragen werden.
 * Vergleicht zwei Pixel auf einmal. Keine Hardware, am PC testbar. Beide Bilder muessen auf 4 Byte liegen. */
#ifndef PX_BANDS_H
#define PX_BANDS_H
#include <stdint.h>
#include "gfx.h"

#define PX_BANDS 6
#define PX_BAND_GAP 8 /* so viele gleiche Zeilen dazwischen lohnen keinen eigenen Streifen */
struct px_band { int first, rows; };

/* Kopiert geaenderte Zeilen von frame nach shown. all = alles neu. Ergebnis: Anzahl Streifen, Zeilen immer gerade. */
static int px_bands(const uint16_t *frame, uint16_t *shown, int all, struct px_band out[PX_BANDS]) {
    int n = 0;
    for (int y = 0; y < PX_H; y += 2) {
        const px_two *a = (const px_two *)(const void *)(frame + y * PX_W);
        px_two *b = (px_two *)(void *)(shown + y * PX_W);
        int i = 0;
        if (!all) while (i < PX_W && a[i] == b[i]) ++i; /* PX_W Paare = zwei Zeilen */
        if (i == PX_W) continue;
        for (; i < PX_W; ++i) b[i] = a[i];
        if (n && (n == PX_BANDS || y - (out[n - 1].first + out[n - 1].rows) <= PX_BAND_GAP)) out[n - 1].rows = y + 2 - out[n - 1].first;
        else { out[n].first = y; out[n].rows = 2; ++n; }
    }
    return n;
}
#endif
