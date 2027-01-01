/*
 * w_sd_wad.c - the WAD lives in RAM, read once from the SD card at start-up.
 *
 * GBADoom reaches lump data by pointer straight into the WAD (&doom_iwad[filepos]), which on the GBA is cartridge ROM.
 * Here doom_iwad points at a RAM region (linker/doom.ld, .wad_buffer) that this file fills from BOARD_WAD_PATH. The
 * WAD must be a GBADoom-processed one (4-byte aligned lumps, converted graphics): see wad/README.md.
 */
#include <stdio.h>
#include <string.h>

#include <appotech/soc.h>
#include <appotech/storage.h>
#include <appotech/sd.h>
#include <appotech/spi.h>

#include "inflate.h"

#include "plat.h"

extern unsigned char __wad_buffer_start[], __wad_buffer_end[];

const unsigned char *const doom_iwad = __wad_buffer_start;
unsigned int doom_iwad_len;

/*
 * Development shortcut: tools/load_wad.py writes the WAD into the buffer over USB (apxtool debug write) and then a
 * 16-byte footer at the very end of the buffer. If the footer is there the SD card is not needed. RAM survives a
 * relaunch of the firmware over USB, so the WAD only has to be sent once per power-on. Garbage from an SPI cold boot does
 * not look like a footer (magic + length + inverted length).
 */
#define FOOTER_SIZE 16u
static unsigned ram_wad_length(void)
{
    const uint32_t *f = (const uint32_t *)(__wad_buffer_end - FOOTER_SIZE);
    const size_t capacity = (size_t)(__wad_buffer_end - __wad_buffer_start) - FOOTER_SIZE;
    if (f[0] != 0x44415744u /* "DWAD" */ || f[1] != ~f[2] || f[1] < 12 || f[1] > capacity) return 0;
    if (memcmp(__wad_buffer_start, "IWAD", 4) != 0) return 0;
    return f[1];
}

static const char *fr_name(FRESULT r)
{
    switch (r) {
    case FR_OK: return "OK";
    case FR_DISK_ERR: return "DISK ERROR";
    case FR_NOT_READY: return "NOT READY";
    case FR_NO_FILE: return "NO FILE";
    case FR_NO_PATH: return "NO PATH";
    case FR_NO_FILESYSTEM: return "NO FILESYSTEM";
    default: return "FS ERROR";
    }
}

/*
 * Fallback: a zlib-compressed copy of the WAD stored in the SPI flash's free area (tools/spi_pack.py appends it right after the
 * image, at apx_spi_image_end()). Header (little endian): "ZWAD", compressed length, raw length, CRC-32 of the raw WAD.
 */
#define ZWAD_MAGIC 0x44415a57u    /* bytes "WZAD" (57 5a 41 44) */

struct zwad_header { uint32_t magic, comp_len, raw_len, crc; };

uint32_t plat_crc32(uint32_t crc, const uint8_t *p, size_t n);
static uint32_t crc32_update(uint32_t crc, const uint8_t *p, size_t n)
{
    static const uint32_t nib[16] = { 0x00000000,0x1db71064,0x3b6e20c8,0x26d930ac,0x76dc4190,0x6b6b51f4,0x4db26158,0x5005713c,
                                      0xedb88320,0xf00f9344,0xd6d6a3e8,0xcb61b38c,0x9b64c2b0,0x86d3d2d4,0xa00ae278,0xbdbdf21c };
    crc = ~crc;
    while (n--) { crc ^= *p++; crc = nib[crc & 15] ^ (crc >> 4); crc = nib[crc & 15] ^ (crc >> 4); }
    return ~crc;
}

static struct {
    uint32_t offset, remaining;
    uint8_t chunk[4096];
} flash_in;

