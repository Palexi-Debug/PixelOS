/* messen.c - Messversion: Tempo des Chips, feste Stellen im Level, normales Spielen. Ergebnis: DOOMMESS.TXT auf der Karte.
 * Zeiten in Takten der 32768-Hz-Uhr ("T"), dazu die Zahl der Vorgaenge. Derselbe Code laeuft im Nachbau (sim/orsim), so laesst er sich eichen. */
#if DOOM_MESSEN
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <appotech/soc.h>
#include <appotech/display.h>
#include <appotech/storage.h>
#include "doomstat.h"
#include "r_main.h"
#include "global_data.h"
#include "plat.h"
#include "plat_video.h"
#include "messen.h"

extern unsigned char __wad_buffer_start[];
extern void mess_icache_drop(void);
extern uint32_t mess_spr(unsigned n);
extern int view_smooth;

static char text[12288] DOOM_BUFFER;
static unsigned used;
static void out(const char *f, ...)
{
    va_list ap;
    va_start(ap, f);
    int n = vsnprintf(text + used, sizeof text - used, f, ap);
    va_end(ap);
    if (n > 0) used += (unsigned)n;
    if (used > sizeof text - 1u) used = sizeof text - 1u;
}

void mess_save(void)
{
    static FIL file;
    UINT n = 0;
    plat_wait_shown();
    FRESULT r = apx_storage_mount();
    if (r == FR_OK) r = f_open(&file, "0:/DOOMMESS.TXT", FA_WRITE | FA_CREATE_ALWAYS);
    if (r == FR_OK) {
        r = f_write(&file, text, used, &n);
        FRESULT c = f_close(&file);
        if (r == FR_OK) r = c;
        if (r == FR_OK) r = apx_storage_sync();
    }
    if (r != FR_OK) (void)apx_storage_unmount();   /* beim naechsten Mal von vorn */
    printf("mess_save: %d, %u bytes\n", (int)r, (unsigned)n);
}

/* ------------------------------------------------------------------ Chip */
#define TIME(name, ops, code) do { apx_maintenance(); { code } apx_maintenance(); const uint32_t t0_ = apx_ticks(); { code } const uint32_t t1_ = apx_ticks(); \
    out("%s; %lu T; %lu\n", name, (unsigned long)(t1_ - t0_), (unsigned long)(ops)); } while (0)
typedef uint32_t (*fn)(uint32_t, uint32_t);

/* n Befehle: abwechselnd a und b, am Ende zurueck */
static fn make(uint32_t *at, unsigned n, uint32_t a, uint32_t b)
{
    for (unsigned i = 0; i < n; i++) at[i] = i & 1u ? b : a;
    at[n] = 0x44004800u;    /* l.jr r9 */
    for (unsigned i = 1; i < 8; i++) at[n + i] = 0x15000000u;
    apx_cache_flush_range(at, at + n + 8);
    mess_icache_drop();
    return (fn)at;
}

static uint32_t sink;
static __attribute__((noinline)) void read_step(const uint8_t *p, unsigned size, unsigned step, unsigned rounds)
{
    uint32_t s = 0;
    while (rounds--)
        for (const uint8_t *q = p; q < p + size; q += step * 8u)
            s += *(const volatile uint32_t *)q + *(const volatile uint32_t *)(q + step) + *(const volatile uint32_t *)(q + step * 2u) + *(const volatile uint32_t *)(q + step * 3u) +
                 *(const volatile uint32_t *)(q + step * 4u) + *(const volatile uint32_t *)(q + step * 5u) + *(const volatile uint32_t *)(q + step * 6u) + *(const volatile uint32_t *)(q + step * 7u);
    sink += s;
}
static __attribute__((noinline)) void write_step(uint8_t *p, unsigned size, unsigned step, unsigned rounds)
{
    while (rounds--)
        for (uint8_t *q = p; q < p + size; q += step * 4u) {
            *(volatile uint32_t *)q = rounds; *(volatile uint32_t *)(q + step) = rounds; *(volatile uint32_t *)(q + step * 2u) = rounds; *(volatile uint32_t *)(q + step * 3u) = rounds;
        }
}
static __attribute__((noinline)) void columns(uint8_t *p, unsigned rounds)
{
    while (rounds--)
        for (unsigned x = 0; x < 220u; x++) { volatile uint8_t *q = p + x; for (unsigned y = 0; y < 144u; y++, q += 224) *q = (uint8_t)y; }
}
static __attribute__((noinline)) void rows(uint8_t *p, unsigned rounds)
{
    while (rounds--)
        for (unsigned y = 0; y < 144u; y++) { volatile uint8_t *q = p + y * 224u; for (unsigned x = 0; x < 220u; x++) *q++ = (uint8_t)x; }
}

