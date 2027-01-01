/* Gemerkte Einstellungen in einem eigenen Flash-Sektor direkt unter den internen Fotos. Lifeboat liegt weit
 * davor, das Recovery-Update und die Fotos dahinter. Nur Logik, am PC testbar. */
#ifndef PX_SETTINGS_H
#define PX_SETTINGS_H
#include <stdint.h>
#include <string.h>
#include "intern.h"

#define PX_SET_ADDR 0x0ff000u /* ein Sektor: 0x0ff000..0x100000 */
#ifndef PX_NAME_LEN
#define PX_NAME_LEN 8
#define PX_NAME_CHARS 41 /* Leerzeichen, A-Z, ÄÖÜ, 0-9, Bindestrich */
#endif

struct px_prefs { int timer, zoom, lapse, bright, color; uint8_t name[PX_NAME_LEN]; uint32_t shots; int seen; int memo, snake; /* Bestwerte, 0 = keiner */ };
/* Die ersten 8 Bytes wie in 0.6.1; dahinter in 0.7 dazugekommen (in alten Saetzen 0xff, dann gilt die Vorgabe). */
/* In 0.8.1 dazu: Zahl der Fotos und zuletzt gestartete Version (eigene Pruefsumme).
 * In 0.9.3: Bestwerte von Memory und Snake in den beiden bisher freien Bytes (0xff = keiner). */
struct px_saved { uint8_t magic[4], timer, zoom, lapse, check, bright, color, name[PX_NAME_LEN], check2, memo, shots[3], seen, check3, snake; };

static uint8_t px_set_check(const struct px_saved *s) { return (uint8_t)(0x5a ^ s->timer ^ (s->zoom << 2) ^ (s->lapse << 4)); }
static uint8_t px_set_check2(const struct px_saved *s) {
    uint8_t c = (uint8_t)(0xa5 ^ s->bright ^ (s->color << 3));
    for (int i = 0; i < PX_NAME_LEN; ++i) c = (uint8_t)((c << 1 | c >> 7) ^ s->name[i]);
    return c;
}

static uint8_t px_set_check3(const struct px_saved *s) { return (uint8_t)(0x3c ^ s->shots[0] ^ (s->shots[1] << 1) ^ (s->shots[2] << 2) ^ s->seen); }

/* Seit 0.9.4 stehen die Saetze hintereinander: Jedes Merken schreibt in den naechsten freien Platz, geloescht wird erst, wenn alle
 * 128 voll sind. Faellt beim Schreiben der Strom aus, stimmt die Pruefsumme nicht und der Satz davor gilt weiter. Platz 0 ohne
 * Pruefsumme stammt von einer aelteren Version. (Aeltere Versionen lesen nur Platz 0.) */
#define PX_SET_SLOTS 128
struct px_slot { struct px_saved s; uint8_t crc[2], free[4]; };
_Static_assert(sizeof(struct px_slot) * PX_SET_SLOTS == 4096, "Einstellungsplaetze");

static unsigned px_set_crc(const struct px_saved *s) { /* CRC-16, nie 0xffff (= leer) */
    unsigned c = 0x1d0f;
    for (unsigned i = 0; i < sizeof *s; ++i) {
        c ^= (unsigned)((const uint8_t *)s)[i] << 8;
        for (int k = 0; k < 8; ++k) c = (c & 0x8000 ? c << 1 ^ 0x1021 : c << 1) & 0xffff;
    }
    return c == 0xffff ? 0 : c;
}

