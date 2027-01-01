/* Memory: sechs verschiedene Fotos holen (Karte und interner Speicher), je Runde ein kleines Stueck. Liest nur.
 * Nimmt die Lade-Schritte der Galerie und deren Vorschau-Speicher; beide sind nie gleichzeitig offen. */
#ifndef PX_MEMO_LOAD_H
#define PX_MEMO_LOAD_H
#include "gallery.h"

#define PX_ME_TRIES 24 /* so viele Fotos hoechstens ansehen, danach fuellen gemalte Bilder auf */
#define PX_ME_PATIENCE (10u * 32768u) /* und hoechstens so lange suchen */

/* Ergebnis 1 = Anzeige geaendert. Ist alles da, wird ausgeteilt. */
static int px_memo_load(struct px_gal *g, struct px_memo *m) {
    static uint8_t seen[PX_GAL_MAX / 8];
    static int tries;
    static uint32_t began;
    if (!g->open) {
        (void)px_gal_open(g); /* ohne Karte bleibt die Liste leer oder enthaelt nur interne Fotos */
        memset(seen, 0, sizeof seen);
        tries = 0;
        began = apx_ticks();
        return 0;
    }
    int photos = g->count - g->clips, r = 0; /* Videos stehen hinten */
    if (g->load) r = px_gal_load_step(g);
    else if (m->ready < PX_ME_PAIRS && tries < PX_ME_TRIES && tries < photos && (uint32_t)(apx_ticks() - began) < PX_ME_PATIENCE) {
        int i = (int)(px_memo_rand(m) % (uint32_t)photos);
        while (seen[i >> 3] >> (i & 7) & 1) i = (i + 1) % photos;
        seen[i >> 3] |= (uint8_t)(1 << (i & 7));
        ++tries;
        (void)px_gal_load_start(g, px_gal_name[i]); /* geht nicht: naechste Runde ein anderes */
        return 0;
    } else {
        for (int k = 0; m->ready < PX_ME_PAIRS; ++k) px_memo_motif(px_gal_full, px_gal_thumb[m->ready++], k);
        px_gal_close(g);
        px_memo_deal(m);
        return 1;
    }
    if (r <= 0) return 0;
    px_nv_card(px_gal_nv, PX_GAL_PITCH, px_gal_thumb[m->ready]);
    for (int k = 0; k < m->ready; ++k) if (px_memo_alike(px_gal_thumb[k], px_gal_thumb[m->ready])) return 0;
    ++m->ready;
    return 1;
}
#endif
