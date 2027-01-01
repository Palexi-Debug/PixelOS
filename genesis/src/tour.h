/* Anleitung beim ersten Einschalten: Claude zeigt die Tasten, man drueckt sie dabei wirklich. Nur Logik und Zeichnen.
 * Kommt von selbst nur ohne gemerkte Einstellungen (frisch geflasht), sonst ueber die Optionen. Bis sie fertig oder
 * uebersprungen ist, merkt main.c nichts: Geht vorher der Strom aus, kommt sie beim naechsten Mal wieder.
 * Ein Schritt = 1/20 s. Wird von app.h eingebunden. */
#ifndef PX_TOUR_H
#define PX_TOUR_H

enum px_tour_step { PX_TO_HELLO, PX_TO_ARROWS, PX_TO_SHUTTER, PX_TO_POWER, PX_TO_CAMERA, PX_TO_GALLERY, PX_TO_RESCUE, PX_TO_END, PX_TO_COUNT };
#define PX_TO_DEAF 6     /* so kurz nach dem Umblaettern zaehlen AUSLOESER und POWER noch nicht (doppelt gedrueckt) */
#define PX_TO_PRAISE 30  /* so lange freut er sich, dann geht es von selbst weiter */
#define PX_TO_WALK 24    /* er kommt herein */

static void px_tour_go(struct px_app *a, int step) { a->tour.step = step; a->tour.t = a->tour.keys = a->tour.done = a->tour.last = 0; }

static void px_tour_open(struct px_app *a) { a->page = PX_TOUR; px_tour_go(a, PX_TO_HELLO); }

/* Nach dem Startbildschirm: beim allerersten Mal die Anleitung, sonst das Menue. */
static void px_boot_done(struct px_app *a) { if (a->tour.due) px_tour_open(a); else a->page = PX_MENU; }

static void px_tour_end(struct px_app *a, int finished) {
    a->claude.party = finished ? PX_PARTY_TOUR : a->tour.due ? 0 : a->claude.party; /* frisch geflasht ist kein Update */
    a->tour.due = 0;
    a->page = PX_MENU;
    a->focus = PX_CAMERA;
}

static void px_tour_next(struct px_app *a) { if (a->tour.step + 1 < PX_TO_COUNT) px_tour_go(a, a->tour.step + 1); else px_tour_end(a, 1); }

static void px_tour_key(struct px_app *a, enum px_key k) {
    struct px_tour *o = &a->tour;
    if ((k == PX_OK || k == PX_HOME) && o->t < PX_TO_DEAF) return;
    if (k == PX_HOME && (o->step != PX_TO_POWER || o->done)) { px_tour_end(a, o->step == PX_TO_END); return; }
    if (o->done) { if (k == PX_OK) px_tour_next(a); return; }
    if (o->step == PX_TO_ARROWS) {
        if (k > PX_RIGHT) return;
        o->keys |= 1 << k; o->last = (int)k; o->t = PX_TO_WALK; /* er schaut hin und huepft mit */
        if (o->keys == (1 << PX_UP | 1 << PX_DOWN | 1 << PX_LEFT | 1 << PX_RIGHT)) { o->done = 1; o->t = 0; }
        return;
    }
    if (k == PX_LEFT) { if (o->step) px_tour_go(a, o->step - 1); }
    else if ((k == PX_OK && (o->step == PX_TO_SHUTTER || o->step == PX_TO_CAMERA)) || (k == PX_HOME && o->step == PX_TO_POWER)) { o->done = 1; o->t = 0; }
    else if (k == PX_OK) px_tour_next(a);
}

static void px_tour_step(struct px_app *a) {
    struct px_tour *o = &a->tour;
    if (o->t < 100000) ++o->t;
    if (o->done && o->t >= PX_TO_PRAISE) px_tour_next(a);
}

/* ---------- Zeichnen ---------- */

static void px_tour_pad(uint16_t *fb, int keys) { /* Steuerkreuz: gedrueckte Pfeile werden gruen mit Haken */
    static const struct { uint8_t key, x, y; } pad[4] = {{PX_UP, 97, 56}, {PX_DOWN, 97, 96}, {PX_LEFT, 68, 76}, {PX_RIGHT, 126, 76}};
    for (int i = 0; i < 4; ++i) {
        int x = pad[i].x, y = pad[i].y, on = keys >> pad[i].key & 1;
        px_rect(fb, x, y, 26, 17, on ? PX_GREEN : PX_PANEL);
        if (!on) { px_small_arrow(fb, i < 2 ? x + 9 : x + 11, i < 2 ? y + 6 : y + 5, i); continue; }
        for (int k = 0; k < 2; ++k) { px_line(fb, x + 7, y + 8 + k, x + 11, y + 12 + k, PX_BG); px_line(fb, x + 11, y + 12 + k, x + 19, y + 4 + k, PX_BG); }
    }
}

