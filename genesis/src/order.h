/* Auftraege der Desktop-App. Sie gehen ueber die Karte, denn einen eigenen Treiber braucht so niemand:
 *
 *   Kamera, beim Start des USB-Modus:  PIXELOS/KAMERA.TXT   "PIXELOS 1.0.2 AUFTRAG 1"
 *   App, dann Karte auswerfen:         PIXELOS/AUFTRAG.TXT  "PIXELOS-AUFTRAG 1 ABCD1234 HALLO"
 *   Kamera, danach wieder am PC:       PIXELOS/ANTWORT.TXT  "ABCD1234 OK 1.0.2"
 *
 * Woerter: HALLO (nur antworten), RETTUNG (Rettungsmenue oeffnen), SICHERN (Backup auf die Karte, Antwort "ABCD1234 OK PIXI0005.BIN"),
 * UPDATE und RECOVERY (APPS/PIXELOS.APX bzw. APPS/RECOVERY.APX einspielen: Das macht die Recovery, PixelOS gibt ihr den Auftrag ueber session.h
 * mit und antwortet vorher LAEUFT. Steht das danach noch da, kennt die Recovery im Flash den Auftrag nicht, vor "Update 10").
 *
 * ABCD1234 ist eine Zufallsnummer: Daran erkennt die App ihre Antwort. Jeder Auftrag gilt nur einmal und nur, solange das Kabel
 * steckt; einen liegen gebliebenen loescht die Kamera, bevor der PC die Karte bekommt.
 * Nur Logik, am PC testbar; die Karte steht in order_dev.h. Das Gegenstueck der App: desktop/src/auftrag.rs */
#ifndef PX_ORDER_H
#define PX_ORDER_H
#include <stdint.h>
#include <string.h>

#define PX_OR_NUMBER 8
enum px_order_kind { PX_OR_NONE, PX_OR_HELLO, PX_OR_RESCUE, PX_OR_UNKNOWN, PX_OR_BACKUP, PX_OR_OS, PX_OR_RECOVERY };
struct px_order { enum px_order_kind kind; char number[PX_OR_NUMBER + 1]; };

/* Ergebnis 0 = kein gueltiger Auftrag. Einen gueltigen, den diese Version nicht kennt, beantwortet sie mit UNBEKANNT. */
static int px_order_read(struct px_order *o, const char *t, uint32_t n) {
    static const char head[] = "PIXELOS-AUFTRAG 1 ";
    static const struct { const char *word; enum px_order_kind kind; } known[] = {{"HALLO", PX_OR_HELLO}, {"RETTUNG", PX_OR_RESCUE}, {"SICHERN", PX_OR_BACKUP},
                                                                             {"UPDATE", PX_OR_OS}, {"RECOVERY", PX_OR_RECOVERY}};
    const uint32_t h = sizeof head - 1, w = h + PX_OR_NUMBER + 1;
    uint32_t end = w;
    *o = (struct px_order){PX_OR_NONE, ""};
    if (n <= w || memcmp(t, head, h) || t[w - 1] != ' ') return 0;
    for (uint32_t i = 0; i < PX_OR_NUMBER; ++i) {
        char c = t[h + i];
        if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z'))) return 0;
    }
    while (end < n && t[end] >= 'A' && t[end] <= 'Z') ++end;
    if (end == w || end == n || (t[end] != '\r' && t[end] != '\n')) return 0; /* ohne Zeilenende fehlt vielleicht etwas */
    memcpy(o->number, t + h, PX_OR_NUMBER);
    o->kind = PX_OR_UNKNOWN;
    for (unsigned i = 0; i < sizeof known / sizeof *known; ++i)
        if (strlen(known[i].word) == end - w && !memcmp(known[i].word, t + w, end - w)) o->kind = known[i].kind;
    return 1;
}
#endif
