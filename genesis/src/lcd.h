/* Ersatzweg fuer die Helligkeit, wenn light.h nicht geht: Gedimmt wird ueber das Display selbst: ILI9225G R14h, unteres Byte = VCOM-Hub (Werk 0x45);
 * mehr Hub = dunkler, wirkt auch auf das Livebild. An der Kamera mit tools/lcd_test.py gefunden.
 * Nur aufrufen, wenn das Display bereit ist und nichts uebertraegt. Nach jedem Einschalten gilt der Werkswert. */
#ifndef PX_LCD_H
#define PX_LCD_H
#include <appotech/display.h>
#include <appotech/gpio.h>
#include <appotech/soc.h>

static int px_lcd_byte(unsigned value) {
    uint32_t until = apx_ticks() + 164; /* ca. 5 ms */
    apx_spr_write(0xa858, value & 255u);
    while (!(apx_spr_read(0xa804) & 0x80000000u)) if (apx_deadline_expired(until)) return -1;
    return 0;
}
static int px_lcd_word(unsigned value, int data) {
    apx_gpio_write(4, 4, data ? 4 : 0); /* RS: Gruppe 4, Maske 0x04 */
    for (int i = 0; i < 200; ++i) apx_cpu_relax();
    if (px_lcd_byte(value >> 8)) return -1;
    for (int i = 0; i < 200; ++i) apx_cpu_relax();
    return px_lcd_byte(value);
}
/* level 0 = volle Helligkeit (Werkswert), 1..3 = dunkler */
static int px_lcd_bright(int level) {
    static const uint16_t vcom[4] = {0x5f45, 0x5f5a, 0x5f6a, 0x5f7a};
    return px_lcd_word(0x14, 0) || px_lcd_word(vcom[level & 3], 1) ? -1 : 0;
}
#endif
