/* Der kleine Claude als Zeichnung: Figur und Requisiten. Braucht nur gfx.h, auch die Recovery benutzt das. */
#ifndef PX_FIGURE_H
#define PX_FIGURE_H
#include <string.h>
#include "gfx.h"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function" /* die Recovery braucht nur einen Teil */

#define PX_CLAUDE PX_RGB(217, 119, 87)
#define PX_COFFEE PX_RGB(120, 72, 40)
#define PX_WHITE PX_RGB(255, 255, 255)
#define PX_GREY PX_RGB(150, 155, 165)
#define PX_WOOD PX_RGB(140, 100, 60)
#define PX_BLUE PX_RGB(90, 160, 255)
#define PX_PINK PX_RGB(255, 120, 130)

enum px_eyes { PX_EYES_NONE, PX_EYES_OPEN, PX_EYES_HAPPY, PX_EYES_SHOCK, PX_EYES_SAD, PX_EYES_CLOSED,
               PX_EYES_DIZZY, PX_EYES_SHY, PX_EYES_UP, PX_EYES_GLASSES, PX_EYES_SHADES };
enum px_arms { PX_ARMS_NONE, PX_ARMS_DOWN, PX_ARMS_UP, PX_ARMS_WAVE, PX_ARMS_OUT, PX_ARMS_DISCO };

/* ---------- Figur ---------- */

/* Claude besteht aus Kloetzchen von 2x2 Pixeln, genau wie in der Desktop-App (desktop/src/figur.rs): keine runden Ecken.
 * Schwung kommt aus Stauchen, Treppen-Schlieren und der dunklen Seite, wenn er sich dreht.
 * Alle Funktionen nehmen x, y = linke obere Ecke des Kopfs (30 breit, der Koerper ragt links und rechts 1 Pixel weiter);
 * die Fuesse stehen bei y + PX_FIG_H. Im Stift zaehlt x ab seiner Mitte und y vom Boden nach oben, side = -1 spiegelt. */
#define PX_FIG_H 32
#if defined(LB_SRC_HASH) && !defined(LB_SLOT)
#define PX_FIG_SMALL /* Der Kern hat kaum Platz: nur, was er zeigt. Beim Laufen sieht man ihn dort von vorn */
#endif
#define PX_CLAUDE_DARK PX_RGB(189, 101, 75)
struct px_pen { uint16_t *fb; int x, floor, side; };
static struct px_pen px_pen_at(uint16_t *fb, int x, int y, int side) { struct px_pen p = {fb, x + 15, y + PX_FIG_H, side}; return p; }
static __attribute__((noinline)) void px_block(const struct px_pen *p, int x, int y, int w, int h, uint16_t c) {
    if (w > 0 && h > 0) px_rect(p->fb, p->x + 2 * (p->side < 0 ? -x - w : x), p->floor - 2 * (y + h), 2 * w, 2 * h, c);
}

/* Beide Augen; a und b = linke Kante, y = untere. Gespiegelt wird hier nicht. */
static void px_eyes_block(const struct px_pen *pen, int a, int b, int y, enum px_eyes eyes, uint16_t c) {
    struct px_pen p = *pen;
    p.side = 1;
    for (int e = 0; e < 2; ++e) {
        int x = e ? b : a;
        switch (eyes) {
        case PX_EYES_OPEN: px_block(&p, x, y, 2, 2, c); break;
        case PX_EYES_UP: px_block(&p, x, y + 1, 2, 2, c); break;
        case PX_EYES_SHOCK: px_block(&p, x, y - 1, 2, 3, c); break;
        case PX_EYES_CLOSED: px_block(&p, x - !e, y, 3, 1, c); break;
        case PX_EYES_HAPPY: px_block(&p, x, y + 1, 2, 1, c); px_block(&p, x - 1, y, 1, 1, c); px_block(&p, x + 2, y, 1, 1, c); break;
        case PX_EYES_SAD: px_block(&p, x, y - 1, 2, 2, c); px_block(&p, e ? x + 2 : x - 1, y - 1, 1, 1, c); break;
#ifndef PX_FIG_SMALL
        case PX_EYES_SHY: px_block(&p, x + e, y + 2, 1, 1, c); px_block(&p, x + !e, y + 1, 1, 1, c); px_block(&p, x + e, y, 1, 1, c); break; /* > < */
        case PX_EYES_DIZZY:
            for (int k = 0; k < 3; ++k) { px_block(&p, x + k - e, y - 1 + k, 1, 1, c); px_block(&p, x + 2 - k - e, y - 1 + k, 1, 1, c); }
            break;
        case PX_EYES_GLASSES:
            px_block(&p, x, y, 2, 2, c); /* grosser Rahmen ums Auge */
            px_block(&p, x - 2, y + 3, 6, 1, PX_TEXT); px_block(&p, x - 2, y - 2, 6, 1, PX_TEXT);
            px_block(&p, x - 2, y - 2, 1, 6, PX_TEXT); px_block(&p, x + 3, y - 2, 1, 6, PX_TEXT);
            if (!e) px_block(&p, x + 4, y + 1, b - a - 6, 1, PX_TEXT);
            break;
        case PX_EYES_SHADES:
            px_block(&p, x - 2, y, 6, 2, c); px_block(&p, x - 1, y - 1, 4, 1, c); px_block(&p, x - 1, y + 1, 1, 1, PX_WHITE);
            if (!e) px_block(&p, x + 4, y + 1, b - a - 6, 1, c);
            break;
#endif
        default: break;
        }
    }
}

