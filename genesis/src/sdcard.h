/* microSD nur lesen: einhaengen, freien Platz abfragen, aushaengen.
 * Bewusst direkt mit FatFs (nicht apx_storage_*): ohne sync schreibt nichts auf die Karte. */
#ifndef PX_SDCARD_H
#define PX_SDCARD_H
#include <appotech/sd.h>
#include <ff.h>

static void px_sd_check(struct px_info *in) {
    static FATFS volume;
    in->sd_total_mb = in->sd_free_mb = in->sd_card_mb = 0;
    apx_sd_shutdown(); /* frisch erkennen, auch nach Kartenwechsel */
    if (apx_sd_init()) { in->sd_state = PX_SD_NONE; apx_sd_shutdown(); return; }
    in->sd_card_mb = (uint32_t)(apx_sd_get_info()->sectors * 512u / 1000000u);
    DWORD free_clusters = 0;
    FATFS *fs = &volume;
    if (f_mount(&volume, "0:", 1) == FR_OK && f_getfree("0:", &free_clusters, &fs) == FR_OK) {
        in->sd_total_mb = (uint32_t)((uint64_t)(fs->n_fatent - 2) * fs->csize * 512u / 1000000u);
        in->sd_free_mb = (uint32_t)((uint64_t)free_clusters * fs->csize * 512u / 1000000u);
        in->sd_format = fs->fs_type == FS_EXFAT ? "exFAT" : fs->fs_type == FS_FAT32 ? "FAT32" : "FAT";
        in->sd_state = PX_SD_OK;
    } else {
        in->sd_state = PX_SD_UNREADABLE;
    }
    f_mount(NULL, "0:", 0);
    apx_sd_shutdown();
}
#endif
