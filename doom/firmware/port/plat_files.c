/*
 * plat_files.c - small files on the card that survive a power cut: saved games and settings.
 *
 * A file is a 16 byte head ("PXDS", version, length, CRC-32) and the data. It is written as NAME.NEW, and only when that is complete does it
 * take the place of NAME. So at any moment one of the two is whole; reading takes NAME, or NAME.NEW if the cut fell between the two.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <appotech/storage.h>

#include "plat.h"

#define MAGIC 0x53445850u
#define FOLDER "0:/DOOMSAVE"

struct head { uint32_t magic, version, size, crc; };

extern uint32_t plat_crc32(uint32_t crc, const uint8_t *p, size_t n);       /* w_sd_wad.c */

static void path(char out[32], const char *name, const char *ending) { snprintf(out, 32, FOLDER "/%s.%s", name, ending); }

static int write_once(const char *name, uint32_t version, const void *data, uint32_t size)
{
    static FIL fil;
    char tmp[32], final[32];
    const struct head h = { MAGIC, version, size, plat_crc32(0, data, size) };
    UINT n = 0;

    path(tmp, name, "NEW");
    path(final, name, "SAV");
    FRESULT r = f_mkdir(FOLDER);
    if (r != FR_OK && r != FR_EXIST) return -1;
    if (f_open(&fil, tmp, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return -1;
    int ok = f_write(&fil, &h, sizeof h, &n) == FR_OK && n == sizeof h;
    for (uint32_t done = 0; ok && done < size; done += n) {
        const UINT want = size - done > 16384u ? 16384u : (UINT)(size - done);
        ok = f_write(&fil, (const uint8_t *)data + done, want, &n) == FR_OK && n == want;
        plat_poll();
    }
    if (f_close(&fil) != FR_OK || !ok) return -1;
    if (apx_storage_sync() != FR_OK) return -1;
    r = f_unlink(final);
    if (r != FR_OK && r != FR_NO_FILE) return -1;
    if (f_rename(tmp, final) != FR_OK) return -1;
    return apx_storage_sync() == FR_OK ? 0 : -1;
}

/* 0: on the card. The card may have been out for a while: one more try after mounting it again. */
int plat_file_save(const char *name, uint32_t version, const void *data, uint32_t size)
{
    plat_wait_shown();                      /* the card and the display transfer do not run side by side */
    int r = write_once(name, version, data, size);
    if (r) {
        (void)apx_storage_unmount();
        if (apx_storage_mount() == FR_OK) r = write_once(name, version, data, size);
        if (r) (void)apx_storage_unmount();
        if (r) (void)apx_storage_mount();
    }
    printf("save %s: %u bytes, %s\n", name, (unsigned)size, r ? "FAILED" : "ok");
    plat_time_resync();
    return r;
}

/* Bytes read, -1 if there is no whole file, -2 if the card does not answer */
static int read_one(const char *file, uint32_t *version, void *data, uint32_t capacity, int whole)
{
    static FIL fil;
    struct head h;
    UINT n = 0;
    int r = -1;
    const FRESULT o = f_open(&fil, file, FA_READ);
    if (o != FR_OK) return o == FR_NO_FILE || o == FR_NO_PATH ? -1 : -2;
    if (f_read(&fil, &h, sizeof h, &n) == FR_OK && n == sizeof h && h.magic == MAGIC && h.size && f_size(&fil) == sizeof h + h.size &&
        (!whole || h.size <= capacity)) {
        const uint32_t want = h.size < capacity ? h.size : capacity;
        if (f_read(&fil, data, want, &n) == FR_OK && n == want && (!whole || plat_crc32(0, data, want) == h.crc)) r = (int)want;
        *version = h.version;
    }
    f_close(&fil);
    return r;
}

/* Bytes read, or -1. whole: the length must fit and the checksum must be right; otherwise just the beginning is read, for a list. */
int plat_file_load(const char *name, uint32_t *version, void *data, uint32_t capacity, int whole)
{
    char p[32];
    int r = -1;
    plat_wait_shown();
    for (int again = 0; r < 0 && again < 2; again++) {
        path(p, name, "SAV");
        r = read_one(p, version, data, capacity, whole);
        if (r < 0) { path(p, name, "NEW"); r = read_one(p, version, data, capacity, whole); }
        if (r != -2) break;
        (void)apx_storage_unmount();
        (void)apx_storage_mount();
    }
    apx_storage_sync();
    plat_time_resync();
    return r < 0 ? -1 : r;
}
