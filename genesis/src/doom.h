/* DOOM ist ein eigenes Programm auf der Karte (Quelle: Ordner doom, GPL v2). Es passt nicht neben PixelOS in den
 * Speicher, deshalb tauschen beide den Platz: PixelOS startet DOOM, und "Quit Game" startet wieder PixelOS. Kein Flash. */
#ifndef PX_DOOM_H
#define PX_DOOM_H
#include <appotech/app_launch.h>
#include <appotech/sd.h>
#include <appotech/storage.h>
#include <ff.h>
#include "dbg.h"

#define PX_DOOM_APP "0:/APPS/DOOM.APX"
#define PX_DOOM_WAD "0:/DOOM.WAD"

static void px_doom_card_off(void) { (void)apx_storage_unmount(); apx_sd_shutdown(); }

/* Kehrt nur bei einem Fehler zurueck, dann mit dem Grund. */
static const char *px_doom_start(void) {
    static FILINFO found;
    const char *why;
    px_doom_card_off(); /* frisch erkennen */
    if (apx_storage_mount() != FR_OK) why = "KEINE KARTE";
    else if (f_stat(PX_DOOM_APP, &found) != FR_OK) why = "APPS/DOOM.APX FEHLT AUF DER KARTE";
    else if (f_stat(PX_DOOM_WAD, &found) != FR_OK) why = "DOOM.WAD FEHLT AUF DER KARTE";
    else {
        int e = apx_app_launch(PX_DOOM_APP);
        px_dbg_num("PX doom fehler=", (uint32_t)-e); px_dbg_text("\n");
        why = e == APX_APP_CRC ? "DOOM.APX IST BESCHÄDIGT" : e == APX_APP_IO ? "LESEFEHLER" : "DOOM.APX PASST NICHT";
    }
    px_doom_card_off();
    return why;
}
#endif
