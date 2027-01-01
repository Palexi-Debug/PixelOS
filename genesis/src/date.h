/* Datum und Uhrzeit rechnen, nur Logik. Gezaehlt wird wie im Chip und in der Original-Firmware: Sekunden seit dem 1.1.2000,
 * Ortszeit (die Kamera kennt keine Zeitzone und keine Sommerzeit). */
#ifndef PX_DATE_H
#define PX_DATE_H
#include <stdint.h>

#define PX_DATE_YEAR_MIN 2026
#define PX_DATE_YEAR_MAX 2069
enum px_date_field { PX_DT_DAY, PX_DT_MONTH, PX_DT_YEAR, PX_DT_HOUR, PX_DT_MINUTE, PX_DT_FIELDS };
struct px_date { int f[PX_DT_FIELDS], second; };

static int px_leap(int year) { return year % 4 == 0; } /* stimmt von 1901 bis 2099 */
static int px_month_days(int year, int month) { return month == 2 ? 28 + px_leap(year) : 30 + ((month + month / 8) & 1); }

static struct px_date px_date_split(uint32_t s) {
    struct px_date d;
    int days = (int)(s / 86400u), year = 2000, month = 1;
    while (days >= 365 + px_leap(year)) { days -= 365 + px_leap(year); ++year; }
    while (days >= px_month_days(year, month)) { days -= px_month_days(year, month); ++month; }
    d.f[PX_DT_DAY] = days + 1; d.f[PX_DT_MONTH] = month; d.f[PX_DT_YEAR] = year;
    d.f[PX_DT_HOUR] = (int)(s / 3600u % 24u); d.f[PX_DT_MINUTE] = (int)(s / 60u % 60u); d.second = (int)(s % 60u);
    return d;
}

static uint32_t px_date_join(const struct px_date *d) {
    int days = d->f[PX_DT_DAY] - 1;
    for (int y = 2000; y < d->f[PX_DT_YEAR]; ++y) days += 365 + px_leap(y);
    for (int m = 1; m < d->f[PX_DT_MONTH]; ++m) days += px_month_days(d->f[PX_DT_YEAR], m);
    return (uint32_t)days * 86400u + (uint32_t)d->f[PX_DT_HOUR] * 3600u + (uint32_t)d->f[PX_DT_MINUTE] * 60u + (uint32_t)d->second;
}

/* 0 = Montag. Der 1.1.2000 war ein Samstag. */
static int px_date_weekday(uint32_t s) { return (int)((s / 86400u + 5u) % 7u); }

/* Nach leerem Akku steht im Zaehler Unsinn oder 0: nur diese Jahre gelten als gestellt. */
static int px_date_plausible(uint32_t s) {
    int year = px_date_split(s).f[PX_DT_YEAR];
    return year >= PX_DATE_YEAR_MIN && year <= PX_DATE_YEAR_MAX;
}

/* Ein Feld eine Stufe weiter (way +1 oder -1), am Ende von vorn. Den 31. gibt es nicht in jedem Monat. */
static void px_date_turn(struct px_date *d, int field, int way) {
    static const int low[PX_DT_FIELDS] = {1, 1, PX_DATE_YEAR_MIN, 0, 0};
    int high[PX_DT_FIELDS] = {px_month_days(d->f[PX_DT_YEAR], d->f[PX_DT_MONTH]), 12, PX_DATE_YEAR_MAX, 23, 59};
    int v = d->f[field] + way;
    d->f[field] = v > high[field] ? low[field] : v < low[field] ? high[field] : v;
    int last = px_month_days(d->f[PX_DT_YEAR], d->f[PX_DT_MONTH]);
    if (d->f[PX_DT_DAY] > last) d->f[PX_DT_DAY] = last;
}

/* Zeitstempel fuer Dateien, Format von FAT. */
static uint32_t px_date_fat(uint32_t s) {
    struct px_date d = px_date_split(s);
    return (uint32_t)(d.f[PX_DT_YEAR] - 1980) << 25 | (uint32_t)d.f[PX_DT_MONTH] << 21 | (uint32_t)d.f[PX_DT_DAY] << 16 |
           (uint32_t)d.f[PX_DT_HOUR] << 11 | (uint32_t)d.f[PX_DT_MINUTE] << 5 | (uint32_t)d.second / 2;
}
#endif
