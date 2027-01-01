/* Der kleine Claude: Figur, Szenen, Reaktionen. Nur Logik und Zeichnen, keine Hardware.
 * Regeln: blockiert nie, jede Taste wirkt sofort, er ist nur auf dem Display (nie im Foto oder Video).
 * Ein Schritt = 1/20 s. Wird von app.h eingebunden (braucht struct px_app und struct px_info). */
#ifndef PX_CLAUDE_H
#define PX_CLAUDE_H
#include "figure.h"

#define PX_SLEEP_AFTER 1200 /* 60 s ohne Taste */
#define PX_QUIET 600        /* 30 s Ruhe, nachdem er gestoert hat */
#define PX_CHANCE 3         /* bei jedem wievielten Menue oder Ereignis er dabei ist (in den Optionen und ihren Unterseiten immer) */
#define PX_SI_CHANCE 10     /* bei jedem wievielten Oeffnen der Optionen Silicon kommt */
#define PX_SI_REST 600      /* danach mindestens 30 s nicht */

enum px_scene { PX_CL_NONE, PX_CL_VISIT, PX_CL_CAT, PX_CL_PLANE, PX_CL_SNAKE, PX_CL_SLEEP, PX_CL_LEAVE, PX_CL_STARTLE,
                PX_CL_HAPPY, PX_CL_DIZZY, PX_CL_TRASH, PX_CL_DANCE, PX_CL_CONFETTI, PX_CL_NERD, PX_CL_POCKETS,
                PX_CL_CABINET, PX_CL_BYE, PX_CL_POSE, PX_CL_GLASS, PX_CL_EXIT, PX_CL_COUNT };

/* Was er bei einem Besuch macht. */
enum px_kind { PX_KIND_WAVE, PX_KIND_THINK, PX_KIND_COFFEE, PX_KIND_CAMERA, PX_KIND_LAPTOP, PX_KIND_COUNT };

/* Andenken auf dem Tisch in den Optionen. */
static void px_keepsakes(uint16_t *fb, uint32_t shots) {
    if (shots >= 10) { /* Pflanze */
        px_rect(fb, 107, 152, 12, 3, PX_RGB(200, 105, 70));
        px_rect(fb, 108, 155, 10, 7, PX_RGB(180, 90, 60));
        px_rect(fb, 112, 142, 2, 10, px_ink('e'));
        px_rect(fb, 106, 145, 6, 3, px_ink('e')); px_rect(fb, 105, 144, 3, 2, px_ink('e'));
        px_rect(fb, 114, 141, 5, 3, px_ink('e')); px_rect(fb, 117, 140, 3, 2, px_ink('e'));
        px_rect(fb, 111, 139, 4, 4, PX_PINK);
    }
    if (shots >= 50) { /* Bild an der Wand */
        px_rect(fb, 172, 60, 30, 24, PX_WOOD);
        px_rect(fb, 175, 63, 24, 18, PX_BLUE);
        px_rect(fb, 175, 74, 24, 7, PX_RGB(70, 170, 80));
        px_rect(fb, 191, 66, 4, 4, PX_AMBER);
    }
    if (shots >= 100) px_sprite(fb, 80, 153, px_cat_nap, 9, 0, PX_H);
    if (shots >= 1000) { /* goldener Pokal */
        px_rect(fb, 62, 147, 10, 7, PX_AMBER);
        px_rect(fb, 59, 148, 3, 3, PX_AMBER);
        px_rect(fb, 72, 148, 3, 3, PX_AMBER);
        px_rect(fb, 66, 154, 2, 5, PX_AMBER);
        px_rect(fb, 62, 159, 10, 3, PX_AMBER);
    }
}

/* ---------- Silicon zu Besuch in den Optionen ---------- */

/* Schritte des Treffens: Zettel, herein, reden, zusammen auf den Laptop gucken, Abschied (dann zaehlt gone). */
#define PX_SI_IN 76
#define PX_SI_BYE 264
#define PX_SI_X 138

static int px_si_x(const struct px_claude *c) {
    int k = c->meet - PX_SI_IN;
    if (c->gone) return c->si_x + c->gone * c->gone / 5;
    return k <= 0 ? PX_W + 4 : k >= 40 ? PX_SI_X : PX_W + 4 - (PX_W + 4 - PX_SI_X) * (80 * k - k * k) / 1600; /* bremst sanft ab */
}
static int px_si_y(const struct px_claude *c) { /* zum Laptop sinkt er etwas tiefer */
    int down = c->meet - 200;
    return c->gone ? c->si_y : 80 + (down < 0 ? 0 : down > 16 ? 16 : down);
}
static int px_note_x(const struct px_claude *c) {
    int m = c->meet;
    if (c->gone) return c->note_x + (c->gone - 1) * 10;
    return m < 14 ? PX_W - m * 7 : m < 90 ? 124 : 124 + (m - 90) * 10;
}

static void px_meet_leave(struct px_claude *c) { /* geht immer von dort, wo er gerade ist */
    if (!c->meet || c->gone) return;
    c->si_x = px_si_x(c); c->si_y = px_si_y(c); c->note_x = px_note_x(c);
    c->gone = 1;
}

static void px_meet_step(struct px_claude *c, int anim) {
    if (c->rest > 0) --c->rest;
    if (!c->meet) { /* erst wenn Claude sitzt und gerade niemand drueckt */
        if (c->due && anim >= 96 && c->idle >= 20 && c->idle < PX_SLEEP_AFTER) { c->due = 0; c->meet = 1; c->gone = 0; }
        return;
    }
    ++c->meet;
    if (c->gone) ++c->gone;
    else if (c->meet >= PX_SI_BYE) px_meet_leave(c);
    if (c->gone && px_si_x(c) >= PX_W && px_note_x(c) >= PX_W) { c->meet = c->gone = 0; c->rest = PX_SI_REST; }
}

/* Silicon, Zettel und was die beiden sagen; Claude selbst zeichnet px_mascot. X, by = seine linke obere Ecke. */
static void px_draw_meet(uint16_t *fb, int X, int by, const struct px_claude *c) {
    static const int bob[8] = {0, 0, 1, 2, 2, 2, 1, 0};
    int m = c->meet, x = px_si_x(c), y = px_si_y(c) + bob[c->clock / 6 & 7], note = px_note_x(c);
    if (note < PX_W) px_note(fb, note, 28);
    if (x < PX_W) {
        int laptop = !c->gone && m >= 200;
        enum px_mood mood = c->clock % 60 < 3 ? PX_MOOD_BLINK : !c->gone && m >= 122 && m < 200 ? PX_MOOD_HAPPY : PX_MOOD_OPEN;
        px_silicon(fb, x, y, mood, c->gone ? 3 : laptop ? 2 : m < 122 ? -3 : 0, laptop && mood == PX_MOOD_OPEN ? 2 : 0);
    }
    if (c->gone) return;
    if (m >= PX_SI_IN && m < 112) px_say(fb, X + 15, by - 19, "Silicon?!", -1);
    else if (m >= 122 && m < 160) px_say(fb, PX_SI_X + 16, 62, "Nice project.", -1);
    else if (m >= 162 && m < 198) { px_say(fb, X + 15, by - 19, "Danke! xD", -1); px_heart(fb, 172, 108 - (m - 162) / 2); }
}

/* ---------- Optionen: Schreibtisch ---------- */

/* Kommt von hinten mit Laptop und Kaffee, stellt ab, klappt auf, dreht sich um, erschrickt und verschuettet, guckt
 * traurig, huepft rueber, wischt auf, trinkt, huepft zurueck. Danach: winken, tippen, trinken, strecken; nach 60 s
 * ohne Taste schlafen. T zaehlt Schritte, t = T / 3 sind die Abschnitte der Geschichte. */
