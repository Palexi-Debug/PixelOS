/* Snake: reine Spiellogik, Feld 22x14. */
#ifndef PX_SNAKE_H
#define PX_SNAKE_H
#include <stdint.h>

#define PX_SN_W 22
#define PX_SN_H 14
#define PX_SN_CELLS (PX_SN_W * PX_SN_H)
enum { PX_SN_WAIT, PX_SN_RUN, PX_SN_OVER };

struct px_snake {
    uint16_t body[PX_SN_CELLS]; /* [0] = Kopf, Zelle = y * W + x */
    int len, dx, dy, ndx, ndy, food, state, score, best;
    uint32_t rng;
};

static void px_snake_food(struct px_snake *s) {
    s->rng ^= s->rng << 13; s->rng ^= s->rng >> 17; s->rng ^= s->rng << 5;
    int k = (int)(s->rng % (uint32_t)(PX_SN_CELLS - s->len));
    for (int c = 0; c < PX_SN_CELLS; ++c) {
        int used = 0;
        for (int i = 0; i < s->len && !used; ++i) used = s->body[i] == c;
        if (!used && !k--) { s->food = c; return; }
    }
}

static void px_snake_reset(struct px_snake *s) {
    s->len = 3; s->score = 0; s->state = PX_SN_WAIT;
    s->dx = s->ndx = 1; s->dy = s->ndy = 0;
    for (int i = 0; i < 3; ++i) s->body[i] = (uint16_t)(7 * PX_SN_W + 6 - i);
    if (!s->rng) s->rng = 2463534242u;
    px_snake_food(s);
}

/* Neue Richtung fuer den naechsten Schritt; direkt umkehren geht nicht. */
static void px_snake_turn(struct px_snake *s, int dx, int dy) {
    if (dx == -s->dx && dy == -s->dy) return;
    s->ndx = dx; s->ndy = dy;
}

static void px_snake_step(struct px_snake *s) {
    if (s->state != PX_SN_RUN) return;
    s->dx = s->ndx; s->dy = s->ndy;
    int x = s->body[0] % PX_SN_W + s->dx, y = s->body[0] / PX_SN_W + s->dy;
    if (x < 0 || y < 0 || x >= PX_SN_W || y >= PX_SN_H) { s->state = PX_SN_OVER; return; }
    int head = y * PX_SN_W + x, eat = head == s->food;
    for (int i = 0; i < s->len - !eat; ++i)
        if (s->body[i] == head) { s->state = PX_SN_OVER; return; }
    if (eat) ++s->len;
    for (int i = s->len - 1; i > 0; --i) s->body[i] = s->body[i - 1];
    s->body[0] = (uint16_t)head;
    if (eat) {
        if (++s->score > s->best) s->best = s->score;
        if (s->len == PX_SN_CELLS) s->state = PX_SN_OVER;
        else px_snake_food(s);
    }
}
#endif