/* Juengster gueltiger Satz nach *s (Ergebnis 1), *next = erster Platz hinter allem Beschriebenen. */
static int px_set_find(const struct px_flash *f, struct px_saved *s, int *next) {
    struct px_slot t;
    int found = 0;
    *next = 0;
    for (int i = 0; i < PX_SET_SLOTS; ++i) {
        if (f->read(PX_SET_ADDR + (uint32_t)i * sizeof t, &t, sizeof t)) { *next = -1; return 0; }
        int used = 0;
        for (unsigned k = 0; k < sizeof t; ++k) used |= ((const uint8_t *)&t)[k] != 0xff;
        if (used) *next = i + 1;
        unsigned crc = t.crc[0] | (unsigned)t.crc[1] << 8;
        if (used && !memcmp(t.s.magic, "PXS1", 4) && (crc == px_set_crc(&t.s) || (!i && crc == 0xffff))) { *s = t.s; found = 1; }
    }
    return found;
}

/* Ergebnis 1 = gueltige Einstellungen gelesen, sonst bleibt alles, wie es ist. */
static int px_set_parse(struct px_saved s, struct px_prefs *p) {
    if (memcmp(s.magic, "PXS1", 4) || s.check != px_set_check(&s) ||
        s.timer > 3 || s.zoom > 2 || s.lapse > 2) return 0;
    p->timer = s.timer;
    p->zoom = s.zoom;
    p->lapse = s.lapse;
    if (s.check3 == px_set_check3(&s)) {
        p->shots = (uint32_t)s.shots[0] | (uint32_t)s.shots[1] << 8 | (uint32_t)s.shots[2] << 16;
        p->seen = s.seen;
        if (s.memo >= 6 && s.memo < 0xff) p->memo = s.memo;
        if (s.snake && s.snake < 0xff) p->snake = s.snake;
    }
    if (s.check2 != px_set_check2(&s) || (s.bright & 0x0f) > 3 || s.color > 3) return 1;
    for (int i = 0; i < PX_NAME_LEN; ++i) if (s.name[i] >= PX_NAME_CHARS) return 1;
    p->bright = (s.bright & 0xf0) == 0x20 ? s.bright & 3 : 0; /* Stufen frueherer Versuche zaehlen nicht: voll */
    p->color = s.color;
    memcpy(p->name, s.name, PX_NAME_LEN);
    return 1;
}

static int px_set_load(const struct px_flash *f, struct px_prefs *p) {
    struct px_saved s;
    int next;
    return px_set_find(f, &s, &next) && px_set_parse(s, p);
}

/* Schreibt nur, wenn sich etwas geaendert hat (schont den Flash). Ergebnis 1 = gespeichert. */
static int px_set_save(const struct px_flash *f, const struct px_prefs *p) {
    struct px_saved s = {{'P', 'X', 'S', '1'}, (uint8_t)p->timer, (uint8_t)p->zoom, (uint8_t)p->lapse, 0,
                         (uint8_t)(0x20 | p->bright), (uint8_t)p->color, {0}, 0, (uint8_t)(p->memo <= 0 || p->memo > 254 ? 0xff : p->memo),
                         {(uint8_t)p->shots, (uint8_t)(p->shots >> 8), (uint8_t)(p->shots >> 16)}, (uint8_t)p->seen, 0,
                         (uint8_t)(p->snake <= 0 ? 0xff : p->snake > 254 ? 254 : p->snake)}, old;
    memcpy(s.name, p->name, PX_NAME_LEN);
    s.check = px_set_check(&s);
    s.check2 = px_set_check2(&s);
    s.check3 = px_set_check3(&s);
    int next, found = px_set_find(f, &old, &next);
    if (next < 0) return 0;
    if (found && !memcmp(&old, &s, sizeof s)) return 1;
    struct px_slot t = {s, {0, 0}, {0xff, 0xff, 0xff, 0xff}};
    unsigned crc = px_set_crc(&s);
    t.crc[0] = (uint8_t)crc; t.crc[1] = (uint8_t)(crc >> 8);
    if (next >= PX_SET_SLOTS) { if (f->erase(PX_SET_ADDR)) return 0; next = 0; }
    return !f->program(PX_SET_ADDR + (uint32_t)next * sizeof t, &t, sizeof t);
}
#endif