/* Nur die Augen, in jeder Farbe (im Dunkeln leuchten sie hell). */
static void px_eyes_draw(uint16_t *fb, int x, int y, enum px_eyes eyes, int look, uint16_t c) {
    struct px_pen p = px_pen_at(fb, x, y, 1);
    look = look < 0 ? -1 : look > 0;
    px_eyes_block(&p, -6 + look, 4 + look, 12, eyes, c);
}

/* Von vorne: Koerper 32x24. leg_a, leg_b = Laenge der Beine, normal 8; wer sie kuerzt, schiebt y nach unten. */
static void px_buddy(uint16_t *fb, int x, int y, enum px_eyes eyes, int look, int leg_a, int leg_b) {
    static const int legs[4] = {-1, 7, 19, 27};
    px_rect(fb, x - 1, y, 32, 24, PX_CLAUDE);
    for (int i = 0; i < 4; ++i) px_rect(fb, x + legs[i], y + 24, 4, i & 1 ? leg_b : leg_a, PX_CLAUDE);
    px_eyes_draw(fb, x, y, eyes, look, 0);
}

static void px_arm_up(uint16_t *fb, int x, int y, int right) { px_rect(fb, right ? x + 31 : x - 9, y - 2, 8, 8, PX_CLAUDE); }
static void px_arm_down(uint16_t *fb, int x, int y, int right) { px_rect(fb, right ? x + 31 : x - 9, y + 8, 8, 8, PX_CLAUDE); }

/* Verwischter Arm: Kreisausschnitt auf dem Raster, dadurch bekommt er eine Treppenkante. Winkel als Cosinus und Sinus mal 100. */
static void px_fan(const struct px_pen *p, int cx, int cy, int r, int cos_a, int sin_a, int cos_b, int sin_b) {
    for (int i = -r; i <= r; ++i)
        for (int j = -r; j <= r; ++j) {
            int u = 2 * i + 1, v = 2 * j + 1;
            if (u * u + v * v <= 4 * r * r && v * cos_a >= u * sin_a && v * cos_b <= u * sin_b) px_block(p, cx + i, cy + j, 1, 1, PX_CLAUDE);
        }
}

static void px_arms(uint16_t *fb, int x, int y, enum px_arms arms, int t) {
    if (arms == PX_ARMS_DOWN) { px_arm_down(fb, x, y, 0); px_arm_down(fb, x, y, 1); }
    else if (arms == PX_ARMS_UP) { px_arm_up(fb, x, y, 0); px_arm_up(fb, x, y, 1); }
#ifndef PX_FIG_SMALL
    else if (arms == PX_ARMS_OUT) { px_rect(fb, x - 11, y + 10, 10, 8, PX_CLAUDE); px_arm_down(fb, x, y, 1); }
    else if (arms == PX_ARMS_DISCO) { px_arm_up(fb, x, y, t / 8 & 1); px_arm_down(fb, x, y + 4, !(t / 8 & 1)); }
#endif
    else if (arms == PX_ARMS_WAVE) { /* vier Bilder: oben, verwischt, unten, verwischt */
        struct px_pen p = px_pen_at(fb, x, y, 1);
        px_arm_down(fb, x, y, 0);
        switch (t / 2 & 3) {
        case 0: px_block(&p, 8, 14, 4, 5, PX_CLAUDE); px_block(&p, 8, 11, 2, 3, PX_CLAUDE); break;
        case 1: px_fan(&p, 7, 10, 9, 97, 26, 17, 98); break;
        case 2: px_block(&p, 8, 10, 5, 4, PX_CLAUDE); break;
        default: px_fan(&p, 7, 10, 9, 94, 34, 26, 97); break;
        }
    }
}

