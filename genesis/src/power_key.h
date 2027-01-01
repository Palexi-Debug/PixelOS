/* Power-Taste und Auto-Aus, gemeinsam fuer PixelOS und Lifeboat.
 * Kurz = Menue. 2 s halten: Licht aus, beim Loslassen ausschalten. 5 Minuten ohne Taste (nur auf Akku): ausschalten. */
#ifndef PX_POWER_KEY_H
#define PX_POWER_KEY_H
#include <appotech/buttons.h>
#include <appotech/display.h>
#include <appotech/power.h>
#include <appotech/soc.h>

#define PX_HOLD_TICKS (2u * 32768u)
#define PX_IDLE_TICKS (5u * 60u * 32768u)

struct px_power_key { int armed, held, off; uint32_t since, activity; };

static void px_power_down(void) {
    (void)apx_power_off(); /* kehrt nur bei Fehler zurueck */
    apx_display_backlight(1);
}

/* In jeder Runde aufrufen. Ergebnis 1 = kurzer Druck. */
static int px_power_key_poll(struct px_power_key *k, int external_power) {
    struct apx_buttons_info b;
    apx_buttons_get_info(&b);
    if (b.state || external_power) k->activity = apx_ticks();
    else if ((uint32_t)(apx_ticks() - k->activity) >= PX_IDLE_TICKS) { k->activity = apx_ticks(); px_power_down(); }
    if (!(b.state & APX_BUTTON_POWER)) {
        int was_short = k->held && !k->off;
        if (k->off) px_power_down();
        k->armed = 1; k->held = k->off = 0;
        return was_short;
    }
    if (k->armed) { /* erst nachdem Power einmal losgelassen war (Einschalten zaehlt nicht) */
        if (!k->held) { k->since = apx_ticks(); k->held = 1; }
        else if (!k->off && (uint32_t)(apx_ticks() - k->since) >= PX_HOLD_TICKS) { k->off = 1; apx_display_backlight(0); }
    }
    return 0;
}
#endif