#define PX_MASCOT_LOOP 96
#define PX_MASCOT_END 113
static void px_mascot(uint16_t *fb, int x, int y, int T, const struct px_claude *c) {
    static const int hop[6] = {9, 15, 18, 18, 15, 9}, jump[9] = {3, 6, 8, 8, 8, 8, 6, 4, 2};
    int t = T / 3, walk = T < 21 ? (21 - T) * 4 : 0, lift = 0;
    if (T >= 60 && T < 66) { walk = -12 * (T - 59); lift = hop[T - 60]; }
    else if (T >= 66 && T < 90) walk = -72;
    else if (T >= 90 && T < 96) { walk = -72 + 12 * (T - 89); lift = hop[T - 90]; }
    if (T >= 36 && T < 45) lift = jump[T - 36];
    int loop = T >= PX_MASCOT_LOOP;
    int meet = loop ? c->meet : 0;
    int asleep = loop && !meet && c->idle >= PX_SLEEP_AFTER, startled = loop && !meet && c->startle > 0;
    int habit = loop && !meet && !asleep && !startled ? c->clock / 80 % 5 : -1; /* 0 winken, 1 tippen, 2 trinken, 3 nachdenken, 4 strecken */
    int scared = (t >= 12 && t < 18) || startled, sad = t == 18 || t == 19, wipe = t >= 22 && t < 26;
    int sip = (T >= 81 && T < 90) || habit == 2;
    int bx = x + walk, X = bx + 27, by = y - lift + (t == 7 || wipe || asleep ? 4 : 0);
    int step = T < 21 && (T / 2 & 1);

    px_keepsakes(fb, c->shots);
    /* Laptop (vor dem Huepfer gezeichnet, damit er darueber springt): kommt unter dem Arm, wird abgestellt und aufgeklappt */
    if (T < 21) { px_rect(fb, bx, y + 14, 12, 2, PX_GREY); px_rect(fb, bx, y + 16, 12, 2, PX_TEXT); }
    else px_laptop(fb, x + 27, y, -1, T < 27 ? 0 : T < 31 ? 1 : 2, 0);

    enum px_eyes eyes = t < 11 ? PX_EYES_NONE : /* Augen nur von vorn */
                        asleep || sip || habit == 4 ? PX_EYES_CLOSED : habit == 3 ? PX_EYES_UP : scared ? PX_EYES_SHOCK :
                        sad || wipe ? PX_EYES_SAD : PX_EYES_OPEN;
    int look = habit == 1 ? -3 : 0;
    enum px_arms arms = PX_ARMS_NONE;
    if (meet) { /* Silicon ist da */
        arms = PX_ARMS_DOWN;
        if (c->gone) { eyes = PX_EYES_HAPPY; arms = PX_ARMS_WAVE; }
        else if (meet < 14 || meet >= 200) look = -3;
        else if (meet < PX_SI_IN) eyes = PX_EYES_UP, look = -2;
        else if (meet < 112) { eyes = PX_EYES_SHOCK; arms = PX_ARMS_UP; }
        else eyes = PX_EYES_HAPPY;
        if ((eyes == PX_EYES_OPEN || eyes == PX_EYES_UP) && meet % 45 < 3) eyes = PX_EYES_CLOSED;
    }
    int low = t == 7 || wipe || asleep ? 4 : 8;
    if (habit == 1) px_type(fb, X, by, -1, c->clock % 60 < 3 ? PX_EYES_CLOSED : PX_EYES_OPEN, c->clock); /* tippt, zum Laptop gedreht */
    else if (T >= 21 && walk) px_walk(fb, X, by, T < 66 ? -1 : 1, eyes, wipe || (T >= 81 && T < 90) ? PX_ARMS_NONE : PX_ARMS_DOWN, T);
    else px_buddy(fb, X, by, eyes, look, T < 21 ? (step ? 6 : 8) : low, T < 21 ? (step ? 8 : 6) : low);

    /* Arme */
    if (meet) {
        px_arms(fb, X, by, arms, c->clock);
    } else if (scared) {
        px_arms(fb, X, by, PX_ARMS_UP, 0);
        px_alarm(fb, X + 13, by - 16);
    } else if (sip) {
        px_arm_down(fb, X, by, 0); px_arm_down(fb, X, by, 1);
        px_cup(fb, X + 8, by + 11);
        px_heart(fb, X + 11, by - 10 - (habit == 2 ? c->clock % 16 : T - 81)); /* steigt */
    } else if (habit == 3) { /* denkt nach: der Funke arbeitet */
        px_arms(fb, X, by, PX_ARMS_DOWN, 0);
        px_spark(fb, X + 15, by - 9, c->clock, PX_CLAUDE);
    } else if (habit == 4) { /* streckt sich */
        px_arms(fb, X, by, PX_ARMS_UP, c->clock);
    } else if (habit == 0) px_arms(fb, X, by, PX_ARMS_WAVE, c->clock);
    else if (habit != 1 && !(T >= 21 && walk)) px_arms(fb, X, by, PX_ARMS_DOWN, 0);

    /* Kaffee links neben dem Laptop */
    if (T < 21) px_cup(fb, bx + 5, y + 7);
    else if (t < 13 || t == 26 || t >= 31) {
        if (habit != 2) { px_cup(fb, x - 20, y + 21); px_steam(fb, x - 14, y + 18, c->clock); }
    } else if (T < 78) { /* umgekippt: Pfuetze waechst, wird dann weggewischt */
        int wide = T < 51 ? T - 38 : T < 66 ? 12 : 78 - T;
        px_rect(fb, x - 21 - 2 * wide, y + 28, 6 + 2 * wide, 3, PX_COFFEE);
        px_rect(fb, x - 15, y + 24, 12, 8, PX_TEXT);
        px_rect(fb, x - 18, y + 26, 3, 6, PX_COFFEE);
    }
    if (wipe) px_rect(fb, x - 36 + (T % 6 < 3 ? T % 6 : 6 - T % 6) * 5, y + 26, 14, 6, PX_BLUE);
    if (asleep) { px_sprite(fb, X + 6, by - 9, px_cap, 13, 0, PX_H); px_zzz(fb, X + 31, by - 6, c->clock); }
    if (meet) px_draw_meet(fb, X, by, c);
}

/* ---------- USB-Seite: der grosse Stecker rechts ---------- */
#define PX_USB_Y (164 - PX_FIG_H)
#define PX_PLUG_X 168
#define PX_BK_PLUG 124 /* hier steht er am Stecker */
#define PX_BK_SHELF 38
static void px_plug(uint16_t *fb, int now) {
    px_rect(fb, 192, 142, 28, 6, PX_RGB(104, 118, 136));
    px_rect(fb, PX_PLUG_X, 130, 4, 32, PX_RGB(200, 210, 222));
    px_rect(fb, PX_PLUG_X + 4, 128, 20, 36, PX_RGB(66, 76, 90));
    px_rect(fb, PX_PLUG_X + 4, 128, 20, 2, PX_RGB(104, 118, 136));
    px_rect(fb, PX_PLUG_X + 11, 140, 6, 10, now / 10 & 1 ? PX_GREEN : PX_RGB(24, 150, 74));
}

/* ---------- USB "nur lesen": traegt Fotos zum Kabel, geht leer zurueck und holt neue ---------- */
#define PX_PH_WALK 80
#define PX_PH_GIVE 18
#define PX_PH_ROUND (2 * PX_PH_WALK + PX_PH_GIVE)
static int px_photos_x(int dt) { int p = dt % PX_PH_ROUND; return p < PX_PH_WALK ? PX_BK_PLUG - 2 * (PX_PH_WALK - p) : p < PX_PH_WALK + PX_PH_GIVE ? PX_BK_PLUG : PX_BK_PLUG - 2 * (p - PX_PH_WALK - PX_PH_GIVE); }
static void px_draw_photos(uint16_t *fb, int dt, int now) {
    int p = dt % PX_PH_ROUND, give = p - PX_PH_WALK, x = px_photos_x(dt), load = give < 0 ? 3 : give < PX_PH_GIVE ? 3 - (give + 5) / 6 : 0;
    px_plug(fb, now);
    if (give >= 0 && give < PX_PH_GIVE) {
        int q = give % 6, px = x + 20 + (PX_PLUG_X - x - 26) * q / 6;
        px_reach(fb, x, PX_USB_Y, 1, PX_EYES_HAPPY, q < 2);
        px_rect(fb, px, 138, 21 - 2 * q, 6, PX_WHITE); px_rect(fb, px + 1, 139, 19 - 2 * q, 3, PX_BLUE);
        px_rect(fb, 192 + q * 4, 143, 6, 4, PX_WHITE); /* saust durchs Kabel */
    } else px_walk(fb, x, PX_USB_Y, give < 0 ? 1 : -1, PX_EYES_OPEN, load ? PX_ARMS_UP : PX_ARMS_DOWN, now);
    for (int i = 0; i < load; ++i) {
        int ox = x + 3 + (i & 1) * 3, oy = PX_USB_Y - 7 - i * 7;
        px_rect(fb, ox, oy, 21, 6, PX_WHITE);
        px_rect(fb, ox + 1, oy + 1, 19, 3, i & 1 ? px_ink('e') : PX_BLUE);
    }
}

/* ---------- USB "lesen und schreiben": Er raeumt Buecher aus dem Kabel ins Regal ---------- */

static uint16_t px_book_color(int i) {
    static const uint16_t c[7] = {PX_RGB(205, 60, 60), PX_RGB(60, 120, 205), PX_RGB(70, 165, 85), PX_RGB(225, 170, 50), PX_RGB(140, 85, 185), PX_RGB(45, 160, 165), PX_RGB(225, 120, 160)};
    return c[i % 7];
}
static void px_book_flat(uint16_t *fb, int x, int y, int i) { /* 21x7, Ruecken links */
    px_rect(fb, x, y, 21, 7, px_book_color(i));
    px_rect(fb, x + 5, y + 1, 15, 5, PX_WHITE);
    px_rect(fb, x + 5, y + 3, 15, 1, PX_RGB(200, 200, 195));
    px_rect(fb, x + 1, y + 2, 2, 3, PX_AMBER);
}
static void px_shelf(uint16_t *fb, int x, int books, int round) { /* 36x42, drei Faecher, je drei Buecher, von oben */
    px_rect(fb, x, 122, 36, 42, PX_WOOD);
    for (int r = 0; r < 3; ++r) {
        px_rect(fb, x + 2, 124 + r * 13, 32, 11, PX_RGB(70, 48, 30));
        for (int k = 0; k < 3; ++k) {
            int i = r * 3 + k, h = 9 + (i * 5 + round) % 3;
            if (i >= books) continue;
            px_rect(fb, x + 4 + k * 10, 135 + r * 13 - h, 8, h, px_book_color(i + round * 9));
            px_rect(fb, x + 6 + k * 10, 138 + r * 13 - h, 4, 2, PX_AMBER);
        }
    }
}