/* Dreiviertel-Ansicht, side = 1 schaut nach rechts: hinten liegt eine dunkle Seite. Masse in Kloetzchen; near/far = Hoehe der Arme ueber dem
 * Bauch, PX_NO_ARM = keiner; leg = je Bein (vor, gehoben). */
#define PX_NO_ARM (-99)
struct px_turned { int up, duck, near, far, near_len, far_len, deep, foot, leg[4][2]; };
static const struct px_turned px_turned_still = {0, 0, 5, 4, 3, 4, 4, 1, {{0, 0}, {0, 0}, {0, 0}, {0, 0}}};
static void px_turn(uint16_t *fb, int x, int y, int side, enum px_eyes eyes, const struct px_turned *t) {
    static const int legs[4] = {-8, -4, 2, 6};
    struct px_pen p = px_pen_at(fb, x, y, side);
    int b = t->up + 4 - t->duck;
    if (t->far != PX_NO_ARM) px_block(&p, 8, b + t->far, t->far_len, 4, PX_CLAUDE_DARK);
    for (int i = 0; i < 4; ++i) {
        int dx = t->leg[i][0], lift = t->leg[i][1], high = b - t->up - lift;
        uint16_t c = i ? PX_CLAUDE : PX_CLAUDE_DARK;
        px_block(&p, legs[i] + dx / 2, t->up + 1 + lift, 2, high > 1 ? high : 1, c);
        px_block(&p, legs[i] - t->foot + dx, t->up + lift, 2, t->duck > 0 ? 1 : 2, c);
    }
    px_block(&p, -8, b, 16, 11, PX_CLAUDE);
    px_block(&p, -8, b, t->deep, 11, PX_CLAUDE_DARK);
    if (t->near != PX_NO_ARM) px_block(&p, 6, b + t->near, 2 + t->near_len, 4, PX_CLAUDE);
    px_eyes_block(&p, side < 0 ? -6 : -3, side < 0 ? 1 : 4, b + 6, eyes, 0);
}

/* Geht. UP: traegt etwas auf dem Kopf. */
static void px_walk(uint16_t *fb, int x, int y, int side, enum px_eyes eyes, enum px_arms arms, int t) {
    static const int step[4][2] = {{2, 0}, {0, 0}, {-2, 0}, {0, 1}};
    static const int phase[4] = {0, 2, 1, 3};
    struct px_turned w = px_turned_still;
    int f = t / 2;
    w.up = f & 1; w.foot = 0;
    w.near = arms == PX_ARMS_UP ? 8 : arms == PX_ARMS_NONE ? PX_NO_ARM : 4 + (f % 4 == 0);
    w.far = arms == PX_ARMS_UP ? 8 : arms == PX_ARMS_NONE ? PX_NO_ARM : 4 + (f % 4 == 2);
    for (int i = 0; i < 4; ++i) { w.leg[i][0] = step[(f + phase[i]) & 3][0]; w.leg[i][1] = step[(f + phase[i]) & 3][1]; }
    px_turn(fb, x, y, side, eyes, &w);
}

/* Steht geduckt und streckt die Arme vor: faengt etwas oder holt Schwung. */
static void px_reach(uint16_t *fb, int x, int y, int side, enum px_eyes eyes, int duck) {
    struct px_turned w = px_turned_still;
    w.duck = duck; w.near = w.far = 8;
    px_turn(fb, x, y, side, eyes, &w);
}

/* Rennt: Die Reihen ziehen verschieden weit nach, vorne bleibt er scharf. len = wie weit, in Kloetzchen. */
static void px_dash(uint16_t *fb, int x, int y, int side, int len) {
    static const int8_t row[6][3] = {{3, 2, 30}, {5, 2, 62}, {7, 2, 100}, {9, 2, 72}, {11, 2, 92}, {13, 1, 45}}, foot[3] = {-5, 0, 4};
    struct px_pen p = px_pen_at(fb, x, y, side);
    for (int i = 0; i < 6; ++i) {
        int b = row[i][0], z = len * row[i][2] / 100;
        px_block(&p, -8 - z, b, 16 + z, row[i][1], PX_CLAUDE);
        px_block(&p, -8 - z, b, z * 3 / 10, 1, PX_CLAUDE_DARK);
        if (row[i][2] > 70) px_block(&p, -13 - z - len / 10, b, 4, 1, PX_CLAUDE); /* abgerissener Streifen */
    }
    for (int i = 0; i < 3; ++i) { px_block(&p, foot[i] - 3, 2, 3, 1, PX_CLAUDE); px_block(&p, foot[i] - 6, 1, 3, 1, i ? PX_CLAUDE : PX_CLAUDE_DARK); }
    px_block(&p, 8, 7, 3, 3, PX_CLAUDE); px_block(&p, 11, 8, 1, 2, PX_CLAUDE);
    int e = 4 + (len > 48 ? 4 : len / 12);
    px_block(&p, 6 - e, 9, e, 2, 0); px_block(&p, -4 - e, 9, e, 2, 0);
}

