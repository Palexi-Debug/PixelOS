/* Lifeboat: Recovery-Menue und Start von PixelOS aus dem Flash. Der Kern (am Anfang des Flash) wird nie beschrieben;
 * die Updates schreiben nur ihren Platz (slot.h: PixelOS oder Recovery), das Zurueckspielen nur interne Fotos und
 * Einstellungen (restore.h). Auf die Karte schreiben nur das Backup (immer eine neue Datei) und der Absturzbericht.
 * Die Recovery (nicht der Kern) gibt die Karte am PC von selbst frei, solange das Menue offen ist. */
#include <appotech/app_launch.h>
#include <appotech/battery.h>
#include <appotech/buttons.h>
#include <appotech/debug.h>
#include <appotech/display.h>
#include <appotech/exception.h>
#include <appotech/power.h>
#include <appotech/sd.h>
#include <appotech/spi.h>
#include <stdio.h>
#include <string.h>
#include <appotech/soc.h>
#include <appotech/storage.h>
#include <appotech/usb.h>
#define LB_BUF __attribute__((section(".extra_bss")))
#include "apxfile.h"
#include "slot.h"
#include "backup.h"
#include "restore.h"
#include "from_flash.h"
#include "menu.h"
#include "../src/power_key.h"
#include "../src/screen.h"
#include "../src/session.h"
#ifdef LB_SLOT
#include <appotech/usb_msc.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function" /* hier wird die Uhr nur gelesen */
#include "../src/rtc.h"
#pragma GCC diagnostic pop
#endif

#define PIXELOS "0:/APPS/PIXELOS.APX" /* nur Quelle fuers Update, gestartet wird aus dem Flash */
#define RECOVERY "0:/APPS/RECOVERY.APX"
#define TICKS_PER_SECOND 32768u
static uint16_t frame[PX_W * PX_H] __attribute__((section(".extra_bss"), aligned(32)));
static struct lb_state state;
static struct lb_info info;

static void service(void) { apx_debug_poll(); apx_display_poll(); apx_buttons_poll(); apx_battery_poll(); apx_maintenance(); }

static struct px_out out;
static void wait_display(void) {
    while (apx_display_status() == APX_DISPLAY_INITIALIZING || apx_display_status() == APX_DISPLAY_BUSY ||
           (px_out_busy(&out) && apx_display_status() == APX_DISPLAY_READY)) { px_out_pump(&out); px_screen_pump(); service(); }
}

/* Nur geaenderte Zeilen und auf dem schnellen Weg (DMA) wie in PixelOS; vorher bis zu 0,3 s je Bild. */
static void show(void) {
    static uint16_t shown[PX_W * PX_H] __attribute__((section(".extra_bss"), aligned(32)));
    static int visible;
    wait_display();
    if (apx_display_status() != APX_DISPLAY_READY) return;
    lb_render(&state, &info, frame);
    (void)px_out_start(&out, frame, shown, !visible);
    if (!visible) { wait_display(); apx_display_backlight(1); visible = 1; }
}

static int read_file(void *ctx, uint32_t offset, void *buffer, uint32_t length) {
    UINT got = 0;
    if (f_lseek(ctx, offset) || f_read(ctx, buffer, length, &got) || got != length) return -1;
    apx_maintenance();
    return 0;
}

static void card_off(void) {
    apx_storage_unmount();
    apx_sd_shutdown();
}

/* Zugriff auf den Flash. Beschreibbar ist nur der Bereich, den der laufende Auftrag freigibt, und nie der Kern. */
static uint32_t may_start, may_end;
static int may(uint32_t a, size_t n) { return a >= LB_OS_START && a >= may_start && a < may_end && n <= may_end - a; }
static int flash_read(uint32_t a, void *b, size_t n) { return apx_spi_read(a, b, n); }
static int flash_program(uint32_t a, const void *b, size_t n) { return may(a, n) ? apx_spi_program(a, b, n) : -1; }
static int flash_erase(uint32_t a) { return may(a, LB_SLOT_SECTOR) ? apx_spi_erase_sector(a) : -1; }
static const struct lb_flash flash = {flash_read, flash_program, flash_erase};

