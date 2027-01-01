/* Karte und Flash fuer das Backup auf Wunsch der App (backup.h). Die Datei heisst NEU.TMP, bis der Vergleich stimmt: Ein halbes
 * Backup sieht so nie wie ein fertiges aus. Vorhandene Backups werden nie ueberschrieben. */
#ifndef PX_BACKUP_DEV_H
#define PX_BACKUP_DEV_H
#include <appotech/sd.h>
#include <appotech/spi.h>
#include <appotech/storage.h>
#include <ff.h>
#include "dbg.h"
#include "order_dev.h"
#include "camview.h"
/* Arbeitsspeicher ist knapp: Im USB-Modus ist die Kamera aus, ihr Bildspeicher also frei. */
#define px_bk_a (px_cam_view)
#define px_bk_b (px_cam_view + PX_BK_STEP)
#include "backup.h"
_Static_assert(sizeof px_cam_view >= 2 * PX_BK_STEP, "Puffer zu klein");

static const char px_bk_tmp[] = "0:/BACKUP/NEU.TMP";
static char px_bk_name[] = "0:/BACKUP/PIXI0000.BIN";
static int px_bk_put(const void *b, uint32_t n) { UINT done = 0; return f_write(&px_order_file, b, n, &done) != FR_OK || done != n; }
static int px_bk_get(void *b, uint32_t n) { UINT done = 0; return f_read(&px_order_file, b, n, &done) != FR_OK || done != n; }
static int px_bk_rewind(void) { return f_close(&px_order_file) != FR_OK || f_open(&px_order_file, px_bk_tmp, FA_READ) != FR_OK || f_size(&px_order_file) != PX_BK_BYTES; }
static int px_bk_flash(uint32_t at, void *b, size_t n) { return apx_spi_read(at, b, n); }
static const struct px_bk_io px_bk_dev = {px_bk_flash, px_bk_put, px_bk_rewind, px_bk_get};

/* Den ersten freien Namen nehmen; f_rename ersetzt nie eine vorhandene Datei. */
static int px_bk_named(void) {
    FRESULT r = FR_EXIST;
    for (int n = 1; n <= 9999 && r == FR_EXIST; ++n) {
        for (int i = 0, v = n; i < 4; ++i, v /= 10) px_bk_name[17 - i] = (char)('0' + v % 10);
        r = f_rename(px_bk_tmp, px_bk_name);
        apx_maintenance();
    }
    return r == FR_OK;
}

static void px_bk_end(struct px_bk *b) { b->phase = 0; apx_spi_shutdown(); (void)apx_storage_unmount(); apx_sd_shutdown(); }

static int px_bk_begin(struct px_bk *b) {
    *b = (struct px_bk){0};
    (void)apx_storage_unmount();
    apx_sd_shutdown();
    if (apx_storage_mount() == FR_OK) {
        FRESULT r = f_mkdir("0:/BACKUP");
        if ((r == FR_OK || r == FR_EXIST) && f_open(&px_order_file, px_bk_tmp, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK) {
            if (!apx_spi_init()) { b->phase = 1; px_dbg_text("PX backup start\n"); return 1; }
            (void)f_close(&px_order_file);
            (void)f_unlink(px_bk_tmp);
        }
    }
    px_bk_end(b);
    px_dbg_text("PX backup FEHLER\n");
    return 0;
}

/* Weiterarbeiten, hoechstens etwa 20 ms am Stueck. Danach steht der Name des Backups in px_bk_name. */
static int px_bk_run(struct px_bk *b) {
    uint32_t t = apx_ticks();
    int r;
    do { r = px_bk_step(b, &px_bk_dev); apx_maintenance(); } while (r == PX_BK_RUN && (uint32_t)(apx_ticks() - t) < 655u);
    if (r == PX_BK_RUN) return r;
    int good = f_close(&px_order_file) == FR_OK && r == PX_BK_DONE && px_bk_named();
    if (!good) (void)f_unlink(px_bk_tmp);
    px_bk_end(b);
    px_dbg_text(good ? "PX backup FERTIG " : "PX backup FEHLER"); if (good) px_dbg_text(px_bk_name + 10); px_dbg_text("\n");
    return good ? PX_BK_DONE : PX_BK_BAD;
}
#endif