/* Ablauf je Runde: dreimal drei Buecher holen, dann das volle Regal hinausschieben und ein leeres holen. */
#define PX_BK_IN 40   /* kommt von links */
#define PX_BK_TAKE 30
#define PX_BK_WALK ((PX_BK_PLUG - PX_BK_SHELF) / 2)
#define PX_BK_PUT 15
#define PX_BK_TRIP (PX_BK_TAKE + PX_BK_WALK + PX_BK_PUT + PX_BK_WALK)
#define PX_BK_SWAP 84
#define PX_BK_ROUND (3 * PX_BK_TRIP + PX_BK_SWAP)
struct px_books { int x, load, shelf, shelf_x, round, walking, look, slide; }; /* load: auf dem Arm; slide: Buch gleitet aus dem Kabel, 0 = keins */
static struct px_books px_books_at(int dt) {
    struct px_books b = {PX_BK_PLUG, 0, 0, 0, 0, 0, 2, 0};
    if (dt < PX_BK_IN) { b.x = PX_BK_PLUG - (PX_BK_IN - dt) * 4; b.walking = 1; b.look = 3; return b; }
    dt -= PX_BK_IN;
    b.round = dt / PX_BK_ROUND;
    dt %= PX_BK_ROUND;
    int trip = dt / PX_BK_TRIP, t = dt % PX_BK_TRIP, late = 2 * PX_BK_TRIP + PX_BK_TAKE + PX_BK_WALK + PX_BK_PUT; /* drittes Mal eingeraeumt */
    if (dt >= late && dt < late + PX_BK_SWAP) {
        int s = dt - late, off = s < PX_BK_SWAP / 2 ? 2 * s : 2 * (PX_BK_SWAP - s);
        b.shelf = s < PX_BK_SWAP / 2 ? 9 : 0;
        b.shelf_x = -off; b.x = PX_BK_SHELF - off; b.walking = 1; b.look = s < PX_BK_SWAP / 2 ? -3 : 3;
        return b;
    }
    if (dt >= late + PX_BK_SWAP) { trip = 3; t = PX_BK_TRIP - PX_BK_WALK + dt - late - PX_BK_SWAP; }
    b.shelf = trip * 3 % 9;
    if (t < PX_BK_TAKE) { b.load = t / 10; b.slide = t % 10 + 1; return b; }
    t -= PX_BK_TAKE;
    if (t < PX_BK_WALK) { b.x = PX_BK_PLUG - 2 * t; b.load = 3; b.walking = 1; b.look = -3; return b; }
    t -= PX_BK_WALK;
    if (t < PX_BK_PUT) { b.x = PX_BK_SHELF; b.load = 2 - t / 5; b.shelf += 1 + t / 5; b.look = -3; return b; }
    t -= PX_BK_PUT;
    if (trip < 3) b.shelf += 3;
    b.x = PX_BK_SHELF + 2 * t; b.walking = 1; b.look = 3;
    return b;
}

static void px_draw_books(uint16_t *fb, int dt, int now) {
    struct px_books b = px_books_at(dt);
    int first = b.round * 9 + (b.shelf + 2) / 3 * 3; /* Farben passen zu den Buechern im Regal */
    px_shelf(fb, b.shelf_x, b.shelf, b.round);
    px_plug(fb, now);
    if (b.walking) px_walk(fb, b.x, PX_USB_Y, b.look < 0 ? -1 : 1, PX_EYES_OPEN, b.load ? PX_ARMS_UP : PX_ARMS_DOWN, now);
    else px_reach(fb, b.x, PX_USB_Y, b.look < 0 ? -1 : 1, b.slide > 6 ? PX_EYES_CLOSED : now % 40 < 20 ? PX_EYES_HAPPY : PX_EYES_SHOCK, b.slide > 7 || (b.load && b.slide == 1)); /* faengt: kurz in die Knie */
    for (int i = 0; i < b.load; ++i) px_book_flat(fb, b.x + 3 + (i & 1) * 3, PX_USB_Y - 7 - i * 7, first + i);
    if (b.slide) { /* im Bogen vom Stecker auf den Stapel */
        int s = b.slide, tx = b.x + 3 + (b.load & 1) * 3, ty = PX_USB_Y - 7 - b.load * 7;
        px_book_flat(fb, PX_PLUG_X - 8 + (tx - PX_PLUG_X + 8) * s / 10, 143 + (ty - 143) * s / 10 - s * (10 - s) / 3, first + b.load);
    }
}

/* ---------- Ereignisse und Zeit ---------- */

static uint32_t px_rand(struct px_claude *c) {
    if (!c->rng) c->rng = 0x2f6e2b1u;
    c->rng ^= c->rng << 13; c->rng ^= c->rng >> 17; c->rng ^= c->rng << 5;
    return c->rng;
}

static int px_luck(struct px_claude *c, uint32_t n) { return (px_rand(c) >> 8) % n == 0; }

/* Auf der Buehne = als Figur unten im Bild. */
static int px_on_stage(const struct px_claude *c) { return c->scene != PX_CL_NONE && c->scene != PX_CL_BYE; }

/* Schublade 0..12 Pixel offen: er drueckt sie zu, sie springt wieder auf. */
static int px_drawer(int t) { return t % 30 < 18 ? 12 - t % 30 * 2 / 3 : t % 30 - 18; }

/* Linke Kante in dieser Szene. Er springt nie: eine neue Szene holt ihn dort ab, wo er war (from), sonst kommt er
 * von rechts herein; zum Gehen laeuft er nach rechts hinaus. */
static int px_claude_x(const struct px_claude *c) {
    int t = c->t, x = 172, walk = 16;
    switch (c->scene) {
    case PX_CL_EXIT: return c->from + t * 6;
    case PX_CL_LEAVE: return t < 14 ? c->from : t < 18 ? c->from + (t - 14) * (t - 14) : c->from + 16 + (t - 18) * 14; /* rennt weg */
    case PX_CL_VISIT:
        walk = 24;
        if (c->chased) { /* erst an der Ecke lugen, dann herein */
            if (t >= 40) return t < 64 ? PX_W - 14 - (PX_W - 14 - 172) * (t - 40) / 24 : 172;
            x = PX_W - 14;
        }
        break;
    case PX_CL_TRASH: case PX_CL_STARTLE: x = 176; break;
    case PX_CL_DANCE: x = 60 + (t % 40 < 20 ? t % 40 : 40 - t % 40) * 4; break;
    case PX_CL_CONFETTI: x = 95; break;
    case PX_CL_NERD: x = 189; break;
    case PX_CL_POCKETS: x = 178; break;
    case PX_CL_CABINET: x = 190 + px_drawer(t); break;
    case PX_CL_POSE: x = 174; break;
    case PX_CL_GLASS: x = 156; break;
    default: break;
    }
    return t < walk ? c->from + (x - c->from) * t / walk : x;
}

static int px_claude_walking(const struct px_claude *c) {
    struct px_claude before = *c;
    before.t = c->t > 0 ? c->t - 1 : 1;
    return px_claude_x(&before) != px_claude_x(c);
}

static void px_scene_start(struct px_claude *c, enum px_scene s) {
    int at = px_on_stage(c) ? px_claude_x(c) : PX_W + 10;
    if ((s == PX_CL_EXIT || s == PX_CL_LEAVE) && c->scene != PX_CL_EXIT && c->scene != PX_CL_LEAVE) { c->last = c->scene; c->last_t = c->t - (c->scene == PX_CL_VISIT && c->chased ? 40 : 0); }
    c->scene = s; c->t = 0; c->from = at;
}

/* Besuch beginnen: nie zweimal hintereinander dasselbe; im Livebild nur, was wenig verdeckt. */
static void px_visit_start(struct px_claude *c, int simple) {
    uint32_t r = px_rand(c);
    if (simple) c->kind = r & 1 ? PX_KIND_WAVE : PX_KIND_CAMERA;
    else c->kind = (c->kind + 1 + (int)(r % (PX_KIND_COUNT - 1u))) % PX_KIND_COUNT;
    px_scene_start(c, PX_CL_VISIT);
}

static int px_scene_length(const struct px_claude *c) { /* 0 = endet nicht nach Zeit */
    static const int len[PX_CL_COUNT] = {0, 90, 126, 130, 140, 0, 0, 50, 44, 50, 54, 120, 80, 70, 80, 90, 0, 0, 0, 0};
    static const int visit[PX_KIND_COUNT] = {90, 130, 110, 110, 130};
    return c->scene == PX_CL_VISIT ? visit[c->kind] + (c->chased ? 40 : 0) : len[c->scene];
}

