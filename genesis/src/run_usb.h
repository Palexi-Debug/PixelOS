/* PC und USB: ein Teil der Hauptschleife (main.c ruft die Funktionen der Reihe nach auf). */
#ifndef PX_RUN_USB_H
#define PX_RUN_USB_H

/* USB bedienen, solange der PC die Karte hat. */
static void px_run_usb_serve(void) {
    if (app.usb_on) { /* der PC hat die Karte: USB bedienen, sonst nichts auf der Karte tun */
        for (int i = 0; i < 4; ++i) apx_usb_poll();
        power.activity = apx_ticks();
    }

    /* Der PC darf schreiben: langes Halten schaltet erst aus, wenn die Rueckfrage zu sehen ist (kurz davor zaehlt es als kurzer Druck). */
    if (app.usb_on && app.usb_write && !app.confirm) power.since = apx_ticks();
    static uint32_t usb_blocks, usb_since;
    if (app.usb_on && apx_usb_msc_blocks_written() != usb_blocks) { usb_blocks = apx_usb_msc_blocks_written(); usb_since = apx_ticks(); if (!info.usb_busy) { info.usb_busy = 1; dirty |= app.confirm; } }
    else if (info.usb_busy && (!app.usb_on || (uint32_t)(apx_ticks() - usb_since) > 2 * TICKS_PER_SECOND)) { info.usb_busy = 0; dirty |= app.confirm; }
}

/* Nach USB fragen, Auswerfen erkennen, Auftraege der App, Karte hin und zurueck. */
static void px_run_usb(void) {
    if (info.uptime_s > 30) back = 0;
    /* PC angesteckt (nicht nur Ladegeraet): einmal je Anstecken nach dem USB-Modus fragen. */
    static int powered;
    if (powered && !info.external_power) apx_usb_unplugged(); /* sonst gilt das naechste Ladegeraet als PC. Nur beim Abziehen: Beim Anstecken redet der PC oft schon, bevor der Strom gemeldet ist */
    powered = info.external_power;
    if (!info.external_power) {
        asked = 0;
        if (app.usb_on) { app.page = PX_MENU; app.confirm = 0; dirty = 1; } /* Kabel gezogen */
    } else if (!asked && !app.backup && px_pc_there() && app.page != PX_BOOT && app.page != PX_TOUR && !app.recording && !app.confirm) {
        asked = 1;
        app.page = PX_USB;
        app.usb_write = app.usb_request = back;
        back = 0;
        dirty = 1;
    }

    /* Der PC hat die Karte ausgeworfen: USB-Modus beenden und nachsehen, ob die App einen Auftrag hat. Die Sekunde Pause laesst
     * den PC das Auswerfen noch zu Ende bringen. Nach der Antwort bekommt er die Karte wieder. */
    static struct px_bk bk;
    static uint32_t ejected_at;
    if (!app.usb_on || !apx_usb_msc_ejected()) ejected_at = 0;
    else if (!ejected_at) ejected_at = apx_ticks() | 1u;
    else if ((int32_t)(apx_ticks() - ejected_at) > (int32_t)TICKS_PER_SECOND) {
        (void)apx_usb_set_mode(APX_USB_MODE_DEBUG);
        apx_sd_shutdown(); /* der PC kann geschrieben haben: neu erkennen */
        app.usb_on = app.confirm = 0;
        px_dbg_text("PX usb ausgeworfen\n");
        if (!app.usb_write || !px_order_take(&order)) app.page = PX_MENU;
        else {
            int update = order.kind == PX_OR_OS || order.kind == PX_OR_RECOVERY, rescue = order.kind == PX_OR_RESCUE || update;
            if (order.kind == PX_OR_BACKUP && px_bk_begin(&bk)) app.backup = 1; /* die Antwort kommt danach */
            else px_order_answer(&order, order.kind == PX_OR_UNKNOWN ? "UNBEKANNT" : order.kind == PX_OR_BACKUP ? "FEHLER" : update ? "LAEUFT" : "OK", PX_VERSION);
            if (rescue) { app.page = PX_LIFEBOAT; app.launch = 1; } else if (!app.backup) { app.usb_request = 1; order.kind = PX_OR_NONE; }
        }
        dirty = 1;
    }
    if ((order.kind == PX_OR_RESCUE || order.kind == PX_OR_OS || order.kind == PX_OR_RECOVERY) && (app.page != PX_LIFEBOAT || app.launch < 0)) { /* abgebrochen oder ging nicht: der App Bescheid geben */
        px_order_answer(&order, "FEHLER", PX_VERSION);
        order.kind = PX_OR_NONE;
        if (info.external_power) { app.page = PX_USB; app.usb_request = 1; }
        dirty = 1;
    }

    if (app.backup) {
        power.activity = apx_ticks(); /* nicht von selbst dunkel werden oder ausgehen */
        int r = px_bk_run(&bk), percent = px_bk_percent(&bk) + 1;
        if (r != PX_BK_RUN) {
            px_order_answer(&order, r == PX_BK_DONE ? "OK" : "FEHLER", r == PX_BK_DONE ? px_bk_name + 10 : PX_VERSION);
            order.kind = PX_OR_NONE;
            app.backup = 0;
            if (info.external_power) { asked = 1; app.usb_request = 1; } else app.page = PX_MENU;
            dirty = 1;
        } else if (percent != app.backup) { app.backup = percent; dirty = 1; }
    }

    /* USB-Speichermodus: Karte an den PC geben bzw. zurueckholen. */
    if (app.usb_request && app.page == PX_USB) {
        app.usb_request = 0;
        if (app.usb_write) px_order_hello();
        int r = app.usb_write ? apx_usb_msc_use_sd_writable() : apx_usb_msc_use_sd();
        if (!r && !apx_usb_set_mode(APX_USB_MODE_MSC)) app.usb_on = 1;
        else info.usb_error = 1;
        dirty = 1;
    }
    if (app.usb_on && app.page != PX_USB) {
        (void)apx_usb_set_mode(APX_USB_MODE_DEBUG);
        apx_sd_shutdown(); /* der PC kann geschrieben haben: neu erkennen */
        app.usb_on = 0;
        dirty = 1;
    }
}
#endif
