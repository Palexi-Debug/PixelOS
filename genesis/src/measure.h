/* Akku-Messung: laesst den Akku mit wechselnder Last leerlaufen und schreibt alle 20 s eine Zeile nach AKKU.TXT.
 * Nur Logik, am PC testbar; das Messen selbst steht in measure_dev.h.
 * Im Chip ist keine Strommessung bekannt (Originalfirmware liest nur Kanal 3, 9 und 11). Darum kommen alle zwoelf
 * Kanaele mit in die Datei: Haengt einer davon an der Last, sieht man es am Wechsel der Phasen. */
#ifndef PX_MEASURE_H
#define PX_MEASURE_H
#include <stdint.h>

#define PX_ME_PHASE_S 360 /* je Phase 6 Minuten */
#define PX_ME_EVERY_S 20
#define PX_ME_END_MV 3400 /* darunter ausschalten; das schont den Akku */
#define PX_ME_CHANNELS 12
#define PX_ME_PM 14       /* Register 0x40, 0x42 .. 0x5a, nur gelesen */

enum { PX_ME_BRIGHT, PX_ME_DARK, PX_ME_CAMERA, PX_ME_CHARGE };
struct px_meas {
    int on, ask;      /* laeuft; Rueckfrage sichtbar, noch so viele Sekunden */
    int request;      /* 1 = bitte starten */
    int charge;       /* am Kabel gestartet: Laden mitschreiben, ohne Lastwechsel */
    int low, bad;     /* Messungen in Folge: Akku leer, Schreiben ging nicht */
    uint32_t s;       /* Sekunden seit dem Start */
    const char *note; /* wie die letzte Messung ausging */
};

static int px_me_phase(const struct px_meas *m) { return m->charge ? PX_ME_CHARGE : (int)(m->s / PX_ME_PHASE_S % 3); }
static int px_me_light(const struct px_meas *m) { int p = px_me_phase(m); return p == PX_ME_DARK || p == PX_ME_CHARGE ? 3 : 0; }
static int px_me_camera(const struct px_meas *m) { return m->on && !m->ask && px_me_phase(m) == PX_ME_CAMERA; }

static void px_me_begin(struct px_meas *m, int cable) { *m = (struct px_meas){0}; m->on = 1; m->charge = cable; }
static void px_me_end(struct px_meas *m, const char *note) { m->on = m->ask = 0; m->note = note; }

/* Eine Taste auf der Akku-Seite oder waehrend der Messung. ok = AUSLOESER. */
static void px_me_key(struct px_meas *m, int ok) {
    if (!m->ask) { m->ask = m->on ? 10 : 30; return; }
    m->ask = 0;
    if (!ok) return;
    if (m->on) px_me_end(m, "BEENDET"); else m->request = 1;
}

/* Jede Sekunde. Ergebnis 1 = jetzt messen. */
static int px_me_second(struct px_meas *m) {
    if (m->ask) --m->ask;
    if (!m->on) return 0;
    return m->s++ % PX_ME_EVERY_S == 0;
}

/* Nach jeder Messung. Ergebnis 1 = Akku leer, jetzt ausschalten. */
static int px_me_check(struct px_meas *m, int valid, uint32_t mv, int written) {
    m->bad = written ? 0 : m->bad + 1;
    if (m->bad >= 3) { px_me_end(m, "KARTENFEHLER"); return 0; }
    m->low = !m->charge && valid && mv <= PX_ME_END_MV ? m->low + 1 : 0;
    if (m->low < 3) return 0;
    px_me_end(m, "AKKU LEER");
    return 1;
}

struct px_me_sample { uint32_t mv, status; uint16_t adc[PX_ME_CHANNELS]; int16_t pm[PX_ME_PM]; }; /* adc: Summe aus 16; -1 = ging nicht */
#define PX_ME_LINE 240
static char *px_me_u(char *p, uint32_t v, uint32_t base) {
    char t[11]; int n = 0;
    do { t[n++] = "0123456789abcdef"[v % base]; v /= base; } while (v);
    while (n) *p++ = t[--n];
    return p;
}
/* "s phase mv status k0 .. k11 pm40 .. pm5a", mit Strichpunkt getrennt. Ergebnis: Laenge. */
static int px_me_row(char *line, const struct px_meas *m, const struct px_me_sample *v) {
    static const char name[4] = {'H', 'D', 'K', 'L'}; /* hell, dunkel, Kamera, laden */
    char *p = px_me_u(line, m->s, 10);
    *p++ = ';'; *p++ = name[px_me_phase(m)];
    *p++ = ';'; p = px_me_u(p, v->mv, 10);
    *p++ = ';'; p = px_me_u(p, v->status, 16);
    for (int i = 0; i < PX_ME_CHANNELS; ++i) { *p++ = ';'; p = px_me_u(p, v->adc[i], 10); }
    for (int i = 0; i < PX_ME_PM; ++i) { *p++ = ';'; if (v->pm[i] < 0) *p++ = '-'; else p = px_me_u(p, (uint32_t)v->pm[i], 16); }
    *p++ = '\r'; *p++ = '\n'; *p = 0;
    return (int)(p - line);
}
#endif