/* Sein Laptop von der Seite wie in der Claude-App, vor ihm auf dem Boden. open 0 = zu .. 2 = ganz auf; sink = so viele Pixel steckt er noch im Boden. */
static void px_laptop(uint16_t *fb, int x, int y, int side, int open, int sink) {
    struct px_pen p = px_pen_at(fb, x, y, side);
    int low = (sink + 1) / 2;
    if (!low) px_block(&p, 9, 0, 6, 1, PX_TEXT);
    if (!open) { if (low < 2) px_block(&p, 9, 1 - low, 6, 1, PX_GREY); return; }
    for (int i = 0; i < 5; ++i) if (1 + i >= low) px_block(&p, 14 + (open > 1 ? i : 0), 1 + i - low, i < 4 || open < 2 ? 2 : 1, 1, PX_TEXT);
}
/* Er tippt darauf */
static void px_type(uint16_t *fb, int x, int y, int side, enum px_eyes eyes, int t) {
    struct px_turned w = px_turned_still;
    int q = t / 2 & 1;
    w.duck = 1; w.near = q ? 0 : 2; w.far = q ? 3 : 1;
    px_turn(fb, x, y, side, eyes, &w);
}

static void px_actor(uint16_t *fb, int x, int y, enum px_eyes eyes, int look, int walking, enum px_arms arms, int t) {
#ifndef PX_FIG_SMALL
    if (walking && arms != PX_ARMS_DISCO) { px_walk(fb, x, y, look > 0 ? 1 : -1, eyes, arms, t); return; }
#endif
    int step = walking && (t / 2 & 1);
    px_buddy(fb, x, y - 2 * step, eyes, look, step ? 6 : 8, walking ? (step ? 10 : 6) : 8);
    px_arms(fb, x, y - 2 * step, arms, t);
}

/* ---------- Requisiten ---------- */

static uint16_t px_ink(char c) {
    switch (c) {
    case 'w': return PX_WHITE;
    case 'g': return PX_GREY;
    case 'd': return PX_RGB(90, 96, 108);
    case 'p': return PX_PANEL;
    case 'a': return PX_AMBER;
    case 'r': return PX_RED;
    case 'b': return PX_BLUE;
    case 'n': return PX_RGB(60, 110, 200);
    case 'f': return PX_RGB(136, 136, 156);
    case 'F': return PX_RGB(96, 96, 116);
    case 'y': return PX_RGB(190, 240, 110);
    case 'm': return PX_PINK;
    case 'c': return PX_CLAUDE;
    case 'e': return PX_RGB(70, 170, 80);
    case 't': return PX_WOOD;
    default: return 0; /* k = schwarz */
    }
}

static void px_dot(uint16_t *fb, int x, int y, uint16_t c) { if ((unsigned)x < PX_W && (unsigned)y < PX_H) fb[y * PX_W + x] = c; }

/* Bild aus Buchstaben, Punkt = frei. Unterhalb von floor wird nichts gezeichnet: so steigen Sachen aus dem Boden. */
static void px_sprite(uint16_t *fb, int x, int y, const char *const *rows, int n, int flip, int floor) {
    int w = (int)strlen(rows[0]);
    for (int j = 0; j < n && y + j < floor; ++j)
        for (int i = 0; i < w; ++i)
            if (rows[j][i] != '.') px_dot(fb, flip ? x + w - 1 - i : x + i, y + j, px_ink(rows[j][i]));
}

/* Wie tief eine Requisite noch im Boden steckt: taucht am Anfang auf und verschwindet am Ende (0 = kein Ende). */
static int px_sink(int t, int length, int height) {
    int in = t < 8 ? (8 - t) * height / 8 : 0, out = length && t > length - 8 ? (t - length + 8) * height / 8 : 0;
    return in > out ? in : out;
}

