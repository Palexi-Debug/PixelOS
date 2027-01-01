/* Startet PixelOS oder die Recovery aus ihrem Platz im Flash. Benutzt den Programmstarter des SDK unveraendert, nur liest er
 * statt aus einer Datei aus dem Flash (umbenannte Kopie durch erneutes Einbinden). */
#ifndef PX_LB_FROM_FLASH_H
#define PX_LB_FROM_FLASH_H
#include <appotech/app_launch.h>
#include <appotech/spi.h>
#include <appotech/storage.h>
#include "slot.h"

static uint32_t lb_from_pos, lb_from_length, lb_from_data; /* data: Adresse der .apx im Flash */
static FRESULT lb_from_open(FIL *f, const TCHAR *path, BYTE mode) { (void)f; (void)path; (void)mode; lb_from_pos = 0; return FR_OK; }
static FRESULT lb_from_close(FIL *f) { (void)f; return FR_OK; }
static FRESULT lb_from_seek(FIL *f, FSIZE_t offset) { (void)f; lb_from_pos = (uint32_t)offset; return FR_OK; }
static FRESULT lb_from_read(FIL *f, void *buffer, UINT length, UINT *got) {
    (void)f;
    *got = 0;
    if (lb_from_pos > lb_from_length || length > lb_from_length - lb_from_pos ||
        apx_spi_read(lb_from_data + lb_from_pos, buffer, length)) return FR_DISK_ERR;
    lb_from_pos += length;
    *got = length;
    return FR_OK;
}
static FATFS *lb_from_volume(void) { static FATFS unused; return &unused; }
static FRESULT lb_from_mount(void) { return FR_OK; }

int lb_flash_launch(const char *path);
int lb_flash_check(const char *path, struct apx_app_info *info);
#define apx_app_launch lb_flash_launch
#define apx_app_check lb_flash_check
#define f_open lb_from_open
#define f_close lb_from_close
#define f_lseek lb_from_seek
#define f_read lb_from_read
#define apx_storage_volume lb_from_volume
#define apx_storage_mount lb_from_mount
#include "src/app_launch.c"
#undef apx_app_launch
#undef apx_app_check
#undef f_open
#undef f_close
#undef f_lseek
#undef f_read
#undef apx_storage_volume
#undef apx_storage_mount
#endif
