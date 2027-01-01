/* Andere Programme: ein Teil der Hauptschleife (main.c ruft die Funktionen der Reihe nach auf). */
#ifndef PX_RUN_LAUNCH_H
#define PX_RUN_LAUNCH_H

/* Fehler-LED, Karte pruefen, DOOM und Rettungsmenue starten. */
static void px_run_launch(void) {
    /* Sichtbarer Fehlerzustand ohne Bild: Status-LED blinkt. */
    if (apx_display_status() == APX_DISPLAY_ERROR) apx_led_set((apx_ticks() >> 13) & 1);

    /* Karte pruefen, erst nachdem "Lese Karte..." auf dem Display steht (die Pruefung blockiert kurz). */
    if (app.sd_request == 1) { info.sd_state = PX_SD_CHECKING; app.sd_request = 2; dirty = 1; }
    else if (app.sd_request == 2 && px_all_shown()) {
        px_sd_check(&info);
        app.sd_request = 0;
        dirty = 1;
    }

    /* DOOM und Rettungsmenue: erst das Ladebild zeigen und Einstellungen sichern, dann ersetzt es PixelOS im Speicher. */
    if (app.page != PX_DOOM && app.page != PX_LIFEBOAT) { app.launch = 0; info.launch_error = 0; }
    else if (app.launch == 1) { info.launch_error = 0; app.launch = 2; dirty = 1; }
    else if (app.launch == 2 && !dirty && !drawn && !sent && !cam.running && visible && (!changed_at || info.safe) &&
             px_lcd_free()) {
        px_hand_put(app.page == PX_DOOM ? PX_H_NONE : order.kind == PX_OR_OS ? PX_H_OS : order.kind == PX_OR_RECOVERY ? PX_H_RECOVERY : PX_H_NONE, order.number);
        info.launch_error = app.page == PX_DOOM ? px_doom_start() : px_rescue_start(); /* kehrt nur bei Fehler zurueck */
        px_hand_put(PX_H_NONE, "");
        app.launch = -1;
        power.activity = apx_ticks();
        dirty = 1;
    }
}
#endif