static int flash_refill(void *ctx, const uint8_t **b, const uint8_t **e)
{
    (void)ctx;
    if (!flash_in.remaining) return 1;
    const uint32_t n = flash_in.remaining > sizeof flash_in.chunk ? sizeof flash_in.chunk : flash_in.remaining;
    if (apx_spi_read(flash_in.offset, flash_in.chunk, n) != APX_SPI_OK) return 1;
    flash_in.offset += n;
    flash_in.remaining -= n;
    *b = flash_in.chunk;
    *e = flash_in.chunk + n;
    plat_poll();                       /* USB and the watchdog stay serviced during the ~1 s inflate */
    return 0;
}

uint32_t plat_crc32(uint32_t crc, const uint8_t *p, size_t n) { return crc32_update(crc, p, n); }

/* Returns 0 on success, 1 if there is no WAD in flash, -1 if there is one and it is damaged. */
static int load_wad_from_flash(void)
{
#if !BOARD_WAD_IN_FLASH
    return 1;
#endif
    if (apx_spi_init() != APX_SPI_OK) return 1;
    const uint32_t base = apx_spi_image_end();
    struct zwad_header h;
    int rc = 1;
    if (base && apx_spi_read(base, &h, sizeof h) == APX_SPI_OK && h.magic == ZWAD_MAGIC) {
        const size_t capacity = (size_t)(__wad_buffer_end - __wad_buffer_start) - FOOTER_SIZE;
        if (h.raw_len < 12 || h.raw_len > capacity || h.comp_len < 2 || base + sizeof h + h.comp_len > BOARD_WAD_FLASH_LIMIT) {
            rc = -1;
        } else {
            plat_status("DOOM", "UNPACKING WAD", "FROM FLASH", 0);
            flash_in.offset = base + (uint32_t)sizeof h;
            flash_in.remaining = h.comp_len;
            const uint32_t t0 = plat_ms();
            const long n = inflate_raw(__wad_buffer_start, h.raw_len, flash_refill, 0);
            if (n != (long)h.raw_len || crc32_update(0, __wad_buffer_start, h.raw_len) != h.crc) {
                printf("flash WAD damaged: inflate returned %ld\n", n);
                rc = -1;
            } else {
                doom_iwad_len = h.raw_len;
                printf("WAD unpacked from flash: %u bytes in %u ms\n", (unsigned)h.raw_len, (unsigned)(plat_ms() - t0));
                rc = 0;
            }
        }
    }
#if !DOOM_STATS
    apx_spi_shutdown();
#endif
    return rc;
}

/* The card is mounted: read BOARD_WAD_PATH into the WAD buffer. On failure returns -1 and leaves a two-line reason in
 * sd_err_1/sd_err_2 (drawn by the caller only if there is nothing to fall back to). */
static const char *sd_err_1, *sd_err_2;

static int load_wad_from_card(void)
{
    const size_t capacity = (size_t)(__wad_buffer_end - __wad_buffer_start) - FOOTER_SIZE;
    FIL fil;
    FRESULT r = f_open(&fil, BOARD_WAD_PATH, FA_READ);
    if (r != FR_OK) {
        printf("open %s failed: %s (%d)\n", BOARD_WAD_PATH, fr_name(r), (int)r);
        sd_err_1 = (r == FR_NO_FILE || r == FR_NO_PATH) ? "NO DOOM.WAD ON CARD" : "CANNOT OPEN DOOM.WAD";
        sd_err_2 = fr_name(r);
        return -1;
    }
    const FSIZE_t size = f_size(&fil);
    if (size < 12 || size > capacity) {
        printf("WAD size %lu does not fit %lu\n", (unsigned long)size, (unsigned long)capacity);
        sd_err_1 = "DOOM.WAD HAS THE";
        sd_err_2 = "WRONG SIZE";
        f_close(&fil);
        return -1;
    }

    unsigned char *dst = __wad_buffer_start;
    FSIZE_t done = 0;
    const uint32_t t0 = plat_ms();
    unsigned last_pct = 101;
    while (done < size) {
        UINT want = (UINT)((size - done) > 32768u ? 32768u : (size - done)), got = 0;
        r = f_read(&fil, dst + done, want, &got);
        if (r != FR_OK || got == 0) {
            printf("read failed at %lu: %s (%d)\n", (unsigned long)done, fr_name(r), (int)r);
            sd_err_1 = "SD READ ERROR";
            sd_err_2 = fr_name(r);
            f_close(&fil);
            return -1;
        }
        done += got;
        const unsigned pct = (unsigned)(done * 100u / size);
        if (pct != last_pct) { last_pct = pct; plat_progress(pct); }
        plat_poll();
    }
    f_close(&fil);
    apx_storage_sync();
    printf("WAD loaded: %lu bytes in %lu ms\n", (unsigned long)size, (unsigned long)(plat_ms() - t0));

    if (memcmp(dst, "IWAD", 4) != 0) {
        sd_err_1 = "DOOM.WAD IS NOT";
        sd_err_2 = "AN IWAD";
        return -1;
    }
    doom_iwad_len = (unsigned)size;
    return 0;
}

