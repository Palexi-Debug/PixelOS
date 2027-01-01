/* Hardwareteil der Akku-Messung. Es wird nur gelesen: Messkanaele waehlen und die Register des Stromteils abfragen. */
#ifndef PX_MEASURE_DEV_H
#define PX_MEASURE_DEV_H
#include <appotech/adc.h>
#include <appotech/battery.h>
#include <appotech/buttons.h>
#include <appotech/clock.h>
#include <appotech/power.h>
#include <appotech/soc.h>
#include <appotech/storage.h>
#include <ff.h>
#include <string.h>
#include "measure.h"

#define PX_ME_OWNER APX_ADC_PRINTER /* diese Kamera hat keinen Drucker, der Platz im SDK ist frei */
static uint16_t px_me_channel(unsigned channel) { /* Summe aus 16; die erste Wandlung nach dem Umschalten zaehlt nicht */
    uint32_t sum = 0, start = apx_ticks();
    for (int n = -1; n < 16;) {
        int r;
        uint16_t v = 0;
        while ((r = apx_adc_begin(PX_ME_OWNER, channel)) == 1) { /* Tasten oder Akku messen gerade: erst fertig werden lassen */
            apx_buttons_poll(); apx_battery_poll(); apx_maintenance();
            if ((uint32_t)(apx_ticks() - start) > 3277u) return 0xffff;
        }
        if (r < 0) return 0xffff;
        while (!(r = apx_adc_result(PX_ME_OWNER, &v))) ;
        if (r < 0) return 0xffff;
        if (n++ >= 0) sum += v;
    }
    return (uint16_t)sum;
}

static void px_me_take(struct px_me_sample *v, uint32_t mv) {
    v->mv = mv;
    v->status = apx_spr_read(0x88e0);
    if (apx_adc_acquire(PX_ME_OWNER)) memset(v->adc, 0xff, sizeof v->adc);
    else {
        for (unsigned i = 0; i < PX_ME_CHANNELS; ++i) v->adc[i] = px_me_channel(i);
        apx_adc_release(PX_ME_OWNER);
    }
    for (unsigned i = 0; i < PX_ME_PM; ++i) {
        uint8_t b;
        v->pm[i] = apx_power_read(0x40u + 2 * i, &b) ? -1 : b;
    }
}

/* Haengt Text an AKKU.TXT an und schliesst die Datei wieder: Geht der Strom aus, fehlt hoechstens eine Zeile. */
static int px_me_write(const char *text, unsigned length) {
    static FIL file;
    UINT done = 0;
    if (apx_storage_mount() != FR_OK || f_open(&file, "0:/AKKU.TXT", FA_WRITE | FA_OPEN_APPEND) != FR_OK) return 0;
    FRESULT r = f_write(&file, text, length, &done);
    return f_close(&file) == FR_OK && r == FR_OK && done == length;
}
#endif