void mess_chip(void)
{
    uint32_t *code = (uint32_t *)(__wad_buffer_start + 0x40000);
    uint8_t *data = __wad_buffer_start + 0x80000;
    static const struct { const char *name; uint32_t a, b; } ops[] = {
        {"nop", 0x15000000u, 0x15000000u}, {"addi", 0x9c630001u, 0x9c630001u}, {"slli", 0xb8630001u, 0xb8630001u}, {"mul", 0xe0632306u, 0xe0632306u},
        {"mul+nop", 0xe0632306u, 0x15000000u}, {"divu", 0xe0a3230au, 0xe0a3230au}, {"lwz", 0x84a30000u, 0x84a30000u}, {"lwz+add", 0x84a30000u, 0xe0c52800u},
        {"lwz+nop", 0x84a30000u, 0x15000000u}, {"sw", 0xd4032000u, 0xd4032000u}, {"sb", 0xd8032000u, 0xd8032000u}, {"j", 0x00000002u, 0x15000000u}, {"sf", 0xe4232000u, 0xe4232000u},
    };
    char name[32];

    plat_status("MESSUNG", "BITTE WARTEN", 0, 0);
    plat_wait_shown();
    used = 0;
    out("DOOM-Messung, Build %s\nCHIP; Zeit; Anzahl\n", APX_BUILD_ID);
    memset(data, 1, 0x40000);

    for (unsigned i = 0; i < sizeof ops / sizeof *ops; i++) {
        fn f = make(code, 256, ops[i].a, ops[i].b);
        const uint32_t a = i >= 6 && i <= 10 ? (uint32_t)(uintptr_t)data : 0x12345678u;
        const unsigned rounds = i == 5 ? 500u : 4000u;    /* Teilen ist langsam, die Uhr laeuft nach 0,5 s ueber */
        TIME(ops[i].name, rounds * 256u, for (unsigned r = 0; r < rounds; r++) sink += f(a, 7););
    }
    for (unsigned kb = 1; kb <= 64; kb *= 2) {
        fn f = make(code, kb * 256u, 0x15000000u, 0x15000000u);
        snprintf(name, sizeof name, "befehle %u KB", kb);
        TIME(name, 512u * 1024u, for (unsigned r = 0; r < 2048u / kb; r++) sink += f(0, 0););
    }
    for (unsigned ways = 1; ways <= 8; ways++) {    /* gleiche Stelle im Cache, 16 KB auseinander */
        fn f[8];
        for (unsigned w = 0; w < ways; w++) f[w] = make(code + w * 4096u, 60, 0x15000000u, 0x15000000u);
        snprintf(name, sizeof name, "befehle %u-fach", ways);
        TIME(name, 8000u * 64u, for (unsigned r = 0, w = 0; r < 8000u; r++) { sink += f[w](0, 0); if (++w == ways) w = 0; });
    }
    for (unsigned kb = 1; kb <= 128; kb *= 2) {
        snprintf(name, sizeof name, "lesen %u KB alle 16", kb);
        TIME(name, 128u * 1024u, read_step(data, kb * 1024u, 16, 2048u / kb););
    }
    TIME("lesen 128 KB alle 4", 128u * 1024u, read_step(data, 0x20000, 4, 4););
    TIME("lesen 128 KB alle 32", 128u * 1024u, read_step(data, 0x20000, 32, 32););
    TIME("lesen 128 KB alle 64", 128u * 1024u, read_step(data, 0x20000, 64, 64););
    for (unsigned ways = 1; ways <= 8; ways++) {
        volatile uint32_t *p = (volatile uint32_t *)data;
        snprintf(name, sizeof name, "lesen %u-fach", ways);
        TIME(name, 100000u, for (unsigned r = 0, w = 0; r < 100000u; r++) { sink += p[w * 4096u]; if (++w == ways) w = 0; });
    }
    TIME("schreiben 2 KB alle 4", 128u * 1024u, write_step(data, 2048, 4, 256););
    TIME("schreiben 128 KB alle 4", 128u * 1024u, write_step(data, 0x20000, 4, 4););
    TIME("schreiben 128 KB alle 16", 128u * 1024u, write_step(data, 0x20000, 16, 16););
    TIME("schreiben 128 KB alle 64", 128u * 1024u, write_step(data, 0x20000, 64, 64););
    TIME("spalten 220x144 Byte", 8u * 220u * 144u, columns(data, 8););
    TIME("zeilen 220x144 Byte", 8u * 220u * 144u, rows(data, 8););
    TIME("memcpy 64 KB", 8u * 65536u, for (unsigned r = 0; r < 8u; r++) memcpy(data, data + 0x20000, 65536););
    TIME("memset 64 KB", 8u * 65536u, for (unsigned r = 0; r < 8u; r++) memset(data, (int)r, 65536););

    /* Bild zum Display, und wie sehr es den Speicher bremst */
    uint32_t sum = 0, best = ~0u, slow = 0, busy = 0;
    for (unsigned i = 0; i < 20; i++) {
        uint32_t t = apx_ticks();
        plat_present();
        plat_wait_shown();
        t = apx_ticks() - t;
        sum += t;
        if (t < best) best = t;
    }
    out("displaybild; %lu T; 20\ndisplaybild schnellstes; %lu T; 1\n", (unsigned long)sum, (unsigned long)best);
    for (unsigned i = 0; i < 20; i++) {
        plat_present();
        const uint32_t t = apx_ticks();
        read_step(data, 0x10000, 16, 1);
        slow += apx_ticks() - t;
        busy += apx_display_status() == APX_DISPLAY_BUSY;
        plat_wait_shown();
    }
    out("lesen 64 KB alle 16 mit Display (%lu von 20 ueberlappt); %lu T; %u\n", (unsigned long)busy, (unsigned long)slow, 20u * 4096u);
    TIME("abfrage", 200u, for (unsigned r = 0; r < 200u; r++) plat_poll(););
    out("cache-schalter; %lx; %lx\n", (unsigned long)mess_spr(0x1800), (unsigned long)mess_spr(0x2000));
}