/* Er "stoert" nur, wenn er von selbst gekommen ist. */
static int px_is_visit(int s) { return s == PX_CL_VISIT || s == PX_CL_CAT || s == PX_CL_PLANE || s == PX_CL_SNAKE || s == PX_CL_NERD; }

/* Vor px_app_key aufrufen; die Taste selbst wirkt immer sofort. */
static void px_claude_key(struct px_app *a, enum px_key k) {
    static const uint8_t code[8] = {PX_UP, PX_UP, PX_DOWN, PX_DOWN, PX_LEFT, PX_RIGHT, PX_LEFT, PX_RIGHT};
    struct px_claude *c = &a->claude;
    int asleep = c->idle >= PX_SLEEP_AFTER;
    c->idle = 0;
    if (a->page == PX_BOOT) return;
    px_meet_leave(c);
    c->knock = a->page == PX_SETTINGS && k == PX_RIGHT ? c->knock + 1 : 0;
    if (c->knock == 5) { c->knock = 0; c->due = 1; } /* geheim: fuenfmal rechts ruft Silicon */
    if (a->page == PX_MENU && (int)k == code[c->code]) {
        if (++c->code == 8) { c->code = 0; px_scene_start(c, PX_CL_DANCE); return; }
    } else c->code = a->page == PX_MENU && k == PX_UP ? 1 : 0;
    if (px_is_visit(c->scene)) {
        px_scene_start(c, PX_CL_LEAVE);
        c->quiet = PX_QUIET;
        c->chased = 1;
    } else if (c->scene == PX_CL_SLEEP) px_scene_start(c, PX_CL_STARTLE);
    else if (c->scene == PX_CL_DANCE || c->scene == PX_CL_CONFETTI) px_scene_start(c, PX_CL_EXIT);
    if (a->page == PX_SETTINGS && asleep) c->startle = 24;
}

static void px_claude_photo(struct px_app *a, int burst) {
    a->claude.shots += burst ? 3u : 1u;
    if (px_luck(&a->claude, PX_CHANCE)) px_scene_start(&a->claude, burst ? PX_CL_DIZZY : PX_CL_HAPPY);
}

/* Konfetti; why (enum px_party) bestimmt, was er dazu ruft */
static void px_confetti(struct px_claude *c, int why) { px_scene_start(c, PX_CL_CONFETTI); c->miss = why; }

/* Memory gewonnen */
static void px_claude_cheer(struct px_app *a) { if (px_luck(&a->claude, PX_CHANCE)) px_confetti(&a->claude, PX_PARTY_MEMO); }

static void px_claude_deleted(struct px_app *a) {
    if (!px_luck(&a->claude, PX_CHANCE)) return;
    a->claude.miss = (int)(px_rand(&a->claude) & 1u);
    px_scene_start(&a->claude, PX_CL_TRASH);
}

/* Die Optionen mit allen Unterseiten: da wohnt er. */
static int px_at_home(int page) {
    return page == PX_SETTINGS || page == PX_SYSINFO || page == PX_LIFEBOAT || page == PX_BATTERY || page == PX_STORAGE ||
           page == PX_USB || page == PX_DISPLAY || page == PX_NAME || page == PX_CLOCK || page == PX_ABOUT;
}

/* Seiten, auf denen er von selbst vorbeikommen darf. */
static int px_may_visit(const struct px_app *a, const struct px_info *in) {
    if (a->page == PX_MENU) return 1;
    if (a->page == PX_GALLERY) return !a->view && !a->playing && !a->confirm;
    if (a->page == PX_CAMERA) return !a->recording && !a->help && !in->camera_message && !in->countdown && !in->camera_error;
    return 0;
}

static int px_storage_full(const struct px_info *in) {
    return in->sd_state == PX_SD_OK && in->sd_total_mb && (in->sd_free_mb < 100 || in->sd_free_mb < in->sd_total_mb / 20);
}

static int px_floor(const struct px_app *a, const struct px_info *in) { return a->page == PX_CAMERA ? (in->camera_message ? 148 : 164) : 164; }

/* Einmal je Schritt. Ergebnis 1 = neu zeichnen. */
static int px_claude_step(struct px_app *a, const struct px_info *in) {
    struct px_claude *c = &a->claude;
    if (a->page == PX_BOOT || a->page == PX_DOOM) return 0;
    int was = c->scene;
    ++c->clock;
    ++c->idle;
    if (c->quiet > 0) --c->quiet;
    if (c->startle > 0) --c->startle;

    if (c->shades > 0) --c->shades;
    if (a->bright != c->bright) { c->bright = a->bright; c->since = c->clock; c->shades = a->bright ? 0 : 100; } /* 5 s Sonnenbrille */
    if ((int)a->page != c->page) {
        c->page = (int)a->page;
        c->told = 0;
        c->since = c->came = c->clock;
        /* Etwa bei jedem dritten Menue ist er dabei; als Besuch kommt er dann nach ein bis zwei Sekunden herein. */
        c->here = px_luck(c, PX_CHANCE) || px_at_home(c->page);
        c->wait = c->here && !c->quiet ? 16 + (int)(px_rand(c) % 24u) : 2400 + (int)(px_rand(c) % 2400u);
        if (c->meet) c->rest = PX_SI_REST;
        c->meet = c->gone = 0;
        c->due = a->page == PX_SETTINGS && !c->rest && px_luck(c, PX_SI_CHANCE);
        /* Wo er nicht gezeichnet wird, ist er weg; sonst laeuft er auf der neuen Seite hinaus. */
        if (a->page == PX_SETTINGS || a->page == PX_SNAKE || a->page == PX_NAME) c->scene = PX_CL_NONE;
        else if (px_on_stage(c) && c->scene != PX_CL_LEAVE && c->scene != PX_CL_STARTLE && c->scene != PX_CL_DANCE &&
                 c->scene != PX_CL_TRASH && c->scene != PX_CL_EXIT) px_scene_start(c, PX_CL_EXIT);
        if (a->page == PX_SYSINFO && c->here && (c->scene == PX_CL_NONE || c->scene == PX_CL_EXIT)) px_scene_start(c, PX_CL_NERD);
    }

    px_meet_step(c, a->page == PX_SETTINGS ? in->anim : 0);

    if (a->usb_on != c->usb) { c->usb = a->usb_on; c->came = c->clock; }
    /* Boden: wechselt mit der Meldungszeile der Kamera, er sinkt oder steigt dann weich mit. */
    int floor = px_floor(a, in);
    if (c->scene == PX_CL_NONE || !c->floor) c->floor = floor;
    else c->floor += c->floor < floor - 3 ? 3 : c->floor > floor + 3 ? -3 : floor - c->floor;

    /* Erst nach 0,4 s: ein kurzer Druck (Menue) ist kein Abschied. */
    if (in->bye >= 8) { if (c->scene != PX_CL_BYE) px_scene_start(c, PX_CL_BYE); }
    else if (c->scene == PX_CL_BYE) c->scene = PX_CL_NONE;
    int busy = a->page != PX_CAMERA ? 0 : in->countdown ? 1 : a->recording && a->video == 2 ? 2 : 0;
    if (busy != c->busy) { c->busy = busy; c->join = busy && px_luck(c, PX_CHANCE); }
    if (busy == 1 && c->join) { if (c->scene != PX_CL_POSE) px_scene_start(c, PX_CL_POSE); }
    else if (c->scene == PX_CL_POSE) px_scene_start(c, PX_CL_EXIT);
    if (busy == 2 && c->join) { if (c->scene != PX_CL_GLASS) px_scene_start(c, PX_CL_GLASS); }
    else if (c->scene == PX_CL_GLASS) px_scene_start(c, PX_CL_EXIT);

    if (c->here && !c->told && c->scene == PX_CL_NONE) { /* einmal je Seitenaufruf */
        enum px_scene tell = PX_CL_NONE;
        if (a->page == PX_STORAGE && in->sd_state == PX_SD_NONE) tell = PX_CL_POCKETS;
        else if (a->page == PX_STORAGE && px_storage_full(in)) tell = PX_CL_CABINET;
        else if (a->page == PX_GALLERY && in->gallery_state == PX_GAL_NO_CARD) tell = PX_CL_POCKETS;
        if (tell != PX_CL_NONE) { c->told = 1; px_scene_start(c, tell); }
    }

    if (c->scene == PX_CL_NONE) {
        if (c->party && a->page == PX_MENU) { px_confetti(c, c->party); c->party = 0; }
        else if (px_may_visit(a, in)) {
            if (a->page == PX_MENU && c->idle >= PX_SLEEP_AFTER) px_scene_start(c, PX_CL_SLEEP);
            else {
                if (c->wait <= 0) c->wait = 2400 + (int)(px_rand(c) % 2400u); /* 2 bis 4 Minuten */
                if (c->quiet == 0 && --c->wait <= 0) {
                    uint32_t r = px_rand(c) % 50u; /* selten eine Ueberraschung */
                    if (r < 3) px_scene_start(c, r == 0 ? PX_CL_CAT : r == 1 ? PX_CL_PLANE : PX_CL_SNAKE);
                    else px_visit_start(c, a->page == PX_CAMERA || a->bright == 3 || px_battery_low(in));
                }
            }
        }
    } else {
        ++c->t;
        int length = px_scene_length(c);
        if (c->scene == PX_CL_EXIT || c->scene == PX_CL_LEAVE) {
            if (px_claude_x(c) >= PX_W + 10) c->scene = PX_CL_NONE; /* erst wenn er ganz draussen ist */
        } else if (length && c->t >= length) {
            int visit = c->scene == PX_CL_VISIT;
            px_scene_start(c, PX_CL_EXIT);
            if (visit) c->chased = 0;
        }
    }

    if (c->scene == PX_CL_SLEEP) return was != PX_CL_SLEEP || px_claude_walking(c) || c->clock % 10 == 0;
    if (c->scene == PX_CL_GLASS) return was != PX_CL_GLASS || c->t < 20 || c->clock % 5 == 0; /* Aufnahme laeuft: sparsam */
    if (c->scene != PX_CL_NONE || was != PX_CL_NONE) return 1;
    if (!c->here) return 0;
    switch (a->page) { /* Seiten, auf denen er dauerhaft etwas tut */
    case PX_DISPLAY: case PX_GAMES: case PX_LIFEBOAT: case PX_CLOCK: case PX_ABOUT: return 1;
    case PX_BATTERY: return in->external_power || px_battery_low(in);
    case PX_USB: return a->usb_on && c->clock % 5 == 0; /* selten, damit USB nicht bremst */
    default: return 0;
    }
}

