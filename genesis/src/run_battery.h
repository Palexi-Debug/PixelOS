/* Akku: ein Teil der Hauptschleife (main.c ruft die Funktionen der Reihe nach auf). */
#ifndef PX_RUN_BATTERY_H
#define PX_RUN_BATTERY_H

/* Tasten und Akku abfragen, Balken nachfuehren. */
static void px_run_battery(void) {
    apx_buttons_poll();
    apx_battery_poll();

    struct apx_battery_info battery;
    apx_battery_get_info(&battery);
    int ready = battery.initialized && battery.valid && battery.level <= 5;
    static uint32_t battery_seen;
    if (ready) battery_seen = apx_ticks();
    /* Eine einzelne Stoerung oder eine lange Pause (Foto, Karte) ist noch kein "?": 30 s gilt der letzte gute Wert. */
    else if (info.battery_valid && (uint32_t)(apx_ticks() - battery_seen) > 30 * TICKS_PER_SECOND) { info.battery_valid = 0; dirty = 1; }
    /* Balken nach Restzeit (je 24 Minuten); nur bis der erste Wert da ist, gilt die Stufe des Treibers. */
    int level = rest.age ? rest.level : battery.level;
    if (ready && (!info.battery_valid || level != info.battery_level)) dirty = 1;
    if ((int)battery.external_power != info.external_power) dirty = 1;
    if (ready) { info.battery_valid = 1; info.battery_level = level; info.battery_mv = battery.millivolts; }
    info.external_power = battery.external_power;
}

/* Akku-Messung starten, Last wechseln, beenden. */
static void px_run_measure(void) {
    /* Akku-Messung: haelt wach, wechselt die Last und endet, wenn das Kabel dazukommt oder abgeht. */
    if (app.meas.request) {
        char line[PX_ME_LINE];
        char *p = px_put(line, "\r\n# PixelOS " PX_VERSION ", Uhr ");
        p = px_num(p, info.rtc_s, 1);
        p = px_put(p, info.external_power ? ", laden" : ", Akku");
        p = px_put(p, "\r\n# s;phase;mV;88e0;Kanal 0-11 (Summe aus 16);PM 40-5a\r\n");
        px_me_begin(&app.meas, info.external_power);
        if (!px_me_write(line, (unsigned)(p - line))) px_me_end(&app.meas, "KEINE KARTE");
        px_dbg_text(app.meas.on ? "PX messung start\n" : "PX messung ohne karte\n");
        dirty = 1;
    }
    if (app.meas.on) {
        power.activity = apx_ticks();
        enum px_page want = px_me_camera(&app.meas) ? PX_CAMERA : PX_BATTERY;
        if (info.external_power != app.meas.charge) { px_me_end(&app.meas, app.meas.charge ? "KABEL AB: FERTIG" : "KABEL DRAN: BEENDET"); want = PX_BATTERY; }
        if (app.page != want) { app.page = want; app.video = app.help = app.shutter = 0; dirty = 1; }
    }
}
#endif
