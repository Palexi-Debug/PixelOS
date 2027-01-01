/* Rettungsmenue direkt aus PixelOS: Die Recovery liegt im Flash (lifeboat/slot.h) und ersetzt PixelOS im Speicher, so wie
 * DOOM. Der Flash wird hier nur gelesen. Der Programmstarter prueft beim Laden Kopf, Board und alle Pruefsummen. */
#ifndef PX_RESCUE_H
#define PX_RESCUE_H
#include <appotech/sd.h>
#include <appotech/storage.h>
#include "dbg.h"
#include "intern_dev.h"
#ifndef LB_BUF
#define LB_BUF __attribute__((section(".extra_bss")))
#endif
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function" /* PixelOS braucht nur den Kopf und den Starter */
#define px_le32 px_apx_le32 /* avi.h hat schon eins zum Schreiben */
#include "../lifeboat/from_flash.h"
#undef px_le32
#pragma GCC diagnostic pop

static const struct lb_flash px_rescue_flash = {px_dev_read, 0, 0}; /* kann nicht schreiben */

/* Kehrt nur bei einem Fehler zurueck, dann mit dem Grund. */
static const char *px_rescue_start(void) {
    const char *why = "FLASH NICHT LESBAR";
    (void)apx_storage_unmount();
    apx_sd_shutdown();
    if (!apx_spi_init()) {
        lb_from_length = lb_slot_peek(&px_rescue_flash, &lb_rec, 0, 0);
        lb_from_data = lb_slot_data(&lb_rec);
        int e = lb_from_length ? lb_flash_launch(lb_rec.magic) : APX_APP_FORMAT;
        px_dbg_num("PX rettung fehler=", (uint32_t)-e); px_dbg_text("\n");
        why = !lb_from_length ? "RETTUNGSMENÜ FEHLT" : e == APX_APP_IO ? why : "RETTUNGSMENÜ IST BESCHÄDIGT";
    }
    apx_spi_shutdown();
    return why;
}
#endif