/* ---------- Zeichnen ---------- */

/* Ausschalten: Laptop zu, winken, Licht aus, nur die Augen bleiben und fallen zu (nach 2 s ist alles aus). */
static void px_draw_bye(uint16_t *fb, int t) {
    px_rect(fb, 0, 0, PX_W, PX_H, 0);
    if (t >= 20) { px_eyes_draw(fb, 100, 98, t < 27 ? PX_EYES_HAPPY : PX_EYES_CLOSED, 0, PX_GREY); return; }
    px_lamp(fb, 30, 130);
    px_laptop(fb, 100, 98, -1, t < 3 ? 2 : t < 5 ? 1 : 0, 0);
    if (t < 5) { px_type(fb, 100, 98, -1, PX_EYES_OPEN, 0); return; }
    px_actor(fb, 100, 98, PX_EYES_HAPPY, 0, 0, PX_ARMS_WAVE, t);
    px_say(fb, 115, 76, "TSCHÜSS!", -1);
}

/* Was er ohne besondere Szene auf einzelnen Seiten tut. dt = Schritte, seit er hier ist: er kommt immer erst herein. */
static void px_draw_page(const struct px_app *a, const struct px_info *in, uint16_t *fb) {
    const struct px_claude *c = &a->claude;
    if (!c->here || (int)a->page != c->page || a->usb_on != c->usb) return; /* gerade erst geoeffnet: ab dem naechsten Schritt */
    int now = c->clock, dt = now - c->came, blink = now % 90 < 4;
    enum px_eyes open = blink ? PX_EYES_CLOSED : PX_EYES_OPEN;
    if (a->page == PX_DISPLAY) {
        int walk = dt < 12 ? (12 - dt) * 5 : 0;
        if (a->bright == 3 && now - c->since < 30) { /* erst nur zwei Augen im Dunkeln */
            px_rect(fb, 154, 50, 64, 56, 0);
            px_eyes_draw(fb, 178, 74, open, now / 8 & 1 ? 2 : -2, PX_GREY);
        } else if (a->bright == 3) {
            px_lamp(fb, 156, 106);
            px_actor(fb, 180, 74, blink ? PX_EYES_CLOSED : PX_EYES_HAPPY, 0, 0, PX_ARMS_DOWN, now);
        } else px_actor(fb, 176 + walk, 74, c->shades ? PX_EYES_SHADES : open, c->shades ? 0 : -2, walk > 0, PX_ARMS_DOWN, now);
    } else if (a->page == PX_GAMES) { /* vor DOOM hinterm Tisch versteckt: lugt hoch, erschrickt, duckt sich */
        int p = dt % 160, seen = p < 40 ? 4 : p < 52 ? 4 + p - 40 : p < 122 ? 16 : p < 128 ? 16 - 2 * (p - 121) : 4;
        int y = 147 - seen, scared = p >= 108 && p < 128;
        px_buddy(fb, 158, y, scared ? PX_EYES_SHOCK : open, scared ? 0 : p / 20 & 1 ? -3 : 3, 0, 0);
        if (scared && p < 122) px_alarm(fb, 171, y - 14);
        px_rect(fb, 138, 147, 70, 4, PX_RGB(170, 125, 80));
        px_rect(fb, 142, 151, 62, 13, PX_WOOD);
        px_rect(fb, 146, 153, 25, 8, PX_RGB(115, 80, 48)); px_rect(fb, 175, 153, 25, 8, PX_RGB(115, 80, 48));
        px_rect(fb, 157, 156, 4, 2, PX_AMBER); px_rect(fb, 186, 156, 4, 2, PX_AMBER);
        if (seen > 10) { px_rect(fb, 152, 144, 6, 5, PX_CLAUDE); px_rect(fb, 188, 144, 6, 5, PX_CLAUDE); } /* Haende */
    } else if (a->page == PX_CLOCK) { /* wartet neben der Sanduhr */
        int walk = dt < 16 ? (16 - dt) * 5 : 0;
        px_actor(fb, 176 + walk, 132, open, dt % 120 < 80 ? -3 : 2, walk > 0, PX_ARMS_DOWN, now);
        px_hourglass(fb, 150 + walk, 164, now, 0);
    } else if (a->page == PX_ABOUT) { /* Abspann: Claude und Silicon verbeugen sich zusammen */
        int walk = dt < 24 ? (24 - dt) * 5 : 0, p = a->roll >= px_about_end() ? 40 + now % 28 : dt % 100, bow = !walk && p >= 70 && p < 84, jump = !walk && p >= 40 && p < 48 ? px_wave[p - 40] * 2 : 0, party = a->roll >= px_about_end();
        px_actor(fb, 66 - walk, 132 - jump, bow || p >= 40 ? PX_EYES_HAPPY : open, p < 40 ? 3 : 0, walk > 0, party && !walk ? PX_ARMS_UP : p >= 40 && p < 68 ? PX_ARMS_WAVE : PX_ARMS_DOWN, now);
        px_silicon(fb, 124 + walk, 132 - (jump ? 0 : px_wave[now / 5 & 7]) + (bow ? 2 : 0), bow || p >= 40 ? PX_MOOD_HAPPY : blink ? PX_MOOD_BLINK : PX_MOOD_OPEN, p < 40 ? -2 : 0, 0);
    } else if (a->page == PX_LIFEBOAT) { /* im Rettungsboot auf den Wellen */
        int bob = px_wave[now / 5 & 7], x = 80 + (dt < 24 ? (24 - dt) * 6 : 0);
        px_actor(fb, x + 15, 115 + bob, in->launch_error ? PX_EYES_SAD : dt % 100 < 40 ? PX_EYES_HAPPY : open, 0, 0, !in->launch_error && dt % 100 < 40 ? PX_ARMS_WAVE : PX_ARMS_DOWN, now);
        px_boat(fb, x, 138 + bob);
        px_sea(fb, 0, PX_W, 149, 162, now);
    } else if (a->page == PX_BATTERY && in->external_power) { /* laedt: Kaffee statt Strom */
        int walk = dt < 24 ? (24 - dt) * 6 : 0, p = dt < 24 ? 0 : (dt - 24) % 140, sip = p >= 104 && p < 136;
        int near = p < 100 ? 0 : p < 104 ? (p - 100) * 6 : p < 136 ? 24 : (140 - p) * 6;
        int level = p < 100 ? p * 18 / 100 : p < 104 ? 18 : p < 136 ? 18 - (p - 104) * 18 / 32 : 0;
        int x = 128 - near, y = 142 - near / 4, sink = px_sink(dt - 24, 0, 24);
        px_actor(fb, 80 + walk, 132, sip ? PX_EYES_CLOSED : p >= 85 ? PX_EYES_HAPPY : open, walk ? -3 : 3, walk > 0, PX_ARMS_DOWN, now);
        if (dt >= 24) {
            if (near == 0 && !sink) { /* Kabel mit Strom */
                px_rect(fb, 146, 159, 74, 2, PX_GREY);
                for (int k = 0; k < 3; ++k) px_rect(fb, 216 - (now * 2 + k * 24) % 70, 158, 4, 4, PX_AMBER);
            }
            if (sink < 22) {
                int h = 22 - sink;
                px_rect(fb, x, y + sink, 20, h, PX_TEXT);
                if (h > 14) px_rect(fb, x + 20, y + sink + 5, 4, 10, PX_TEXT);
                if (!sink) { px_rect(fb, x + 2, y + 2, 16, 18, PX_PANEL); px_rect(fb, x + 2, y + 20 - level, 16, level, PX_COFFEE); }
            }
            if (level > 12 && !near) px_steam(fb, x + 7, y - 3, now);
            if (sip) px_heart(fb, 91, 124 - (p - 104) / 3);
        }
    } else if (a->page == PX_BATTERY && px_battery_low(in)) { /* muede */
        int yawn = now % 80 < 24, walk = dt < 32 ? (32 - dt) * 4 : 0;
        px_actor(fb, 95 + walk, 132, yawn && !walk ? PX_EYES_CLOSED : PX_EYES_SAD, 0, walk > 0, PX_ARMS_NONE, now);
        if (yawn && !walk) px_rect(fb, 108, 142, 4, 2, 0);
        px_blanket(fb, 95 + walk, 132);
        if (!walk) px_zzz(fb, 133, 142, now);
    } else if (a->page == PX_USB && a->usb_on) {
        if (a->usb_write) px_draw_books(fb, dt, now);
        else px_draw_photos(fb, dt, now);
    }
}