/* Ergebnis 1 = Flash bereit und das installierte Abbild endet vor allem, was hier beschrieben wird. Danach flash_close(). */
static int flash_open(uint32_t start, uint32_t end) {
    uint32_t image = apx_spi_image_end();
    if (image && image <= LB_OS_START && !apx_spi_init()) { may_start = start; may_end = end; return 1; }
    apx_spi_shutdown();
    return 0;
}
static void flash_close(void) { may_start = may_end = 0; apx_spi_shutdown(); }

/* Kurz nachsehen, ob PixelOS im Flash liegt (nur der Kopf; der Starter prueft beim Laden alles). */
static void look_for_os(void) {
    state.os = 0;
    state.os_version[0] = 0;
    if (!flash_open(0, 0)) return;
    state.os = lb_slot_peek(&flash, &lb_os, state.os_version, 0) != 0;
    flash_close();
}

static void progress(int percent) {
    service();
    if (state.page == LB_FLASHING && state.percent == percent) return; /* nichts Neues zu zeigen */
    state.page = LB_FLASHING;
    state.percent = percent;
    show();
    wait_display();
    service();
    printf("LB %s %d%%\n", state.title, percent);
}

/* Die zwei Updates: gleiche Schritte, anderer Platz. */
struct update { const char *path, *mark, *missing, *wrong, *done; const struct lb_area *area; enum lb_action write; };
static const struct update os_update = {PIXELOS, LB_OS_MARK, "APPS/PIXELOS.APX auf die Karte", "Kein PixelOS oder vor 0.9.2", "PixelOS ist installiert", &lb_os, LB_OS_UPDATE};
static const struct update rec_update = {RECOVERY, LB_MARK, "APPS/RECOVERY.APX auf die Karte", "Das ist keine Recovery", "Aktiv beim nächsten Start", &lb_rec, LB_UPDATE};

/* Kabel dran, oder der Akku zeigt mehr als zwei von fuenf Balken. */
#define LB_BARS 3
static int powered(void) {
    struct apx_battery_info b;
    apx_battery_get_info(&b);
    return b.external_power || (b.initialized && b.valid && b.level >= LB_BARS && b.level <= 5);
}
/* Backup zurueck schreibt viel mehr und dauert laenger: nur am Kabel. */
static int plugged(void) {
    struct apx_battery_info b;
    apx_battery_get_info(&b);
    return b.external_power;
}

/* Datei von der Karte oeffnen und komplett pruefen. Ergebnis 1: Datei offen, Karte eingehaengt. */
static char new_build[25], new_version[LB_VERSION_MAX];
static int update_open(const struct update *u, FIL *file) {
    const char *title = "Akku zu leer", *detail = "Kabel anstecken, dann erneut";
    card_off();
    if (!powered()) goto fail;
    title = "Keine Karte"; detail = "oder Format nicht lesbar";
    if (apx_storage_mount() != FR_OK) goto fail;
    title = "Datei fehlt"; detail = u->missing;
    if (f_open(file, u->path, FA_READ) != FR_OK) goto fail;
    title = "Abgelehnt"; detail = "Datei ist zu groß";
    enum px_apx result = PX_APX_FORMAT;
    if (f_size(file) <= lb_slot_max(u->area)) {
        result = px_apx_verify(read_file, file, "action-vision", u->mark, new_build, new_version);
        /* Eine Recovery enthaelt den gesuchten Text auch, aber ohne Version dahinter. */
        if (result == PX_APX_OK && u == &os_update && !new_version[0]) result = PX_APX_KIND;
        detail = result == PX_APX_KIND ? u->wrong : result == PX_APX_BOARD ? "Für ein anderes Board gebaut" :
                 result == PX_APX_IO ? "Datei ist nicht lesbar" : "Datei ist beschädigt";
    }
    if (result != PX_APX_OK) { f_close(file); goto fail; }
    return 1;
fail:
    card_off();
    lb_message(&state, title, detail, 0);
    return 0;
}

