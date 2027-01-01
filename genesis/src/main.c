#include <string.h>
/* PixelOS Genesis: Hardwareschicht. Laeuft nur aus dem RAM, kein Flash- oder SD-Zugriff. */
#include <appotech/battery.h>
#include <appotech/buttons.h>
#include <appotech/clock.h>
#include <appotech/debug.h>
#include <appotech/display.h>
#include <appotech/power.h>
#include <appotech/soc.h>
#include <appotech/usb.h>
#include <appotech/usb_msc.h>
#include "app.h"
#include "camview.h"
#include "doom.h"
#include "dbg.h"
#include "gallery.h"
#include "memo_load.h"
#include "video.h"
#include "lcd.h"
#include "light.h"
#include "measure_dev.h"
#include "battery_time.h"
#include "backup_dev.h"
#include "order_dev.h"
#include "power_key.h"
#include "rescue.h"
#include "rtc.h"
#include "screen.h"
#include "sdcard.h"
#include "session.h"
#include "settings.h"

/* Diese leere SDK-Funktion laeuft als eine der ersten vor jedem Ausschalten, Neustart und Programmwechsel. */
void apx_mic_shutdown(void) { px_light_stop(); px_session_end(); }

/* Daran erkennt das Rettungsmenue die Datei und liest die Version ab (lifeboat/menu.h, LB_OS_MARK). */
static const char version_mark[] = "@PixelOS-Version:" PX_VERSION;

#include "state.h"
#include "run_display.h"
#include "run_battery.h"
#include "run_motion.h"
#include "run_settings.h"
#include "run_keys.h"
#include "run_usb.h"
#include "run_second.h"
#include "run_launch.h"
#include "run_camera.h"
#include "run_gallery.h"

/* Einmal beim Einschalten. */
static void px_start(void) {
    info.thumbs = px_gal_thumb[0];
    info.full = px_gal_full;

    px_app_init(&app);
    info.safe = px_session_safe(); /* Sicherer Start: Werkseinstellungen, nichts merken, kein Timer-Licht, keine Figur */
    px_session_begin(APX_BUILD_ID);
    char served[9];
    back = px_hand_take(served) == PX_H_BACK; /* Update per Knopf ist durch: die App wartet auf die Karte */
    px_dbg_text(version_mark); px_dbg_text("\n");
    if (!info.safe && set_open()) { app.tour.due = !px_set_load(&set_flash, &kept); apx_spi_shutdown(); } /* nichts gemerkt = frisch geflasht: Anleitung */
    int light_crashed = px_light_boot();
    app.timer = kept.timer; app.zoom = kept.zoom; app.lapse = kept.lapse; app.bright = kept.bright; app.color = kept.color;
    for (int i = 0; i < PX_NAME_LEN; ++i) app.name[i] = kept.name[i];
    px_accent = px_accents[app.color];
    app.claude.shots = kept.shots;
    app.memo.best = kept.memo; app.snake.best = kept.snake;
    app.claude.party = kept.seen != PX_VERSION_CODE; /* neue Version: Konfetti */
    if (info.safe) { px_light_broken = 1; app.claude.party = 0; }
    if (light_crashed) app.bright = 0; /* wird unten auch so gemerkt */
    stack_free = px_stack_mark();
    extern char __runtime_used_end[], __px_extra_end[];
    info.ram_used_kb = (uint32_t)(((uintptr_t)__runtime_used_end - 0x02180000u) + ((uintptr_t)__px_extra_end - 0x02220000u)) / 1024u;
    apx_usb_init();
    apx_display_init();
    apx_buttons_init();
    /* Liest nur den ADC; die dauerhaften Power-Register bleiben unangetastet. */
    info.battery_ready = apx_battery_init() == 0;
    px_rtc_sync();
    info.rtc_ok = px_rtc_known; info.rtc_s = px_rtc_now();
    app.page = PX_BOOT;
    second = step = power.activity = apx_ticks();
}

int main(void) {
    px_start();
    for (;;) {
        uint32_t round_start = apx_ticks();
        px_run_display();
        px_run_battery();
        px_run_motion();
        px_run_settings();
        px_run_usb_serve();
        px_run_keys();
        px_run_measure();
        px_run_reboot();
        px_run_second();
        px_run_usb();
        px_run_launch();
        px_run_camera();
        px_run_gallery();
        px_run_draw();
        /* Laengste Runde: haengt hier etwas laenger, ruckelt es sichtbar. */
        uint32_t round = apx_ticks() - round_start;
        if (round > stat.pause) stat.pause = round;
    }
}
