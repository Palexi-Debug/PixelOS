/* Interne Fotos und Einstellungen aus einem Backup zurueckholen. Der Kern und der Update-Platz gehoeren ausdruecklich
 * nicht dazu. Gleiche Sektoren bleiben unberuehrt, jeder geschriebene wird geprueft. Bricht es ab, einfach noch einmal.
 * Nur Logik, am PC testbar. */
#ifndef PX_LB_RESTORE_H
#define PX_LB_RESTORE_H
#include "backup.h"

#define LB_RESTORE_START 0x0ff000u /* Einstellungen (ein Sektor), dahinter die Fotos */
#define LB_RESTORE_END 0x1a0000u

/* "PIXI0012.BIN" -> 12, sonst 0. */
static int lb_backup_number(const char *name) {
    int n = 0;
    for (int i = 0; i < 4; ++i) if ((name[i] & ~32) != "PIXI"[i]) return 0;
    for (int i = 4; i < 8; ++i) { if (name[i] < '0' || name[i] > '9') return 0; n = n * 10 + name[i] - '0'; }
    if (name[8] != '.') return 0;
    for (int i = 0; i < 3; ++i) if ((name[9 + i] & ~32) != "BIN"[i]) return 0;
    return name[12] ? 0 : n;
}

/* Nur ein Backup mit PixelOS-Einstellungen passt; ein Dump der Originalfirmware hat dort anderes. */
static int lb_restore_fits(px_reader read, void *ctx) {
    uint8_t magic[4];
    return !read(ctx, LB_RESTORE_START, magic, 4) && !memcmp(magic, "PXS1", 4);
}

static int lb_restore_write(const struct lb_flash *f, px_reader read, void *ctx, void (*progress)(int percent)) {
    const uint32_t count = (LB_RESTORE_END - LB_RESTORE_START) / LB_SLOT_SECTOR;
    for (uint32_t i = 1; i <= count; ++i) { /* erst die Fotos, die Einstellungen zuletzt */
        uint32_t at = LB_RESTORE_START + i % count * LB_SLOT_SECTOR;
        if (read(ctx, at, lb_slot_buf, LB_SLOT_SECTOR) || f->read(at, lb_slot_back, LB_SLOT_SECTOR)) return 0;
        if (memcmp(lb_slot_buf, lb_slot_back, LB_SLOT_SECTOR)) {
            if (f->erase(at)) return 0;
            for (uint32_t p = 0; p < LB_SLOT_SECTOR; p += 256) {
                int empty = 1;
                for (int k = 0; k < 256 && empty; ++k) empty = lb_slot_buf[p + k] == 0xff;
                if (!empty && f->program(at + p, lb_slot_buf + p, 256)) return 0;
            }
            if (f->read(at, lb_slot_back, LB_SLOT_SECTOR) || memcmp(lb_slot_buf, lb_slot_back, LB_SLOT_SECTOR)) return 0;
        }
        if (progress) progress((int)(i * 100 / count));
    }
    return 1;
}
#endif