static void update_ask(const struct update *u) {
    static FIL file LB_BUF;
    lb_message(&state, "Prüfe...", u->path + 3, 1);
    show();
    wait_display();
    if (!update_open(u, &file)) return;
    f_close(&file);
    card_off();
    lb_confirm(&state, u->write, u == &os_update ? new_version : new_build);
}

static void update_write(const struct update *u) {
    static FIL file LB_BUF;
    if (!update_open(u, &file)) return;
    int ok = 0, usable = 0;
    if (flash_open(u->area->start, u->area->end)) {
        uint32_t length = (uint32_t)f_size(&file);
        printf("LB update start %s %lu bytes %s\n", u->path, (unsigned long)length, new_build);
        state.title = "Schreibe";
        state.detail = "KABEL UND KARTE NICHT ZIEHEN";
        progress(0); /* sofort den Fortschritt zeigen, nicht erst nach dem ersten Sektor */
        ok = lb_slot_write(&flash, u->area, read_file, &file, length, new_version, progress) && lb_slot_length(&flash, u->area) == length;
        usable = lb_slot_length(&flash, u->area) != 0; /* bei fruehem Abbruch kann das alte noch gelten */
        flash_close();
    }
    f_close(&file);
    card_off();
    if (u == &os_update) look_for_os();
#ifndef LB_SLOT
    else state.slot = usable;
#endif
    printf("LB update %s\n", ok ? "FERTIG" : "FEHLER");
    lb_message(&state, ok ? "Fertig" : "Fehler", ok ? u->done : usable ? "Es bleibt beim alten Stand" : "Bitte noch einmal versuchen", ok);
    if (u == &os_update) state.item = ok ? LB_ITEM_START : LB_ITEM_OS;
}

static int write_file(void *ctx, const void *buffer, uint32_t length) {
    UINT put = 0;
    return f_write(ctx, buffer, length, &put) || put != length ? -1 : 0;
}

/* Den ganzen Flash (nur lesend) als neue Datei auf die Karte sichern und vergleichen. */
static void backup(void) {
    static FIL file LB_BUF;
    static char name[] = "0:/BACKUP/PIXI0000.BIN";
    const char *title = "Keine Karte", *detail = "oder Format nicht lesbar";
    int good = 0;
    lb_message(&state, "Backup...", "Einen Moment", 1);
    show();
    wait_display();
    card_off();
    if (apx_storage_mount() != FR_OK) goto end;
    title = "Fehler"; detail = "Karte lässt sich nicht beschreiben";
    FRESULT r = f_mkdir("0:/BACKUP");
    if (r != FR_OK && r != FR_EXIST) goto end;
    r = FR_EXIST;
    for (int n = 1; n <= 9999 && r == FR_EXIST; ++n) { /* nie etwas ueberschreiben */
        for (int i = 0, v = n; i < 4; ++i, v /= 10) name[17 - i] = (char)('0' + v % 10);
        r = f_open(&file, name, FA_WRITE | FA_CREATE_NEW);
        service();
    }
    if (r != FR_OK) goto end;
    uint32_t crc = 0;
    int copied = 0, same = 0;
    state.title = "Sichere";
    state.detail = "KARTE NICHT ZIEHEN";
    progress(0);
    if (!apx_spi_init()) copied = lb_backup_copy(&flash, write_file, &file, &crc, progress);
    copied = f_close(&file) == FR_OK && copied;
    if (copied && f_open(&file, name, FA_READ) == FR_OK) {
        same = f_size(&file) == LB_BACKUP_BYTES && lb_backup_check(&flash, read_file, &file, crc, progress);
        f_close(&file);
    }
    flash_close();
    if (same) { title = "Backup fertig"; detail = name + 3; good = 1; }
    else { (void)f_unlink(name); detail = copied ? "Vergleich fehlgeschlagen" : "Karte voll oder Lesefehler"; }
end:
    if (apx_storage_unmount() != FR_OK && good) { title = "Fehler"; detail = "Karte nicht sauber beendet"; good = 0; }
    apx_sd_shutdown();
    printf("LB backup %s\n", good ? "FERTIG" : "FEHLER");
    lb_message(&state, title, detail, good);
}