/* Schreibt oder guckt durch die kleine Kamera usw.: was er beim Gehen in der Hand hat. */
static void px_draw_carry(const struct px_claude *c, const struct px_info *in, uint16_t *fb, int x, int y) {
    int t = c->last_t;
    switch (c->last) {
    case PX_CL_VISIT:
        if (px_battery_low(in)) px_blanket(fb, x, y);
        else if (t < 0) break;
        else if (c->kind == PX_KIND_COFFEE) px_cup(fb, x - 15, y + 5);
        else if (c->kind == PX_KIND_CAMERA) {
            px_sprite(fb, x + 7, y + 13, px_cam, 11, 0, PX_H);
            if (t >= 66) px_sprite(fb, x - 19, y - 2, px_polaroid, 15, 0, PX_H);
        } else if (c->kind == PX_KIND_LAPTOP) { px_rect(fb, x - 16, y + 16, 12, 2, PX_GREY); px_rect(fb, x - 16, y + 18, 12, 2, PX_TEXT); }
        break;
    case PX_CL_PLANE:
        if (t >= 94) px_sprite(fb, x + 7, y - 6, px_plane, 7, 1, PX_H);
        else if (t < 24) px_sprite(fb, x - 14, y + 4, px_plane, 7, 0, PX_H);
        break;
    case PX_CL_HAPPY: px_sprite(fb, x - 19, y - 2, px_polaroid, 15, 0, PX_H); break;
    case PX_CL_CONFETTI: px_sprite(fb, x + 10, y - 8, px_hat, 9, 0, PX_H); break;
    default: break;
    }
}

static void px_calculator(uint16_t *fb, int x, int y, int t) { /* 14x13 */
    px_rect(fb, x, y, 14, 13, PX_GREY);
    px_rect(fb, x + 2, y + 2, 10, 3, px_ink('y'));
    for (int k = 0; k < 8; ++k) px_rect(fb, x + 2 + (k % 4) * 3 - (k % 4 == 3 ? 1 : 0), y + 7 + (k / 4) * 3, 2, 2, k == t / 4 % 8 ? PX_AMBER : PX_TEXT);
}

/* Er kommt vorbei und macht jedes Mal etwas anderes (enum px_kind). */
static void px_draw_visit(const struct px_app *a, const struct px_info *in, uint16_t *fb, int floor, int x, int walking) {
    static const char *const words[6] = {"Grübel...", "Pixel zählen...", "Bugs suchen...", "Tüftel...", "Hmm...", "Träume..."};
    const struct px_claude *c = &a->claude;
    int t = c->t, y = floor - PX_FIG_H, peek = c->chased ? 40 : 0;
    if (t < peek) { /* erst vorsichtig um die Ecke lugen */
        px_buddy(fb, x, y, t > 28 && t < 34 ? PX_EYES_CLOSED : PX_EYES_OPEN, -3, 8, 8);
        return;
    }
    t -= peek;
    enum px_eyes open = c->shades ? PX_EYES_SHADES : t % 50 >= 40 && t % 50 < 43 ? PX_EYES_CLOSED : PX_EYES_OPEN;
    if (px_battery_low(in)) { /* muede: mit Decke, gaehnt */
        px_actor(fb, x, y, PX_EYES_CLOSED, 0, walking, PX_ARMS_NONE, c->t);
        if (t >= 50 && t < 80) px_rect(fb, x + 13, y + 10, 4, 2, 0);
        px_blanket(fb, x, y);
        return;
    }
    if (a->bright == 3 && !walking) px_lamp(fb, x - 34, floor);
    if (walking) {
        px_actor(fb, x, y, c->shades ? PX_EYES_SHADES : PX_EYES_OPEN, -3, 1, PX_ARMS_DOWN, c->t);
        if (c->kind == PX_KIND_COFFEE) px_cup(fb, x - 15, y + 5);
        else if (c->kind == PX_KIND_CAMERA) px_sprite(fb, x + 7, y + 13, px_cam, 11, 0, PX_H);
        else if (c->kind == PX_KIND_LAPTOP) { px_rect(fb, x - 16, y + 16, 12, 2, PX_GREY); px_rect(fb, x - 16, y + 18, 12, 2, PX_TEXT); }
        return;
    }
    switch (c->kind) {
    case PX_KIND_THINK: /* der Funke arbeitet, dann die Idee */
        if (t < 98) {
            px_actor(fb, x, y, t < 28 ? open : t % 40 < 3 ? PX_EYES_CLOSED : PX_EYES_UP, t / 24 & 1 ? -2 : 2, 0, PX_ARMS_DOWN, t);
            if (t >= 28) px_say(fb, x + 15, y - 19, words[(c->rng >> 7) % 6u], t);
        } else {
            px_actor(fb, x, y - (t < 102 ? t - 98 : t < 106 ? 106 - t : 0), PX_EYES_HAPPY, 0, 0, PX_ARMS_UP, t);
            px_spark_size(fb, x + 15, y - 14, t & 2 ? 4 : 3, PX_AMBER);
        }
        break;
    case PX_KIND_COFFEE: {
        int sip = (t >= 40 && t < 62) || (t >= 78 && t < 96);
        px_actor(fb, x, y, sip ? PX_EYES_CLOSED : t >= 62 ? PX_EYES_HAPPY : open, sip ? 0 : -2, 0, PX_ARMS_DOWN, t);
        if (sip) { px_cup(fb, x + 7, y + 11); px_heart(fb, x + 11, y - 9 - (t - 40) % 38 / 2); }
        else { px_cup(fb, x - 15, y + 5); px_steam(fb, x - 9, y + 2, t); }
        break;
    }
    case PX_KIND_CAMERA: { /* knipst zurueck und zeigt das Bild */
        int up = t < 32 ? 0 : t < 38 ? (t - 32) * 11 / 6 : t < 56 ? 11 : t < 62 ? (62 - t) * 11 / 6 : 0;
        px_actor(fb, x, y, up > 4 ? PX_EYES_NONE : t < 66 ? open : PX_EYES_HAPPY, 0, 0, t < 66 ? PX_ARMS_NONE : PX_ARMS_DOWN, t);
        px_sprite(fb, x + 7, y + 13 - up, px_cam, 11, 0, PX_H);
        px_rect(fb, x + 1, y + 16 - up, 6, 6, PX_CLAUDE_DARK); px_rect(fb, x + 23, y + 16 - up, 6, 6, PX_CLAUDE_DARK);
        if (t >= 46 && t < 52) { /* Blitz */
            int r = (t < 49 ? t - 45 : 52 - t) * 6; /* Stern mit vier Zacken */
            for (int k = -r; k <= r; ++k) {
                int m = k < 0 ? -k : k, thick = (r - m) * (r - m) / (r * 3) + 1;
                px_rect(fb, x + 15 + k, y + 7 - thick, 1, 2 * thick, PX_WHITE);
                px_rect(fb, x + 15 - thick, y + 7 + k, 2 * thick, 1, PX_WHITE);
            }
        }
        if (t >= 66) px_sprite(fb, x - 19, y - 2 - (t < 74 ? 0 : 1), px_polaroid, 15, 0, PX_H);
        break;
    }
    case PX_KIND_LAPTOP: { /* setzt sich hin und programmiert */
        px_laptop(fb, x, y, -1, t < 30 || t >= 104 ? 0 : t < 32 || t >= 102 ? 1 : 2, px_sink(t - 24, 106, 4));
        if (t >= 34 && t < 104) { px_type(fb, x, y, -1, open, t); px_spark(fb, x + 15, y - 7, t, PX_CLAUDE); }
        else px_actor(fb, x, y, t >= 104 ? PX_EYES_HAPPY : open, t >= 104 ? 0 : -3, 0, PX_ARMS_DOWN, t);
        break;
    }
    default:
        px_actor(fb, x, y, c->shades ? PX_EYES_SHADES : t >= 50 ? PX_EYES_HAPPY : open, c->shades || t >= 50 ? 0 : -2, 0, t >= 50 ? PX_ARMS_WAVE : PX_ARMS_DOWN, t);
        break;
    }
}

