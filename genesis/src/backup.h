/* Backup auf Wunsch der App (order.h, Wort SICHERN): den ganzen Flash in eine neue Datei kopieren und danach vergleichen.
 * Der Flash wird nur gelesen. Nur Logik, am PC testbar; Karte und Flash stehen in backup_dev.h. */
#ifndef PX_BACKUP_H
#define PX_BACKUP_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define PX_BK_BYTES 0x200000u /* 2 MiB, der ganze Baustein */
#define PX_BK_STEP 4096u
enum { PX_BK_RUN, PX_BK_DONE, PX_BK_BAD };

struct px_bk { int phase; uint32_t at; }; /* phase: 0 aus, 1 kopieren, 2 vergleichen */
struct px_bk_io { /* 0 = ok */
    int (*flash)(uint32_t at, void *buffer, size_t length);
    int (*put)(const void *buffer, uint32_t length);
    int (*rewind)(void); /* geschriebene Datei schliessen und zum Lesen oeffnen */
    int (*get)(void *buffer, uint32_t length);
};
#ifndef px_bk_a /* auf der Kamera geliehen, siehe backup_dev.h */
static uint8_t px_bk_a[PX_BK_STEP], px_bk_b[PX_BK_STEP];
#endif

/* Ein kleines Stueck, damit Anzeige und Tasten weiterlaufen. */
static int px_bk_step(struct px_bk *b, const struct px_bk_io *io) {
    if (b->phase == 1) {
        if (io->flash(b->at, px_bk_a, PX_BK_STEP) || io->put(px_bk_a, PX_BK_STEP)) return PX_BK_BAD;
        if ((b->at += PX_BK_STEP) < PX_BK_BYTES) return PX_BK_RUN;
        b->phase = 2; b->at = 0;
        return io->rewind() ? PX_BK_BAD : PX_BK_RUN;
    }
    if (b->phase != 2 || io->get(px_bk_a, PX_BK_STEP) || io->flash(b->at, px_bk_b, PX_BK_STEP) || memcmp(px_bk_a, px_bk_b, PX_BK_STEP)) return PX_BK_BAD;
    return (b->at += PX_BK_STEP) < PX_BK_BYTES ? PX_BK_RUN : PX_BK_DONE;
}
static int px_bk_percent(const struct px_bk *b) { return (int)((b->phase == 2 ? 50u : 0u) + b->at / (PX_BK_BYTES / 50u + 1u)); }
#endif