/* Neuestes Backup auf der Karte suchen und nachfragen; geschrieben wird erst nach JA. */
static char restore_name[] = "0:/BACKUP/PIXI0000.BIN";
static int restore_open(FIL *file) {
    const char *title = "Kein Strom", *detail = "Kabel anstecken, dann erneut";
    card_off();
    if (!plugged()) goto fail;
    title = "Keine Karte"; detail = "oder Format nicht lesbar";
    if (apx_storage_mount() != FR_OK) goto fail;
    title = "Kein Backup"; detail = "Nichts in BACKUP gefunden";
    static DIR dir LB_BUF;
    static FILINFO entry LB_BUF;
    int newest = 0;
    if (f_opendir(&dir, "0:/BACKUP") != FR_OK) goto fail;
    while (f_readdir(&dir, &entry) == FR_OK && entry.fname[0]) {
        int n = lb_backup_number(entry.fname);
        if (n > newest && entry.fsize == LB_BACKUP_BYTES) newest = n;
        service();
    }
    f_closedir(&dir);
    if (!newest) goto fail;
    for (int i = 0; i < 4; ++i, newest /= 10) restore_name[17 - i] = (char)('0' + newest % 10);
    title = "Abgelehnt"; detail = "Das ist kein PixelOS-Backup";
    if (f_open(file, restore_name, FA_READ) != FR_OK) goto fail;
    if (!lb_restore_fits(read_file, file)) { f_close(file); goto fail; }
    return 1;
fail:
    card_off();
    lb_message(&state, title, detail, 0);
    return 0;
}

static void restore_ask(void) {
    static FIL file LB_BUF;
    lb_message(&state, "Suche...", "Neuestes Backup", 1);
    show();
    wait_display();
    if (!restore_open(&file)) return;
    f_close(&file);
    card_off();
    lb_confirm(&state, LB_RESTORE, restore_name + 3);
}

static void restore_write(void) {
    static FIL file LB_BUF;
    int ok = 0;
    if (!restore_open(&file)) return;
    if (flash_open(LB_RESTORE_START, LB_RESTORE_END)) {
        state.title = "Hole zurück";
        state.detail = "KABEL UND KARTE NICHT ZIEHEN";
        progress(0);
        ok = lb_restore_write(&flash, read_file, &file, progress);
        flash_close();
    }
    f_close(&file);
    card_off();
    printf("LB restore %s\n", ok ? "FERTIG" : "FEHLER");
    lb_message(&state, ok ? "Fertig" : "Fehler", ok ? "Fotos und Einstellungen da" : "Bitte noch einmal versuchen", ok);
}

/* Absturz von PixelOS einmal an FEHLER.TXT anhaengen. Karte ist eingehaengt. Fehler hier stoeren den Start nie. */
static char crash_build[17];
static void crash_report(void) {
    static FIL file LB_BUF;
    static char text[256];
    if (!state.crashes) return;
    struct apx_exception e;
    int n = snprintf(text, sizeof text, "PixelOS Build %s abgestuerzt, %d. Mal hintereinander: ", crash_build, state.crashes);
    if (apx_exception_previous(&e))
        n += snprintf(text + n, sizeof text - (size_t)n, "%s vector=%lx s20=%lx s30=%lx s40=%lx sp=%lx lr=%lx\r\n", apx_exception_name(e.vector),
                      (unsigned long)e.vector, (unsigned long)e.spr20, (unsigned long)e.spr30, (unsigned long)e.spr40, (unsigned long)e.sp, (unsigned long)e.lr);
    else n += snprintf(text + n, sizeof text - (size_t)n, "haengen geblieben (Wachhund)\r\n");
    state.crashes = 0;
    if (n <= 0 || n >= (int)sizeof text || f_open(&file, "0:/FEHLER.TXT", FA_WRITE | FA_OPEN_APPEND) != FR_OK) return;
    if (f_size(&file) < 65536u) (void)write_file(&file, text, (uint32_t)n);
    f_close(&file);
}