static const char *const px_cat_walk[11] = {
    "................f.....f.",
    "ff..............ff...ff.",
    "ff..............fffffff.",
    ".ff............fffffffff",
    ".ff............ffyfffyff",
    "..ff...........ffyfffyff",
    "..fffffffffffffffffmffff",
    "...ffFffFffFfffffffffff.",
    "...ffFffFffFffffffffff..",
    "...fffffffffffffffff....",
    "...fffffffffffffffff....",
};
static const char *const px_cat_sit[16] = {
    "..f.......f.....",
    "..ff.....ff.....",
    "..fffffffff.....",
    ".fffffffffff....",
    ".ffyfffffyff....",
    ".ffyfffffyff....",
    ".fffffmfffff....",
    "..fffffffff.....",
    "...fffffff......",
    "..fffffffff..ff.",
    "..fFfffffFf...ff",
    "..fFfffffFf...ff",
    "..fffffffff..fff",
    "..ffffffffffFff.",
    "..ffffffffffff..",
    "..ff.fff.ff.....",
};
static const char *const px_cat_nap[9] = {
    ".f...f..............",
    ".ff.ff....fffff.....",
    ".fffff..fffFffFff...",
    "fffffffffffFffFffff.",
    "fFFfFFffffffffFfffff",
    "fffmffffffffffffffff",
    "ffffffffffffffffffff",
    ".ffffffFFFFFFFFffff.",
    "..ffffffffffffffff..",
};
static const char *const px_plane[7] = { /* Papierflieger nach links */
    ".............www",
    "..........wwwwww",
    ".......wwwwwwgw.",
    "....wwwwwwwggw..",
    ".wwwwwwwwggww...",
    "....gggwwwww....",
    ".......gww......",
};
static const char *const px_polaroid[15] = { /* ein Bild von ihm */
    "wwwwwwwwwwwwwwww",
    "wbbbbbbbbbbbbbbw",
    "wbbbbbbbbbbaaabw",
    "wbbbbbbbbbbaaabw",
    "wbbbbbbbbbbbbbbw",
    "wbbbccccccccbbbw",
    "wbbbckcccckcbbbw",
    "wbbccccccccccbbw",
    "wbbbccccccccbbbw",
    "weeeceeeeeeceeew",
    "weeeeeeeeeeeeeew",
    "wwwwwwwwwwwwwwww",
    "wwwwwwwwwwwwwwww",
    "wwwwwwwwwwwwwwww",
    "wwwwwwwwwwwwwwww",
};
static const char *const px_cap[13] = { /* Schlafmuetze mit Bommel, Zipfel haengt rechts herunter */
    ".........bbbb.........",
    ".......bbbbbbbb.......",
    "......bbbbbbbbbbb.....",
    ".....bbbbbbbbbbbbb....",
    ".....nnnnnnnnbbbbbb...",
    "....bbbbbbbbb..bbbb...",
    "....bbbbbbbbbb..bbb...",
    "...nnnnnnnnnnn..wwww..",
    "...bbbbbbbbbbb.wwwwww.",
    "..bbbbbbbbbbbbbwwwwww.",
    ".wwwwwwwwwwwwwwwwwww..",
    "wwwwwwwwwwwwwwwww.....",
    ".wwwwwwwwwwwwwww......",
};
static const char *const px_hat[9] = { /* Partyhut */
    "....ww....", "....aa....", "...mmmm...", "...bbmm...", "..mmbbmm..", "..mmmmbb..", ".bbmmmmmm.", ".mmbbmmmm.", "aaaaaaaaaa",
};
static const char *const px_cam[11] = { /* seine kleine Kamera */
    "....gggggg......",
    "...gggggggg.....",
    "dddddddddddddddd",
    "dggggwwwwggggrrd",
    "dgggwkkkkwgggrrd",
    "dggwkkbbkkwggggd",
    "dggwkbwbkkwggggd",
    "dggwkkbbkkwggggd",
    "dgggwkkkkwgggggd",
    "dggggwwwwggggggd",
    "dddddddddddddddd",
};
static const char *const px_bin[20] = {
    "........gggggg........",
    "wwwwwwwwwwwwwwwwwwwwww",
    "wwwwwwwwwwwwwwwwwwwwww",
    "..gggggggggggggggggg..",
    "..gggdggggdggggdgggg..",
    "..gggdggggdggggdgggg..",
    "..gggdggggdggggdgggg..",
    "..gggdggggdggggdgggg..",
    "..gggdggggdggggdgggg..",
    "..gggdggggdggggdgggg..",
    "..gggdggggdggggdgggg..",
    "...ggdggggdggggdggg...",
    "...ggdggggdggggdggg...",
    "...ggdggggdggggdggg...",
    "...ggdggggdggggdggg...",
    "...ggdggggdggggdggg...",
    "...ggdggggdggggdggg...",
    "...ggdggggdggggdggg...",
    "...gggggggggggggggg...",
    "...gggggggggggggggg...",
};
static const char *const px_paper[7] = {"..www..", ".wwgww.", "wwwwwgw", "wgwwwww", "wwwgwww", ".wwwwg.", "..www.."};

