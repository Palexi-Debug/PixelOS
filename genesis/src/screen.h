/* Display zuegig bedienen und beim Start erst einschalten, wenn das erste Bild komplett da ist
 * (vorher steht im Bildspeicher des Displays Rauschen). Gemeinsam fuer PixelOS und Recovery. */
#ifndef PX_SCREEN_H
#define PX_SCREEN_H
#include <appotech/buttons.h>
#include <appotech/display.h>
#include "bands.h"

/* Mehrere Uebertragungsschritte pro Runde, aber begrenzt. Dazwischen Tasten abfragen: sonst vergehen
 * zwischen zwei Messungen mehr als 20 ms und ein einzelner Stoerwert zaehlt als Tastendruck. */
static void px_screen_pump(void) {
    for (int i = 0; i < 64 && apx_display_status() == APX_DISPLAY_BUSY; ++i) { apx_display_poll(); apx_buttons_poll(); }
}

/* Der schnelle Weg (DMA) hinterlaesst in der letzten Spalte einzelne gruene Punkte (Ursache ungeklaert, am Foto
 * ausgemessen). Deshalb den rechten Rand danach noch einmal auf dem langsamen, sauberen Weg zeichnen. */
#define PX_EDGE 2
struct px_out { const uint16_t *shown; struct px_band band[PX_BANDS]; int count, next, edge, failed; };

static int px_out_busy(const struct px_out *o) { return o->edge || o->next < o->count; }

/* Naechsten Teil anstossen, sobald das Display frei ist. */
static void px_out_pump(struct px_out *o) {
    if (!px_out_busy(o) || apx_display_status() != APX_DISPLAY_READY) return;
    if (o->edge) {
        const struct px_band *b = &o->band[o->next - 1];
        (void)apx_display_blit(PX_W - PX_EDGE, (unsigned)b->first, PX_EDGE, (unsigned)b->rows, &o->shown[b->first * PX_W + PX_W - PX_EDGE], PX_W);
        o->edge = 0;
        return;
    }
    const struct px_band *b = &o->band[o->next++];
    if (apx_display_blit_dma(0, (unsigned)b->first, PX_W, (unsigned)b->rows, &o->shown[b->first * PX_W])) { o->failed = 1; o->count = o->next = 0; }
    else o->edge = 1;
}

/* Nur aufrufen, wenn das Display frei und nichts mehr offen ist. Ergebnis: Anzahl uebertragener Zeilen. */
static int px_out_start(struct px_out *o, const uint16_t *frame, uint16_t *shown, int all) {
    int rows = 0;
    o->shown = shown;
    o->count = px_bands(frame, shown, all || o->failed, o->band); /* nach einem Fehler alles neu */
    o->next = o->edge = o->failed = 0;
    for (int i = 0; i < o->count; ++i) rows += o->band[i].rows;
    px_out_pump(o);
    return rows;
}
#endif