/* Startet, was in dem Platz liegt. Der Starter prueft beim Laden Kopf, Board und alle Pruefsummen. Kehrt nur bei Fehler zurueck. */
static int launch(const struct lb_area *area) {
    int e = APX_APP_IO;
    if (flash_open(0, 0)) {
        lb_from_length = lb_slot_peek(&flash, area, 0, 0);
        lb_from_data = lb_slot_data(area);
        e = lb_from_length ? lb_flash_launch(area->magic) : APX_APP_FORMAT;
    }
    flash_close();
    return e;
}

/* Der Bericht ueber einen Absturz gehoert auf die Karte; ohne Karte geht es einfach weiter. */
static void report_first(void) {
    if (!state.crashes) return;
    card_off();
    if (apx_storage_mount() == FR_OK) crash_report();
    card_off();
}

static void start(int safe) {
    if (!state.os) { state.item = LB_ITEM_OS; lb_message(&state, "PixelOS fehlt", "Wähl \"PixelOS-Update\"", 0); return; }
    lb_message(&state, "Starte...", safe ? "PixelOS ohne Einstellungen" : "PixelOS", 1);
    show();
    wait_display();
    report_first();
    px_session_ask_safe(safe);
    int e = launch(&lb_os); /* kehrt nur bei Fehler zurueck */
    px_session_ask_safe(0);
    printf("LB start fehler %d\n", e);
    state.item = LB_ITEM_OS;
    lb_message(&state, "Start fehlt", e == APX_APP_IO ? "Flash nicht lesbar" : "Bitte PixelOS neu installieren", 0);
}

static void run_slot(void) {
    report_first();
    lb_message(&state, "Starte...", "Rettungsmenü", 1);
    show();
    wait_display();
    (void)launch(&lb_rec); /* kehrt nur bei Fehler zurueck */
    state.slot = 0;
    lb_message(&state, "Start fehlt", "Kern-Recovery läuft weiter", 0);
}

/* Beim Oeffnen der Diagnose: Karte, PixelOS im Flash (ganz, mit Pruefsummen) und Flash pruefen, alles nur lesend. */
static int read_os(void *ctx, uint32_t offset, void *buffer, uint32_t length) {
    (void)ctx;
    apx_maintenance();
    return offset > lb_slot_max(&lb_os) || length > lb_slot_max(&lb_os) - offset ? -1 : apx_spi_read(lb_slot_data(&lb_os) + offset, buffer, length);
}
static void probe(void) {
    static char build[25], version[LB_VERSION_MAX];
    info.keys_seen = info.probed = info.card_ok = info.app_ok = 0;
    show();
    wait_display();
    card_off();
    snprintf(info.card, sizeof info.card, "fehlt");
    snprintf(info.app, sizeof info.app, "fehlt");
    if (apx_storage_mount() == FR_OK) {
        uint32_t tenth = (uint32_t)apx_sd_get_info()->sectors / 195312u; /* 0,1 GB */
        info.card_ok = 1;
        snprintf(info.card, sizeof info.card, "%u.%u GB", (unsigned)(tenth / 10 % 1000), (unsigned)(tenth % 10));
    }
    card_off();
    info.flash_ok = flash_open(0, 0);
    if (info.flash_ok && lb_slot_peek(&flash, &lb_os, 0, 0)) {
        info.app_ok = lb_slot_length(&flash, &lb_os) && px_apx_verify(read_os, 0, "action-vision", LB_OS_MARK, build, version) == PX_APX_OK;
        snprintf(info.app, sizeof info.app, "%s", !info.app_ok ? "kaputt" : version[0] ? version : "OK");
    }
    flash_close();
    info.probed = 1;
}

