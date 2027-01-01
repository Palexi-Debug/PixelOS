/* os_flash.c - start PixelOS from its slot in the internal flash. Read only: nothing here writes the flash.
 * The slot is a fixed agreement with the rescue menu (PixelOS repository, genesis/lifeboat/slot.h): one 4 KiB sector with the head
 * { "PXO1", length, crc32, version[12] }, then the .apx file. The SDK's app launcher is compiled here once, under another name, and reads
 * either that slot or, on a camera without PixelOS in the flash, the file on the card. It checks header, board and CRCs itself. */
#include <appotech/app_launch.h>
#include <appotech/spi.h>
#include <appotech/storage.h>
#include <stdio.h>
#include <string.h>

#define OS_START 0x0ac000u
#define OS_END   0x0ff000u
#define OS_DATA  (OS_START + 4096u)

static uint32_t os_pos, os_length;   /* os_length: bytes in the slot, 0 = read the card */

static FRESULT os_open(FIL *f, const TCHAR *path, BYTE mode) { os_pos = 0; return os_length ? FR_OK : f_open(f, path, mode); }
static FRESULT os_close(FIL *f) { return os_length ? FR_OK : f_close(f); }
static FRESULT os_seek(FIL *f, FSIZE_t offset) { os_pos = (uint32_t)offset; return os_length ? FR_OK : f_lseek(f, offset); }
static FRESULT os_read(FIL *f, void *buffer, UINT length, UINT *got)
{
    if (!os_length) return f_read(f, buffer, length, got);
    *got = 0;
    if (os_pos > os_length || length > os_length - os_pos || apx_spi_read(OS_DATA + os_pos, buffer, length)) return FR_DISK_ERR;
    os_pos += length;
    *got = length;
    return FR_OK;
}
/* the slot needs no card */
static FATFS *os_volume(void) { static FATFS unused; return os_length ? &unused : apx_storage_volume(); }
static FRESULT os_mount(void) { return os_length ? FR_OK : apx_storage_mount(); }

int os_app_launch(const char *path);
int os_app_check(const char *path, struct apx_app_info *info);
#define apx_app_launch os_app_launch
#define apx_app_check os_app_check
#define f_open os_open
#define f_close os_close
#define f_lseek os_seek
#define f_read os_read
#define apx_storage_volume os_volume
#define apx_storage_mount os_mount
#include "../sdk/src/app_launch.c"
#undef apx_app_launch
#undef apx_app_check

/* Returns only on failure. */
void os_start(const char *card_path)
{
    struct { char magic[4]; uint32_t length, crc; } head;
    if (!apx_spi_init() && !apx_spi_read(OS_START, &head, sizeof head) && !memcmp(head.magic, "PXO1", 4) && head.length <= OS_END - OS_DATA) {
        os_length = head.length;
        if (os_length) printf("back to PixelOS, flash: %d\n", os_app_launch("flash"));
    }
    apx_spi_shutdown();
    os_length = 0;
    printf("back to PixelOS, card: %d\n", os_app_launch(card_path));
}
