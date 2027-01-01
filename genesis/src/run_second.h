/* Sekundentakt: ein Teil der Hauptschleife (main.c ruft die Funktionen der Reihe nach auf). */
#ifndef PX_RUN_SECOND_H
#define PX_RUN_SECOND_H

/* Stapel (16 KB ab 0x02200000) unterhalb des Stapelzeigers markieren: was spaeter ueberschrieben ist, wurde benutzt.
 * Die Grenze muss vom Stapelzeiger r1 kommen: main selbst belegt darueber mehr als 1 KB. */
static __attribute__((noinline)) volatile uint32_t *px_stack_mark(void) {
    uintptr_t sp;
    __asm__ volatile("l.ori %0,r1,0" : "=r"(sp));
    volatile uint32_t *low = (volatile uint32_t *)0x02200000u, *end = (volatile uint32_t *)((sp - 512u) & ~(uintptr_t)3);
    if ((uintptr_t)end > 0x02204000u || end < low) return low; /* Stapel woanders: nichts markieren */
    for (volatile uint32_t *w = low; w < end; ++w) *w = 0x5ac35ac3u;
    return end;
}
static volatile uint32_t *const stack_low = (volatile uint32_t *)0x02200000u;
static volatile uint32_t *stack_free; /* Ende der Markierung */

/* Einmal je Sekunde: Messwerte ausgeben, Restzeit, Uhr. */
static void px_run_second(void) {
    static uint32_t minute;
    if ((uint32_t)(apx_ticks() - second) >= TICKS_PER_SECOND) {
        second += TICKS_PER_SECOND;
        if (++info.uptime_s == 60) px_session_stable();
        if (stat.frames) { /* eine Zeile je Sekunde, Mittelwerte je Bild */
            px_dbg_num("PX ui seite=", (uint32_t)app.page);
            px_dbg_num(" bilder=", stat.frames);
            px_dbg_num(" zeilen=", stat.rows / stat.frames);
            px_dbg_ms(" zeichnen=", stat.draw / stat.frames);
            px_dbg_ms(" vergleichen=", stat.compare / stat.frames);
            px_dbg_ms(" gesamt=", stat.total / stat.frames);
            px_dbg_ms(" laengstes=", stat.worst);
            px_dbg_ms(" pause=", stat.pause);
            px_dbg_text("\n");
            memset(&stat, 0, sizeof stat);
        }
        const volatile uint32_t *w = stack_low;
        while (w < stack_free && *w == 0x5ac35ac3u) ++w;
        info.stack_used_b = stack_free > stack_low ? (uint32_t)(0x02204000u - (uintptr_t)w) : 0;
        if (px_rest_second(&rest, info.battery_valid ? (int)info.battery_mv : 0, px_rest_load(lit < 0 ? 0 : lit, cam.running), info.external_power)) {
            info.battery_rest = rest.shown;
            px_dbg_num("PX akku mv=", info.battery_mv); px_dbg_num(" rest=", (uint32_t)rest.shown); px_dbg_num(" balken=", (uint32_t)rest.level); px_dbg_text("\n");
        }
        if (px_me_second(&app.meas)) {
            static char line[PX_ME_LINE];
            struct px_me_sample v;
            uint32_t t = apx_ticks();
            px_me_take(&v, info.battery_mv);
            int written = px_me_write(line, (unsigned)px_me_row(line, &app.meas, &v));
            px_dbg_num("PX messung s=", app.meas.s); px_dbg_num(" mv=", v.mv); px_dbg_num(" datei=", (uint32_t)written); px_dbg_ms(" dauer=", apx_ticks() - t); px_dbg_text("\n");
            if (px_me_check(&app.meas, info.battery_valid, v.mv, written)) { px_dbg_text("PX messung akku leer\n"); px_power_down(); }
        }
        if (app.page == PX_SYSINFO || app.page == PX_BATTERY) dirty = 1;
        if (app.page == PX_SYSINFO || app.page == PX_CLOCK || !px_rtc_known || info.uptime_s % 60 == 0) px_rtc_sync();
        info.rtc_ok = px_rtc_known;
        info.rtc_s = px_rtc_now();
        if (info.rtc_s / 60u != minute && (app.page == PX_MENU || app.page == PX_CLOCK)) dirty = 1;
        minute = info.rtc_s / 60u;
    }
}
#endif