static void px_cat_draw(uint16_t *fb, int x, int floor, int t, int left) { /* laeuft nach rechts oder links */
    static const int legs[4] = {4, 8, 14, 18};
    px_sprite(fb, x, floor - 14, px_cat_walk, 11, left, floor);
    for (int i = 0; i < 4; ++i) px_rect(fb, left ? x + 22 - legs[i] : x + legs[i], floor - 3, 2, (t / 3 ^ i) & 1 ? 2 : 3, px_ink('f'));
}

static void px_cup(uint16_t *fb, int x, int y) { /* 14x11, Henkel links */
    px_rect(fb, x + 3, y, 11, 11, PX_TEXT);
    px_rect(fb, x, y + 3, 2, 6, PX_TEXT);
    px_rect(fb, x + 2, y + 3, 1, 2, PX_TEXT);
    px_rect(fb, x + 2, y + 7, 1, 2, PX_TEXT);
    px_rect(fb, x + 5, y, 7, 3, PX_COFFEE);
}

static void px_steam(uint16_t *fb, int x, int y, int t) {
    for (int k = 0; k < 2; ++k) for (int j = 0; j < 3; ++j) px_rect(fb, x + k * 4 + ((t / 5 + j + k) & 1), y - j * 2, 1, 2, PX_DIM);
}

static void px_heart(uint16_t *fb, int x, int y) { /* 8x6 */
    px_rect(fb, x + 1, y, 2, 1, PX_RED); px_rect(fb, x + 5, y, 2, 1, PX_RED);
    px_rect(fb, x, y + 1, 8, 2, PX_RED); px_rect(fb, x + 1, y + 3, 6, 1, PX_RED);
    px_rect(fb, x + 2, y + 4, 4, 1, PX_RED); px_rect(fb, x + 3, y + 5, 2, 1, PX_RED);
}

static void px_alarm(uint16_t *fb, int x, int y) { px_rect(fb, x, y, 3, 8, PX_RED); px_rect(fb, x, y + 10, 3, 3, PX_RED); } /* ! */

/* Sein Funke: waechst und schrumpft wie beim Nachdenken im Terminal. Groesse 0..4. */
static void px_spark_size(uint16_t *fb, int cx, int cy, int size, uint16_t c) {
    static const int cross[5] = {0, 2, 3, 4, 5}, diag[5] = {0, 0, 2, 3, 3};
    px_rect(fb, cx - 1, cy - 1, 3, 3, c);
    px_rect(fb, cx - cross[size], cy, 2 * cross[size] + 1, 1, c);
    px_rect(fb, cx, cy - cross[size], 1, 2 * cross[size] + 1, c);
    for (int k = 1; k <= diag[size]; ++k) {
        px_rect(fb, cx - k, cy - k, 1, 1, c); px_rect(fb, cx + k, cy - k, 1, 1, c);
        px_rect(fb, cx - k, cy + k, 1, 1, c); px_rect(fb, cx + k, cy + k, 1, 1, c);
    }
}
static void px_spark(uint16_t *fb, int cx, int cy, int t, uint16_t c) {
    static const int size[8] = {0, 1, 2, 3, 4, 3, 2, 1};
    px_spark_size(fb, cx, cy, size[t / 3 & 7], c);
}

/* Sprechblase ueber mid, bleibt im Bild; spark >= 0: davor sein Funke. */
static void px_say(uint16_t *fb, int mid, int y, const char *s, int spark) {
    int lead = spark >= 0 ? 14 : 0, w = px_text_width(s, 1) + 8 + lead, x = mid - w / 2;
    if (x + w > PX_W - 3) x = PX_W - 3 - w;
    if (x < 3) x = 3;
    px_rect(fb, x + 1, y, w - 2, 13, PX_WHITE);
    px_rect(fb, x, y + 1, w, 11, PX_WHITE);
    px_rect(fb, mid - 2, y + 13, 5, 1, PX_WHITE); px_rect(fb, mid - 1, y + 14, 3, 1, PX_WHITE); px_rect(fb, mid, y + 15, 1, 1, PX_WHITE);
    if (spark >= 0) px_spark(fb, x + 9, y + 6, spark, PX_CLAUDE);
    px_text(fb, x + 4 + lead, y + 3, s, 1, 0);
}