static void run(enum lb_action action) {
    if (action == LB_REBOOT) { (void)apx_reboot(); lb_message(&state, "Fehler", "Neustart nicht möglich", 0); }
    else if (action == LB_ASK_UPDATE) update_ask(&rec_update);
    else if (action == LB_UPDATE) update_write(&rec_update);
    else if (action == LB_ASK_OS) update_ask(&os_update);
    else if (action == LB_OS_UPDATE) update_write(&os_update);
    else if (action == LB_RUN_SLOT) run_slot();
    else if (action == LB_START) start(0);
    else if (action == LB_SAFE) start(1);
    else if (action == LB_ASK_RESTORE) restore_ask();
    else if (action == LB_RESTORE) restore_write();
    else if (action == LB_BACKUP) backup();
    else if (action == LB_PROBE) probe();
}

#ifdef LB_SLOT
/* Auftrag der App (src/order.h), von PixelOS mitgegeben: ohne Nachfrage einspielen, denn bestaetigt wurde er in der App. Danach antworten und
 * zurueck zu PixelOS. Fehlt PixelOS danach, bleibt das Menue offen und die App findet die Antwort auf der Karte am PC. */
static int answer(const char *number, int good) {
    static FIL file LB_BUF;
    static char line[96];
    int n = snprintf(line, sizeof line, "%s %s %s\r\n", number, good ? "OK" : "FEHLER", good ? new_version[0] ? new_version : new_build : state.detail), ok = 0;
    card_off();
    if (n > 0 && n < (int)sizeof line && apx_storage_mount() == FR_OK) {
        FRESULT r = f_mkdir("0:/PIXELOS");
        if ((r == FR_OK || r == FR_EXIST) && f_open(&file, "0:/PIXELOS/ANTWORT.TXT", FA_WRITE | FA_CREATE_ALWAYS) == FR_OK) {
            ok = !write_file(&file, line, (uint32_t)n);
            ok = f_close(&file) == FR_OK && ok;
        }
    }
    ok = apx_storage_unmount() == FR_OK && ok;
    apx_sd_shutdown();
    return ok;
}
static void serve(enum px_handover what, const char *number) {
    uint32_t t = apx_ticks();
    printf("LB auftrag %d\n", (int)what);
    lb_message(&state, "Prüfe...", "Auftrag der App", 1);
    show();
    for (int ready = 0; !ready && (uint32_t)(apx_ticks() - t) < TICKS_PER_SECOND;) { /* der Akku ist erst nach ein paar Messungen bekannt */
        struct apx_battery_info b;
        service();
        px_out_pump(&out);
        px_screen_pump();
        apx_battery_get_info(&b);
        ready = b.initialized && b.valid;
    }
    wait_display();
    state.good = 0; /* update_write setzt es nur, wenn alles geklappt hat */
    update_write(what == PX_H_OS ? &os_update : &rec_update);
    int good = state.good, told = answer(number, good);
    printf("LB auftrag %s antwort=%d\n", good ? "FERTIG" : "FEHLER", told);
    show();
    wait_display();
    for (t = apx_ticks(); (uint32_t)(apx_ticks() - t) < TICKS_PER_SECOND;) service(); /* kurz lesbar */
    if (!state.os) return;
    const char *title = state.title, *detail = state.detail;
    px_hand_put(PX_H_BACK, number);
    start(0); /* kehrt nur bei Fehler zurueck */
    px_hand_put(PX_H_NONE, "");
    if (!good) lb_message(&state, title, detail, 0);
}

/* Steckt die Kamera am PC, gehoert ihm die Karte, solange das Menue offen ist. Jede Arbeit holt sie vorher zurueck. */
static int usb_pause; /* ausgeworfen oder keine Karte: erst nach der naechsten Arbeit oder neuem Anstecken wieder */
static uint32_t usb_menu, usb_ejected, usb_written;
static char served[9]; /* Nummer des Auftrags, mit dem die Recovery gestartet wurde */

static void usb_take(void) {
    if (!state.usb) return;
    (void)apx_usb_set_mode(APX_USB_MODE_DEBUG);
    apx_sd_shutdown(); /* der PC kann geschrieben haben: neu erkennen */
    state.usb = 0;
    printf("LB usb karte zurueck\n");
}