/* ------------------------------------------------------------------ Phasen */
static uint32_t spent[M_ANZAHL], since, pictures, histogram[12], last_picture, worst;
static unsigned phase;
int mess_view, mess_x, mess_y, mess_no_present;
unsigned mess_angle;

void mess_mark(unsigned next)
{
    const uint32_t t = apx_ticks();
    spent[phase] += t - since;
    since = t;
    phase = next;
}

/* Die Abfrage steckt mitten in den anderen Phasen */
static unsigned around;
void mess_poll_begin(void) { around = phase; mess_mark(M_ABFRAGE); }
void mess_poll_end(void) { mess_mark(around); }

void mess_frame(void)
{
    const uint32_t t = apx_ticks(), d = t - last_picture;
    last_picture = t;
    pictures++;
    const unsigned ms5 = d / 164u;                /* Stufen zu 5 ms */
    histogram[ms5 > 11u ? 11u : ms5]++;
    if (d > worst) worst = d;
}

static void reset(void)
{
    memset(spent, 0, sizeof spent);
    memset(histogram, 0, sizeof histogram);
    pictures = worst = 0;
    since = last_picture = apx_ticks();
}

static void report(const char *what)
{
    static const char *const names[M_ANZAHL] = {"spiel", "waende", "flaechen", "figuren", "rest", "leiste", "warten", "abfrage"};
    mess_mark(phase);
    uint32_t all = 0;
    for (unsigned i = 0; i < M_ANZAHL; i++) all += spent[i];
    out("%s; %lu Bilder; %lu T;", what, (unsigned long)pictures, (unsigned long)all);
    for (unsigned i = 0; i < M_ANZAHL; i++) out(" %s %lu", names[i], (unsigned long)spent[i]);
    out(" laengstes %lu;", (unsigned long)worst);
    for (unsigned i = 0; i < 12; i++) out(" %lu", (unsigned long)histogram[i]);
    out("\n");
}

void mess_scenes(void (*display)(void))
{
    static const struct { short x, y; unsigned angle; } view[] = {
#include "messen_orte.h"
    };
    static int done;
    if (done || _g->gamestate != GS_LEVEL || _g->wipegamestate != GS_LEVEL || _g->menuactive || _g->leveltime < 20) return;
    done = 1;
    const int smooth = view_smooth;
    view_smooth = 0;
    out("ORTE; Bilder; Zeit; Phasen; laengstes; Bilder je 5-ms-Stufe\n");
    for (unsigned pass = 0; pass < 2; pass++)
        for (unsigned i = 0; i < sizeof view / sizeof *view; i++) {
            char name[32];
            mess_view = 1; mess_x = view[i].x << 16; mess_y = view[i].y << 16; mess_angle = view[i].angle * (0x40000000u / 90u);
            mess_no_present = (int)pass;
            display(); display();
            reset();
            for (unsigned n = 0; n < 30u; n++) display();
            snprintf(name, sizeof name, "ort %u %s", i, pass ? "ohne Display" : "mit Display");
            report(name);
        }
    mess_view = mess_no_present = 0;
    view_smooth = smooth;
    out("ENDE DER FESTEN MESSUNG\n");
    mess_save();
    plat_time_resync();
    reset();
}

void mess_finish(void) { report("gespielt"); mess_save(); }
#endif
