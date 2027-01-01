/* PC-Test des Tastenlesers mit simuliertem Messwandler. Beide SDK-Fassungen:
 * gcc -DAPX_ADC_SPARSE_POLL=1 -I../../firmware/sdk/include -I../../firmware/sdk/boards/action-vision buttons_test.c -o t && ./t */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef SRC
#define SRC "../../firmware/sdk/src/buttons.c"
#endif
static uint32_t now, reg[65536], power; static int level = 1023, noise, begun; static uint32_t bounce_until;
uint32_t apx_ticks(void) { static int n; if (!(++n & 7)) ++now; return now; }
static uint32_t test_spr_read(uint32_t r) { return reg[r & 65535]; } static void test_spr_write(uint32_t r, uint32_t v) { reg[r & 65535] = v; }
#define apx_spr_read asm_spr_read /* die echten sind Maschinenbefehle der Kamera */
#define apx_spr_write asm_spr_write
#define __asm__(...) (void)0
#define asm(...) (void)0
#include <appotech/soc.h>
#undef __asm__
#undef asm
#undef apx_spr_read
#undef apx_spr_write
#define apx_spr_read test_spr_read
#define apx_spr_write test_spr_write
#include SRC
int apx_adc_acquire(unsigned o) { (void)o; return 0; } void apx_adc_release(unsigned o) { (void)o; }
int apx_adc_begin(unsigned o, unsigned c) { (void)o; assert(c == 3); begun = 1; now += 2; return 0; }
int apx_adc_result(unsigned o, uint16_t *v) { (void)o; assert(begun); begun = 0; int x = level + (noise ? rand() % (2 * noise + 1) - noise : 0);
    if ((int32_t)(bounce_until - now) > 0 && rand() & 1) x = 1023; *v = (uint16_t)(x < 0 ? 0 : x > 1023 ? 1023 : x); return 1; }
int apx_gpio_configure(unsigned a, uint32_t b, enum apx_gpio_direction c, enum apx_gpio_pull d, uint32_t e) { (void)a; (void)b; (void)c; (void)d; (void)e; return 0; }
int apx_gpio_set_override(unsigned a, uint32_t b, enum apx_gpio_override c) { (void)a; (void)b; (void)c; return 0; }
int apx_gpio_read(unsigned a, uint32_t m, uint32_t *v) { (void)a; (void)m; *v = power; return 0; }
int apx_gpio_write(unsigned a, uint32_t b, uint32_t c) { (void)a; (void)b; (void)c; return 0; }
static uint32_t state(void) { struct apx_buttons_info i; apx_buttons_get_info(&i); return i.state; }
static void wait_ms(unsigned ms, unsigned every) { for (uint32_t t = now + ms * 33; (int32_t)(t - now) > 0;) { apx_buttons_poll(); now += every * 33; } }
int main(void) {
    static const int want[5] = {0, 306, 484, 658, 817};
    static const uint32_t key[5] = {APX_BUTTON_SHUTTER, APX_BUTTON_DOWN, APX_BUTTON_UP, APX_BUTTON_LEFT, APX_BUTTON_RIGHT};
    const unsigned every = APX_ADC_SPARSE_POLL ? 28 : 1; /* Bildtakt von DOOM bzw. PixelOS */
    apx_buttons_init(); noise = 6;
    for (int k = 0; k < 5; ++k) for (int drift = -7; drift <= 7; ++drift) { /* Messwerte bis 7 % daneben */
        level = 1023; wait_ms(200, every); assert(!state());
        level = want[k] + want[k] * drift / 100; bounce_until = now + 60; wait_ms(120, every); assert(state() == key[k]);
    }
    int hit = 0, wrong = 0;
    for (int i = 0; i < 1000; ++i) { /* kurzes Antippen von RECHTS */
        level = 1023; wait_ms(100 + rand() % 30, every);
        level = 817; int seen = 0; for (unsigned n = 0; n < 60 / every; ++n) { apx_buttons_poll(); seen |= state() == APX_BUTTON_RIGHT; wrong += state() && state() != APX_BUTTON_RIGHT; now += every * 33; }
        hit += seen;
    }
    level = 1023; wait_ms(100, every); power = 1; wait_ms(100, every); assert(state() == APX_BUTTON_POWER);
    level = 817; wait_ms(100, every); assert(state() == (APX_BUTTON_POWER | APX_BUTTON_RIGHT)); power = 0;
    printf("Tasten OK, 60 ms Antippen erkannt: %d von 1000, falsche Taste: %d\n", hit, wrong);
}