static void px_tour_disc(uint16_t *fb, int cx, int cy, int r, uint16_t c) {
    for (int y = -r; y <= r; ++y) { int w = 0; while ((w + 1) * (w + 1) + y * y <= r * r) ++w; px_rect(fb, cx - w, cy + y, 2 * w + 1, 1, c); }
}

static void px_tour_render(const struct px_app *a, const struct px_info *in, uint16_t *fb) {
    static const struct { const char *title, *line[3], *foot; } page[PX_TO_COUNT] = {
        {"HALLO!", {"Ich bin Claude und wohne hier.", "Ich zeig dir kurz, wie alles geht.", 0}, "AUSLÖSER: LOS  POWER: ÜBERSPRINGEN"},
        {"PFEILE", {"Damit wählst du aus.", "Drück alle vier einmal!", 0}, "POWER: ÜBERSPRINGEN"},
        {"AUSLÖSER", {"Der öffnet und bestätigt.", "LINKS geht wieder zurück.", "Drück den AUSLÖSER!"}, "POWER: ÜBERSPRINGEN"},
        {"POWER", {"Kurz drücken: ins Menü.", "2 Sekunden halten: ausschalten.", "Drück mal ganz kurz!"}, "AUSLÖSER: WEITER  LINKS: ZURÜCK"},
        {"KAMERA", {"Mach ein Foto mit dem AUSLÖSER!", 0, 0}, "LINKS: ZURÜCK  POWER: ÜBERSPRINGEN"},
        {"GALERIE", {"Da sind deine Fotos und Videos.", "HOCH löscht, aber fragt vorher.", "Per Kabel kommen sie auf den PC."}, "AUSLÖSER: WEITER  LINKS: ZURÜCK"},
        {"NOTFALL", {"Hängt mal etwas? Ausschalten,", "HOCH halten und einschalten:", "Dann kommt das Rettungsmenü."}, "AUSLÖSER: WEITER  LINKS: ZURÜCK"},
        {"FERTIG!", {"Das war schon alles.", "Nochmal lesen? Die Anleitung", "steht in den OPTIONEN."}, "AUSLÖSER: LOS GEHT'S"},
    };
    static const int hop[10] = {0, 4, 7, 9, 10, 9, 7, 4, 0, 0};
    const struct px_tour *o = &a->tour;
    int s = o->step, t = o->t, blink = t % 90 >= 60 && t % 90 < 64, x = 95, y = 164 - PX_FIG_H;
    enum px_eyes open = blink ? PX_EYES_CLOSED : PX_EYES_OPEN;
    px_header(fb, page[s].title);
    px_status(fb, in);
    px_rect(fb, PX_W * (s + 1) / PX_TO_COUNT, 22, PX_W, 2, PX_DIM); /* die Linie oben zeigt, wie weit man ist */
    for (int i = 0; i < 3 && page[s].line[i]; ++i) px_center(fb, 31 + i * 12, page[s].line[i], 1, PX_TEXT);
    px_footer(fb, o->done ? "AUSLÖSER: WEITER" : page[s].foot);

    if (s == PX_TO_HELLO) {
        int walk = t < PX_TO_WALK ? (PX_TO_WALK - t) * 6 : 0;
        px_actor(fb, x + walk, y, walk ? open : PX_EYES_HAPPY, walk ? -3 : 0, walk > 0, walk ? PX_ARMS_DOWN : PX_ARMS_WAVE, t);
        if (!walk) px_say(fb, 110, y - 24, "Hallo!", t);
        return;
    }
    if (s == PX_TO_ARROWS) px_tour_pad(fb, o->keys);
    else if (s == PX_TO_SHUTTER) {
        int down = o->done && t < 6 ? 2 : 0;
        px_tour_disc(fb, 110, 91, 18, PX_GREY);
        px_tour_disc(fb, 110, 89 + down, 15, o->done ? PX_GREEN : PX_RED);
    } else if (s == PX_TO_POWER) { /* Ring, oben offen, mit Strich */
        uint16_t c = o->done ? PX_GREEN : PX_TEXT;
        px_tour_disc(fb, 110, 91, 17, c); px_tour_disc(fb, 110, 91, 13, PX_BG);
        px_rect(fb, 104, 72, 13, 12, PX_BG); px_rect(fb, 108, 70, 5, 19, c);
    } else if (s == PX_TO_CAMERA) px_camera_help(fb, 0);
    else if (s == PX_TO_GALLERY) {
        for (int i = 0; i < 3; ++i) { /* drei Bilder an der Wand, sein Lieblingsbild wackelt */
            int up = i == 1 && t / 10 % 4 == 1;
            px_rect(fb, 46 + i * 46, 74 - up, 36, 28, PX_WHITE);
            px_rect(fb, 49 + i * 46, 77 - up, 30, 18, i == 0 ? PX_BLUE : i == 1 ? PX_RGB(80, 200, 110) : PX_AMBER);
            if (i == 0) { px_rect(fb, 49, 89, 30, 6, px_ink('e')); px_rect(fb, 69, 79, 6, 6, PX_AMBER); }
            else if (i == 1) { px_rect(fb, 103, 82 - up, 14, 9, PX_CLAUDE); px_rect(fb, 106, 85 - up, 2, 3, 0); px_rect(fb, 112, 85 - up, 2, 3, 0); }
            else px_heart(fb, 152, 83);
        }
    } else if (s == PX_TO_RESCUE) { /* er sitzt im Rettungsboot */
        int bob = px_wave[t / 6 & 7];
        px_actor(fb, x, 112 + bob, open, 0, 0, PX_ARMS_WAVE, t);
        px_boat(fb, 80, 136 + bob);
        px_sea(fb, 0, PX_W, 149, 162, t);
        return;
    } else if (s == PX_TO_END) {
        int up = hop[t % 20 < 10 ? t % 20 : 9];
        px_actor(fb, x, y - up, PX_EYES_HAPPY, 0, 0, PX_ARMS_UP, t);
        px_sprite(fb, x + 10, y - 8 - up, px_hat, 9, 0, PX_H);
        for (int k = 0; k < 4; ++k) px_spark(fb, 40 + k * 46 + (k > 1 ? 4 : 0), k & 1 ? 100 : 124, t + k * 6, k & 1 ? PX_PINK : PX_AMBER);
        px_center(fb, 78, "VIEL SPASS!", 2, PX_GREEN);
        return;
    }

    if (o->done) { /* geschafft */
        int up = hop[t % 10];
        px_actor(fb, x, y - up, PX_EYES_HAPPY, 0, 0, PX_ARMS_UP, t);
        if (s == PX_TO_CAMERA) {
            px_sprite(fb, x + 7, y - 17 - up, px_polaroid, 15, 0, PX_H);
            if (t < 3) px_blend(fb, 0, 24, PX_W, PX_H - 24, PX_WHITE, 3 - t); /* Blitz */
        } else { /* Sprechblase neben ihm, oben ist kein Platz */
            const char *say = s == PX_TO_ARROWS ? "Super!" : s == PX_TO_SHUTTER ? "Genau!" : "Klappt!";
            int w = px_text_width(say, 1) + 8;
            px_rect(fb, 140, 133, w, 13, PX_WHITE); px_rect(fb, 139, 134, w + 2, 11, PX_WHITE);
            for (int k = 0; k < 4; ++k) px_rect(fb, 135 + k, 139 - k, 1, 2 * k + 1, PX_WHITE);
            px_text(fb, 144, 136, say, 1, 0);
        }
        return;
    }
    int hit = s == PX_TO_ARROWS && o->last && t < PX_TO_WALK + 10 ? o->last : 0; /* reagiert auf den letzten Pfeil */
    int up = hit == PX_UP ? hop[t - PX_TO_WALK] : hit == PX_DOWN ? -4 : 0;
    int look = hit == PX_LEFT ? -4 : hit == PX_RIGHT ? 4 : 0;
    if (s == PX_TO_CAMERA) {
        px_actor(fb, x, y, open, 0, 0, PX_ARMS_NONE, t);
        px_sprite(fb, x + 7, y + 13, px_cam, 11, 0, PX_H);
        return;
    }
    if (hit == PX_DOWN) px_buddy(fb, x, y + 4, open, 0, 4, 4); /* duckt sich */
    else px_buddy(fb, x + look, y - up, s != PX_TO_ARROWS || (!hit && t % 60 < 40) || hit == PX_UP ? PX_EYES_UP : open, look, 8, 8);
    px_arms(fb, x + look, y - (hit == PX_DOWN ? -4 : up), hit == PX_UP ? PX_ARMS_UP : PX_ARMS_DOWN, t);
}
#endif
