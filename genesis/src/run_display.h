/* Bild: ein Teil der Hauptschleife (main.c ruft die Funktionen der Reihe nach auf). */
#ifndef PX_RUN_DISPLAY_H
#define PX_RUN_DISPLAY_H

/* Steckt ein PC dran? Linux und Mac richten jedes Geraet fertig ein (configured). Windows laesst das weg, wenn es keinen Treiber kennt,
 * und den braucht erst der USB-Modus. Angesprochen hat es die Kamera da aber schon, ein Ladegeraet tut das nie.
 * Beides bleibt nach dem Abziehen stehen, deshalb apx_usb_unplugged in run_usb.h. */
_Bool tud_connected(void);
static __attribute__((noinline)) int px_usb_spoken(void) { return tud_connected(); }
static int px_pc_there(void) {
    static uint32_t since;
    if (apx_usb_configured()) return 1;
    if (!px_usb_spoken()) { since = 0; return 0; }
    if (!since) since = apx_ticks() | 1u;
    return (int32_t)(apx_ticks() - since) > (int32_t)TICKS_PER_SECOND; /* das Anmelden erst zu Ende bringen lassen */
}

/* Display und Uebertragung bedienen; Licht an, sobald das erste Bild steht. */
static void px_run_display(void) {
    apx_debug_poll();
    apx_display_poll();
    px_screen_pump();
    px_out_pump(&out);
    if (sent && px_lcd_free()) { /* Umrechnen + Uebertragen fertig */
        uint32_t took = apx_ticks() - begun;
        ++stat.frames;
        stat.total += took;
        if (took > stat.worst) stat.worst = took;
        sent = 0;
    }
    if (!visible && apx_display_status() != APX_DISPLAY_INITIALIZING) {
        visible = valid && apx_display_status() == APX_DISPLAY_READY; /* erstes Bild fertig? */
        apx_display_backlight(visible);
    }
}

/* Seite malen und uebertragen, sobald das Display frei ist. */
static void px_run_draw(void) {
    /* Schon malen, waehrend das vorige Bild noch uebertragen wird (das liest aus shown, nicht aus frame). */
    if (dirty) {
        struct apx_clock_info clock;
        apx_clock_get_info(&clock);
        info.cpu_hz = clock.cpu_hz_estimate;
        info.usb_connected = px_pc_there();
        info.usb_high_speed = apx_usb_high_speed();
        uint32_t t = apx_ticks();
        px_app_render(&app, &info, frame);
        stat.draw += apx_ticks() - t;
        if (!drawn) sending = t; /* sonst wartet schon ein aelterer Wunsch */
        drawn = 1;
        dirty = 0;
    }
    if (drawn && !sent && px_lcd_free()) { /* erst alle Streifen fertig */
        uint32_t t = apx_ticks();
        int rows = px_out_start(&out, frame, shown, !valid);
        stat.compare += apx_ticks() - t;
        valid = 1;
        drawn = 0;
        if (rows) {
            stat.rows += (uint32_t)rows;
            begun = sending;
            sent = 1;
        }
    }
}
#endif
