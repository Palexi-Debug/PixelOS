/* Die zwei Plaetze im Flash, die das Rettungsmenue beschreibt: PixelOS und die aktualisierbare Recovery.
 * Sektor 0 = Kopf, ab Sektor 1 die .apx. Der Kopf wird zuerst geloescht und zuletzt geschrieben: bricht etwas ab, gilt der
 * Platz als leer und man wiederholt das Update. Der Kern (Anfang des Flash), Einstellungen und Fotos werden hier nie
 * beschrieben. Nur Logik, am PC testbar.
 *
 *   0x000000  Kern (nur vom PC aus)       0x0ff000  Einstellungen     0x1a0000  Recovery
 *   0x0ac000  PixelOS, hoechstens 328 KB  0x100000  interne Fotos     0x1f0000  frei / Diagnose des SDK
 *
 * Adressen und Kopf sind mit dem Kern fest verabredet, auch DOOM liest sie (doom/firmware/port/os_flash.c): nicht mehr aendern. */
#ifndef PX_LB_SLOT_H
#define PX_LB_SLOT_H
#include <stddef.h>
#include "apxfile.h"

#define LB_SLOT_SECTOR 4096u
#define LB_VERSION_MAX 12 /* mit Nullbyte */
struct lb_area { uint32_t start, end; char magic[5]; };
#define LB_OS_START 0x0ac000u
#define LB_OS_END 0x0ff000u
#define LB_REC_START 0x1a0000u
#define LB_REC_END 0x1f0000u
static const struct lb_area lb_os = {LB_OS_START, LB_OS_END, "PXO1"}, lb_rec = {LB_REC_START, LB_REC_END, "PXR1"};
static uint32_t lb_slot_data(const struct lb_area *a) { return a->start + LB_SLOT_SECTOR; }
static uint32_t lb_slot_max(const struct lb_area *a) { return a->end - a->start - LB_SLOT_SECTOR; }
#ifndef LB_BUF
#define LB_BUF
#endif

struct lb_flash {
    int (*read)(uint32_t address, void *buffer, size_t length);
    int (*program)(uint32_t address, const void *buffer, size_t length); /* innerhalb einer 256-B-Seite */
    int (*erase)(uint32_t address); /* ein Sektor */
};
struct lb_slot_head { uint8_t magic[4]; uint32_t length, crc; char version[LB_VERSION_MAX]; }; /* version: bis Update 5 nicht da (0xff) */

static uint8_t lb_slot_buf[LB_SLOT_SECTOR] LB_BUF, lb_slot_back[LB_SLOT_SECTOR] LB_BUF;

/* Nur den Kopf lesen (schnell): Laenge laut Kopf, 0 = leer. version (darf 0 sein) ist danach immer ein sauberer Text. */
static uint32_t lb_slot_peek(const struct lb_flash *f, const struct lb_area *a, char version[LB_VERSION_MAX], uint32_t *crc) {
    struct lb_slot_head h;
    if (version) version[0] = 0;
    if (f->read(a->start, &h, sizeof h) || memcmp(h.magic, a->magic, 4) || !h.length || h.length > lb_slot_max(a)) return 0;
    if (crc) *crc = h.crc;
    for (int i = 0; version && i < LB_VERSION_MAX; ++i) {
        version[i] = i < LB_VERSION_MAX - 1 && h.version[i] > 32 && h.version[i] < 127 ? h.version[i] : 0;
        if (!version[i]) break;
    }
    return h.length;
}

/* Alles lesen und nachrechnen: Laenge des gueltigen Inhalts, 0 = keiner. */
static uint32_t lb_slot_length(const struct lb_flash *f, const struct lb_area *a) {
    uint32_t want = 0, crc = 0, length = lb_slot_peek(f, a, 0, &want);
    for (uint32_t done = 0; done < length;) {
        uint32_t n = length - done > LB_SLOT_SECTOR ? LB_SLOT_SECTOR : length - done;
        if (f->read(lb_slot_data(a) + done, lb_slot_back, n)) return 0;
        crc = px_crc32(crc, lb_slot_back, n);
        done += n;
    }
    return crc == want ? length : 0;
}

/* Kopiert length Bytes aus der Quelle in den Platz und prueft jeden Sektor. Was schon stimmt, bleibt unberuehrt: schont den
 * Flash, und ein abgebrochenes Update geht beim zweiten Mal schneller. Ergebnis 1 = gelungen. */
static int lb_slot_write(const struct lb_flash *f, const struct lb_area *a, px_reader source, void *ctx, uint32_t length, const char *version,
                         void (*progress)(int percent)) {
    if (!length || length > lb_slot_max(a) || f->erase(a->start)) return 0;
    uint32_t crc = 0, sectors = (length + LB_SLOT_SECTOR - 1) / LB_SLOT_SECTOR;
    for (uint32_t i = 0; i < sectors; ++i) {
        uint32_t done = i * LB_SLOT_SECTOR, n = length - done > LB_SLOT_SECTOR ? LB_SLOT_SECTOR : length - done;
        uint32_t at = lb_slot_data(a) + done;
        if (source(ctx, done, lb_slot_buf, n) || f->read(at, lb_slot_back, n)) return 0;
        if (memcmp(lb_slot_buf, lb_slot_back, n)) {
            if (f->erase(at)) return 0;
            for (uint32_t p = 0; p < n; p += 256)
                if (f->program(at + p, lb_slot_buf + p, n - p > 256 ? 256 : n - p)) return 0;
            if (f->read(at, lb_slot_back, n) || memcmp(lb_slot_buf, lb_slot_back, n)) return 0;
        }
        crc = px_crc32(crc, lb_slot_buf, n);
        if (progress) progress((int)((i + 1) * 100 / sectors));
    }
    struct lb_slot_head h = {{0}, length, crc, {0}}, check;
    memcpy(h.magic, a->magic, 4);
    for (int i = 0; version && version[i] && i < LB_VERSION_MAX - 1; ++i) h.version[i] = version[i];
    return !f->program(a->start, &h, sizeof h) && !f->read(a->start, &check, sizeof check) && !memcmp(&h, &check, sizeof h);
}
#endif
