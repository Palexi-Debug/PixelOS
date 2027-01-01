/* Kleiner Merkzettel im SRAM des Chips zwischen PixelOS und Lifeboat. Er uebersteht einen Neustart nach einem Absturz,
 * aber nicht das Ausschalten. PixelOS setzt beim Start "laeuft" und loescht es beim sauberen Ende; findet der Kern die
 * Marke beim Einschalten noch vor, ist PixelOS abgestuerzt oder haengen geblieben. */
#ifndef PX_SESSION_H
#define PX_SESSION_H
#include <stdint.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function" /* beide Seiten brauchen nur ihren Teil */

#ifndef PX_SESSION_BASE
#define PX_SESSION_BASE 0x34e4u /* frei: davor Marke von light.h (0x34e0) und Absturzbericht des SDK (bis 0x34c3) */
#endif
#define PX_SESSION_RUN 0x52554e21u
#define PX_SESSION_SAFE 0x53414645u
#define PX_SESSION_COUNT 0x43520000u
enum { PX_S_RUN, PX_S_COUNT, PX_S_SAFE, PX_S_BUILD, PX_S_WORDS = PX_S_BUILD + 4 };

static volatile uint32_t *px_session(void) {
    uintptr_t a = (uintptr_t)PX_SESSION_BASE;
    __asm__("" : "+r"(a)); /* feste kleine Adresse vor dem Compiler verstecken, sonst haelt er sie fuer einen Nullzeiger */
    return (volatile uint32_t *)a;
}

/* PixelOS: laeuft ab jetzt. */
static void px_session_begin(const char *build) {
    volatile uint32_t *s = px_session();
    for (int w = 0, i = 0; w < 4; ++w) {
        uint32_t v = 0;
        for (int k = 0; k < 4; ++k) { v = v << 8 | (uint8_t)build[i]; if (build[i]) ++i; }
        s[PX_S_BUILD + w] = v;
    }
    s[PX_S_RUN] = PX_SESSION_RUN;
}
/* PixelOS: laeuft schon eine Weile gut, fruehere Abstuerze zaehlen nicht mehr. */
static void px_session_stable(void) { px_session()[PX_S_COUNT] = 0; }
/* PixelOS: sauber beendet. */
static void px_session_end(void) { px_session()[PX_S_RUN] = 0; px_session()[PX_S_COUNT] = 0; }

/* Kern, einmal beim Einschalten: Abstuerze hintereinander (0 = keiner), build = abgestuerzte Version. */
static int px_session_crashes(char build[17]) {
    volatile uint32_t *s = px_session();
    uint32_t n = 0;
    build[0] = 0;
    if (s[PX_S_RUN] == PX_SESSION_RUN) {
        n = (s[PX_S_COUNT] & 0xffff0000u) == PX_SESSION_COUNT ? (s[PX_S_COUNT] & 0xffffu) + 1 : 1;
        if (n > 99) n = 99;
        for (int i = 0; i < 16; ++i) {
            char c = (char)(s[PX_S_BUILD + i / 4] >> (24 - i % 4 * 8));
            build[i] = !c || ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')) ? c : '?';
        }
        build[16] = 0;
    }
    s[PX_S_RUN] = 0;
    s[PX_S_COUNT] = PX_SESSION_COUNT | n;
    return (int)n;
}

/* Sicherer Start: Lifeboat bestellt ihn, PixelOS holt die Bestellung genau einmal ab. */
static void px_session_ask_safe(int on) { px_session()[PX_S_SAFE] = on ? PX_SESSION_SAFE : 0; }
static int px_session_safe(void) {
    int safe = px_session()[PX_S_SAFE] == PX_SESSION_SAFE;
    px_session()[PX_S_SAFE] = 0;
    return safe;
}

/* Update per Knopf: PixelOS gibt der Recovery den Auftrag der App mit, sie danach PixelOS Bescheid, dass die App wartet.
 * Vier Woerter vor der Marke von light.h (0x34d0..0x34df). Gilt genau einmal; Muell nach dem Einschalten faellt an der Summe auf. */
enum px_handover { PX_H_NONE, PX_H_OS, PX_H_RECOVERY, PX_H_BACK };
#define PX_HAND_MARK 0x41554600u
static volatile uint32_t *px_hand(void) { return px_session() - 5; }
static void px_hand_put(enum px_handover what, const char *number) {
    volatile uint32_t *h = px_hand();
    uint32_t n[2] = {0, 0};
    for (int i = 0; what != PX_H_NONE && i < 8; ++i) n[i / 4] = n[i / 4] << 8 | (uint8_t)number[i];
    h[0] = what == PX_H_NONE ? 0 : PX_HAND_MARK | (uint32_t)what;
    h[1] = n[0]; h[2] = n[1]; h[3] = ~(h[0] ^ n[0] ^ (n[1] << 1));
}
static enum px_handover px_hand_take(char number[9]) {
    volatile uint32_t *h = px_hand();
    uint32_t w = h[0], n[2] = {h[1], h[2]}, sum = h[3];
    px_hand_put(PX_H_NONE, "");
    number[0] = 0;
    if (w <= PX_HAND_MARK || w > (PX_HAND_MARK | PX_H_BACK) || sum != ~(w ^ n[0] ^ (n[1] << 1))) return PX_H_NONE;
    for (int i = 0; i < 8; ++i) {
        char c = (char)(n[i / 4] >> (24 - i % 4 * 8));
        if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z'))) return PX_H_NONE;
        number[i] = c;
    }
    number[8] = 0;
    return (enum px_handover)(w & 255);
}
#pragma GCC diagnostic pop
#endif
