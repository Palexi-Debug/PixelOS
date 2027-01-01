/* Memory zeichnen, dazu die Ersatzbilder, falls es weniger als sechs verschiedene Fotos gibt. Keine Hardware. */
#ifndef PX_MEMO_DRAW_H
#define PX_MEMO_DRAW_H
#include "figure.h"

#define PX_ME_W 50 /* Kartenbild; ein Bild liegt dicht gepackt am Anfang eines Vorschau-Felds der Galerie */
#define PX_ME_H 44
#define PX_ME_SLOT (PX_THUMB_W * PX_THUMB_H)

/* Ersatzbild k = 0..5 nach out. scratch: Zeichenflaeche PX_W breit, mindestens PX_ME_H Zeilen, wird ueberschrieben. */
static void px_memo_motif(uint16_t *scratch, uint16_t *out, int k) {
    static const uint16_t ground[PX_ME_PAIRS] = {PX_RGB(60, 110, 190), PX_RGB(90, 60, 130), PX_RGB(70, 140, 80), PX_RGB(250, 225, 230), PX_RGB(70, 130, 140), PX_RGB(130, 200, 250)};
    int twice = k >= 2; /* kleine Bilder doppelt so gross */
    for (int y = 0; y < PX_ME_H; ++y) for (int x = 0; x < PX_ME_W; ++x) scratch[y * PX_W + x] = ground[k];
    switch (k) {
    case 0: px_buddy(scratch, 10, 7, PX_EYES_HAPPY, 0, 8, 8); px_arms(scratch, 10, 7, PX_ARMS_UP, 0); break;
    case 1: px_silicon(scratch, 9, 6, PX_MOOD_HAPPY, 0, 0); break;
    case 2: px_sprite(scratch, 5, 3, px_cat_sit, 16, 0, PX_H); break;
    case 3: px_heart(scratch, 8, 8); break;
    case 4: px_cup(scratch, 5, 8); px_steam(scratch, 11, 5, 0); break;
    default: px_sprite(scratch, 5, 7, px_plane, 7, 0, PX_H); break;
    }
    for (int y = 0; y < PX_ME_H; ++y)
        for (int x = 0; x < PX_ME_W; ++x) out[y * PX_ME_W + x] = scratch[(y >> twice) * PX_W + (x >> twice)];
}

/* Sehen zwei Bilder fast gleich aus (Serienbild, zweimal dasselbe)? Mittlerer Unterschied je Farbe, 0..63. */
static int px_memo_alike(const uint16_t *a, const uint16_t *b) {
    uint32_t sum = 0, n = 0;
    for (int i = 0; i < PX_ME_W * PX_ME_H; i += 3, n += 3) {
        int r = (a[i] >> 11) - (b[i] >> 11), g = (a[i] >> 5 & 63) - (b[i] >> 5 & 63), v = (a[i] & 31) - (b[i] & 31);
        sum += (uint32_t)((r < 0 ? -r : r) * 2 + (g < 0 ? -g : g) + (v < 0 ? -v : v) * 2);
    }
    return sum < n * 5u;
}

/* Eine Karte, beim Umdrehen schmaler (w statt PX_ME_W). picture 0 = Rueckseite. */
static void px_memo_card(uint16_t *fb, int x, int y, int w, const uint16_t *picture) {
    int left = x + (PX_ME_W - w) / 2;
    if (w <= 0) return;
    if (picture) {
        for (int r = 0; r < PX_ME_H; ++r)
            for (int c = 0; c < w; ++c) fb[(y + r) * PX_W + left + c] = picture[r * PX_ME_W + c * PX_ME_W / w];
        return;
    }
    px_rect(fb, left, y, w, PX_ME_H, PX_DIM);
    if (w > 4) px_rect(fb, left + 2, y + 2, w - 4, PX_ME_H - 4, PX_PANEL);
    if (w == PX_ME_W) /* die Kamera vom Startbild */
        for (int r = 0; r < 11; ++r)
            for (int c = 0; c < 16; ++c) if (px_logo[r] & (0x8000 >> c)) px_rect(fb, x + 9 + c * 2, y + 11 + r * 2, 2, 2, PX_GREEN);
}