static void px_claude_draw(const struct px_app *a, const struct px_info *in, uint16_t *fb) {
    const struct px_claude *c = &a->claude;
    int t = c->t, now = c->clock;
    if (c->scene == PX_CL_BYE) { px_draw_bye(fb, t); return; }
    if (a->page == PX_BOOT || a->page == PX_SNAKE || a->page == PX_NAME || (a->page == PX_GALLERY && a->playing)) return;
    if (a->page == PX_DOOM) { /* Ladebild: Sonnenbrille auf, los gehts; bei Fehlern traurig */
        px_actor(fb, 95, in->launch_error ? 106 : 98, in->launch_error ? PX_EYES_SAD : PX_EYES_SHADES, 0, 0, in->launch_error ? PX_ARMS_DOWN : PX_ARMS_UP, 0);
        return;
    }
    if (a->page == PX_SETTINGS) return; /* dort sitzt er am Schreibtisch (px_mascot) */
    int floor = c->floor ? c->floor : px_floor(a, in), y = floor - PX_FIG_H;
    int x = px_claude_x(c), walking = px_claude_walking(c);
    static const int hop[10] = {0, 4, 7, 9, 10, 9, 7, 4, 0, 0};

    switch (c->scene) {
    case PX_CL_NONE: px_draw_page(a, in, fb); break;
    case PX_CL_VISIT: px_draw_visit(a, in, fb, floor, x, walking); break;
    case PX_CL_EXIT:
        px_actor(fb, x, y, c->last == PX_CL_NERD ? PX_EYES_GLASSES : c->last == PX_CL_DANCE ? PX_EYES_SHADES : PX_EYES_OPEN,
                 3, 1, PX_ARMS_DOWN, t);
        px_draw_carry(c, in, fb, x, y);
        break;
    case PX_CL_CAT: { /* die Katze kommt, setzt sich zu ihm und wird gestreichelt */
        int cx = t < 56 ? -26 + t * 3 : t < 98 ? 142 : 142 + (t - 98) * 4, pet = t >= 62 && t < 98;
        px_actor(fb, x, y, pet || t >= 98 ? PX_EYES_HAPPY : PX_EYES_OPEN, pet ? 0 : cx < x ? -3 : 3, walking, pet ? PX_ARMS_NONE : t >= 104 ? PX_ARMS_WAVE : PX_ARMS_DOWN, t);
        if (pet) {
            px_sprite(fb, 148, floor - 16, px_cat_sit, 16, 0, floor);
            px_rect(fb, 149, floor - 12, 11, 2, px_ink('f')); /* Augen zu, geniesst */
            px_rect(fb, 150, floor - 11, 3, 1, 0); px_rect(fb, 156, floor - 11, 3, 1, 0);
            px_rect(fb, x - 15 - (t / 3 & 1) * 2, floor - 20, 14 + (t / 3 & 1) * 2, 6, PX_CLAUDE);
            px_arm_down(fb, x, y, 1);
            px_heart(fb, 150, floor - 28 - (t - 62) % 18);
        } else if (t >= 56 && t < 62) px_sprite(fb, 148, floor - 16, px_cat_sit, 16, 0, floor);
        else px_cat_draw(fb, cx, floor, t, 0);
        break;
    }
    case PX_CL_PLANE: { /* wirft einen Papierflieger; der kommt zurueck und landet auf seinem Kopf */
        enum px_eyes eyes = t < 24 ? PX_EYES_OPEN : t < 58 ? PX_EYES_HAPPY : t < 94 ? PX_EYES_OPEN : t < 104 ? PX_EYES_SHOCK : t < 112 ? PX_EYES_UP : PX_EYES_HAPPY;
        px_actor(fb, x, y, eyes, t >= 94 ? 0 : -3, walking, t < 24 ? PX_ARMS_DOWN : t < 30 ? PX_ARMS_OUT : t < 58 ? PX_ARMS_WAVE : t < 94 ? PX_ARMS_DOWN : t < 104 ? PX_ARMS_UP : PX_ARMS_DOWN, t);
        if (t < 24) px_sprite(fb, x - 14, y + 4, px_plane, 7, 0, PX_H);
        else if (t < 66) { int f = t - 24; px_sprite(fb, x - 14 - f * 5, y + 4 - f * 2 + f * f / 60, px_plane, 7, 0, PX_H); }
        else if (t < 94) { int f = 94 - t; px_sprite(fb, x + 7 - f * 7, y - 6 - f * 2 + f * f / 40, px_plane, 7, 1, PX_H); }
        else px_sprite(fb, x + 7, y - 6, px_plane, 7, 1, PX_H);
        break;
    }
    case PX_CL_SNAKE: { /* die Schlange aus dem Spiel bekommt einen Apfel und waechst */
        int s = t < 52 ? t * 3 : t < 60 ? 156 : 156 + (t - 60) * 3, n = t < 56 ? 5 : 6;
        px_actor(fb, x, y, t >= 52 ? PX_EYES_HAPPY : PX_EYES_OPEN, t >= 52 ? 0 : -3, walking, t >= 64 ? PX_ARMS_WAVE : t >= 20 && t < 30 ? PX_ARMS_OUT : PX_ARMS_DOWN, t);
        for (int k = n - 1; k >= 0; --k) { /* Weg: nach rechts, ein Feld hoch, zurueck nach links */
            int p = s - k * 9, sx = p < 150 ? p - 9 : p < 159 ? 141 : 141 - (p - 159), sy = p < 150 ? floor - 8 : p < 159 ? floor - 8 - (p - 150) : floor - 17;
            px_rect(fb, sx, sy, 8, 8, k ? PX_GREEN : PX_AMBER);
            if (!k) px_rect(fb, sx + (p < 159 ? 5 : 1), sy + 2, 2, 2, 0);
        }
        if (t < 54) { /* Apfel: erst in der Hand, dann auf dem Boden */
            int ax = t < 24 ? x - 13 : 152, ay = t < 24 ? y + 6 : floor - 8;
            px_rect(fb, ax, ay + 1, 8, 7, PX_RED); px_rect(fb, ax + 4, ay - 1, 2, 2, px_ink('e'));
        } else if (t < 76) px_heart(fb, 142, floor - 26 - (t - 54) / 2);
        break;
    }
    case PX_CL_SLEEP: /* mit Schlafmuetze */
        if (walking) { px_actor(fb, x, y, PX_EYES_OPEN, -3, 1, PX_ARMS_DOWN, t); px_sprite(fb, x + 6, y - 11, px_cap, 13, 0, PX_H); break; }
        if (a->bright == 3) px_lamp(fb, x - 34, floor);
        px_buddy(fb, x, y + 6 - 2 * (now / 20 & 1), PX_EYES_CLOSED, 0, 2 + 2 * (now / 20 & 1), 2 + 2 * (now / 20 & 1)); /* atmet */
        px_sprite(fb, x + 6, y - 3 - 2 * (now / 20 & 1), px_cap, 13, 0, PX_H);
        px_zzz(fb, x + 32, y - 2, now);
        break;
    case PX_CL_LEAVE: /* ups, ich stoere */
        if (t < 12) px_actor(fb, x, y, PX_EYES_SHY, 0, 0, PX_ARMS_DOWN, t);
        else if (t < 15) { struct px_turned go = px_turned_still; go.duck = 3; go.near = 1; go.far = 0; px_turn(fb, x - 2 * (t - 11), y, 1, PX_EYES_SHY, &go); } /* holt Schwung */
        else px_dash(fb, x, y, 1, t < 17 ? 10 : 26);
        if (t < 15) px_draw_carry(c, in, fb, x, y);
        if (t < 16) px_say(fb, x + 15 > 200 ? 200 : x + 15, y - 19, "ups", -1);
        break;
    case PX_CL_STARTLE: /* geweckt: die Muetze fliegt, dann tut er, als haette er gearbeitet */
        if (t < 14) px_sprite(fb, x + 6 + t * 4, y - 11 - t * 3 + t * t / 3, px_cap, 13, 0, PX_H);
        if (t < 10) {
            px_actor(fb, x, y - (t < 5 ? t : 10 - t), PX_EYES_SHOCK, 0, 0, PX_ARMS_UP, t);
            px_alarm(fb, x + 14, y - 20);
        } else {
            px_laptop(fb, x, y, -1, t < 12 ? 1 : 2, px_sink(t - 10, 40, 12));
            px_type(fb, x, y, -1, t % 20 < 6 ? PX_EYES_SHY : PX_EYES_OPEN, t);
        }
        break;
    case PX_CL_HAPPY: { /* neues Foto: haelt das Bild hoch und huepft */
        int up = walking ? 0 : hop[t % 10] / 2;
        px_actor(fb, x, y - up, PX_EYES_HAPPY, 0, walking, PX_ARMS_UP, t);
        px_sprite(fb, x + 7, y - 17 - up, px_polaroid, 15, 0, PX_H);
        if (!walking)
            for (int k = 0; k < 3; ++k) px_spark(fb, k == 0 ? x - 16 : k == 1 ? x + 41 : x - 4, k == 0 ? y - 2 : k == 1 ? y - 8 : y - 16, t + k * 8, k & 1 ? PX_PINK : PX_AMBER);
        break;
    }
    case PX_CL_DIZZY: { /* nach dem Serienbild */
        static const int sway[8] = {0, 2, 3, 2, 0, -2, -3, -2};
        int sx = walking ? x : x + sway[t / 2 % 8];
        px_actor(fb, sx, y, PX_EYES_DIZZY, 0, walking, PX_ARMS_DOWN, t);
        for (int k = 0; k < 3; ++k) {
            int p = (t + k * 5) % 16;
            px_spark_size(fb, sx - 1 + (p < 8 ? p * 4 : (16 - p) * 4), y - 5 - (p < 8 ? 0 : 4), p < 8 ? 2 : 1, PX_AMBER);
        }
        break;
    }
    case PX_CL_TRASH: { /* zerknuellt das Foto und wirft es weg */
        int p = t < 20 ? 0 : t < 34 ? t - 20 : 14, goal = c->miss ? 116 : 140;
        px_sprite(fb, 132, floor - 20 + px_sink(t, 54, 20), px_bin, 20, 0, floor);
        px_actor(fb, x, y, t < 36 ? PX_EYES_OPEN : c->miss ? PX_EYES_SAD : PX_EYES_HAPPY, t < 36 ? -3 : 0, walking,
                 t >= 20 && t < 26 ? PX_ARMS_UP : t >= 36 && !c->miss ? PX_ARMS_UP : PX_ARMS_DOWN, t);
        if (t < 34 || c->miss) {
            int from = x - 12, bx = from + (goal - from) * p / 14, by = y + 8 + (floor - (c->miss ? 7 : 20) - y - 8) * p / 14 - p * (14 - p) * 3 / 4;
            px_sprite(fb, bx, by, px_paper, 7, 0, floor);
        }
        break;
    }
    case PX_CL_DANCE: { /* geheime Tastenfolge: Disco */
        static const uint16_t col[4] = {PX_AMBER, PX_PINK, PX_BLUE, PX_RGB(80, 220, 120)};
        static const int half[13] = {2, 4, 5, 6, 6, 6, 6, 6, 6, 6, 5, 4, 2};
        int drop = t < 14 ? t : t > 106 ? 120 - t : 14, top = 10 + drop;
        if (drop < 0) drop = 0;
        if (drop > 8)
            for (int k = 0; k < 14; ++k) { /* Lichtflecken wandern */
                int lx = (k * 47 + (k & 1 ? t * 3 : 3 * (400 - t))) % PX_W, ly = 28 + k * 37 % 118;
                px_blend(fb, lx, ly, 8, 5, col[k & 3], 2);
                px_blend(fb, lx + 2, ly - 1, 4, 7, col[k & 3], 2);
            }
        if (top > 21) px_rect(fb, 110, 21, 1, top - 21, PX_GREY);
        for (int r = 0; r < 13; ++r)
            for (int i = -half[r]; i <= half[r]; ++i)
                if (top + r > 21) px_rect(fb, 110 + i, top + r, 1, 1, r % 3 == 2 || (i + 12) % 3 == 2 ? px_ink('d') : ((i + 12) / 3 + r / 3 + t / 3) % 4 ? PX_GREY : PX_WHITE);
        px_actor(fb, x, y - hop[t % 10] / 2, PX_EYES_SHADES, 0, 1, PX_ARMS_DISCO, t);
        for (int k = 0; k < 3; ++k) { /* Noten */
            int ny = y - 14 - (t + k * 13) % 40, nx = 30 + k * 76;
            px_rect(fb, nx, ny, 4, 3, PX_WHITE); px_rect(fb, nx + 3, ny - 8, 1, 9, PX_WHITE);
            px_rect(fb, nx + 7, ny - 1, 4, 3, PX_WHITE); px_rect(fb, nx + 10, ny - 9, 1, 9, PX_WHITE);
            px_rect(fb, nx + 3, ny - 9, 8, 2, PX_WHITE);
        }
        break;
    }
    case PX_CL_CONFETTI: { /* neue Version, Anleitung fertig, Memory gewonnen */
        static const uint16_t col[4] = {PX_AMBER, PX_PINK, PX_BLUE, PX_RGB(80, 220, 120)};
        for (int k = 0; k < 48; ++k) { /* faellt einmal durch, dann ist gut */
            int cy = t * (4 + k % 3) - k * 31 % 110;
            if (cy > 0 && cy < PX_H) px_rect(fb, (k * 53 + 7 + (cy / 9 & 1) * 3) % PX_W, cy, cy / 5 & 1 ? 4 : 2, cy / 5 & 1 ? 2 : 4, col[k & 3]);
        }
        int up = walking ? 0 : hop[t % 10];
        px_actor(fb, x, y - up, PX_EYES_HAPPY, 0, walking, PX_ARMS_UP, t);
        px_sprite(fb, x + 10, y - 8 - up, px_hat, 9, 0, PX_H);
        if (!walking) px_say(fb, 110, y - 36, c->miss == PX_PARTY_TOUR ? "LOS GEHT'S!" : c->miss == PX_PARTY_MEMO ? "GEWONNEN!" : "UPDATE DA!", t);
        break;
    }
    case PX_CL_NERD: /* Systeminfo: Brille auf, rechnet mit */
        px_actor(fb, x, y, PX_EYES_GLASSES, -2, walking, PX_ARMS_NONE, t);
        px_calculator(fb, x + 8, y + 14, t);
        px_rect(fb, x + 3, y + 17, 6, 6, PX_CLAUDE_DARK); px_rect(fb, x + 20, y + 15 + (t / 4 & 1) * 2, 6, 6, PX_CLAUDE_DARK);
        break;
    case PX_CL_POCKETS: { /* keine Karte: Taschen umdrehen */
        int out = t / 10 & 1;
        px_actor(fb, x, y, out ? PX_EYES_SAD : PX_EYES_OPEN, out ? 0 : (t / 20 & 1 ? 3 : -3), walking, PX_ARMS_DOWN, t);
        px_rect(fb, x - 6, y + 17, 7, out ? 8 : 4, PX_WHITE); px_rect(fb, x - 6, y + 16, 7, 1, PX_GREY);
        px_rect(fb, x + 29, y + 17, 7, out ? 4 : 8, PX_WHITE); px_rect(fb, x + 29, y + 16, 7, 1, PX_GREY);
        if (!walking) px_say(fb, x + 15, y - 19, "?", -1);
        break;
    }
    case PX_CL_CABINET: { /* fast voll: Schrank zudruecken */
        int open = px_drawer(t), top = floor - 30 + px_sink(t, 90, 30);
        px_rect(fb, 166, top, 16, floor - top, PX_GREY);
        for (int k = 0; k < 3; ++k) {
            int d = top + 2 + k * 9;
            if (d + 7 >= floor) break;
            px_rect(fb, 168, d, 12, 7, px_ink('d')); px_rect(fb, 172, d + 2, 4, 2, PX_TEXT);
        }
        if (top == floor - 30) { /* die mittlere Schublade quillt ueber */
            px_rect(fb, 182, top + 11, open, 7, PX_TEXT);
            if (open > 3) { px_rect(fb, 183, top + 7, open - 3, 4, PX_WHITE); px_rect(fb, 184, top + 8, open - 5 > 0 ? open - 5 : 0, 2, PX_BLUE); }
        }
        px_actor(fb, x, y, PX_EYES_SHY, 0, walking, PX_ARMS_OUT, t);
        break;
    }
    case PX_CL_POSE: { /* Selbstausloeser: macht mit, bei 1 Luft anhalten */
        int left = in->countdown;
        enum px_arms arms = left <= 1 ? PX_ARMS_DOWN : left % 3 == 0 ? PX_ARMS_UP : left % 3 == 2 ? PX_ARMS_WAVE : PX_ARMS_DISCO;
        px_actor(fb, x, y, left <= 1 ? PX_EYES_CLOSED : PX_EYES_HAPPY, 0, walking, arms, t);
        if (left <= 1) { px_rect(fb, x - 3, y + 10, 8, 6, PX_PINK); px_rect(fb, x + 25, y + 10, 8, 6, PX_PINK); }
        break;
    }
    case PX_CL_GLASS: /* Zeitraffer: Sanduhr, er nickt daneben ein */
        px_hourglass(fb, 196, floor, now, px_sink(t, 0, 24));
        if (walking) { px_actor(fb, x, y, PX_EYES_OPEN, -3, 1, PX_ARMS_DOWN, t); break; }
        px_buddy(fb, x, y + 2 + 2 * (now / 15 & 1), PX_EYES_CLOSED, 0, 6 - 2 * (now / 15 & 1), 6 - 2 * (now / 15 & 1));
        px_zzz(fb, x - 14, y - 2, now);
        break;
    default: break;
    }
}
#endif