/*
 * DOOM.PAK (tools/level_pack.py): [512 bytes of head][common part][part 0][part 1]..[part 9]. Memory holds an IWAD made of the common part and
 * one of the others, which starts with the directory. The common part never moves, so pointers into it survive a change of level.
 */
#define PAK_PATH "0:/DOOM.PAK"
#define PAK_PARTS 10u
static struct {
    uint32_t magic, version, parts, common_size, common_crc, reserved[3];
    struct { uint32_t offset, size, crc; } part[PAK_PARTS];
    uint32_t fill[90];
} pak;
_Static_assert(sizeof pak == 512, "head of DOOM.PAK");
static int pak_part = -1;           /* in memory, -1: no DOOM.PAK in use */

/* Percent runs from `from` to `to`. */
static int pak_read(FIL *fil, uint32_t offset, unsigned char *dst, uint32_t size, uint32_t crc, unsigned from, unsigned to)
{
    if (f_lseek(fil, offset) != FR_OK) return -1;
    uint32_t sum = 0;
    for (uint32_t done = 0; done < size;) {
        const UINT want = size - done > 32768u ? 32768u : (UINT)(size - done);
        UINT got = 0;
        if (f_read(fil, dst + done, want, &got) != FR_OK || got != want) return -1;
        sum = crc32_update(sum, dst + done, got);
        done += got;
        plat_poll();
        plat_progress(from + (to - from) * (done >> 8) / (size >> 8 ? size >> 8 : 1u));
    }
    return sum == crc ? 0 : -1;
}

/* 0: fine, 1: there is no DOOM.PAK, -1: there is one and it cannot be used. */
static int pak_open(void)
{
    const uint32_t capacity = (uint32_t)(__wad_buffer_end - __wad_buffer_start) - FOOTER_SIZE;
    FIL fil;
    UINT got = 0;
    const FRESULT r = f_open(&fil, PAK_PATH, FA_READ);
    if (r == FR_NO_FILE || r == FR_NO_PATH) return 1;
    if (r != FR_OK) return -1;
    int ok = f_read(&fil, &pak, sizeof pak, &got) == FR_OK && got == sizeof pak && pak.magic == 0x50445850u /* "PXDP" */ && pak.version == 1u &&
        pak.parts == PAK_PARTS && pak.common_size >= 512u && pak.common_size < capacity;
    for (unsigned i = 0; ok && i < PAK_PARTS; i++) ok = pak.part[i].size && pak.part[i].size <= capacity - pak.common_size;
    ok = ok && pak_read(&fil, 512u, __wad_buffer_start, pak.common_size, pak.common_crc, 0, 70) == 0 && memcmp(__wad_buffer_start, "IWAD", 4) == 0 &&
        pak_read(&fil, pak.part[0].offset, __wad_buffer_start + pak.common_size, pak.part[0].size, pak.part[0].crc, 70, 100) == 0;
    f_close(&fil);
    apx_storage_sync();
    if (!ok) return -1;
    pak_part = 0;
    doom_iwad_len = pak.common_size + pak.part[0].size;
    return 0;
}