static void px_memo_render(const struct px_memo *m, const struct px_info *in, uint16_t *fb) {
    char line[32], *p;
    px_rect(fb, 0, 0, PX_W, 21, PX_PANEL);
    px_text(fb, 6, 7, "MEMORY", 1, PX_GREEN);
    px_num(px_put(line, "ZÜGE "), (uint32_t)m->moves, 1);
    px_text(fb, 64, 7, line, 1, PX_TEXT);
    if (m->best) { px_num(px_put(line, "BESTE "), (uint32_t)m->best, 1); px_text(fb, 120, 7, line, 1, PX_DIM); }
    px_status(fb, in);
    if (m->state == PX_ME_LOAD) {
        px_center(fb, 62, "MISCHE...", 2, PX_TEXT);
        for (int i = 0; i < PX_ME_PAIRS; ++i) {
            px_rect(fb, 38 + i * 25, 94, 19, 24, i < m->ready ? PX_GREEN : PX_DIM);
            px_rect(fb, 40 + i * 25, 96, 15, 20, PX_PANEL);
            if (i < m->ready) px_heart(fb, 43 + i * 25, 103);
        }
        px_footer(fb, "LINKS: ZURÜCK");
        return;
    }
    for (int i = 0; i < PX_ME_CARDS; ++i) {
        int x = 4 + i % PX_ME_COLS * 54, y = 25 + i / PX_ME_COLS * 48, f = m->flip[i], open = m->side[i] != PX_ME_BACK;
        /* Drehung: erst wird die alte Seite schmal, dann die neue breit */
        int w = f > PX_ME_FLIP / 2 ? PX_ME_W * (f - PX_ME_FLIP / 2) / (PX_ME_FLIP / 2 + 1) : PX_ME_W * (PX_ME_FLIP / 2 + 1 - f) / (PX_ME_FLIP / 2 + 1);
        if (f > PX_ME_FLIP / 2) open = !open;
        if (i == m->cur && m->state == PX_ME_RUN) px_rect(fb, x - 2, y - 2, PX_ME_W + 4, PX_ME_H + 4, m->side[i] == PX_ME_FOUND ? PX_DIM : PX_GREEN);
        if (i == m->cur && w < PX_ME_W) px_rect(fb, x, y, PX_ME_W, PX_ME_H, PX_BG);
        px_memo_card(fb, x, y, w, open && in->thumbs ? in->thumbs + m->card[i] * PX_ME_SLOT : 0);
        if (m->side[i] == PX_ME_FOUND && !f) { /* Haken: gefunden */
            px_rect(fb, x + 36, y + 31, 13, 12, PX_BG);
            for (int k = 0; k < 8; ++k) px_rect(fb, x + 38 + k, y + (k < 3 ? 36 + k : 40 - k + 1), 2, 2, PX_GREEN);
        }
    }
    if (m->state == PX_ME_WON) {
        px_rect(fb, 28, 50, 164, 58, PX_GREEN);
        px_rect(fb, 30, 52, 160, 54, PX_PANEL);
        px_center(fb, 58, "GESCHAFFT!", 2, PX_GREEN);
        p = px_num(line, (uint32_t)m->moves, 1);
        px_put(p, m->record ? " ZÜGE - NEUER REKORD!" : " ZÜGE");
        px_center(fb, 79, line, 1, m->record ? PX_AMBER : PX_TEXT);
        px_center(fb, 93, "AUSLÖSER: NOCHMAL", 1, PX_TEXT);
    }
    px_rect(fb, 0, 168, PX_W, 8, PX_BG);
    px_center(fb, 168, m->state == PX_ME_WON ? "LINKS: ZURÜCK     POWER: MENÜ" : "AUSLÖSER: AUFDECKEN  POWER: MENÜ", 1, PX_DIM);
}
#endif