static void px_zzz(uint16_t *fb, int x, int y, int t) {
    int n = t / 20 % 3;
    px_text(fb, x, y, "z", 1, PX_TEXT);
    if (n > 0) px_text(fb, x + 6, y - 6, "z", 1, PX_TEXT);
    if (n > 1) px_text(fb, x + 12, y - 13, "Z", 1, PX_TEXT);
}

static void px_blend(uint16_t *fb, int x, int y, int w, int h, uint16_t c, int quarters) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < PX_H; ++j)
        for (int i = x < 0 ? 0 : x; i < x + w && i < PX_W; ++i) {
            uint16_t *p = &fb[j * PX_W + i];
            if (*p == PX_KEY) { if (!(i & 1) && !(j & 1)) *p = c; continue; } /* ueber dem Livebild: nur Lichtpunkte */
            unsigned r = (unsigned)((*p >> 11) * (4 - quarters) + (c >> 11) * quarters) / 4;
            unsigned g = (unsigned)(((*p >> 5) & 63) * (4 - quarters) + ((c >> 5) & 63) * quarters) / 4;
            unsigned b = (unsigned)((*p & 31) * (4 - quarters) + (c & 31) * quarters) / 4;
            *p = (uint16_t)(r << 11 | g << 5 | b);
        }
}

/* Stehlampe mit Lichtkegel; floor = Boden. */
static void px_lamp(uint16_t *fb, int x, int floor) {
    for (int k = 0; k < 8; ++k) px_blend(fb, x - 6 - 2 * k, floor - 32 + 4 * k, 24 + 4 * k, 4, PX_RGB(255, 214, 120), 1);
    px_rect(fb, x, floor - 3, 13, 3, PX_GREY);
    px_rect(fb, x + 5, floor - 34, 3, 31, PX_GREY);
    for (int k = 0; k < 8; ++k) px_rect(fb, x + 2 - k / 2, floor - 42 + k, 9 + (k / 2) * 2, 1, PX_RGB(255, 196, 70));
    px_rect(fb, x + 1, floor - 34, 11, 2, PX_RGB(255, 240, 170));
}

static void px_blanket(uint16_t *fb, int x, int y) {
    px_rect(fb, x - 4, y + 13, 38, PX_FIG_H - 13, PX_BLUE);
    for (int k = 0; k < 5; ++k) px_rect(fb, x - 1 + k * 7, y + 13, 3, PX_FIG_H - 13, px_ink('n'));
    px_rect(fb, x - 4, y + 13, 38, 2, PX_WHITE);
}

#define PX_CUT(yy, hh) ((yy) >= floor ? 0 : (yy) + (hh) > floor ? floor - (yy) : (hh))
static void px_hourglass(uint16_t *fb, int x, int floor, int t, int sink) { /* 14x24 */
    int fall = t / 8 % 8, y = floor - 24 + sink; /* 0..7 Sand unten */
    px_rect(fb, x, y, 14, PX_CUT(y, 2), PX_WOOD);
    px_rect(fb, x, y + 22, 14, PX_CUT(y + 22, 2), PX_WOOD);
    for (int r = 0; r < 20 && y + 2 + r < floor; ++r) {
        int half = r < 10 ? 6 - r / 2 : 2 + (r - 10) / 2;
        px_rect(fb, x + 7 - half, y + 2 + r, 2 * half, 1, PX_PANEL);
        if ((r >= 2 + fall && r < 10) || r >= 19 - fall) px_rect(fb, x + 8 - half, y + 2 + r, 2 * half - 2, 1, PX_AMBER);
    }
    if (!sink) px_rect(fb, x + 6, y + 12, 1, 8 - fall, PX_AMBER);
}

static void px_boat(uint16_t *fb, int x, int y) { /* Rettungsboot 60x15 mit Ring */
    for (int k = 0; k < 15; ++k) {
        int in = k < 3 ? 0 : (k - 2) * 2 / 3;
        px_rect(fb, x + in, y + k, 60 - 2 * in, 1, k < 2 ? PX_WHITE : PX_RGB(255, 120, 30));
    }
    for (int e = 0; e < 2; ++e) { px_rect(fb, x + 7 + e * 36, y + 4, 10, 2, PX_WHITE); px_rect(fb, x + 9 + e * 36, y + 7, 6, 1, PX_WHITE); }
    px_rect(fb, x + 24, y + 1, 12, 8, PX_WHITE); px_rect(fb, x + 26, y, 8, 10, PX_WHITE); /* Ring */
    px_rect(fb, x + 24, y + 1, 3, 2, PX_RED); px_rect(fb, x + 33, y + 1, 3, 2, PX_RED);
    px_rect(fb, x + 24, y + 7, 3, 2, PX_RED); px_rect(fb, x + 33, y + 7, 3, 2, PX_RED);
    px_rect(fb, x + 28, y + 3, 4, 4, px_ink('n'));
}

