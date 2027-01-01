/* Ganzen Flash in eine Datei sichern und danach mit der Datei vergleichen. Liest den Flash nur. Nur Logik, am PC testbar. */
#ifndef PX_LB_BACKUP_H
#define PX_LB_BACKUP_H
#include "slot.h"

#define LB_BACKUP_BYTES 0x200000u /* 2 MiB, der ganze Baustein */
typedef int (*lb_writer)(void *ctx, const void *buffer, uint32_t length); /* 0 = ok */

/* Kopieren: Fortschritt 0..50. Ergebnis 1 = alles geschrieben, crc = Pruefsumme des Gelesenen. */
static int lb_backup_copy(const struct lb_flash *f, lb_writer write, void *ctx, uint32_t *crc, void (*progress)(int percent)) {
    *crc = 0;
    for (uint32_t at = 0; at < LB_BACKUP_BYTES; at += LB_SLOT_SECTOR) {
        if (f->read(at, lb_slot_buf, LB_SLOT_SECTOR) || write(ctx, lb_slot_buf, LB_SLOT_SECTOR)) return 0;
        *crc = px_crc32(*crc, lb_slot_buf, LB_SLOT_SECTOR);
        if (progress) progress((int)((uint64_t)(at + LB_SLOT_SECTOR) * 50u / LB_BACKUP_BYTES));
    }
    return 1;
}

/* Datei und Flash noch einmal lesen und Byte fuer Byte vergleichen: Fortschritt 50..100. */
static int lb_backup_check(const struct lb_flash *f, px_reader read, void *ctx, uint32_t crc, void (*progress)(int percent)) {
    uint32_t again = 0;
    for (uint32_t at = 0; at < LB_BACKUP_BYTES; at += LB_SLOT_SECTOR) {
        if (read(ctx, at, lb_slot_buf, LB_SLOT_SECTOR) || f->read(at, lb_slot_back, LB_SLOT_SECTOR) ||
            memcmp(lb_slot_buf, lb_slot_back, LB_SLOT_SECTOR)) return 0;
        again = px_crc32(again, lb_slot_buf, LB_SLOT_SECTOR);
        if (progress) progress((int)(50u + (uint64_t)(at + LB_SLOT_SECTOR) * 50u / LB_BACKUP_BYTES));
    }
    return again == crc;
}
#endif
