/* Kamera: ein Teil der Hauptschleife (main.c ruft die Funktionen der Reihe nach auf). */
#ifndef PX_RUN_CAMERA_H
#define PX_RUN_CAMERA_H

/* Kamera: Livebild, Foto, Video, Selbstausloeser. */
static void px_run_camera(void) {
    static unsigned photo_from;
    /* Kamera: erst starten, nachdem "Startet..." auf dem Display steht; beim Verlassen abschalten. */
    static uint32_t message_since;
    if (app.page == PX_CAMERA) {
        if (!cam.running && px_all_shown()) {
            px_cam_start(&cam);
            if (cam.error) { info.camera_error = cam.error; dirty = 1; px_dbg_num("PX cam start fehler=", (uint32_t)cam.error); px_dbg_text("\n"); }
        }
        /* Aufnahme beenden, wenn Power gehalten wird, der Akku fast leer ist oder die Aufnahme selbst abbricht. */
        if (app.recording) {
            const char *reason = power.off ? "BEENDET" :
                px_battery_empty(&info) ? "AKKU FAST LEER" : px_rec_poll(&rec);
            if (reason || app.shutter) {
                app.shutter = 0;
                info.camera_message = px_rec_stop(&rec, &cam, reason);
                message_since = apx_ticks();
                app.recording = info.recording = 0;
                dirty = 1;
            } else {
                power.activity = apx_ticks(); /* kein Auto-Aus waehrend der Aufnahme */
                cam.last_frame = apx_ticks();
                uint32_t seconds = (apx_ticks() - rec.start) / TICKS_PER_SECOND;
                if (seconds != info.record_s) { info.record_s = seconds; dirty = 1; }
                if (info.lapse_frames != (int)rec.avi.frames) { info.lapse_frames = (int)rec.avi.frames; dirty = 1; }
            }
        }
        if (info.video != app.video) { info.video = app.video; dirty = 1; }
        if (info.help != (app.help > 0)) { info.help = app.help > 0; dirty = 1; }
        /* Das fertige Foto steht gut eine Sekunde, eine Taste geht sofort weiter. */
        if (cam.review && (cam.hurry || (uint32_t)(apx_ticks() - cam.review) > TICKS_PER_SECOND * 6 / 5) && px_cam_review_end(&cam)) {
            if (info.camera_message && strstr(info.camera_message, "GESPEICHERT")) { info.camera_message = 0; px_claude_photo(&app, app.timer == 3); }
            message_since = apx_ticks();
            dirty = 1;
        }
        cam.hurry = 0;
        if (!app.recording && px_cam_poll(&cam)) { info.camera_error = cam.error; dirty = 1; px_dbg_num("PX cam fehler=", (uint32_t)cam.error); px_dbg_text("\n"); }
        if (cam.running && !cam.error) {
            int fps = px_cam_fps(&cam);
            if (fps >= 0) { px_dbg_num("PX cam bilder_pro_s=", (uint32_t)fps); px_dbg_text("\n"); }
            if (fps >= 0 && fps != info.camera_fps) { info.camera_fps = fps; dirty = 1; }
            if (info.camera_message && !cam.review && (uint32_t)(apx_ticks() - message_since) > 2 * TICKS_PER_SECOND) { info.camera_message = 0; dirty = 1; }
            if (info.timer != (app.video == 2 ? 0 : app.timer) || info.lapse != app.lapse || info.zoom != (app.video ? 0 : app.zoom)) {
                info.timer = app.video == 2 ? 0 : app.timer;
                info.lapse = app.lapse;
                info.zoom = app.video ? 0 : app.zoom;
                dirty = 1;
            }
            px_cam_zoom = app.recording || app.video ? 0 : app.zoom;
            /* Selbstausloeser: erster Druck startet, zweiter bricht ab. */
            if (app.shutter && app.timer && app.timer != 3 && app.video != 2 && !app.recording) {
                app.shutter = 0;
                /* nie in der Zukunft (sonst laeuft die Zeit sofort ab), und nie 0 = aus */
                count_start = count_start ? 0 : (apx_ticks() - 1u) | 1u;
                info.countdown = 0;
                dirty = 1;
            }
            if (count_start) {
                uint32_t passed = apx_ticks() - count_start, total = app.timer == 1 ? 3 : 10;
                power.activity = apx_ticks();
                if (passed >= total * TICKS_PER_SECOND) {
                    count_start = 0;
                    info.countdown = 0;
                    app.shutter = 1;
                    dirty = 1;
                } else if (info.countdown != (int)(total - passed / TICKS_PER_SECOND)) {
                    info.countdown = (int)(total - passed / TICKS_PER_SECOND);
                    dirty = 1;
                }
            }
            if (app.shutter && px_battery_empty(&info)) { /* nichts mehr auf die Karte schreiben */
                app.shutter = 0;
                info.camera_message = "AKKU LEER: BITTE LADEN";
                message_since = apx_ticks();
                dirty = 1;
            }
            if (app.shutter && app.video) {
                app.shutter = 0;
                static const uint32_t lapse_s[3] = {2, 5, 30};
                rec.every = app.video == 2 ? lapse_s[app.lapse] * TICKS_PER_SECOND : 0;
                info.lapse_frames = 0;
                info.camera_message = px_rec_start(&rec);
                message_since = apx_ticks();
                if (!info.camera_message) { app.recording = info.recording = 1; info.record_s = 0; }
                dirty = 1;
            }
            if (app.shutter) { /* erst den Hinweis zeigen, dann aufnehmen */
                app.shutter = 0;
                photo_wait = 1;
                photo_from = px_cam_frames;
                info.camera_message = "BITTE STILLHALTEN...";
                message_since = apx_ticks();
                dirty = 1;
            }
            if (photo_wait && (px_cam_frames - photo_from >= 3 || (uint32_t)(apx_ticks() - message_since) > TICKS_PER_SECOND / 2)) {
                photo_wait = 0;
                uint32_t shot = apx_ticks();
                info.camera_message = px_cam_photo(&cam, px_gal_file, app.timer == 3 ? 3 : 1, frame);
                if (!cam.review && strstr(info.camera_message, "GESPEICHERT")) px_claude_photo(&app, app.timer == 3);
                px_dbg_text("PX foto "); px_dbg_text(info.camera_message); px_dbg_ms(" dauer=", apx_ticks() - shot); px_dbg_text("\n");
                message_since = apx_ticks();
                dirty = 1;
            }
            /* Livebild nicht ueberzeichnen; px_ov_set merkt sich die Oberflaeche darueber. */
            if (dirty || !px_cam_overlay_on) { px_camera_overlay(frame, &info); px_claude_draw(&app, &info, frame); px_ov_set(frame); px_cam_overlay_on = 1; }
            dirty = drawn = 0; /* frame enthaelt jetzt die Oberflaeche, keine ganze Seite */
            valid = 0;
        }
    } else if (app.recording) { /* Seite verlassen: erst die Datei sauber schliessen */
        (void)px_rec_stop(&rec, &cam, 0);
        app.recording = info.recording = 0;
        app.shutter = 0;
    } else if (cam.running && px_cam_stop(&cam)) {
        info.camera_error = 0;
        info.camera_message = 0;
        app.shutter = 0;
        valid = 0;
        dirty = 1;
    }
}
#endif
