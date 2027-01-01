/* Tasten: ein Teil der Hauptschleife (main.c ruft die Funktionen der Reihe nach auf). */
#ifndef PX_RUN_KEYS_H
#define PX_RUN_KEYS_H

static enum px_key key_of(uint32_t pressed) {
    if (pressed & APX_BUTTON_UP) return PX_UP;
    if (pressed & APX_BUTTON_DOWN) return PX_DOWN;
    if (pressed & APX_BUTTON_LEFT) return PX_LEFT;
    if (pressed & APX_BUTTON_RIGHT) return PX_RIGHT;
    if (pressed & APX_BUTTON_SHUTTER) return PX_OK;
    return (enum px_key)0;
}

/* Power-Taste, Tasten und Uhr stellen. */
static void px_run_keys(void) {
    if (px_power_key_poll(&power, info.external_power)) { px_claude_key(&app, PX_HOME); px_app_key(&app, PX_HOME); dirty = 1; }
    px_light_block(power.off);
    /* Waehrend Power gehalten wird, verabschiedet er sich (nach 2 s geht das Licht aus). */
    info.bye = power.held && !power.off && app.page != PX_BOOT && !app.recording ?
               1 + (int)((apx_ticks() - power.since) / (TICKS_PER_SECOND / 20)) : 0;

    struct apx_button_event event;
    while (apx_buttons_next(&event)) {
        enum px_key key = key_of(event.pressed);
        if (key) { info.delete_failed = info.usb_error = 0; app.claude.rng ^= apx_ticks(); px_claude_key(&app, key); px_app_key(&app, key); cam.hurry = 1; dirty = 1; }
    }

    px_clock_follow(&app, &info);
    if (app.clock_set) { /* Uhr stellen; geht es schief, steht das auf der Seite */
        app.clock_set = 0;
        uint32_t s = px_date_join(&app.date);
        s -= s % 60u;
        int ok = px_rtc_set(s);
        px_dbg_num("PX uhr gestellt=", (uint32_t)ok); px_dbg_num(" wert=", s); px_dbg_text("\n");
        info.rtc_ok = px_rtc_known; info.rtc_s = px_rtc_now();
        if (!ok) { app.page = PX_CLOCK; app.clock_error = 1; }
        dirty = 1;
    }
}

/* Neustart auf Wunsch. */
static void px_run_reboot(void) {
    if (app.reboot) { app.reboot = 0; (void)apx_reboot(); } /* kehrt nur bei Fehler zurueck */
}
#endif
