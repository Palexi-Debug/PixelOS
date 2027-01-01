/* Restlaufzeit des Akkus, geschaetzt aus der Spannung. Nur Logik, am PC testbar.
 * Grundlage ist eine Messung an der Kamera (0.9.8, 31.12.2026): voll bis 3,4 V in 121 Minuten, je ein Drittel Display
 * hell, Display dunkel und Livebild. Bei 500 mAh sind das im Mittel 250 mA. Den Strom selbst kann der Chip nicht messen.
 * Die Spannung allein springt beim Lastwechsel. Darum zaehlt die Zeit herunter und wird nur langsam zur Kurve gezogen. */
#ifndef PX_BATTERY_TIME_H
#define PX_BATTERY_TIME_H
#include <stdint.h>

struct px_rest {
    int32_t left;  /* Restzeit in 1/64 s */
    int32_t age;   /* Sekunden seit dem ersten Wert; 0 = noch keiner */
    int shown;     /* angezeigte Minuten, auf 5 gerundet; 1 = gleich leer, 0 = unbekannt */
    int level;     /* Balken 0..5, je 24 Minuten */
    int low;       /* Sekunden in Folge, in denen die Spannung fast leer sagt */
};

/* Spannung bei hellem Display -> Restminuten */
static int32_t px_rest_curve(int mv) {
    static const uint16_t t[][2] = {{3357, 0}, {3449, 2}, {3475, 4}, {3487, 6}, {3500, 8}, {3520, 10}, {3558, 13}, {3618, 16}, {3680, 20}, {3703, 25}, {3726, 30},
        {3780, 40}, {3802, 50}, {3831, 60}, {3850, 70}, {3872, 80}, {3922, 90}, {3964, 100}, {4007, 110}, {4042, 118}, {4080, 121}};
    const int n = sizeof t / sizeof *t;
    if (mv <= t[0][0]) return 0;
    for (int i = 1; i < n; ++i)
        if (mv < t[i][0]) return 60 * t[i - 1][1] + 60 * (t[i][1] - t[i - 1][1]) * (mv - t[i - 1][0]) / (t[i][0] - t[i - 1][0]);
    return 60 * 121;
}

/* Weniger Last hebt die Spannung: auf "Display hell" umrechnen. Gemessen sind Stufe 0 und 3 und die Kamera. */
static int px_rest_load(int light, int camera) { return (camera ? 8 : 0) - 11 * light; }

/* Jede Sekunde aufrufen. mv = 0: gerade kein Messwert. Am Kabel faengt alles neu an. Ergebnis 1 = Anzeige aendert sich. */
static int px_rest_second(struct px_rest *r, int mv, int load, int cable) {
    int shown = r->shown, level = r->level;
    if (cable) { *r = (struct px_rest){0}; return shown != 0; }
    if (!mv) { if (r->age && r->left >= 64) r->left -= 64; return 0; }
    int32_t want = px_rest_curve(mv + load) * 64;
    if (!r->age) r->left = want;
    else {
        int32_t slow = r->age < 280 ? 20 + r->age : 300; /* am Anfang schneller, dann traege */
        r->left += (want - r->left) / slow - 64;
        if (r->left < 0) r->left = 0;
    }
    /* Bricht die Spannung ein, gilt sie nach 10 s sofort: lieber zu frueh sperren als mitten im Schreiben ausgehen. */
    r->low = want < 5 * 60 * 64 ? r->low + 1 : 0;
    if (r->low >= 10 && r->left > want) r->left = want;
    if (r->age < 1000) ++r->age;
    int min = r->left / (64 * 60);
    /* Nur bei deutlicher Aenderung umspringen, sonst flackert die Anzeige zwischen zwei Werten. */
    if (r->age == 1 || r->age == 20 || min <= r->shown - 4 || min >= r->shown + 4) r->shown = min < 5 ? 1 : (min + 2) / 5 * 5;
    int up = min < 5 ? 0 : 1 + min / 24; if (up > 5) up = 5;
    int down = min < 8 ? 0 : 1 + (min - 3) / 24; if (down > 5) down = 5;
    if (r->age == 1 || up < r->level) r->level = up;
    else if (down > r->level) r->level = down;
    return shown != r->shown || level != r->level;
}
#endif