/* Das Einhaengen allein schreibt auch schon einen Block. */
static int usb_unsafe(void) { return state.usb && !apx_usb_msc_ejected() && apx_usb_msc_blocks_written() - usb_written > 2; }

/* Mit Vorzeichen: since ist wegen des |1 (0 heisst "laeuft nicht") manchmal einen Takt voraus. */
static int since_over(uint32_t since, int32_t ticks) { return (int32_t)(apx_ticks() - since) > ticks; }

/* Der PC liest oder schreibt gerade viel: dann seltener zeichnen, damit es nicht bremst. Dass er die Karte nur ab und zu anschaut, zaehlt nicht. */
static int usb_busy(void) {
    static uint32_t since, blocks;
    static int busy;
    if (!state.usb) return busy = 0;
    if ((uint32_t)(apx_ticks() - since) >= TICKS_PER_SECOND / 4) {
        uint32_t now = apx_usb_msc_blocks_read() + apx_usb_msc_blocks_written();
        busy = now - blocks > 64;
        since = apx_ticks(); blocks = now;
    }
    return busy;
}

/* Ergebnis 1 = neu zeichnen */
static int usb_step(void) {
    struct apx_battery_info b;
    apx_battery_get_info(&b);
    if (!b.external_power) usb_pause = 0;
    if (state.usb) {
        for (int i = 0; i < 4; ++i) apx_usb_poll();
        if (!apx_usb_msc_ejected()) usb_ejected = 0;
        else if (!usb_ejected) usb_ejected = apx_ticks() | 1u;
        int out = usb_ejected && since_over(usb_ejected, TICKS_PER_SECOND); /* der PC bringt das Auswerfen noch zu Ende */
        if (!out && b.external_power) return 0;
        usb_pause = out;
        usb_take();
        return 1;
    }
    if ((state.page != LB_MENU && !(served[0] && state.page == LB_MESSAGE)) || usb_pause || !b.external_power || !apx_usb_configured()) { usb_menu = 0; return 0; }
    if (!usb_menu) usb_menu = apx_ticks() | 1u;
    if (!since_over(usb_menu, 2 * TICKS_PER_SECOND)) return 0; /* Umschalten dauert 0,4 s und nimmt keine Tasten an: nur, wenn gerade niemand drueckt */
    usb_menu = usb_ejected = 0;
    card_off();
    if (apx_usb_msc_use_sd_writable() || apx_usb_set_mode(APX_USB_MODE_MSC)) { usb_pause = 1; apx_sd_shutdown(); printf("LB usb keine karte\n"); return 0; }
    usb_written = apx_usb_msc_blocks_written();
    state.usb = 1;
    printf("LB usb karte am pc\n");
    return 1;
}
#else
static int usb_busy(void) { return 0; } /* der Kern gibt die Karte nie her */
#endif

