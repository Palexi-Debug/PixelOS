/* Karte fuer die Auftraege der App (order.h). Alles nur, waehrend der PC die Karte nicht hat. */
#ifndef PX_ORDER_DEV_H
#define PX_ORDER_DEV_H
#include <appotech/sd.h>
#include <appotech/storage.h>
#include <ff.h>
#include "dbg.h"
#include "order.h"

static FIL px_order_file;
static int px_order_open(void) { (void)apx_storage_unmount(); apx_sd_shutdown(); return apx_storage_mount() == FR_OK; }
static int px_order_close(void) { int ok = apx_storage_unmount() == FR_OK; apx_sd_shutdown(); return ok; }
static uint32_t px_order_get(const char *path, char *text, uint32_t size) {
    UINT n = 0;
    if (f_open(&px_order_file, path, FA_READ) != FR_OK) return 0;
    if (f_read(&px_order_file, text, size, &n) != FR_OK) n = 0;
    (void)f_close(&px_order_file);
    return n;
}
static int px_order_put(const char *path, const char *text) {
    UINT n = (UINT)strlen(text), done = 0;
    if (f_open(&px_order_file, path, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return 0;
    int ok = f_write(&px_order_file, text, n, &done) == FR_OK && done == n;
    return f_close(&px_order_file) == FR_OK && ok;
}

/* Bevor der PC die Karte bekommt: alten Auftrag weg, und die App soll sehen, wer hier ist. Geschrieben wird nur, was neu ist. */
static void px_order_hello(void) {
    static const char card[] = "PIXELOS " PX_VERSION " AUFTRAG 1\r\n";
    char old[sizeof card + 1];
    if (px_order_open()) {
        FRESULT r = f_mkdir("0:/PIXELOS");
        if (r == FR_OK || r == FR_EXIST) {
            (void)f_unlink("0:/PIXELOS/AUFTRAG.TXT");
            if (px_order_get("0:/PIXELOS/KAMERA.TXT", old, sizeof old) != sizeof card - 1 || memcmp(old, card, sizeof card - 1)) (void)px_order_put("0:/PIXELOS/KAMERA.TXT", card);
        }
    }
    (void)px_order_close();
}

/* Der PC hat ausgeworfen: Liegt ein Auftrag da? Er kommt erst von der Karte, damit er nie zweimal laeuft. */
static int px_order_take(struct px_order *o) {
    char text[64];
    int got = px_order_open();
    if (got) {
        uint32_t n = px_order_get("0:/PIXELOS/AUFTRAG.TXT", text, sizeof text);
        got = n && f_unlink("0:/PIXELOS/AUFTRAG.TXT") == FR_OK && px_order_read(o, text, n);
    }
    got = px_order_close() && got;
    if (!got) o->kind = PX_OR_NONE;
    px_dbg_num("PX auftrag art=", (uint32_t)o->kind); px_dbg_text("\n");
    return got;
}

static void px_order_answer(const struct px_order *o, const char *result, const char *detail) {
    char line[48];
    px_put(px_put(px_put(px_put(px_put(px_put(line, o->number), " "), result), " "), detail), "\r\n");
    int ok = px_order_open() && px_order_put("0:/PIXELOS/ANTWORT.TXT", line);
    ok = px_order_close() && ok;
    px_dbg_text("PX auftrag antwort "); px_dbg_text(result); px_dbg_num(" geschrieben=", (uint32_t)ok); px_dbg_text("\n");
}
#endif
