/* Bewegung: ein Teil der Hauptschleife (main.c ruft die Funktionen der Reihe nach auf). */
#ifndef PX_RUN_MOTION_H
#define PX_RUN_MOTION_H

/* Alles, was sich bewegt: Startbild, Claude, Abspann, Snake, Memory. */
static void px_run_motion(void) {
    static uint32_t snake_step;
    /* Startbildschirm, sobald das Display bereit ist: Terminal 11, Logo und Claude 20 Schritte je s. */
    if (app.page == PX_BOOT && apx_display_status() != APX_DISPLAY_INITIALIZING &&
        (uint32_t)(apx_ticks() - step) >= TICKS_PER_SECOND / (app.boot >= PX_BOOT_LOGO ? 20 : 11)) {
        step = apx_ticks();
        px_app_boot_step(&app);
        dirty = 1;
    }

    /* Ein gemeinsamer Takt fuer alles, was sich bewegt: 20 Schritte je s, ohne Abdriften. Im Abspann so oft,
     * wie die Schrift weiterrueckt, damit beides in einem Bild landet und gleichmaessig laeuft. */
    const uint32_t beat = TICKS_PER_SECOND / (app.page == PX_ABOUT ? PX_ABOUT_RATE : 20);
    if (app.page != PX_SETTINGS) info.anim = 0; /* beim Oeffnen von vorn */
    if ((uint32_t)(apx_ticks() - claude_step) >= beat) {
        claude_step += beat;
        if ((uint32_t)(apx_ticks() - claude_step) >= TICKS_PER_SECOND / 5) claude_step = apx_ticks(); /* nach einer Pause nicht nachholen */
        if (!info.safe && px_claude_step(&app, &info)) dirty = 1;
        if (app.page == PX_TOUR) { px_tour_step(&app); dirty = 1; }
        if (app.page == PX_MEMO && px_memo_step(&app.memo)) dirty = 1;
        if (app.page == PX_ABOUT) { px_about_step(&app); dirty = 1; if (app.roll < px_about_end()) power.activity = apx_ticks(); } /* laeuft noch: nicht dimmen */
        if (app.page == PX_CAMERA && px_cam_frames && app.help > 0) --app.help; /* zaehlt erst, wenn das Bild da ist */
        if (app.page == PX_SETTINGS) { info.anim = info.anim >= PX_MASCOT_END ? PX_MASCOT_LOOP : info.anim + 1; dirty = 1; } /* danach nur noch winken */
    }

    if (app.page == PX_SNAKE && app.snake.state == PX_SN_RUN) {
        uint32_t pace = TICKS_PER_SECOND * (app.snake.score < 30 ? 240 - 4 * app.snake.score : 120) / 1000;
        if ((uint32_t)(apx_ticks() - snake_step) >= pace) {
            snake_step = apx_ticks();
            app.snake.rng ^= snake_step;
            if (!app.snake.rng) app.snake.rng = 1;
            px_snake_step(&app.snake);
            dirty = 1;
        }
        power.activity = apx_ticks();
    }
    if (app.page == PX_MEMO) app.memo.rng ^= apx_ticks() << 7;
    if (app.memo.cheer) { app.memo.cheer = 0; if (!info.safe) px_claude_cheer(&app); }
    if (app.page != PX_CAMERA && count_start) { count_start = 0; info.countdown = 0; }
    if (app.page != PX_CAMERA) photo_wait = 0;
}
#endif
