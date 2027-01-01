/* Anbindung an den SPI-Flash der Kamera. Vor jedem Zugriff init, danach shutdown (gibt die Pins zurueck). */
#ifndef PX_INTERN_DEV_H
#define PX_INTERN_DEV_H
#include <appotech/spi.h>
#define PX_INT_BUF __attribute__((section(".extra_bss"))) /* RUNTIME-Bereich ist knapp */
#include "intern.h"

static int px_dev_read(uint32_t a, void *b, size_t n) { return apx_spi_read(a, b, n); }
static int px_dev_program(uint32_t a, const void *b, size_t n) {
    if (a < PX_INT_START || a >= PX_INT_END || n > PX_INT_END - a) return -1;
    return apx_spi_program(a, b, n);
}
static int px_dev_erase(uint32_t a) {
    if (a < PX_INT_START || a >= PX_INT_END) return -1;
    return apx_spi_erase_sector(a);
}
static const struct px_flash px_dev_flash = {px_dev_read, px_dev_program, px_dev_erase};

/* Ergebnis 1 = Flash bereit und das installierte Abbild endet vor unserem Bereich. */
static int px_dev_open(void) {
    uint32_t end = apx_spi_image_end();
    if (end && end <= PX_INT_START && !apx_spi_init()) return 1;
    apx_spi_shutdown();
    return 0;
}
static void px_dev_close(void) { apx_spi_shutdown(); }
#endif