int main(void) {
    int dirty = 1;
    uint32_t second, wave;
    struct px_power_key power = {0};

    info.build_id = APX_BUILD_ID;
    lb_init(&state);
#ifndef LB_SLOT /* nur der Kern laeuft direkt nach dem Einschalten */
    lb_crashed(&state, px_session_crashes(crash_build));
#endif
    apx_usb_init();
    apx_display_init();
    apx_buttons_init();
    apx_battery_init();
#ifdef LB_SLOT
    px_rtc_sync(); /* fuer das Datum der Backups */
#else
    if (flash_open(0, 0)) { state.slot = lb_slot_length(&flash, &lb_rec) != 0; flash_close(); }
#endif
    look_for_os();
    if (!state.os && !state.crashes) state.item = LB_ITEM_OS;
    wait_display();
    apx_display_backlight(0); /* erst mit dem ersten Bild wieder an */
    show();
#ifdef LB_SLOT
    enum px_handover what = px_hand_take(served);
    if (what == PX_H_OS || what == PX_H_RECOVERY) { serve(what, served); dirty = 1; }
    else served[0] = 0;
#endif
    second = wave = power.activity = apx_ticks();
    for (;;) {
        service();
        px_screen_pump();
        px_out_pump(&out);
        enum lb_action action = LB_NONE;

        {
            struct apx_battery_info b;
            apx_battery_get_info(&b);
            if (px_power_key_poll(&power, b.external_power)) { action = lb_key_press(&state, LB_HOME); dirty = 1; }
        }

        struct apx_buttons_info buttons;
        apx_buttons_get_info(&buttons);
        int held = (buttons.state & APX_BUTTON_UP ? 1 : 0) | (buttons.state & APX_BUTTON_DOWN ? 2 : 0) | (buttons.state & APX_BUTTON_LEFT ? 4 : 0) |
                   (buttons.state & APX_BUTTON_RIGHT ? 8 : 0) | (buttons.state & APX_BUTTON_SHUTTER ? 16 : 0);
        if (held != info.keys_held && state.page == LB_DIAG) dirty = 1;
        info.keys_held = held;

        struct apx_button_event event;
        while (action == LB_NONE && apx_buttons_next(&event)) {
            int key = event.pressed & APX_BUTTON_UP ? LB_UP : event.pressed & APX_BUTTON_DOWN ? LB_DOWN :
                      event.pressed & APX_BUTTON_LEFT ? LB_LEFT : event.pressed & APX_BUTTON_RIGHT ? LB_RIGHT :
                      event.pressed & APX_BUTTON_SHUTTER ? LB_OK : 0;
            if (!key) continue;
            if (state.page == LB_DIAG) info.keys_seen |= 1 << (key - 1);
            action = lb_key_press(&state, (enum lb_key)key);
#ifdef LB_SLOT
            usb_menu = 0;
#endif
            dirty = 1;
        }

        if ((uint32_t)(apx_ticks() - second) >= TICKS_PER_SECOND) {
            second += TICKS_PER_SECOND;
            enum lb_action timed = lb_second(&state);
            if (timed != LB_NONE) action = timed;
            dirty = 1;
        }

        if ((state.page == LB_MENU || state.page == LB_MESSAGE || state.page == LB_DIAG) && (uint32_t)(apx_ticks() - wave) >= TICKS_PER_SECOND / 20 * (usb_busy() ? 4 : 1)) {
            /* Nach der Uhr, nicht nach Bildern: So bleibt das Tempo gleich, auch wenn eine Runde laenger dauert. */
            uint32_t steps = (apx_ticks() - wave) / (TICKS_PER_SECOND / 20);
            wave += steps * (TICKS_PER_SECOND / 20);
            state.clock += (int)(steps > 8 ? 1 : steps);
            dirty = 1;
        }

#ifdef LB_SLOT
        if (usb_step()) dirty = 1;
        if (action != LB_NONE && !state.pull && usb_unsafe()) { lb_ask_pull(&state, action); action = LB_NONE; dirty = 1; }
        if (action != LB_NONE) { usb_take(); state.pull = usb_pause = 0; if (action == LB_PROBE) state.page = LB_DIAG; }
#endif

        if (action != LB_NONE) {
            run(action);
            struct apx_button_event drop;
            while (apx_buttons_next(&drop)) {} /* Tasten waehrend der Arbeit verwerfen */
            second = apx_ticks();
            dirty = 1;
        }

        if (dirty && !px_out_busy(&out) && apx_display_status() == APX_DISPLAY_READY) {
            struct apx_battery_info battery;
            apx_battery_get_info(&battery);
            info.battery_valid = battery.initialized && battery.valid && battery.level <= 5;
            info.battery_level = battery.level;
            snprintf(info.volt, sizeof info.volt, "%u.%02u V", (unsigned)(battery.millivolts / 1000 % 10), (unsigned)(battery.millivolts / 10 % 100));
            info.external_power = battery.external_power;
            info.usb_connected = apx_usb_configured();
            show();
            dirty = 0;
        }
    }
}
