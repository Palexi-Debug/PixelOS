/* Memory: reine Spiellogik, 4x3 Karten, 6 Paare. Die Bilder liegen woanders (px_info.thumbs), hier stehen nur Nummern. */
#ifndef PX_MEMO_H
#define PX_MEMO_H
#include <stdint.h>

#define PX_ME_COLS 4
#define PX_ME_ROWS 3
#define PX_ME_CARDS (PX_ME_COLS * PX_ME_ROWS)
#define PX_ME_PAIRS (PX_ME_CARDS / 2)
#define PX_ME_FLIP 6   /* Schritte zum Umdrehen (20 je s) */
#define PX_ME_SHOW 26  /* so lange liegen zwei falsche Karten offen */
enum { PX_ME_LOAD, PX_ME_RUN, PX_ME_WON };
enum { PX_ME_BACK, PX_ME_OPEN, PX_ME_FOUND };

struct px_memo {
    int state, cur, first, show, moves, found, best, record; /* first: offene erste Karte oder -1; best: 0 = noch keiner */
    int ready, asked, cheer; /* fertige Bilder; Laden angefordert; gerade gewonnen */
    uint8_t card[PX_ME_CARDS], side[PX_ME_CARDS], flip[PX_ME_CARDS]; /* Bildnummer, Seite, Rest der Drehung */
    uint32_t rng;
};

static uint32_t px_memo_rand(struct px_memo *m) {
    if (!m->rng) m->rng = 0x51f15e5u;
    m->rng ^= m->rng << 13; m->rng ^= m->rng >> 17; m->rng ^= m->rng << 5;
    return m->rng >> 4;
}

static void px_memo_reset(struct px_memo *m) {
    m->state = PX_ME_LOAD; m->first = -1; m->asked = 1;
    m->cur = m->show = m->moves = m->found = m->record = m->ready = m->cheer = 0;
    for (int i = 0; i < PX_ME_CARDS; ++i) m->card[i] = m->side[i] = m->flip[i] = 0;
}

/* Alle Bilder sind da: mischen und austeilen. */
static void px_memo_deal(struct px_memo *m) {
    for (int i = 0; i < PX_ME_CARDS; ++i) { m->card[i] = (uint8_t)(i / 2); m->side[i] = PX_ME_BACK; m->flip[i] = 0; }
    for (int i = PX_ME_CARDS - 1; i > 0; --i) {
        int k = (int)(px_memo_rand(m) % (uint32_t)(i + 1));
        uint8_t t = m->card[i]; m->card[i] = m->card[k]; m->card[k] = t;
    }
    m->state = PX_ME_RUN;
    m->first = -1;
    m->show = 0;
}

static void px_memo_turn(struct px_memo *m, int i, int side) { m->side[i] = (uint8_t)side; m->flip[i] = PX_ME_FLIP; }

/* Zwei falsche Karten wieder zudecken. */
static void px_memo_cover(struct px_memo *m) {
    m->show = 0;
    for (int i = 0; i < PX_ME_CARDS; ++i) if (m->side[i] == PX_ME_OPEN) px_memo_turn(m, i, PX_ME_BACK);
}

static void px_memo_move(struct px_memo *m, int dx, int dy) { /* am Rand bleibt der Rahmen stehen */
    int x = m->cur % PX_ME_COLS + dx, y = m->cur / PX_ME_COLS + dy;
    if (x >= 0 && x < PX_ME_COLS && y >= 0 && y < PX_ME_ROWS) m->cur = y * PX_ME_COLS + x;
}

static void px_memo_pick(struct px_memo *m) {
    if (m->show) px_memo_cover(m); /* wer schneller ist, muss nicht warten */
    int i = m->cur;
    if (m->side[i] != PX_ME_BACK || m->flip[i]) return;
    px_memo_turn(m, i, PX_ME_OPEN);
    if (m->first < 0) { m->first = i; return; }
    ++m->moves;
    if (m->card[i] == m->card[m->first]) {
        m->side[i] = m->side[m->first] = PX_ME_FOUND;
        ++m->found;
    } else m->show = PX_ME_SHOW;
    m->first = -1;
}

/* Ein Schritt = 1/20 s. Ergebnis 1 = neu zeichnen. */
static int px_memo_step(struct px_memo *m) {
    int moving = 0;
    if (m->state != PX_ME_RUN) return 0;
    for (int i = 0; i < PX_ME_CARDS; ++i) if (m->flip[i]) { --m->flip[i]; moving = 1; }
    if (m->show && !--m->show) { px_memo_cover(m); moving = 1; }
    if (m->found == PX_ME_PAIRS && !moving) { /* erst wenn die letzte Karte offen liegt */
        m->state = PX_ME_WON;
        m->record = !m->best || m->moves < m->best;
        if (m->record) m->best = m->moves;
        m->cheer = moving = 1;
    }
    return moving;
}
#endif
