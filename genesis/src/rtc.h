/* Uhr im Dauerstrom-Bereich des Chips: zaehlt Sekunden seit dem 1.1.2000, auch wenn die Kamera aus ist (an der Kamera geprueft).
 * Befehl E0 liest, F0 stellt, so macht es auch die Original-Firmware (Abbild 0x28788 und 0x287dc).
 * Gleicher Weg wie power.c im SDK: 88e0 Bit 8 = waehlen, Bit 3 = beschaeftigt. */
#ifndef PX_RTC_H
#define PX_RTC_H
#include <appotech/clock.h>
#include <appotech/soc.h>
#include <ff.h>
#include "date.h"

static int px_rtc_byte(uint32_t out, uint8_t *in) {
    apx_spr_write(0x88ec, out);
    uint32_t start = apx_ticks();
    while (apx_spr_read(0x88e0) & 8u) if ((uint32_t)(apx_ticks() - start) > 164u) return 0; /* 5 ms */
    if (in) *in = (uint8_t)apx_spr_read(0x88ec);
    return 1;
}

/* Ergebnis 1 = Befehl und vier Byte sind durch. */
static int px_rtc_move(uint32_t command, uint8_t *b, int write) {
    if (apx_spr_read(0x88e0) & 0x108u) return 0; /* jemand anderes ist dran */
    apx_spr_write(0x88e0, apx_spr_read(0x88e0) | 0x140u);
    int ok = px_rtc_byte(command, 0);
    for (int i = 0; i < 4 && ok; ++i) ok = write ? px_rtc_byte(b[i], 0) : px_rtc_byte(0, &b[i]);
    apx_spr_write(0x88e0, apx_spr_read(0x88e0) & ~0x100u);
    return ok;
}
static int px_rtc_read(uint32_t *seconds) {
    uint8_t b[4] = {0};
    int ok = px_rtc_move(0xe0, b, 0);
    *seconds = (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
    return ok;
}

/* Dazwischen wird mit apx_ticks() weitergezaehlt, damit nicht jede Datei die Uhr abfragt. */
static uint32_t px_rtc_base, px_rtc_tick;
static int px_rtc_known; /* gelesen und gestellt */
static void px_rtc_sync(void) {
    uint32_t s;
    if (!px_rtc_read(&s)) return;
    px_rtc_base = s;
    px_rtc_tick = apx_ticks();
    px_rtc_known = px_date_plausible(s);
}
static uint32_t px_rtc_now(void) { return px_rtc_base + (uint32_t)(apx_ticks() - px_rtc_tick) / 32768u; }

/* Stellen und zur Kontrolle zuruecklesen. */
static int px_rtc_set(uint32_t s) {
    uint8_t b[4] = {(uint8_t)(s >> 24), (uint8_t)(s >> 16), (uint8_t)(s >> 8), (uint8_t)s};
    if (!px_rtc_move(0xf0, b, 1)) return 0;
    px_rtc_sync();
    return px_rtc_known && px_rtc_base - s <= 2;
}

/* FatFs fragt hier bei jeder geschriebenen Datei. Ohne gestellte Uhr wie frueher: 1.1.2026. */
DWORD get_fattime(void) { return px_rtc_known ? px_date_fat(px_rtc_now()) : (DWORD)(2026 - 1980) << 25 | 1u << 21 | 1u << 16; }
#endif