int plat_has_level(int map) { return pak_part < 0 ? map == 1 : map >= 1 && map < (int)PAK_PARTS; }

void plat_level(int part)
{
    static char name[] = "LEVEL 1";
    if (pak_part < 0 || part == pak_part || part < 0 || part >= (int)PAK_PARTS) return;
    const uint32_t t0 = plat_ms();
    plat_wait_shown();                     /* the card is not read beside a transfer to the display */
    name[6] = (char)('0' + part);
    for (unsigned attempt = 0;; attempt++) {
        FIL fil;
        plat_loading(part ? name : 0);
        if (f_open(&fil, PAK_PATH, FA_READ) == FR_OK) {
            const int bad = pak_read(&fil, pak.part[part].offset, __wad_buffer_start + pak.common_size, pak.part[part].size, pak.part[part].crc, 0, 100);
            f_close(&fil);
            if (!bad) break;
        }
        /* Card out, or a bad read: there is nothing left to play with, so ask for it. Holding POWER still switches off. */
        printf("level %d: read failed, attempt %u\n", part, attempt);
        if (attempt) plat_status("SPEICHERKARTE", "FEHLT ODER", "UNLESBAR", 1);
        for (const uint32_t t = plat_ms(); plat_ms() - t < 1000u;) plat_poll();
        (void)apx_storage_unmount();
        (void)apx_storage_mount();
    }
    apx_storage_sync();
    pak_part = part;
    doom_iwad_len = pak.common_size + pak.part[part].size;
    printf("part %d: %u bytes in %u ms\n", part, (unsigned)pak.part[part].size, (unsigned)(plat_ms() - t0));
    plat_time_resync();
}

int plat_load_wad(void)
{
    FRESULT r = FR_NOT_READY;
    char l2[24];

    if ((doom_iwad_len = ram_wad_length()) != 0) {
        printf("WAD already in RAM (%u bytes), SD card not used\n", doom_iwad_len);
        return 0;
    }

    plat_loading("LOADING");
    for (unsigned attempt = 0;; attempt++) {
        r = apx_storage_mount();
        if (r == FR_OK) break;
        snprintf(l2, sizeof l2, "SD: %s", fr_name(r));
        printf("SD mount failed: %s (%d), attempt %u\n", fr_name(r), (int)r, attempt);
        if (attempt == 2) {                    /* no usable card: use the copy in flash if the image has one */
            const int f = load_wad_from_flash();
            if (f == 0) return 0;
            if (f < 0) { plat_status("DOOM", "FLASH WAD DAMAGED", "REFLASH THE IMAGE", 1); return -1; }
        }
        plat_status("DOOM", l2, "RETRYING", 0);
        for (uint32_t t = plat_ms(); plat_ms() - t < 1000u;) {
            plat_poll();
            if ((doom_iwad_len = ram_wad_length()) != 0) {
                printf("WAD arrived in RAM (%u bytes)\n", doom_iwad_len);
                return 0;
            }
        }
    }

    /* A card is in and mounted. Use its DOOM.WAD; if that is missing or unusable fall back to the copy in the firmware image. */
    const int p = pak_open();
    if (p == 0) return 0;
    if (p < 0) printf("DOOM.PAK is damaged, playing level 1 from DOOM.WAD\n");
    if (load_wad_from_card() == 0) return 0;
    const int f = load_wad_from_flash();
    if (f == 0) return 0;
    if (f < 0) { plat_status("DOOM", "FLASH WAD DAMAGED", "REFLASH THE IMAGE", 1); return -1; }
    plat_status("DOOM", sd_err_1, sd_err_2, 1);
    return -1;
}