/* ---------- Silicon, der Gast aus DamageAI: das Logo selbst, das Quadrat ist sein Auge ---------- */
#define PX_SILICON PX_RGB(239, 68, 68)
enum px_mood { PX_MOOD_OPEN, PX_MOOD_HAPPY, PX_MOOD_BLINK };

static void px_silicon(uint16_t *fb, int x, int y, enum px_mood mood, int dx, int dy) { /* 32x32 */
    for (int j = 0; j < 32; ++j) {
        int a = j > 18 ? j - 18 : 0, b = j < 13 ? j + 19 : 32;
        if (j < 7 || j >= 25) { px_rect(fb, x + a, y + j, b - a, 1, PX_SILICON); continue; }
        int c = j > 15 ? j - 8 : 7, d = j < 16 ? j + 9 : 25;
        px_rect(fb, x + a, y + j, c - a, 1, PX_SILICON);
        px_rect(fb, x + d, y + j, b - d, 1, PX_SILICON);
    }
    int ex = x + 13 + dx, ey = y + 13 + dy;
    static const int arc[8] = {3, 2, 1, 0, 0, 1, 2, 3};
    if (mood == PX_MOOD_HAPPY) for (int k = 0; k < 8; ++k) px_rect(fb, ex - 1 + k, ey + arc[k], 1, 3, PX_SILICON);
    else if (mood == PX_MOOD_BLINK) px_rect(fb, ex - 1, ey + 2, 8, 2, PX_SILICON);
    else px_rect(fb, ex, ey, 6, 6, PX_SILICON);
}

static void px_line(uint16_t *fb, int x0, int y0, int x1, int y1, uint16_t c) {
    int w = x1 > x0 ? x1 - x0 : x0 - x1, h = y1 > y0 ? y1 - y0 : y0 - y1, n = w > h ? w : h;
    for (int i = 0; i <= n; ++i) px_dot(fb, x0 + (n ? (x1 - x0) * i / n : 0), y0 + (n ? (y1 - y0) * i / n : 0), c);
}

/* Sein Zettel, 94x46: das Logo wie von Hand gezeichnet. */
static void px_note(uint16_t *fb, int x, int y) {
    static const int8_t pts[3][7][2] = {{{0, 1}, {19, 0}, {31, 12}, {32, 32}, {13, 31}, {1, 20}, {0, -1}},
                                        {{8, 7}, {16, 8}, {24, 16}, {25, 25}, {16, 24}, {7, 16}, {7, 6}},
                                        {{13, 13}, {18, 13}, {19, 18}, {13, 19}, {13, 12}, {14, 17}, {17, 14}}};
    px_rect(fb, x + 2, y + 2, 94, 46, 0);
    px_rect(fb, x, y, 94, 46, PX_WHITE);
    for (int i = 9; i < 44; i += 9) px_rect(fb, x + 3, y + i, 88, 1, PX_RGB(210, 220, 240));
    px_rect(fb, x, y, 3, 46, PX_SILICON);
    for (int s = 0; s < 3; ++s)
        for (int i = 0; i < 6; ++i)
            px_line(fb, x + 10 + pts[s][i][0], y + 7 + pts[s][i][1], x + 10 + pts[s][i + 1][0], y + 7 + pts[s][i + 1][1], PX_RGB(190, 40, 45));
    px_text(fb, x + 54, y + 12, "Hey", 1, PX_RGB(40, 50, 80));
    px_text(fb, x + 54, y + 26, ";D", 1, PX_RGB(40, 50, 80));
}

/* Wellen von x an w breit, oberste Zeile um y, bis bottom. */
static const int px_wave[8] = {0, 1, 2, 2, 2, 1, 0, 0};
static void px_sea(uint16_t *fb, int x, int w, int y, int bottom, int t) {
    for (int k = 0; k < w / 4; ++k) {
        int top = y + px_wave[(k + t / 3) & 7];
        px_rect(fb, x + k * 4, top, 4, bottom - top, px_ink('n'));
        px_rect(fb, x + k * 4, top, 4, 1, PX_BLUE);
    }
}
#pragma GCC diagnostic pop
#endif
