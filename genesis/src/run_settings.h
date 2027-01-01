/* Einstellungen: ein Teil der Hauptschleife (main.c ruft die Funktionen der Reihe nach auf). */
#ifndef PX_RUN_SETTINGS_H
#define PX_RUN_SETTINGS_H

/* Schreiben und loeschen nur im Einstellungs-Sektor, und nur wenn das installierte Abbild davor endet. */
static int set_program(uint32_t a, const void *b, size_t n) { return a >= PX_SET_ADDR && a < PX_SET_ADDR + 4096u && n <= APX_SPI_PAGE - a % APX_SPI_PAGE ? apx_spi_program(a, b, n) : -1; }
static int set_erase(uint32_t a) { return a == PX_SET_ADDR ? apx_spi_erase_sector(a) : -1; }
static const struct px_flash set_flash = {px_dev_read, set_program, set_erase};
static int set_open(void) {
    uint32_t end = apx_spi_image_end();
    if (end && end <= PX_SET_ADDR && !apx_spi_init()) return 1;
    apx_spi_shutdown();
    return 0;
}

/* Einstellungen merken, Helligkeit und Displaytakt nachfuehren. */
static void px_run_settings(void) {
    /* Einstellungen merken: erst schreiben, wenn 2 s nichts mehr geaendert wurde und nichts laeuft. */
    {
        struct px_prefs now = {app.timer, app.zoom, app.lapse, app.bright, app.color, {0}, app.claude.shots, PX_VERSION_CODE, app.memo.best, app.snake.best > 254 ? 254 : app.snake.best};
        for (int i = 0; i < PX_NAME_LEN; ++i) now.name[i] = app.name[i];
        if (now.timer != kept.timer || now.zoom != kept.zoom || now.lapse != kept.lapse || now.bright != kept.bright ||
            now.color != kept.color || now.shots != kept.shots || now.seen != kept.seen || now.memo != kept.memo || now.snake != kept.snake || memcmp(now.name, kept.name, PX_NAME_LEN)) {
            kept = now;
            changed_at = apx_ticks() | 1u;
        }
    }
    /* Helligkeit ans Display geben, wenn gerade nichts uebertragen wird. */
    /* 15 s ohne Taste: dunkler, spart Akku. Am Kabel, bei Video, Snake, Wiedergabe und USB haelt power.activity es wach. */
    static const uint8_t idle_light[4] = {2, 2, 3, 3};
    int light = app.meas.on ? px_me_light(&app.meas) : !info.safe && app.page != PX_BOOT && (uint32_t)(apx_ticks() - power.activity) >= PX_DIM_TICKS ? idle_light[app.bright] : app.bright;
    if (light != lit && visible) {
        if (px_light_set(light)) { lit = light; info.light = lit ? 1 : 0; }
        else if (px_lcd_free() && !cam.running && !px_lcd_bright(light)) {
            lit = light;
            info.light = 2;
        }
        if (lit == light) { px_dbg_num("PX licht stufe=", (uint32_t)lit); px_dbg_num(" weg=", (uint32_t)info.light); px_dbg_num(" irq=", px_light_state[3]); px_dbg_text("\n"); }
    }
    /* Display-Seite: erst beim Verlassen, falls das Bild unlesbar ist. Kamera: nicht nach jedem Foto, sondern beim
     * Verlassen, nach 10 s ohne Taste oder wenn gerade ausgeschaltet wird (schont den Flash, kein Ruckler). */
    int leaving = info.bye >= 8;
    if (changed_at && !info.safe && !app.backup && !app.tour.due && app.page != PX_DISPLAY && !app.recording && (app.page != PX_SNAKE || app.snake.state != PX_SN_RUN || leaving) && !photo_wait && !count_start &&
        (app.page != PX_CAMERA || leaving || app.claude.idle >= 200) &&
        (leaving || (uint32_t)(apx_ticks() - changed_at) > 2 * TICKS_PER_SECOND)) {
        changed_at = 0;
        if (set_open()) {
            uint32_t t = apx_ticks();
            int ok = px_set_save(&set_flash, &kept);
            apx_spi_shutdown();
            px_dbg_text(ok ? "PX einstellungen gemerkt" : "PX einstellungen FEHLER"); px_dbg_ms(" dauer=", apx_ticks() - t); px_dbg_text("\n");
        }
    }
}
#endif
