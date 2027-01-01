/* Galerie: ein Teil der Hauptschleife (main.c ruft die Funktionen der Reihe nach auf). */
#ifndef PX_RUN_GALLERY_H
#define PX_RUN_GALLERY_H

/* Galerie, Wiedergabe und die Bilder fuer Memory. */
static void px_run_gallery(void) {
    /* Galerie und Memory teilen sich die Bilderliste: bei jedem Wechsel (auch zwei Tasten in einer Runde) neu anfangen. */
    static enum px_page gallery_page;
    if (gallery.open && (gallery_page != app.page || (app.page == PX_GALLERY && app.photos != gallery.count))) {
        app.playing = 0;
        px_gal_close(&gallery);
        info.gallery_state = PX_GAL_LOADING;
    }
    gallery_page = app.page;

    /* Galerie: erst die Seite zeigen, dann die Karte lesen und je Runde ein Bild laden. */
    if (app.page == PX_GALLERY) {
        if (gallery.open && !app.del && !app.playing && !gallery.playing) { /* Bilder laden, auch waehrend das Display noch arbeitet */
            int r = dirty || cam.running ? 0 : px_gal_step(&gallery, &app, &info);
            if (r == 1) { px_dbg_ms("PX galerie bild=", apx_ticks() - gallery.since); px_dbg_text("\n"); }
            if (r) dirty = 1;
        } else if (px_all_shown() && !cam.running) {
            if (!gallery.open) {
                info.thumb_ok = info.thumb_bad = 0;
                info.gallery_state = px_gal_open(&gallery);
                app.photos = gallery.count;
                app.clips = gallery.clips;
                px_dbg_num("PX galerie bilder=", (uint32_t)gallery.count); px_dbg_text("\n");
                dirty = 1;
            } else if (app.del) {
                app.del = 0;
                info.delete_failed = !px_gal_delete(&gallery, app.sel);
                if (!info.delete_failed) px_claude_deleted(&app);
                px_dbg_num("PX galerie geloescht=", !info.delete_failed); px_dbg_text("\n");
                app.view = 0;
                if (!info.delete_failed && gallery.count < PX_GAL_MAX) {
                    px_gal_forget(&gallery, app.sel);
                    if (!gallery.count) info.gallery_state = PX_GAL_EMPTY;
                } else { /* Fehler oder volle Liste (es kann Nachruecker geben): Karte neu lesen */
                    px_gal_close(&gallery);
                    info.thumb_ok = info.thumb_bad = 0;
                    info.gallery_state = px_gal_open(&gallery);
                }
                app.photos = gallery.count;
                app.clips = gallery.clips;
                if (app.sel >= app.photos) app.sel = app.photos ? app.photos - 1 : 0;
                dirty = 1;
            } else if (app.playing) {
                if (!gallery.playing && !px_gal_play(&gallery, app.sel)) { app.playing = 0; dirty = 1; }
            } else { px_gal_stop(&gallery); dirty = 1; }
        }
    } else if (app.page == PX_MEMO && app.memo.state == PX_ME_LOAD) { /* Memory holt sich seine Bilder */
        if (app.memo.asked) { app.memo.asked = 0; if (gallery.open) px_gal_close(&gallery); dirty = 1; }
        else if (gallery.open ? !dirty : px_all_shown() && !cam.running) {
            if (px_memo_load(&gallery, &app.memo)) dirty = 1;
            power.activity = apx_ticks();
        }
    } else if (gallery.open) {
        app.playing = 0;
        px_gal_close(&gallery);
        info.gallery_state = PX_GAL_LOADING;
    }

    /* Wiedergabe: Bilder gehen direkt aufs Display, die Leiste darunter bleibt von der letzten Seite. */
    if (app.page == PX_GALLERY && app.playing && gallery.playing && !dirty && !drawn && !px_out_busy(&out)) {
        if (!px_gal_play_step(&gallery)) { app.playing = 0; px_gal_stop(&gallery); dirty = 1; }
        else { power.activity = apx_ticks(); valid = 0; } /* danach alles neu zeichnen */
    }
}
#endif
