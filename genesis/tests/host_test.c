/* PC-Test der Menuelogik und Renderer. KEIN Hardwaretest. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/nv.h"
#include "../src/avi.h"
#include "../src/intern.h"
#include "../src/app.h"
#include "../src/bands.h"
#include "../src/overlay.h"
#include "../src/viewfit.h"
#include "../src/enhance.h"
#include "../src/settings.h"
#include "../src/order.h"
#include "../src/backup.h"
#include "../src/battery_time.h"
#include "battery_run.h"
#include <stdlib.h>
#include <time.h>

static uint16_t fb[PX_W * PX_H + 64];

static int battery_valid = 1;
static enum px_sd_state sd_state = PX_SD_OK;
static uint32_t sd_total = 63848, sd_free = 55800;

static int shot_anim;
static uint32_t shot_clock = 852055152u; /* 31.12.2026 17:59:12 */
static const char *shot_launch; /* Fehlertext der DOOM-Seite */
static void shot(const struct px_app *a, const char *dir, const char *name) {
    struct px_info in = {"HOSTTEST", "PC", 3725, 144000000u, 1, 1, 1, battery_valid, 3, 3910, 1, sd_state, 63864, sd_total, sd_free, "FAT32", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, shot_clock != 0, shot_clock, 0};
    char path[512];
    in.anim = shot_anim;
    in.launch_error = shot_launch;
    px_app_render(a, &in, fb);
    for (int i = 0; i < 64; ++i) assert(fb[PX_W * PX_H + i] == 0); /* kein Ueberlauf */
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE *f = fopen(path, "wb");
    assert(f);
    fprintf(f, "P6 %d %d 255\n", PX_W, PX_H);
    for (int i = 0; i < PX_W * PX_H; ++i) {
        unsigned char p[3] = {(unsigned char)((fb[i] >> 11) << 3), (unsigned char)(((fb[i] >> 5) & 63) << 2), (unsigned char)((fb[i] & 31) << 3)};
        fwrite(p, 1, 3, f);
    }
    fclose(f);
}


static uint8_t nor[0x200000];
static int nor_read(uint32_t a, void *b, size_t n) { memcpy(b, nor + a, n); return 0; }
static int nor_program(uint32_t a, const void *b, size_t n) {
    assert(a >= PX_INT_START && a + n <= PX_INT_END && a / 256 == (a + n - 1) / 256);
    for (size_t i = 0; i < n; ++i) nor[a + i] &= ((const uint8_t *)b)[i];
    return 0;
}
static int nor_erase(uint32_t a) {
    assert(a >= PX_INT_START && a < PX_INT_END && a % 4096 == 0);
    memset(nor + a, 0xff, 4096);
    return 0;
}

/* Datum gegen die C-Bibliothek, jeder Tag von 2000 bis 2099; Stellen und Abspann. */
static void test_clock(const char *dir) {
    static struct px_app a;
    struct px_info in = {0};
    for (uint32_t day = 0; day < 36525; ++day) {
        uint32_t s = day * 86400u + day * 7919u % 86400u;
        time_t t = (time_t)s + 946684800;
        const struct tm *g = gmtime(&t);
        struct px_date d = px_date_split(s);
        assert(d.f[PX_DT_DAY] == g->tm_mday && d.f[PX_DT_MONTH] == g->tm_mon + 1 && d.f[PX_DT_YEAR] == g->tm_year + 1900);
        assert(d.f[PX_DT_HOUR] == g->tm_hour && d.f[PX_DT_MINUTE] == g->tm_min && d.second == g->tm_sec);
        assert(px_date_join(&d) == s && px_date_weekday(s) == (g->tm_wday + 6) % 7);
        assert(px_date_plausible(s) == (g->tm_year >= 126 && g->tm_year <= 169));
        uint32_t f = px_date_fat(s);
        assert((int)(f >> 25) == g->tm_year - 80 && (int)(f >> 21 & 15) == g->tm_mon + 1 && (int)(f >> 16 & 31) == g->tm_mday);
        assert((int)(f >> 11 & 31) == g->tm_hour && (int)(f >> 5 & 63) == g->tm_min && (int)(f & 31) == g->tm_sec / 2);
    }
    assert(!px_date_plausible(0) && !px_date_plausible(0xffffffffu) && px_date_plausible(shot_clock));
    px_app_init(&a);
    a.page = PX_SETTINGS; a.setting = 1;
    px_app_key(&a, PX_OK); assert(a.page == PX_CLOCK);
    in.rtc_ok = 1; in.rtc_s = shot_clock;
    px_clock_follow(&a, &in);
    assert(a.date.f[PX_DT_DAY] == 31 && a.date.f[PX_DT_MONTH] == 12 && a.date.f[PX_DT_YEAR] == 2026 && a.date.f[PX_DT_HOUR] == 17);
    a.claude.here = 1; a.claude.page = PX_CLOCK; a.claude.clock = 60;
    shot(&a, dir, "uhr");
    px_app_key(&a, PX_OK); assert(a.page == PX_SETTINGS && !a.clock_set); /* nichts geaendert */
    px_app_key(&a, PX_OK); px_clock_follow(&a, &in);
    px_app_key(&a, PX_RIGHT); px_app_key(&a, PX_DOWN); /* 31.12. -> November hat nur 30 Tage */
    assert(a.date.f[PX_DT_MONTH] == 11 && a.date.f[PX_DT_DAY] == 30);
    in.rtc_s += 86400u; px_clock_follow(&a, &in); assert(a.date.f[PX_DT_DAY] == 30); /* laeuft beim Aendern nicht weg */
    for (int i = 0; i < 9; ++i) px_app_key(&a, PX_RIGHT);
    assert(a.field == PX_DT_MINUTE);
    px_app_key(&a, PX_UP); assert(a.date.f[PX_DT_MINUTE] == 0 && a.date.f[PX_DT_HOUR] == 17);
    a.clock_error = 1; shot(&a, dir, "uhr-fehler"); a.clock_error = 0;
    px_app_key(&a, PX_OK); assert(a.page == PX_SETTINGS && a.clock_set);
    a.clock_set = 0;
    px_app_key(&a, PX_OK); px_app_key(&a, PX_UP); px_app_key(&a, PX_HOME); assert(a.page == PX_MENU && !a.clock_set); /* Power bricht ab */
    a.page = PX_CLOCK; a.field = a.touched = 0;
    uint32_t was = shot_clock; shot_clock = 0; shot(&a, dir, "uhr-leer");
    unsigned seed = 7;
    for (int i = 0; i < 200000; ++i) { /* immer ein echtes Datum */
        seed = seed * 1103515245u + 12345u;
        a.page = PX_CLOCK;
        px_app_key(&a, (enum px_key)(1 + (seed >> 16) % 4));
        uint32_t s = px_date_join(&a.date);
        struct px_date d = px_date_split(s);
        for (int k = 0; k < PX_DT_FIELDS; ++k) assert(d.f[k] == a.date.f[k]);
        assert(px_date_plausible(s));
    }
    shot_clock = was;
    a.page = PX_SETTINGS; a.setting = PX_SETTINGS_COUNT - 1;
    px_app_key(&a, PX_OK); assert(a.page == PX_ABOUT && !a.roll);
    a.claude.here = 1; a.claude.page = PX_ABOUT; a.claude.came = 0;
    int end = px_about_end();
    for (int i = 0; i <= end; ++i) {
        a.claude.clock = i; a.roll = i;
        if (i % 90 == 0 || i == end) { char name[32]; snprintf(name, sizeof name, "ueber-%02d", (i + 89) / 90); shot(&a, dir, name); }
        else { px_app_render(&a, &in, fb); for (int k = 0; k < 64; ++k) assert(fb[PX_W * PX_H + k] == 0); }
    }
    a.roll = 0;
    for (int i = 1; i <= end; ++i) { px_about_step(&a); assert(a.roll == i); } /* jeder Schritt genau ein Pixel, nie eine Luecke */
    for (int i = 0; i < 100; ++i) px_about_step(&a);
    assert(a.roll == end); /* bleibt beim Dank stehen */
    px_app_key(&a, PX_DOWN); px_about_step(&a); assert(a.roll == end && !a.glide);
    px_app_key(&a, PX_UP); for (int i = 1; i <= 6; ++i) { px_about_step(&a); assert(a.roll == end - 4 * i); } /* schiebt, springt nicht */
    px_about_step(&a); assert(a.roll == end - 24 && a.hold); a.hold = 0;
    printf("Abspann %d s\n", end / PX_ABOUT_RATE);
    a.roll = 0;
    for (int i = 0; i < PX_CREDITS; ++i) assert(px_text_width(px_credits[i].text, px_credits[i].kind == 3 ? 3 : px_credits[i].kind == 2 ? 2 : 1) <= PX_W - 4);
    px_app_key(&a, PX_UP); px_about_step(&a); assert(!a.roll && !a.glide && a.hold);
    px_app_key(&a, PX_DOWN); for (int i = 0; i < 6; ++i) px_about_step(&a);
    assert(a.roll == PX_ABOUT_KEY); px_about_step(&a); assert(a.roll == PX_ABOUT_KEY + 1);
    px_app_key(&a, PX_LEFT); assert(a.page == PX_SETTINGS);
}

/* Interner Speicher gegen nachgebildeten NOR-Flash, vorbelegt mit Altdaten. */
static void test_intern(void) {
    static const struct px_flash f = {nor_read, nor_program, nor_erase};
    static struct px_int_entry list[PX_INT_SECTORS];
    static uint8_t data[PX_INT_FILE_MAX], back[PX_INT_FILE_MAX];
    for (size_t i = 0; i < sizeof nor; ++i) nor[i] = (uint8_t)(i * 7 + i / 4096);
    static uint8_t before[0x200000];
    memcpy(before, nor, sizeof nor);
    for (size_t i = 0; i < sizeof data; ++i) data[i] = (uint8_t)(i ^ i >> 8);
    assert(px_int_scan(&f, list) == 0);
    assert(px_int_save(&f, data, 50000) == 1 && px_int_save(&f, data, 4081) == 2 && px_int_save(&f, data, 100) == 3);
    assert(px_int_load(&f, 1, back, sizeof back) == 50000 && !memcmp(back, data, 50000));
    assert(px_int_load(&f, 2, back, sizeof back) == 4081 && !memcmp(back, data, 4081));
    assert(px_int_delete(&f, 2) && !px_int_load(&f, 2, back, sizeof back) && px_int_scan(&f, list) == 2);
    assert(px_int_save(&f, data + 1, 8000) == 4); /* fuellt die Luecke */
    assert(px_int_load(&f, 3, back, sizeof back) == 100 && px_int_load(&f, 4, back, sizeof back) == 8000);
    while (px_int_save(&f, data, 60000) > 0) {}
    assert(px_int_scan(&f, list) == PX_INT_MAX && px_int_save(&f, data, 60000) == 0);
    assert(px_int_load(&f, 1, back, sizeof back) == 50000 && !memcmp(back, data, 50000));
    assert(!memcmp(nor, before, PX_INT_START) && !memcmp(nor + PX_INT_END, before + PX_INT_END, sizeof nor - PX_INT_END));
}

static uint32_t noise_seed = 1;
static int noise(int amount) { noise_seed = noise_seed * 1103515245u + 12345u; return (int)((noise_seed >> 16) % (2 * amount + 1)) - amount; }

/* Nachgestellter Sensor: Szene in doppelter Aufloesung, ein Sensorpunkt = 2x2 Szenenpunkte, um (sx, sy)
 * halbe Sensorpunkte verschoben, mit Rauschen. */
static uint8_t scene[960 * 1280];
static void sensor(uint8_t *out, int sx, int sy, int amount) {
    for (int y = 0; y < 480; ++y)
        for (int x = 0; x < 640; ++x) {
            int v = 0;
            for (int j = 0; j < 4; ++j) {
                int X = 2 * x + sx + (j & 1), Y = 2 * y + sy + (j >> 1);
                X = X < 0 ? 0 : X > 1279 ? 1279 : X;
                Y = Y < 0 ? 0 : Y > 959 ? 959 : Y;
                v += scene[Y * 1280 + X];
            }
            out[y * 640 + x] = px_clip((v + 2) / 4 + noise(amount));
        }
}

static void make_scene(void) {
    for (int y = 0; y < 960; ++y)
        for (int x = 0; x < 1280; ++x) scene[y * 1280 + x] = 90;
    for (int n = 0; n < 2600; ++n) { /* viele kleine und grosse Rechtecke als Detail */
        noise_seed = noise_seed * 1103515245u + 12345u;
        unsigned r = noise_seed >> 8;
        noise_seed = noise_seed * 1103515245u + 12345u;
        unsigned q = noise_seed >> 8;
        int x = (int)(r % 1280), y = (int)(q % 960), w = 3 + (int)((r >> 11) % 26), h = 3 + (int)((q >> 11) % 26);
        for (int j = y; j < y + h && j < 960; ++j)
            for (int i = x; i < x + w && i < 1280; ++i) scene[j * 1280 + i] = (uint8_t)(30 + (r >> 4) % 200);
    }
}

static uint8_t set_nor[4096];
static int set_writes; /* Loeschvorgaenge */
static int set_cut = -1; /* Strom weg nach so vielen Bytes */
static int set_read(uint32_t a, void *b, size_t n) { assert(a >= PX_SET_ADDR && a + n <= PX_SET_ADDR + 4096); memcpy(b, set_nor + a - PX_SET_ADDR, n); return 0; }
static int set_prog(uint32_t a, const void *b, size_t n) {
    assert(a >= PX_SET_ADDR && a + n <= PX_SET_ADDR + 4096 && a / 256 == (a + n - 1) / 256);
    for (size_t i = 0; i < n; ++i) { if (set_cut >= 0 && set_cut-- == 0) return -1; set_nor[a - PX_SET_ADDR + i] &= ((const uint8_t *)b)[i]; }
    return 0;
}
static int set_wipe(uint32_t a) { assert(a == PX_SET_ADDR); ++set_writes; memset(set_nor, 0xff, sizeof set_nor); return 0; }

static void test_settings(void) {
    static const struct px_flash f = {set_read, set_prog, set_wipe};
    struct px_prefs p = {0}, q = {0};
    for (size_t i = 0; i < sizeof set_nor; ++i) set_nor[i] = (uint8_t)(i * 7); /* Altdaten */
    assert(!px_set_load(&f, &q) && !q.timer && !q.bright && !q.shots && !q.seen);
    p.timer = 3; p.zoom = 2; p.lapse = 1; p.bright = 2; p.color = 3; p.name[0] = 16; p.name[7] = 40; p.shots = 70000; p.seen = 81; p.memo = 9; p.snake = 31;
    assert(px_set_save(&f, &p) && set_writes == 1);
    assert(px_set_load(&f, &q) && !memcmp(&p, &q, sizeof p));
    assert(px_set_save(&f, &p) && set_writes == 1); /* unveraendert: kein Schreiben */
    /* Satz einer aelteren Version: nur Platz 0, ohne Pruefsumme dahinter */
    memset(set_nor + 26, 0xff, sizeof set_nor - 26);
    set_nor[10] ^= 1; /* Name beschaedigt: Kamera-Einstellungen bleiben, Rest Vorgabe */
    memset(&q, 0, sizeof q);
    assert(px_set_load(&f, &q) && q.timer == 3 && !q.bright && !q.name[0]);
    set_nor[10] ^= 1; set_nor[19] = set_nor[25] = 0xff; /* Satz von 0.9.2: noch keine Bestwerte */
    memset(&q, 0, sizeof q);
    assert(px_set_load(&f, &q) && q.color == 3 && q.shots == 70000 && !q.memo && !q.snake);
    memset(set_nor + 8, 0xff, 16); /* Satz von 0.6.1 */
    memset(&q, 0, sizeof q);
    assert(px_set_load(&f, &q) && q.zoom == 2 && !q.color && !q.name[0]);
    assert(px_set_save(&f, &p) && set_writes == 1 && set_nor[32] == 'P'); /* angehaengt statt geloescht */
    memset(&q, 0, sizeof q);
    assert(px_set_load(&f, &q) && !memcmp(&p, &q, sizeof p));
    memset(set_nor, 0xff, sizeof set_nor); set_writes = 0;
    for (int i = 0; i < 1000; ++i) { /* oft merken: selten loeschen, immer der letzte Stand */
        p.shots = (uint32_t)i;
        assert(px_set_save(&f, &p));
        memset(&q, 0, sizeof q);
        assert(px_set_load(&f, &q) && !memcmp(&p, &q, sizeof p));
    }
    assert(set_writes == 7);
    for (int cut = 0; cut < 33; ++cut) for (int slot = 1; slot < 128; slot += 9) { /* Strom weg mitten im Schreiben */
        memset(set_nor, 0xff, sizeof set_nor);
        for (int i = 0; i < slot; ++i) { p.shots = 100u + (uint32_t)i; assert(px_set_save(&f, &p)); }
        struct px_prefs old = p;
        p.shots = 5000; p.name[0] = 7; p.memo = 11; set_cut = cut;
        (void)px_set_save(&f, &p);
        set_cut = -1; memset(&q, 0, sizeof q);
        assert(px_set_load(&f, &q) && (!memcmp(&q, &old, sizeof q) || !memcmp(&q, &p, sizeof q)));
        assert(px_set_save(&f, &p) && px_set_load(&f, &q) && !memcmp(&p, &q, sizeof p)); /* danach geht es normal weiter */
        p = old;
    }
    memset(set_nor, 0, 8); memset(set_nor + 8, 0xff, sizeof set_nor - 8);
    memset(&q, 0, sizeof q);
    assert(!px_set_load(&f, &q) && !q.zoom); /* beschaedigt: ignorieren */
    _Static_assert(PX_SET_ADDR + 4096 <= PX_INT_START, "Einstellungen vor den Fotos");
}

static void test_enhance(void) {
    enum { N = 640 * 480, SW = 368, SH = 288 };
    static uint8_t a[N * 3 / 2], b[N * 3 / 2], crop[4][SW * SH], out[N];
    make_scene();

    /* Ausrichten: bekannte Verschiebungen (in halben Sensorpunkten) wiederfinden */
    static const int shift[4][2] = {{0, 0}, {7, -3}, {-12, 9}, {21, 14}};
    int off[4][2] = {{0, 0}};
    for (int k = 0; k < 4; ++k) {
        sensor(a, shift[k][0], shift[k][1], 6);
        px_cut(crop[k], a, 640, 160 - 24, 120 - 24, SW, SH);
        if (!k) continue;
        assert(px_align(crop[0], crop[k], SW, SH, &off[k][0], &off[k][1]));
        /* cur(x + off) = ref(x): die Szene ist um +shift gewandert, der Versatz also -shift/2 Punkte */
        assert(abs(off[k][0] + shift[k][0] * 2) <= 1 && abs(off[k][1] + shift[k][1] * 2) <= 1);
    }

    /* Normales Foto, dunkel und wackelig: 6 ausgerichtete Aufnahmen gegen 4 unausgerichtete */
    static const int shake[4][2] = {{0, 0}, {8, 4}, {-6, 10}, {12, -8}};
    static uint8_t clean[N], plain[N];
    sensor(clean, 0, 0, 0);
    sensor(a, 0, 0, 12);
    memcpy(plain, a, N);
    memcpy(out, a, N);
    for (int k = 1; k < 4; ++k) {
        int qx = 0, qy = 0;
        sensor(b, shake[k][0], shake[k][1], 12);
        assert(px_align(out, b, 640, 480, &qx, &qy));
        px_merge(out, b, 640, 480, px_round4(qx), px_round4(qy), k + 1, 36);
        px_merge(plain, b, 640, 480, 0, 0, k + 1, 36); /* zum Vergleich: ohne Ausrichten */
    }
    px_smooth(out, 640, 480, 1, 14);
    double e_old = 0, e_new = 0;
    for (int y = 16; y < 464; ++y)
        for (int x = 16; x < 624; ++x) {
            e_old += (plain[y * 640 + x] - clean[y * 640 + x]) * (plain[y * 640 + x] - clean[y * 640 + x]);
            e_new += (out[y * 640 + x] - clean[y * 640 + x]) * (out[y * 640 + x] - clean[y * 640 + x]);
        }
    printf("Dunkel Fehler: vorher %.0f, neu %.0f\n", e_old / (448 * 608), e_new / (448 * 608));
    assert(e_new < e_old * 0.6);

    assert(px_round4(6) == 2 && px_round4(-6) == -2 && px_round8(12) == 2 && px_round8(-12) == -2);
    /* weiche Grenze: nirgends ein Sprung, ab der Grenze keine Wirkung */
    for (int d = -60; d < 60; ++d) assert(abs(px_soft(d + 1, 40) - px_soft(d, 40)) <= 2);
    assert(px_soft(10, 40) == 10 && px_soft(39, 40) <= 2 && !px_soft(40, 40) && !px_soft(-200, 40));
    /* ein ganz anderes Bild wird beim Ausrichten abgelehnt */
    for (int i = 0; i < N; ++i) b[i] = (uint8_t)(noise(120) + 128);
    { int qx, qy; assert(!px_align(clean, b, 640, 480, &qx, &qy)); }
    /* Bewegung: stark abweichende Werte aendern nichts */
    memset(a, 50, 100); memset(b, 200, 100);
    px_merge(a, b, 10, 10, 0, 0, 2, 18);
    assert(a[0] == 50 && a[99] == 50);
    /* Glaetten: Rauschen weg, Kante bleibt */
    for (int y = 0; y < 8; ++y) for (int x = 0; x < 16; ++x) a[y * 16 + x] = (uint8_t)((x < 8 ? 60 : 160) + noise(3));
    px_smooth(a, 16, 8, 1, 14);
    for (int y = 1; y < 7; ++y) for (int x = 1; x < 15; ++x) assert(abs(a[y * 16 + x] - (x < 8 ? 60 : 160)) <= 3);
    /* dunkel und flau -> heller und mit mehr Kontrast, Reihenfolge bleibt */
    for (int i = 0; i < N; ++i) a[i] = (uint8_t)(20 + i % 60);
    px_levels(a, N);
    assert(px_mean(a, N) > 62 && a[59] - a[0] > 70); /* vorher im Mittel 49 */
    for (int i = 1; i < 60; ++i) assert(a[i] >= a[i - 1]);
    /* schon voll ausgesteuert -> kaum veraendert */
    for (int i = 0; i < N; ++i) a[i] = (uint8_t)(i % 256);
    px_levels(a, N);
    for (int i = 0; i < 256; ++i) assert(abs(a[i] - i) <= 12);
    /* einfarbig schwarz: kein Absturz, bleibt dunkel */
    memset(a, 0, N); px_levels(a, N); assert(a[0] == 0);

    uint8_t vu[3] = {128, 168, 0};
    px_saturate(vu, 3);
    assert(vu[0] == 128 && vu[1] == 173 && vu[2] == 0);

    /* Kante wird steiler, Flaeche und leichtes Rauschen bleiben */
    for (int y = 0; y < 8; ++y) for (int x = 0; x < 16; ++x) a[y * 16 + x] = x < 8 ? 80 : 160;
    a[3 * 16 + 3] = 82;
    px_sharpen(a, 16, 8, 4);
    assert(a[4 * 16 + 7] < 80 && a[4 * 16 + 8] > 160 && a[4 * 16 + 3] == 80 && a[3 * 16 + 3] == 82);
    assert(a[4 * 16 + 7] >= 48 && a[4 * 16 + 8] <= 192);
}

/* Der kleine Claude: jede Szene auf jeder Seite zeichnen, Stoerregel, Ereignisse. */
/* Streifen: nach jeder Aenderung muss das Display genau das Bild zeigen, und nur geaenderte Zeilen (plus kleine Luecken) gehen raus. */
static void test_bands(void) {
    static uint16_t a[PX_W * PX_H] __attribute__((aligned(32))), shown[PX_W * PX_H] __attribute__((aligned(32))), lcd[PX_W * PX_H];
    struct px_band b[PX_BANDS];
    uint32_t r = 99;
    int n = px_bands(a, shown, 1, b);
    assert(n == 1 && b[0].first == 0 && b[0].rows == PX_H);
    assert(px_bands(a, shown, 0, b) == 0);
    for (int round = 0; round < 20000; ++round) {
        int changes = round % 12, rows = 0;
        for (int i = 0; i < changes; ++i) {
            r ^= r << 13; r ^= r >> 17; r ^= r << 5;
            a[r % (PX_W * PX_H)] = (uint16_t)(r >> 16);
        }
        n = px_bands(a, shown, 0, b);
        assert(n <= PX_BANDS && (changes || !n));
        for (int i = 0; i < n; ++i) {
            assert(!(b[i].first & 1) && !(b[i].rows & 1) && b[i].rows > 0 && b[i].first + b[i].rows <= PX_H);
            assert(!i || b[i].first > b[i - 1].first + b[i - 1].rows);
            rows += b[i].rows;
            memcpy(lcd + b[i].first * PX_W, shown + b[i].first * PX_W, (size_t)b[i].rows * PX_W * 2);
        }
        assert(!memcmp(lcd, a, sizeof a) && !memcmp(shown, a, sizeof a));
        if (changes == 1) assert(rows <= 2);
    }
}

/* Oberflaeche ueber dem Livebild: genau dasselbe Ergebnis wie die alte Rechnung Pixel fuer Pixel. */
static void old_overlay(const uint16_t *ov, uint8_t *luma, uint8_t *vu, unsigned pitch) {
    for (unsigned y = 0; y < PX_H; ++y)
        for (unsigned x = 0; x < PX_W; ++x) {
            uint16_t c = ov[y * PX_W + x];
            if (c == PX_KEY) continue;
            int r = (c >> 11) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3;
            luma[y * pitch + x] = (uint8_t)((77 * r + 150 * g + 29 * b) >> 8);
            if ((x & 1) || (y & 1)) continue;
            int u = 128 + ((-43 * r - 85 * g + 128 * b) >> 8), v = 128 + ((128 * r - 107 * g - 21 * b) >> 8);
            vu[y / 2 * pitch + x] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
            vu[y / 2 * pitch + x + 1] = (uint8_t)(u < 0 ? 0 : u > 255 ? 255 : u);
        }
}
static void test_overlay(void) {
    static uint8_t one[224 * PX_H * 3 / 2], two[224 * PX_H * 3 / 2];
    struct px_app a;
    struct px_info in = {0};
    px_app_init(&a);
    a.page = PX_CAMERA; a.claude.page = PX_CAMERA;
    for (int scene = 0; scene < PX_CL_COUNT + 20; ++scene) {
        px_camera_overlay(fb, &in);
        a.claude.scene = scene % PX_CL_COUNT; a.claude.t = 30; a.bright = scene & 3;
        px_claude_draw(&a, &in, fb);
        uint32_t r = (uint32_t)scene * 7919u + 1;
        if (scene >= PX_CL_COUNT) for (int i = 0; i < 9000; ++i) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; fb[r % (PX_W * PX_H)] = r & 1u << 30 ? PX_KEY : (uint16_t)(r >> 8); }
        for (size_t i = 0; i < sizeof one; ++i) one[i] = two[i] = (uint8_t)(i * 31 + i / 224);
        old_overlay(fb, one, one + 224 * PX_H, 224);
        px_ov_set(fb);
        px_ov_apply(two, two + 224 * PX_H, 224);
        assert(!memcmp(one, two, sizeof one));
    }
}

/* Akku-Messung: Ablauf der Phasen, Rueckfragen, Ende bei leerem Akku oder kaputter Karte, Zeilenformat. */
static void test_measure(const char *dir) {
    struct px_app a;
    struct px_meas m;
    px_app_init(&a); a.page = PX_BATTERY;
    px_app_key(&a, PX_OK); assert(a.meas.ask && !a.meas.on); shot(&a, dir, "akku-1-frage");
    px_app_key(&a, PX_LEFT); assert(!a.meas.ask && !a.meas.request && a.page == PX_BATTERY);
    px_app_key(&a, PX_OK); px_app_key(&a, PX_OK); assert(a.meas.request && !a.meas.ask);
    px_me_begin(&a.meas, 0); assert(a.meas.on && !a.meas.request);
    int rows = 0, seen[4] = {0};
    for (int i = 0; i < 3 * PX_ME_PHASE_S; ++i) { ++seen[px_me_phase(&a.meas)]; assert(px_me_light(&a.meas) == (px_me_phase(&a.meas) == PX_ME_DARK ? 3 : 0)); rows += px_me_second(&a.meas); }
    assert(rows == 3 * PX_ME_PHASE_S / PX_ME_EVERY_S && seen[0] == PX_ME_PHASE_S && seen[1] == PX_ME_PHASE_S && seen[2] == PX_ME_PHASE_S && !seen[3]);
    a.meas.s = 2 * PX_ME_PHASE_S + 5; assert(px_me_camera(&a.meas));
    a.page = PX_CAMERA; px_app_key(&a, PX_OK); /* Ausloeser macht waehrend der Messung kein Foto, sondern fragt */
    assert(!a.shutter && a.page == PX_BATTERY && a.meas.ask && !px_me_camera(&a.meas)); a.meas.s = 5025; shot(&a, dir, "akku-2-beenden");
    for (int i = 0; i < 10; ++i) (void)px_me_second(&a.meas);
    assert(!a.meas.ask && a.meas.on); shot(&a, dir, "akku-3-laeuft"); /* keine Antwort: laeuft weiter */
    px_app_key(&a, PX_HOME); assert(a.meas.ask && a.page == PX_BATTERY);
    px_app_key(&a, PX_OK); assert(!a.meas.on && a.meas.note); shot(&a, dir, "akku-4-beendet");
    px_app_key(&a, PX_LEFT); assert(a.page == PX_SETTINGS && !a.meas.note);
    px_me_begin(&m, 0);
    assert(!px_me_check(&m, 1, 3400, 1) && !px_me_check(&m, 1, 3390, 1) && !px_me_check(&m, 1, 3401, 1)); /* ein Ausreisser zaehlt nicht */
    assert(!px_me_check(&m, 1, 3400, 1) && !px_me_check(&m, 0, 3000, 1)); /* ungueltig zaehlt nicht */
    assert(!px_me_check(&m, 1, 3400, 1) && !px_me_check(&m, 1, 3400, 1) && px_me_check(&m, 1, 3400, 1) && !m.on);
    px_me_begin(&m, 0); assert(!px_me_check(&m, 1, 3900, 0) && !px_me_check(&m, 1, 3900, 0) && m.on && !px_me_check(&m, 1, 3900, 0) && !m.on);
    px_me_begin(&m, 1); for (int i = 0; i < 9; ++i) assert(!px_me_check(&m, 1, 3300, 1)); /* beim Laden nie ausschalten */
    assert(m.on && px_me_phase(&m) == PX_ME_CHARGE);
    char line[PX_ME_LINE + 8]; struct px_me_sample v = {4294967295u, 0xffffffffu, {0}, {0}};
    memset(line, 0x7f, sizeof line); memset(v.adc, 0xff, sizeof v.adc); for (int i = 0; i < PX_ME_PM; ++i) v.pm[i] = 255;
    m.s = 4294967295u; int n = px_me_row(line, &m, &v); assert(n < PX_ME_LINE && line[n] == 0 && line[n + 1] == 0x7f);
    v = (struct px_me_sample){3912, 0x245, {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}, {6, 0xe0, -1}}; m.charge = 0; m.s = 21;
    px_me_row(line, &m, &v); assert(!strcmp(line, "21;H;3912;245;1;2;3;4;5;6;7;8;9;10;11;12;6;e0;-;0;0;0;0;0;0;0;0;0;0;0\r\n"));
}

/* Kamera-Oberflaeche ueber einem Testbild (640x480, RGB, als PPM), jede Lage als Bild; Kamerabild einpassen. */
static uint8_t scene_rgb[640 * 480 * 3];
static int have_scene;
static void camera_shot(const struct px_info *in, const char *dir, const char *name, int review) {
    static uint8_t raw[640 * 480 * 3 / 2], view[224 * PX_H * 3 / 2 + 64];
    char path[512];
    for (int y = 0; y < 480; ++y) for (int x = 0; x < 640; ++x) {
        const uint8_t *p = scene_rgb + (y * 640 + x) * 3; int c = have_scene ? 0 : (x ^ y) & 255, R = p[0] + c, G = p[1] + c, B = p[2] + c;
        raw[y * 640 + x] = (uint8_t)((77 * R + 150 * G + 29 * B) >> 8);
        if ((x | y) & 1) continue;
        int u = 128 + ((-43 * R - 85 * G + 128 * B) >> 8), v = 128 + ((128 * R - 107 * G - 21 * B) >> 8);
        raw[640 * 480 + y / 2 * 640 + x] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); raw[640 * 480 + y / 2 * 640 + x + 1] = (uint8_t)(u < 0 ? 0 : u > 255 ? 255 : u);
    }
    memset(view, 0, sizeof view); memset(view + 224 * PX_H * 3 / 2, 0xa5, 64);
    struct px_nv to = {view, view + 224 * PX_H, 224};
    if (review) {
        px_review_frame(fb, review == 1 ? "GESPEICHERT PX000123" : "KARTE VOLL?", review == 2);
        px_view_scale(to, PX_REVIEW_X, PX_REVIEW_Y, PX_REVIEW_W, PX_REVIEW_H, raw, raw + 640 * 480, 640, 640, 480);
    } else { /* wie die Kamera: Farbe direkt hinter 164 Zeilen, dann auseinanderziehen */
        struct px_nv tight = {view, view + 224 * PX_VIEW_H, 224};
        px_view_scale(tight, 0, 0, PX_W, PX_VIEW_H, raw, raw + 640 * 480, 640, 640, 480);
        px_view_open(view, view + 224 * PX_H, 224);
        for (int i = 0; i < 224 * (PX_H - PX_VIEW_H); ++i) assert(view[224 * PX_VIEW_H + i] == 0);
        px_camera_overlay(fb, in);
    }
    px_ov_set(fb); px_ov_apply(to.luma, to.vu, 224);
    for (int i = 0; i < 64; ++i) assert(view[224 * PX_H * 3 / 2 + i] == 0xa5 && fb[PX_W * PX_H + i] == 0);
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE *f = fopen(path, "wb"); assert(f); fprintf(f, "P6 %d %d 255\n", PX_W, PX_H);
    for (int y = 0; y < PX_H; ++y) for (int x = 0; x < PX_W; ++x) {
        int l = view[y * 224 + x], v = to.vu[y / 2 * 224 + (x & ~1)] - 128, u = to.vu[y / 2 * 224 + (x | 1)] - 128;
        int c[3] = {l + 359 * v / 256, l - (88 * u + 183 * v) / 256, l + 454 * u / 256};
        for (int k = 0; k < 3; ++k) fputc(c[k] < 0 ? 0 : c[k] > 255 ? 255 : c[k], f);
    }
    fclose(f);
}
static void camera_shot_page(const struct px_app *a, const struct px_info *in, const char *dir, const char *name) {
    char path[512]; snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    px_app_render(a, in, fb);
    for (int i = 0; i < 64; ++i) assert(fb[PX_W * PX_H + i] == 0);
    FILE *f = fopen(path, "wb"); assert(f);
    fprintf(f, "P6 %d %d 255\n", PX_W, PX_H);
    for (int i = 0; i < PX_W * PX_H; ++i) { fputc((fb[i] >> 11) << 3, f); fputc(((fb[i] >> 5) & 63) << 2, f); fputc((fb[i] & 31) << 3, f); }
    fclose(f);
}
/* Spielt die echte Messung ab: von vorn und mit Einschalten zu jeder fuenften Minute. */
static void test_battery_time(void) {
    const int n = sizeof battery_run / sizeof *battery_run;
    for (int from = 0; from < n - 5; from += 5) {
        struct px_rest r = {0};
        int worst = 0, jumps = 0, shown = 0, dir = 0, turns = 0, first = 0;
        for (int s = from * 60; s < BATTERY_RUN_S; ++s) {
            const uint16_t *v = battery_run[s / 60 < n ? s / 60 : n - 1];
            px_rest_second(&r, v[1], px_rest_load(v[0] == 1 ? 3 : 0, v[0] == 2), 0);
            int left = (BATTERY_RUN_S - s) / 60, off = r.left / 3840 - left;
            assert(r.shown >= 1 && r.shown <= 125 && r.level >= 0 && r.level <= 5);
            if (s == from * 60 + 60) first = off;
            if (s >= from * 60 + 300 && abs(off) > abs(worst)) worst = off;
            if (r.shown != shown) { int d = r.shown > shown ? 1 : -1; if (dir && d != dir) ++turns; dir = d; ++jumps; shown = r.shown; }
        }
        printf("akku ab %3d min: nach 1 min %+d, spaeter hoechstens %+d min daneben, %d Wechsel, %d hin und her\n", from, first, worst, jumps, turns);
        assert(abs(worst) <= 12 && r.level == 0 && r.shown == 1);
    }
    struct px_rest r = {0};
    assert(!px_rest_second(&r, 0, 0, 0) && !r.shown);
    px_rest_second(&r, 4100, 0, 0); assert(r.shown == 120 && r.level == 5);
    for (int i = 0; i < 100; ++i) px_rest_second(&r, 0, 0, 0); /* kein Messwert: zaehlt weiter */
    assert(r.left < 120 * 3840);
    for (int i = 0; i < 9; ++i) px_rest_second(&r, 3420, 0, 0); /* kurzer Einbruch zaehlt nicht, ein langer sofort */
    assert(r.level >= 4);
    px_rest_second(&r, 3420, 0, 0); assert(!r.level && r.shown == 1);
    assert(px_rest_second(&r, 4100, 0, 1) && !r.shown && !r.age);
    for (int mv = 0; mv < 5000; ++mv) assert(px_rest_curve(mv) <= px_rest_curve(mv + 1));
}
static void test_camera(const char *dir, const char *scene) {
    FILE *f = scene ? fopen(scene, "rb") : 0;
    if (f) { fseek(f, -(long)sizeof scene_rgb, SEEK_END); have_scene = fread(scene_rgb, 1, sizeof scene_rgb, f) == sizeof scene_rgb; fclose(f); }
    struct px_info in = {0};
    struct px_app a;
    in.battery_valid = 1; in.battery_level = 4;
    in.help = 1; camera_shot(&in, dir, "kam-1-hilfe", 0);
    in.video = 1; camera_shot(&in, dir, "kam-2-hilfe-video", 0);
    in.video = 2; in.lapse = 1; camera_shot(&in, dir, "kam-3-hilfe-raffer", 0);
    in.help = 0; in.video = 0; camera_shot(&in, dir, "kam-4-foto", 0);
    in.timer = 3; in.zoom = 2; in.external_power = 1; camera_shot(&in, dir, "kam-5-serie-zoom", 0);
    in.external_power = 0; in.battery_level = 1; in.timer = 2; in.countdown = 10; camera_shot(&in, dir, "kam-6-countdown", 0);
    in.countdown = 0; in.camera_message = "BITTE STILLHALTEN..."; camera_shot(&in, dir, "kam-7-meldung", 0);
    in.camera_message = 0; camera_shot(&in, dir, "kam-8-gespeichert", 1); camera_shot(&in, dir, "kam-9-fehler", 2);
    in.video = 1; in.timer = in.zoom = 0; in.recording = 1; in.record_s = 84; in.battery_level = 3; camera_shot(&in, dir, "kam-a-video", 0);
    in.video = 2; in.lapse_frames = 1234; camera_shot(&in, dir, "kam-b-raffer", 0);
    in.recording = 0; in.battery_valid = 0; camera_shot(&in, dir, "kam-c-raffer-bereit", 0);
    /* Hilfe: beim Oeffnen und beim ersten Besuch je Modus, jede andere Taste raeumt sie weg */
    px_app_init(&a);
    px_app_key(&a, PX_OK); assert(a.page == PX_CAMERA && a.help == PX_HELP_STEPS);
    px_app_key(&a, PX_UP); assert(!a.help && a.timer == 1);
    px_app_key(&a, PX_RIGHT); assert(a.video == 1 && a.help);
    px_app_key(&a, PX_LEFT); assert(!a.video && !a.help);
    px_app_key(&a, PX_RIGHT); assert(!a.help);
    px_app_key(&a, PX_RIGHT); assert(a.video == 2 && a.help);
    px_app_key(&a, PX_OK); assert(a.shutter && !a.help);
    a.shutter = 0; a.recording = 1; px_app_key(&a, PX_LEFT); assert(a.video == 2);
    a.recording = 0; for (int i = 0; i < 3; ++i) px_app_key(&a, PX_LEFT);
    assert(a.page == PX_MENU);
}

/* Rechtecke: gleiches Ergebnis wie Pixel fuer Pixel, auch schief und ausserhalb. */
/* Videos lesen: eigenes Format, Aufbau der Originalfirmware, kaputte Dateien ohne Endlosschleife oder Lesen daneben. */
static uint8_t avi[8192];
static uint32_t avi_size;
static int avi_read(void *ctx, uint32_t at, void *buffer, uint32_t length) {
    (void)ctx;
    if (at > avi_size || length > avi_size - at) return 1;
    memcpy(buffer, avi + at, length);
    return 0;
}
static void avi_put(const char *tag, uint32_t size) { px_tag(avi + avi_size, tag); px_le32(avi + avi_size + 4, size); avi_size += 8 + size + (size & 1); }
static void test_avi(void) {
    uint32_t usec = 0, bytes = 0, at;
    px_avi_header(avi, 320, 240, 2, 80842, 101, 0, 1);
    avi_size = PX_AVI_HEADER;
    avi_put("00dc", 101); avi_put("00dc", 50); avi_put("idx1", 32);
    px_avi_index(avi + avi_size - 32, 4, 101);
    at = px_avi_movi(avi_read, 0, &usec);
    assert(at == PX_AVI_HEADER && usec == 80842);
    assert(px_avi_next(avi_read, 0, &at, &bytes) == PX_AVI_HEADER + 8 && bytes == 101);
    assert(px_avi_next(avi_read, 0, &at, &bytes) == PX_AVI_HEADER + 8 + 102 + 8 && bytes == 50); /* ungerade Laenge aufgefuellt */
    assert(!px_avi_next(avi_read, 0, &at, &bytes));
    /* wie MOV00000.AVI: Fuellblock vor movi und darin, Ton zwischen den Bildern */
    avi_size = 212; avi_put("JUNK", 2000);
    px_tag(avi + avi_size, "LIST"); px_le32(avi + avi_size + 4, 3000); px_tag(avi + avi_size + 8, "movi"); avi_size += 12;
    uint32_t first = avi_size;
    avi_put("JUNK", 700); uint32_t one = avi_size + 8; avi_put("00dc", 300); avi_put("01wb", 200); uint32_t two = avi_size + 8; avi_put("00dc", 504);
    at = px_avi_movi(avi_read, 0, &usec);
    assert(at == first);
    assert(px_avi_next(avi_read, 0, &at, &bytes) == one && bytes == 300);
    assert(px_avi_next(avi_read, 0, &at, &bytes) == two && bytes == 504 && !px_avi_next(avi_read, 0, &at, &bytes));
    for (int round = 0; round < 20000; ++round) { /* Muell */
        for (int i = 0; i < 6; ++i) avi[rand() % 260] = (uint8_t)rand();
        if (round % 50 == 0) px_avi_header(avi, 320, 240, 2, 80842, 101, 0, 1);
        if ((at = px_avi_movi(avi_read, 0, 0)) != 0) for (int i = 0; i < 100 && px_avi_next(avi_read, 0, &at, &bytes); ++i) {}
    }
}

/* Umrechnung der Fotos: genau dasselbe Ergebnis wie die alte Rechnung Punkt fuer Punkt; Vorschaubild ohne Fehlgriff daneben. */
static void test_nv(void) {
    enum { PITCH = 224 };
    uint8_t *nv = malloc(PITCH * PX_FULL_H * 3 / 2); /* genau so gross wie auf der Kamera, ASan passt auf */
    static uint16_t got[PX_W * PX_FULL_H];
    uint16_t *thumb = malloc(PX_THUMB_W * PX_THUMB_H * 2);
    for (int round = 0; round < 6; ++round) {
        for (int i = 0; i < PITCH * PX_FULL_H * 3 / 2; ++i) nv[i] = round == 0 ? 128 : round == 1 ? 255 : (uint8_t)rand();
        px_nv_full(nv, PITCH, got);
        const uint8_t *vu = nv + PITCH * PX_FULL_H;
        for (int y = 0; y < PX_FULL_H; ++y)
            for (int x = 0; x < PX_W; ++x) {
                int l = nv[y * PITCH + x], v = vu[y / 2 * PITCH + (x & ~1)] - 128, u = vu[y / 2 * PITCH + (x | 1)] - 128;
                assert(got[y * PX_W + x] == PX_RGB(px_clamp8(l + (359 * v >> 8)), px_clamp8(l - ((88 * u + 183 * v) >> 8)), px_clamp8(l + (454 * u >> 8))));
            }
        px_nv_thumb(nv, PITCH, thumb);
        if (round < 1) for (int i = 0; i < PX_THUMB_W * PX_THUMB_H; ++i) assert(thumb[i] == PX_RGB(128, 128, 128));
    }
    free(nv); free(thumb);
}

static void test_rect(void) {
    static uint16_t a[PX_W * PX_H + 64], b[PX_W * PX_H + 64];
    uint32_t r = 5;
    for (int n = 0; n < 20000; ++n) {
        int v[4];
        for (int i = 0; i < 4; ++i) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; v[i] = (int)(r >> 8) % 260 - 20; }
        px_rect(a, v[0], v[1], v[2] / (1 + n % 9), v[3] / (1 + n % 5), (uint16_t)r);
        for (int y = v[1]; y < v[1] + v[3] / (1 + n % 5); ++y)
            for (int x = v[0]; x < v[0] + v[2] / (1 + n % 9); ++x) if (x >= 0 && y >= 0 && x < PX_W && y < PX_H) b[y * PX_W + x] = (uint16_t)r;
        assert(n % 50 || !memcmp(a, b, sizeof a));
    }
    assert(!memcmp(a, b, sizeof a));
}

static void test_claude(const char *dir) {
    struct px_app a;
    struct px_info in = {0};
    in.build_id = in.build_date = "TEST"; in.sd_format = "FAT32";
    px_app_init(&a);
    for (int page = 0; page <= PX_BOOT; ++page)
        for (int scene = 0; scene < PX_CL_COUNT; ++scene)
            for (int t = 0; t < 160; ++t) {
                a.page = (enum px_page)page;
                a.claude.scene = scene; a.claude.t = t; a.claude.clock = t * 7; a.claude.chased = t & 1; a.claude.miss = t >> 1 & 1;
                a.claude.page = page; a.claude.here = t % 7 != 0; a.claude.usb = page == PX_USB; a.claude.came = t & 4 ? 0 : t * 7 - t; /* lange da oder gerade gekommen */
                a.claude.kind = t % PX_KIND_COUNT; a.claude.last = t * 3 % PX_CL_COUNT; a.claude.last_t = t - 40; a.claude.from = t % 2 ? 230 : 60;
                a.claude.floor = t % 3 ? 0 : 132 + t % 33; a.claude.rng = (uint32_t)t * 977u;
                a.claude.shots = 1000; a.claude.idle = t * 20; a.claude.startle = t % 5;
                a.bright = t % 4; a.usb_on = page == PX_USB;
                in.external_power = t >> 3 & 1; in.battery_valid = 1; in.battery_level = t % 6; in.countdown = t % 11;
                in.anim = t % (PX_MASCOT_END + 1);
                a.claude.meet = page == PX_SETTINGS && (t & 2) ? 1 + scene * 160 / PX_CL_COUNT * 2 + t : 0; a.claude.gone = t % 5 ? 0 : t / 4;
                a.claude.si_x = 60 + t; a.claude.si_y = 80 + t % 17; a.claude.note_x = 122 + t;
                px_app_render(&a, &in, fb);
                for (int i = 0; i < 64; ++i) assert(fb[PX_W * PX_H + i] == 0);
            }
    /* Nach einiger Zeit kommt er ins Menue; eine Taste vertreibt ihn fuer 30 s und wirkt trotzdem. */
    px_app_init(&a);
    a.claude.page = PX_MENU;
    memset(&in, 0, sizeof in);
    int steps = 0;
    while (a.claude.scene == PX_CL_NONE && steps < 6000) { px_claude_step(&a, &in); ++steps; a.claude.idle = 0; }
    assert(steps >= 2400 && steps <= 4800 && px_is_visit(a.claude.scene));
    px_claude_key(&a, PX_RIGHT); px_app_key(&a, PX_RIGHT);
    assert(a.claude.scene == PX_CL_LEAVE && a.focus == 1 && a.claude.quiet == PX_QUIET);
    for (int i = 0; i < PX_QUIET - 1; ++i) { px_claude_step(&a, &in); assert(!px_is_visit(a.claude.scene)); }
    /* Ohne Taste schlaeft er ein, eine Taste weckt ihn. */
    for (int i = 0; i < PX_SLEEP_AFTER + 200; ++i) px_claude_step(&a, &in);
    assert(a.claude.scene == PX_CL_SLEEP);
    px_claude_key(&a, PX_UP);
    assert(a.claude.scene == PX_CL_STARTLE);
    /* Geheime Tastenfolge: Tanz. */
    px_app_init(&a);
    static const enum px_key code[8] = {PX_UP, PX_UP, PX_DOWN, PX_DOWN, PX_LEFT, PX_RIGHT, PX_LEFT, PX_RIGHT};
    for (int i = 0; i < 8; ++i) { px_claude_key(&a, code[i]); px_app_key(&a, code[i]); }
    assert(a.claude.scene == PX_CL_DANCE && a.page == PX_MENU);
    /* Fotos zaehlen, Loeschen, Countdown, Zeitraffer, Verabschieden. */
    a.page = PX_CAMERA; a.claude.page = PX_CAMERA; a.claude.scene = PX_CL_NONE;
    px_claude_photo(&a, 0); assert(a.claude.shots == 1);
    px_claude_photo(&a, 1); assert(a.claude.shots == 4);
    int saw[5] = {0}; /* bei etwa jedem dritten Ereignis ist er dabei */
    for (int i = 0; i < 3000; ++i) {
        a.claude.scene = PX_CL_NONE; px_claude_photo(&a, 0); saw[0] += a.claude.scene == PX_CL_HAPPY;
        a.claude.scene = PX_CL_NONE; px_claude_photo(&a, 1); saw[1] += a.claude.scene == PX_CL_DIZZY;
        a.claude.scene = PX_CL_NONE; px_claude_deleted(&a); saw[2] += a.claude.scene == PX_CL_TRASH;
        a.claude.scene = PX_CL_NONE;
        in.countdown = 3; px_claude_step(&a, &in); int pose = a.claude.scene == PX_CL_POSE; saw[3] += pose;
        in.countdown = 2; px_claude_step(&a, &in); assert(pose == (a.claude.scene == PX_CL_POSE)); /* einmal entschieden */
        in.countdown = 0; px_claude_step(&a, &in); assert(a.claude.scene != PX_CL_POSE);
        a.claude.scene = PX_CL_NONE;
        a.video = 2; a.recording = 1; px_claude_step(&a, &in); saw[4] += a.claude.scene == PX_CL_GLASS;
        a.recording = 0; px_claude_step(&a, &in); assert(a.claude.scene != PX_CL_GLASS);
    }
    for (int i = 0; i < 5; ++i) assert(saw[i] > 850 && saw[i] < 1150);
    in.bye = 3; px_claude_step(&a, &in); assert(a.claude.scene != PX_CL_BYE); /* kurzer Druck = nur Menue */
    in.bye = 8; px_claude_step(&a, &in); assert(a.claude.scene == PX_CL_BYE);
    in.bye = 0; px_claude_step(&a, &in); assert(a.claude.scene != PX_CL_BYE);
    /* Menuewechsel: draussen etwa jedes dritte Mal, in den Optionen und Unterseiten immer. */
    px_app_init(&a);
    memset(&in, 0, sizeof in);
    int came = 0;
    for (int i = 0; i < 3000; ++i) {
        a.page = PX_SNAKE; px_claude_step(&a, &in);
        a.page = i & 1 ? PX_MENU : PX_GALLERY; in.gallery_state = PX_GAL_OK;
        a.claude.quiet = 0;
        for (int k = 0; k < 60; ++k) px_claude_step(&a, &in);
        came += px_is_visit(a.claude.scene);
        a.claude.idle = 0; a.claude.party = 0;
        static const enum px_page home[8] = {PX_SETTINGS, PX_SYSINFO, PX_LIFEBOAT, PX_BATTERY, PX_STORAGE, PX_USB, PX_DISPLAY, PX_NAME};
        a.page = home[i % 8]; px_claude_step(&a, &in); assert(a.claude.here);
    }
    assert(came > 850 && came < 1150);
    /* Silicon: etwa jedes zehnte Oeffnen der Optionen, danach 30 s nicht. */
    px_app_init(&a);
    int meets = 0;
    for (int i = 0; i < 6000; ++i) {
        a.page = PX_MENU; px_claude_step(&a, &in);
        a.claude.rest = 0;
        a.page = PX_SETTINGS; px_claude_step(&a, &in); meets += a.claude.due;
    }
    assert(meets > 500 && meets < 700);
    px_app_init(&a);
    a.page = PX_SETTINGS; in.anim = 0; px_claude_step(&a, &in);
    a.claude.due = 0;
    for (int i = 0; i < 5; ++i) { px_claude_key(&a, PX_RIGHT); px_app_key(&a, PX_RIGHT); }
    assert(a.claude.due && a.page == PX_SETTINGS);
    for (int cut = 0; cut <= 340; cut += 7) { /* laeuft durch oder wird an jeder Stelle gestoert: springt nie */
        a.claude.due = 1; a.claude.rest = 0; a.claude.idle = 0; in.anim = 96;
        for (int i = 0; i < 19; ++i) { px_claude_step(&a, &in); assert(!a.claude.meet); }
        int n = 0, x = PX_W + 4, note = PX_W;
        do {
            px_claude_step(&a, &in);
            if (cut < 330 && n == cut) px_claude_key(&a, PX_DOWN);
            if (!a.claude.meet) break;
            assert(px_si_x(&a.claude) - x <= 14 && x - px_si_x(&a.claude) <= 14 && px_note_x(&a.claude) - note <= 10 && note - px_note_x(&a.claude) <= 10);
            x = px_si_x(&a.claude); note = px_note_x(&a.claude);
            if (cut == 336 && dir && n % 2 == 0) { char f[300]; snprintf(f, sizeof f, "silicon%03d", n / 2); shot_anim = 100; shot(&a, dir, f); shot_anim = 0; }
        } while (++n < 400);
        assert(n < 320 && x >= PX_W - 14 && note >= PX_W - 10 && (a.claude.rest == PX_SI_REST));
        if (cut == 0) { /* Pause: auch beim erneuten Oeffnen kommt er nicht */
            for (int i = 0; i < PX_SI_REST - 2; ++i) { a.page = i & 1 ? PX_SETTINGS : PX_MENU; px_claude_step(&a, &in); assert(!a.claude.due); }
            a.page = PX_SETTINGS; px_claude_step(&a, &in);
        }
    }
    /* Lampe ueber dem Livebild: keine Mischfarben aus der Durchsicht-Farbe (war pink). */
    px_rect(fb, 0, 0, PX_W, PX_H, PX_KEY);
    px_blend(fb, 10, 10, 40, 40, PX_AMBER, 1);
    for (int i = 0; i < PX_W * PX_H; ++i) assert(fb[i] == PX_KEY || fb[i] == PX_AMBER);
    /* Jeder Besuch laeuft durch und endet draussen; nie zweimal dasselbe hintereinander. */
    px_app_init(&a);
    memset(&in, 0, sizeof in);
    for (int i = 0, kinds = 0; i < 40; ++i) {
        int before = a.claude.kind, n = 0;
        px_visit_start(&a.claude, 0);
        assert(a.claude.kind != before);
        kinds |= 1 << a.claude.kind;
        while (a.claude.scene != PX_CL_NONE && ++n < 400) { a.claude.idle = 0; px_claude_step(&a, &in); }
        assert(n < 200 && (i < 39 || kinds == (1 << PX_KIND_COUNT) - 1));
    }
    /* Er springt nie: zufaellige Tasten, Seiten und Ereignisse; verschwinden darf er nur ausserhalb des Bildes. */
    px_app_init(&a);
    uint32_t r = 12345;
    memset(&in, 0, sizeof in);
    for (long i = 0; i < 400000; ++i) {
        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
        struct px_claude before = a.claude;
        int roll = (int)(r % 1000u);
        if (roll < 3) { static const enum px_page pages[5] = {PX_MENU, PX_CAMERA, PX_GALLERY, PX_STORAGE, PX_SYSINFO}; a.page = pages[(r >> 12) % 5u]; }
        else if (roll < 6) px_claude_key(&a, (enum px_key)(1 + (r >> 12) % 6u));
        else if (roll == 6) px_claude_photo(&a, (int)(r >> 12 & 1));
        else if (roll == 7) px_claude_deleted(&a);
        else if (roll == 8) in.countdown = a.page == PX_CAMERA ? (int)((r >> 12) % 4u) : 0;
        else if (roll == 9) { a.video = 2; a.recording = a.page == PX_CAMERA && (r >> 12 & 1); }
        else if (roll == 10) in.sd_state = r >> 12 & 1 ? PX_SD_NONE : PX_SD_OK;
        px_claude_step(&a, &in);
        if (px_on_stage(&before) && px_on_stage(&a.claude)) {
            int jump = px_claude_x(&a.claude) - px_claude_x(&before);
            assert(jump >= -20 && jump <= 20);
        }
        if (px_on_stage(&before) && !px_on_stage(&a.claude) && a.page != PX_SETTINGS) assert(px_claude_x(&before) >= PX_W - 4);
        if (!px_on_stage(&before) && px_on_stage(&a.claude)) assert(px_claude_x(&a.claude) >= PX_W - 4);
    }
    (void)dir;
}

/* Auftraege der App: nur genau so, wie sie die App schreibt (dieselben Zeilen prueft desktop/src/auftrag.rs). */
static void order_test(void) {
    struct px_order o;
#define ORDER(t) px_order_read(&o, t, sizeof t - 1)
    assert(ORDER("PIXELOS-AUFTRAG 1 ABCD1234 HALLO\r\n") && o.kind == PX_OR_HELLO && !strcmp(o.number, "ABCD1234"));
    assert(ORDER("PIXELOS-AUFTRAG 1 00000000 RETTUNG\n") && o.kind == PX_OR_RESCUE);
    assert(ORDER("PIXELOS-AUFTRAG 1 ABCD1234 SICHERN\r\n") && o.kind == PX_OR_BACKUP);
    assert(ORDER("PIXELOS-AUFTRAG 1 ABCD1234 TANZEN\r\n") && o.kind == PX_OR_UNKNOWN);
    assert(ORDER("PIXELOS-AUFTRAG 1 ABCD1234 HALLOO\r\n") && o.kind == PX_OR_UNKNOWN);
    assert(!ORDER("") && !ORDER("PIXELOS-AUFTRAG 1 ABCD1234 HALLO") && !ORDER("PIXELOS-AUFTRAG 1 ABCD1234 \r\n") && !ORDER("PIXELOS-AUFTRAG 1 ABCD1234"));
    assert(!ORDER("PIXELOS-AUFTRAG 2 ABCD1234 HALLO\r\n") && !ORDER("PIXELOS-AUFTRAG 1 ABCD123 HALLO\r\n") && !ORDER("PIXELOS-AUFTRAG 1 abcd1234 HALLO\r\n"));
    assert(!ORDER("PIXELOS-AUFTRAG 1 ABCD1234 HALLO WELT\r\n") && o.kind == PX_OR_NONE);
    static const char good[] = "PIXELOS-AUFTRAG 1 ABCD1234 HALLO\r\n";
    for (uint32_t n = 0; n < sizeof good - 3; ++n) assert(!px_order_read(&o, good, n)); /* abgeschnitten */
}

/* Backup fuer die App: ganz kopiert, jeder Fehler faellt auf, der Balken laeuft nur vorwaerts. */
static uint8_t bk_chip[PX_BK_BYTES], bk_copy[PX_BK_BYTES];
static uint32_t bk_pos, bk_fail;
static int bk_flash(uint32_t at, void *b, size_t n) { assert(at + n <= PX_BK_BYTES); memcpy(b, bk_chip + at, n); return bk_fail && !--bk_fail; }
static int bk_put(const void *b, uint32_t n) { assert(bk_pos + n <= PX_BK_BYTES); memcpy(bk_copy + bk_pos, b, n); bk_pos += n; return bk_fail && !--bk_fail; }
static int bk_rewind(void) { int all = bk_pos == PX_BK_BYTES; bk_pos = 0; return !all || (bk_fail && !--bk_fail); }
static int bk_get(void *b, uint32_t n) { memcpy(b, bk_copy + bk_pos, n); bk_pos += n; return bk_fail && !--bk_fail; }
static int bk_all(uint32_t fail, uint32_t flip) {
    static const struct px_bk_io io = {bk_flash, bk_put, bk_rewind, bk_get};
    struct px_bk b = {1, 0};
    int r, last = 0;
    bk_pos = 0; bk_fail = fail;
    while ((r = px_bk_step(&b, &io)) == PX_BK_RUN) {
        int p = px_bk_percent(&b);
        assert(p >= last && p <= 100);
        last = p;
        if (flip && b.phase == 2 && !b.at) bk_copy[flip] ^= 1;
    }
    return r;
}
static void backup_test(void) {
    for (uint32_t i = 0; i < PX_BK_BYTES; ++i) bk_chip[i] = (uint8_t)(i * 2654435761u >> 24);
    assert(bk_all(0, 0) == PX_BK_DONE && !memcmp(bk_chip, bk_copy, PX_BK_BYTES));
    const uint32_t steps = PX_BK_BYTES / PX_BK_STEP * 4 + 1;
    for (uint32_t f = 1; f <= steps; f += f < 1020 || f > 1030 ? 97 : 1) assert(bk_all(f, 0) == PX_BK_BAD);
    assert(bk_all(1025, 0) == PX_BK_BAD && bk_all(steps, 0) == PX_BK_BAD && bk_all(steps + 1, 0) == PX_BK_DONE);
    assert(bk_all(0, 1) == PX_BK_BAD && bk_all(0, PX_BK_BYTES - 1) == PX_BK_BAD);
}

/* Memory: Regeln, Zeichnen in jedem Zustand, Ersatzbilder; Buecher-Ablauf der USB-Seite ohne Spruenge. */
static void test_memo(const char *dir) {
    struct px_app a;
    struct px_info in = {0};
    static uint16_t pics[PX_PER_PAGE][PX_THUMB_W * PX_THUMB_H], scratch[PX_W * PX_FULL_H];
    static uint8_t nv[((PX_W + 31) & ~31) * PX_FULL_H * 3 / 2];
    assert(PX_ME_W * PX_ME_H <= PX_THUMB_W * PX_THUMB_H && PX_ME_PAIRS <= PX_PER_PAGE);
    for (int k = 0; k < PX_ME_PAIRS; ++k) px_memo_motif(scratch, pics[k], k);
    for (int i = 0; i < PX_ME_PAIRS; ++i) for (int k = 0; k < PX_ME_PAIRS; ++k) assert(px_memo_alike(pics[i], pics[k]) == (i == k));
    memset(nv, 128, sizeof nv); /* graues Foto */
    px_nv_card(nv, (PX_W + 31) & ~31, scratch);
    for (int i = 0; i < PX_ME_W * PX_ME_H; ++i) assert(scratch[i] == scratch[0]);
    in.battery_valid = 1; in.battery_level = 4; in.thumbs = pics[0];
    px_app_init(&a);
    a.page = PX_GAMES;
    px_app_key(&a, PX_UP); assert(a.game == PX_GAME_DOOM);
    px_app_key(&a, PX_DOWN); px_app_key(&a, PX_DOWN); assert(a.game == PX_GAME_MEMO);
    shot(&a, dir, "games");
    px_app_key(&a, PX_OK);
    struct px_memo *m = &a.memo;
    assert(a.page == PX_MEMO && m->state == PX_ME_LOAD && m->asked);
    m->ready = 3; px_app_render(&a, &in, fb); 
    px_app_key(&a, PX_OK); assert(m->state == PX_ME_LOAD);
    for (int round = 0; round < 300; ++round) {
        px_memo_reset(m); m->ready = PX_ME_PAIRS;
        px_memo_deal(m);
        int have[PX_ME_PAIRS] = {0};
        for (int i = 0; i < PX_ME_CARDS; ++i) ++have[m->card[i]];
        for (int i = 0; i < PX_ME_PAIRS; ++i) assert(have[i] == 2);
        int best = m->best, moves = 0;
        for (int i = 0; m->state == PX_ME_RUN; ++i) { /* zufaellige Tasten, mal schnell, mal langsam */
            assert(i < 200000);
            uint32_t v = px_memo_rand(m);
            px_app_key(&a, (enum px_key)(1 + v % 5));
            assert(a.page == PX_MEMO && m->cur >= 0 && m->cur < PX_ME_CARDS);
            for (uint32_t k = 0; k < (v >> 4) % (round & 1 ? 40u : 3u); ++k) px_memo_step(m);
            int open = 0, found = 0;
            for (int k = 0; k < PX_ME_CARDS; ++k) { open += m->side[k] == PX_ME_OPEN; found += m->side[k] == PX_ME_FOUND; }
            assert(open <= 2 && found == 2 * m->found);
            if (round < 6 || i % 16 == 0) { px_app_render(&a, &in, fb); for (int k = 0; k < 64; ++k) assert(fb[PX_W * PX_H + k] == 0); }
            moves = m->moves;
        }
        assert(m->state == PX_ME_WON && m->moves == moves && m->moves >= PX_ME_PAIRS && m->cheer);
        assert(m->best == (best && best < moves ? best : moves) && m->record == (!best || moves < best));
    }
    /* perfekt gespielt: 6 Zuege; offene Karte noch einmal druecken zaehlt nicht */
    px_memo_reset(m); px_memo_deal(m);
    for (int i = 0; i < PX_ME_CARDS; ++i) for (int k = i + 1; k < PX_ME_CARDS; ++k) if (m->card[i] == m->card[k]) {
        m->cur = i; px_memo_pick(m); px_memo_pick(m); assert(m->moves == m->found && m->first == i);
        m->cur = k; px_memo_pick(m); for (int t = 0; t < 10; ++t) px_memo_step(m);
    }
    assert(m->state == PX_ME_WON && m->moves == 6 && m->best == 6);
    px_app_key(&a, PX_LEFT); assert(a.page == PX_GAMES);
    px_accent = px_accents[0];
    for (int i = 0; i < 4; ++i) { /* Bilder zum Ansehen */
        char path[512]; snprintf(path, sizeof path, "%s/memo%d.ppm", dir, i);
        a.page = PX_MEMO; px_memo_reset(m); m->best = i ? 14 : 0; m->ready = 4;
        if (i) { px_memo_deal(m); m->cur = 5; m->moves = 9; for (int k = 0; k < PX_ME_CARDS; ++k) if (i == 3 || m->card[k] < 3) { m->side[k] = PX_ME_FOUND; } }
        if (i == 2) { m->cur = 0; while (m->side[m->cur]) ++m->cur; px_memo_pick(m); for (int t = 0; t < 4; ++t) px_memo_step(m); }
        if (i == 3) { m->state = PX_ME_WON; m->record = 1; }
        px_app_render(&a, &in, fb);
        FILE *f = fopen(path, "wb"); assert(f);
        fprintf(f, "P6 %d %d 255\n", PX_W, PX_H);
        for (int k = 0; k < PX_W * PX_H; ++k) {
            unsigned char p[3] = {(unsigned char)((fb[k] >> 11) << 3), (unsigned char)(((fb[k] >> 5) & 63) << 2), (unsigned char)((fb[k] & 31) << 3)};
            fwrite(p, 1, 3, f);
        }
        fclose(f);
    }
    int danced = 0;
    for (int i = 0; i < 3000; ++i) { a.claude.scene = PX_CL_NONE; px_claude_cheer(&a); danced += a.claude.scene == PX_CL_CONFETTI; }
    assert(danced > 850 && danced < 1150);
    /* Buecher: er und das Regal springen nie; das Regal fuellt sich nur beim Einraeumen */
    struct px_books b = px_books_at(0);
    for (int dt = 1; dt < PX_BK_IN + 5 * PX_BK_ROUND; ++dt) {
        struct px_books n = px_books_at(dt);
        assert(n.x - b.x <= 4 && b.x - n.x <= 4 && n.shelf_x - b.shelf_x <= 4 && b.shelf_x - n.shelf_x <= 4);
        assert(n.load >= 0 && n.load <= 3 && n.shelf >= 0 && n.shelf <= 9);
        assert(n.shelf == b.shelf || n.shelf == b.shelf + 1 || (n.shelf == 0 && b.shelf == 9 && b.shelf_x < -36));
        assert(n.load + n.shelf == b.load + b.shelf || n.load == b.load + 1 || (n.shelf == 0 && b.shelf == 9));
        b = n;
    }
    px_app_init(&a);
    a.page = PX_USB; a.usb_on = a.usb_write = 1;
    memset(&in, 0, sizeof in);
    in.battery_valid = 1; in.battery_level = 4; in.external_power = 1;
    for (int i = 0; i < PX_BK_IN + 2 * PX_BK_ROUND; ++i) {
        px_claude_step(&a, &in);
        px_app_render(&a, &in, fb);
        for (int k = 0; k < 64; ++k) assert(fb[PX_W * PX_H + k] == 0);
        char f[40]; snprintf(f, sizeof f, "buch%03d", i / 12);
        if (i % 12 == 0 && i < PX_BK_IN + PX_BK_ROUND + 100) shot(&a, dir, f);
    }
}

/* Anleitung: jede Seite schaffen, zurueck, ueberspringen, nie haengen bleiben. */
static void tour_wait(struct px_app *a, int n) { while (n--) px_tour_step(a); }
static void test_tour(const char *dir) {
    struct px_app a;
    struct px_info in = {0};
    char name[32];
    px_app_init(&a);
    a.page = PX_BOOT; px_app_key(&a, PX_OK); assert(a.page == PX_MENU); /* mit Einstellungen: keine Anleitung */
    a.page = PX_BOOT; px_app_key(&a, PX_HOME); assert(a.page == PX_MENU);
    px_app_init(&a); a.tour.due = 1; a.page = PX_BOOT; a.claude.party = PX_PARTY_UPDATE;
    for (int i = 0; i < PX_BOOT_END; ++i) px_app_boot_step(&a);
    assert(a.page == PX_TOUR && a.tour.step == PX_TO_HELLO);
    px_app_key(&a, PX_OK); assert(a.tour.step == PX_TO_HELLO); /* zu frueh: zaehlt nicht */
    tour_wait(&a, 5); shot(&a, dir, "tour0a");
    tour_wait(&a, 40); shot(&a, dir, "tour0");
    px_app_key(&a, PX_LEFT); assert(a.page == PX_TOUR && a.tour.step == PX_TO_HELLO);
    px_app_key(&a, PX_OK); assert(a.tour.step == PX_TO_ARROWS);
    tour_wait(&a, 10); shot(&a, dir, "tour1");
    px_app_key(&a, PX_OK); assert(a.tour.step == PX_TO_ARROWS && !a.tour.done);
    px_app_key(&a, PX_UP); tour_wait(&a, 4); shot(&a, dir, "tour1a");
    px_app_key(&a, PX_DOWN); tour_wait(&a, 4); shot(&a, dir, "tour1b");
    px_app_key(&a, PX_DOWN); px_app_key(&a, PX_LEFT); assert(!a.tour.done); tour_wait(&a, 4); shot(&a, dir, "tour1c");
    px_app_key(&a, PX_RIGHT); assert(a.tour.done); tour_wait(&a, 4); shot(&a, dir, "tour1d");
    tour_wait(&a, PX_TO_PRAISE); assert(a.tour.step == PX_TO_SHUTTER && !a.tour.done); /* von selbst weiter */
    tour_wait(&a, 10); shot(&a, dir, "tour2");
    px_app_key(&a, PX_LEFT); assert(a.tour.step == PX_TO_ARROWS && !a.tour.keys);
    for (int k = PX_UP; k <= PX_RIGHT; ++k) px_app_key(&a, (enum px_key)k);
    tour_wait(&a, PX_TO_DEAF); px_app_key(&a, PX_OK); assert(a.tour.step == PX_TO_SHUTTER); /* oder mit dem Ausloeser */
    tour_wait(&a, PX_TO_DEAF); px_app_key(&a, PX_OK); assert(a.tour.done); tour_wait(&a, 4); shot(&a, dir, "tour2a");
    tour_wait(&a, PX_TO_PRAISE); assert(a.tour.step == PX_TO_POWER);
    tour_wait(&a, 10); shot(&a, dir, "tour3");
    px_app_key(&a, PX_HOME); assert(a.page == PX_TOUR && a.tour.done); tour_wait(&a, 4); shot(&a, dir, "tour3a"); /* hier gehoert POWER dazu */
    tour_wait(&a, PX_TO_PRAISE); assert(a.tour.step == PX_TO_CAMERA);
    tour_wait(&a, 10); shot(&a, dir, "tour4");
    px_app_key(&a, PX_OK); assert(a.tour.done); shot(&a, dir, "tour4a"); tour_wait(&a, 14); shot(&a, dir, "tour4b");
    tour_wait(&a, PX_TO_PRAISE);
    for (int i = PX_TO_GALLERY; i < PX_TO_COUNT; ++i) {
        assert(a.page == PX_TOUR && a.tour.step == i && a.tour.due);
        tour_wait(&a, 13); snprintf(name, sizeof name, "tour%d", i); shot(&a, dir, name);
        px_app_key(&a, PX_OK);
    }
    assert(a.page == PX_MENU && !a.tour.due && a.claude.party == PX_PARTY_TOUR);
    for (int i = 0; i < 60; ++i) px_claude_step(&a, &in);
    assert(a.claude.scene == PX_CL_CONFETTI); shot(&a, dir, "tour-konfetti");
    /* Ueberspringen geht von jeder Seite, auf der Seite POWER beim zweiten Druck. Frisch geflasht: kein "UPDATE DA!". */
    for (int i = 0; i < PX_TO_COUNT; ++i) {
        px_app_init(&a); a.tour.due = 1; a.claude.party = PX_PARTY_UPDATE; px_boot_done(&a); px_tour_go(&a, i); tour_wait(&a, PX_TO_DEAF);
        px_app_key(&a, PX_HOME);
        if (i == PX_TO_POWER) { assert(a.page == PX_TOUR); tour_wait(&a, PX_TO_DEAF); px_app_key(&a, PX_HOME); }
        assert(a.page == PX_MENU && !a.tour.due && a.claude.party == (i == PX_TO_END ? PX_PARTY_TOUR : PX_PARTY_NONE));
    }
    /* Aus den Optionen; ein ausstehendes Update-Konfetti bleibt beim Ueberspringen */
    px_app_init(&a); a.page = PX_SETTINGS; a.setting = PX_SETTINGS_COUNT - 2; a.claude.party = PX_PARTY_UPDATE; a.tour.step = 5;
    shot(&a, dir, "tour-optionen");
    px_app_key(&a, PX_OK); assert(a.page == PX_TOUR && a.tour.step == PX_TO_HELLO && !a.tour.due);
    tour_wait(&a, PX_TO_DEAF); px_app_key(&a, PX_HOME); assert(a.page == PX_MENU && a.claude.party == PX_PARTY_UPDATE);
    /* Beliebige Tasten zu beliebiger Zeit: Zustand bleibt gueltig, jedes Bild laesst sich malen, man kommt immer heraus. */
    unsigned seed = 7; int left = 0;
    for (int i = 0; i < 60000; ++i) {
        seed = seed * 1103515245u + 12345u;
        if (a.page != PX_TOUR) { ++left; px_tour_open(&a); }
        if ((seed >> 20) % 3 == 0) px_app_key(&a, (enum px_key)(1 + (seed >> 16) % ((seed >> 24) % 40 ? 5 : 6)));
        px_tour_step(&a);
        assert(a.tour.step >= 0 && a.tour.step < PX_TO_COUNT);
        if (i % 7 == 0) shot(&a, dir, "random");
    }
    assert(left > 20);
}

int main(int argc, char **argv) {
    order_test();
    backup_test();
    const char *dir = argc > 1 ? argv[1] : ".";
    test_enhance();
    test_settings();
    test_tour(dir);
    struct px_app a;
    px_app_init(&a);
    shot(&a, dir, "menu");
    /* Alle vier Kacheln erreichbar, jede App fuehrt zurueck ins Menue. */
    const enum px_key to_next[] = {PX_RIGHT, PX_DOWN, PX_LEFT, PX_UP};
    const int expect[] = {PX_GALLERY, PX_SETTINGS, PX_GAMES, PX_CAMERA};
    for (int i = 0; i < 4; ++i) {
        px_app_key(&a, to_next[i]);
        assert(a.focus == expect[i]);
        px_app_key(&a, PX_OK);
        assert((int)a.page == expect[i]);
        px_app_key(&a, PX_LEFT);
        assert(a.page == PX_MENU && a.focus == expect[i]);
    }
    px_app_key(&a, PX_LEFT); /* am Rand: Fokus bleibt */
    px_app_key(&a, PX_UP);
    assert(a.page == PX_MENU && a.focus == PX_CAMERA);
    px_app_key(&a, PX_OK);
    assert(a.page == PX_CAMERA);
    shot(&a, dir, "camera");
    px_app_key(&a, PX_LEFT);
    a.focus = PX_SETTINGS;
    px_app_key(&a, PX_OK);
    shot(&a, dir, "settings");
    for (int i = 0; i < 5; ++i) px_app_key(&a, PX_DOWN);
    px_app_key(&a, PX_OK);
    assert(a.page == PX_SYSINFO);
    shot(&a, dir, "sysinfo");
    for (int i = 0; i < 99; ++i) px_app_key(&a, PX_DOWN);
    assert(a.scroll == PX_INFO_ROWS - PX_INFO_VISIBLE);
    shot(&a, dir, "sysinfo2");
    px_app_key(&a, PX_LEFT);
    px_app_key(&a, PX_DOWN);
    px_app_key(&a, PX_OK);
    assert(a.page == PX_LIFEBOAT);
    shot(&a, dir, "lifeboat");
    px_app_key(&a, PX_OK); assert(a.launch == 1 && !a.reboot); shot(&a, dir, "lifeboat_load");
    a.launch = -1; shot_launch = "RETTUNGSMENÜ IST BESCHÄDIGT"; shot(&a, dir, "lifeboat_error"); shot_launch = 0; /* ging nicht: nur noch Neustart */
    px_app_key(&a, PX_OK); assert(a.launch == -1 && a.reboot);
    a.page = PX_CAMERA;
    shot(&a, dir, "camera");
    {
        struct px_info in = {0};
        in.battery_valid = 1; in.battery_level = 3;
        in.camera_fps = 15; in.camera_message = "GESPEICHERT PX000001";
        px_camera_overlay(fb, &in);
        for (int i = 0; i < 64; ++i) assert(fb[PX_W * PX_H + i] == 0);
        assert(fb[PX_W * 90 + 110] == PX_KEY && fb[0] == PX_KEY);
        char path[512]; snprintf(path, sizeof path, "%s/overlay.ppm", dir);
        FILE *f = fopen(path, "wb"); assert(f);
        fprintf(f, "P6 %d %d 255\n", PX_W, PX_H);
        for (int i = 0; i < PX_W * PX_H; ++i) {
            uint16_t c = fb[i] == PX_KEY ? PX_RGB(90, 100, 90) : fb[i];
            unsigned char p[3] = {(unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2), (unsigned char)((c & 31) << 3)};
            fwrite(p, 1, 3, f);
        }
        fclose(f);
    }
    a.page = PX_CAMERA;
    px_app_key(&a, PX_OK);
    assert(a.shutter && a.page == PX_CAMERA);
    px_app_key(&a, PX_LEFT);
    assert(a.page == PX_MENU);
    /* Loeschen nur nach Rueckfrage; USB-Seite */
    {
        px_app_init(&a);
        a.page = PX_GALLERY; a.photos = 3; a.view = 1;
        px_app_key(&a, PX_UP); assert(a.confirm && !a.del);
        px_app_key(&a, PX_RIGHT); assert(!a.confirm && !a.del && a.sel == 0 && a.view);
        px_app_key(&a, PX_UP); px_app_key(&a, PX_HOME); assert(!a.confirm && !a.del && a.page == PX_MENU);
        a.page = PX_GALLERY; a.view = 1;
        px_app_key(&a, PX_UP); px_app_key(&a, PX_OK); assert(a.del);
        a.del = 0; a.confirm = 1;
        struct px_info in = {0};
        in.battery_valid = 1; in.battery_level = 1; in.gallery_state = PX_GAL_OK;
        px_app_render(&a, &in, fb);
        assert(px_battery_low(&in) && !px_battery_empty(&in));
        in.external_power = 1; assert(!px_battery_low(&in));
        px_app_init(&a);
        a.page = PX_SETTINGS; a.setting = 2;
        px_app_key(&a, PX_OK); assert(a.page == PX_USB);
        shot(&a, dir, "usb");
        px_app_key(&a, PX_DOWN); assert(a.usb_write);
        px_app_key(&a, PX_OK); assert(a.usb_request);
        a.usb_request = 0; a.usb_on = 1;
        px_app_key(&a, PX_OK); assert(!a.usb_request);
        shot(&a, dir, "usb-on");
        for (int k = PX_UP; k <= PX_HOME; ++k) for (int way = 0; way < 2; ++way) { /* Schreiben: LINKS und Power fragen erst, nur der Ausloeser beendet */
            a.page = PX_USB; a.confirm = 0;
            px_app_key(&a, way ? PX_HOME : PX_LEFT); assert(a.page == PX_USB && a.confirm);
            if (k == 1 && !way) shot(&a, dir, "usb-frage");
            px_app_key(&a, (enum px_key)k); assert(!a.confirm && a.page == (k == PX_OK ? PX_SETTINGS : PX_USB));
        }
        a.page = PX_USB; a.usb_write = 0; px_app_key(&a, PX_LEFT); assert(a.page == PX_SETTINGS && !a.confirm); /* nur lesen: sofort */
        a.page = PX_USB; a.usb_on = 0; a.usb_write = 0;
        px_app_key(&a, PX_UP); assert(a.usb_write == 2);
        px_app_key(&a, PX_OK); assert(a.page == PX_MENU && !a.usb_request);
    }
    test_intern();
    test_clock(dir);
    test_camera(dir, argc > 2 ? argv[2] : 0);
    test_battery_time();
    {
        static const int rest[4] = {120, 65, 20, 1}, level[4] = {5, 3, 1, 0}, mv[4] = {4080, 3840, 3690, 3450};
        struct px_app a; px_app_init(&a); a.page = PX_BATTERY;
        for (int i = 0; i < 4; ++i) {
            char name[24]; struct px_info in = {0};
            in.battery_valid = 1; in.battery_rest = rest[i]; in.battery_level = level[i]; in.battery_mv = (uint32_t)mv[i];
            snprintf(name, sizeof name, "rest-%d", rest[i]); camera_shot_page(&a, &in, dir, name);
        }
    }
    test_measure(dir);
    px_app_init(&a); a.page = PX_CAMERA;
    px_app_key(&a, PX_RIGHT); assert(a.video);
    px_app_key(&a, PX_LEFT); assert(!a.video && a.page == PX_CAMERA);
    px_app_key(&a, PX_LEFT); assert(a.page == PX_MENU);
    px_app_init(&a); a.page = PX_SETTINGS; a.setting = PX_SETTINGS_COUNT - 1;
    for (int i = 0; i <= PX_MASCOT_END; ++i) { /* jedes Animationsbild */
        struct px_info in = {0};
        in.anim = i;
        px_app_render(&a, &in, fb);
    }
    shot(&a, dir, "options");
    test_avi();
    test_nv();
    test_rect();
    test_bands();
    test_overlay();
    test_claude(dir);
    test_memo(dir);
    /* Timer, Zoom, Snake */
    {
        px_app_init(&a); a.page = PX_CAMERA;
        px_app_key(&a, PX_UP); assert(a.timer == 1);
        px_app_key(&a, PX_DOWN); px_app_key(&a, PX_DOWN); assert(a.zoom == 2);
        px_app_key(&a, PX_DOWN); assert(a.zoom == 0);
        struct px_info in = {0};
        in.zoom = 1; in.timer = 2; in.countdown = 10;
        px_camera_overlay(fb, &in);
        px_app_init(&a); a.page = PX_GAMES;
        shot(&a, dir, "games");
        px_app_key(&a, PX_UP); assert(a.game == PX_GAME_DOOM); shot(&a, dir, "games_doom");
        px_app_key(&a, PX_OK); assert(a.page == PX_DOOM && a.launch == 1); shot(&a, dir, "doom_load");
        shot_launch = "APPS/DOOM.APX FEHLT AUF DER KARTE"; shot(&a, dir, "doom_error"); shot_launch = 0;
        px_app_key(&a, PX_LEFT); assert(a.page == PX_GAMES); px_app_key(&a, PX_DOWN); assert(!a.game);
        px_app_key(&a, PX_OK); assert(a.page == PX_SNAKE && a.snake.state == PX_SN_WAIT);
        px_app_key(&a, PX_OK); assert(a.snake.state == PX_SN_RUN);
        px_app_key(&a, PX_LEFT); assert(a.page == PX_SNAKE && a.snake.ndx == 1); /* kein Umkehren */
        a.snake.food = a.snake.body[0] + 1;
        px_snake_step(&a.snake); assert(a.snake.len == 4 && a.snake.score == 1 && a.snake.best == 1);
        for (int i = 0; i < 3; ++i) assert(a.snake.food != a.snake.body[i]);
        shot(&a, dir, "snake");
        px_app_key(&a, PX_OK); assert(a.snake.state == PX_SN_WAIT);
        px_snake_step(&a.snake); assert(a.snake.len == 4);
        px_app_key(&a, PX_OK);
        for (int i = 0; i < PX_SN_W; ++i) px_snake_step(&a.snake);
        assert(a.snake.state == PX_SN_OVER);
        px_app_key(&a, PX_OK); assert(a.snake.state == PX_SN_RUN && a.snake.len == 3 && a.snake.best >= 1);
        px_app_key(&a, PX_HOME); assert(a.page == PX_MENU);
    }
    /* Serienbild und Zeitraffer */
    {
        px_app_init(&a); a.page = PX_CAMERA;
        for (int i = 1; i <= 3; ++i) { px_app_key(&a, PX_UP); assert(a.timer == i); }
        struct px_info in = {0};
        in.timer = 3;
        px_camera_overlay(fb, &in);
        px_app_key(&a, PX_RIGHT); assert(a.video == 1 && a.timer == 0); /* Serie nur bei Fotos */
        for (int i = 0; i < 3; ++i) px_app_key(&a, PX_UP);
        assert(a.timer == 0);
        px_app_key(&a, PX_RIGHT); assert(a.video == 2);
        px_app_key(&a, PX_UP); assert(a.lapse == 1 && a.timer == 0);
        px_app_key(&a, PX_UP); px_app_key(&a, PX_UP); assert(a.lapse == 0);
        px_app_key(&a, PX_DOWN); assert(a.zoom == 0);
        in.timer = 0; in.video = 2; in.recording = 1; in.lapse = 2; in.lapse_frames = 123;
        px_camera_overlay(fb, &in);
        in.recording = 0;
        px_camera_overlay(fb, &in);
        px_app_key(&a, PX_RIGHT); assert(a.video == 2); /* am Rand ist Schluss, wie in der Leiste */
        px_app_key(&a, PX_LEFT); assert(a.video == 1);
        px_app_key(&a, PX_LEFT); assert(a.video == 0 && a.page == PX_CAMERA);
    }
    /* Video: Modus wechseln, waehrend der Aufnahme nur Stopp */
    {
        px_app_init(&a);
        a.page = PX_CAMERA;
        px_app_key(&a, PX_RIGHT); assert(a.video);
        px_app_key(&a, PX_OK); assert(a.shutter);
        a.recording = 1; a.shutter = 0;
        px_app_key(&a, PX_LEFT); assert(a.page == PX_CAMERA);
        px_app_key(&a, PX_RIGHT); assert(a.video);
        px_app_key(&a, PX_OK); assert(a.shutter);
        struct px_info in = {0};
        in.battery_valid = 1; in.battery_level = 3; in.video = 1; in.recording = 1; in.record_s = 12;
        px_camera_overlay(fb, &in);
        for (int i = 0; i < 64; ++i) assert(fb[PX_W * PX_H + i] == 0);
        char path[512]; snprintf(path, sizeof path, "%s/rec.ppm", dir);
        FILE *f = fopen(path, "wb"); assert(f);
        fprintf(f, "P6 %d %d 255\n", PX_W, PX_H);
        for (int i = 0; i < PX_W * PX_H; ++i) {
            uint16_t c = fb[i] == PX_KEY ? PX_RGB(90, 100, 90) : fb[i];
            unsigned char p[3] = {(unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2), (unsigned char)((c & 31) << 3)};
            fwrite(p, 1, 3, f);
        }
        fclose(f);
    }
    /* Galerie: Raster, Seiten, Einzelbild */
    {
        static uint16_t thumbs[PX_PER_PAGE * PX_THUMB_W * PX_THUMB_H], full[PX_W * PX_FULL_H];
        for (int i = 0; i < PX_PER_PAGE * PX_THUMB_W * PX_THUMB_H; ++i) thumbs[i] = PX_RGB(90, 100, 160);
        struct px_info in = {0};
        in.battery_valid = 1; in.battery_level = 3;
        in.gallery_state = PX_GAL_OK; in.thumbs = thumbs; in.full = full; in.full_ok = 1; in.thumb_ok = 0x1f; in.thumb_bad = 0x20;
        px_app_init(&a);
        a.page = PX_GALLERY; a.photos = 8;
        px_app_key(&a, PX_DOWN); assert(a.sel == 3);
        px_app_key(&a, PX_DOWN); assert(a.sel == 6);
        px_app_key(&a, PX_RIGHT); px_app_key(&a, PX_RIGHT); assert(a.sel == 7);
        px_app_key(&a, PX_UP); assert(a.sel == 4);
        px_app_key(&a, PX_DOWN); assert(a.sel == 7);
        a.sel = 5; px_app_key(&a, PX_DOWN); assert(a.sel == 7);
        a.sel = 1; a.clips = 4; /* die letzten vier Eintraege sind Videos */
        px_app_render(&a, &in, fb);
        for (int i = 0; i < 64; ++i) assert(fb[PX_W * PX_H + i] == 0);
        char path[512]; snprintf(path, sizeof path, "%s/gallery.ppm", dir);
        FILE *f = fopen(path, "wb"); assert(f);
        fprintf(f, "P6 %d %d 255\n", PX_W, PX_H);
        for (int i = 0; i < PX_W * PX_H; ++i) {
            unsigned char p[3] = {(unsigned char)((fb[i] >> 11) << 3), (unsigned char)(((fb[i] >> 5) & 63) << 2), (unsigned char)((fb[i] & 31) << 3)};
            fwrite(p, 1, 3, f);
        }
        fclose(f);
        px_app_key(&a, PX_OK); assert(a.view);
        px_app_render(&a, &in, fb);
        for (int i = 0; i < 64; ++i) assert(fb[PX_W * PX_H + i] == 0);
        px_app_key(&a, PX_LEFT); assert(a.view && a.sel == 0);
        a.sel = 7;
        px_app_key(&a, PX_OK); assert(a.view && a.playing);
        px_app_render(&a, &in, fb);
        px_app_key(&a, PX_OK); assert(a.view && !a.playing);
        px_app_key(&a, PX_OK); px_app_key(&a, PX_LEFT); assert(a.sel == 6 && !a.playing);
        px_app_key(&a, PX_DOWN); assert(!a.view);
        a.view = 1; a.sel = 0;
        px_app_key(&a, PX_LEFT); assert(!a.view);
        px_app_key(&a, PX_LEFT); assert(a.page == PX_MENU);
        a.page = PX_GALLERY; a.photos = 0;
        px_app_key(&a, PX_OK); assert(!a.view);
        px_app_key(&a, PX_DOWN); assert(a.sel == 0);
    }
    /* Power kurz fuehrt von jeder Seite ins Menue. */
    for (int p = PX_CAMERA; p <= PX_MENU; ++p) {
        if (p == PX_TOUR) continue; /* dort ueberspringt POWER, siehe test_tour */
        a.page = (enum px_page)p;
        px_app_key(&a, PX_HOME);
        assert(a.page == PX_MENU);
    }
    /* Startbildschirm: laeuft von selbst ins Menue, jede Taste ueberspringt. */
    px_app_init(&a);
    a.page = PX_BOOT;
    for (int i = 0; i < PX_BOOT_END; ++i) {
        assert(a.page == PX_BOOT);
        if (i == PX_BOOT_TYPE + 6) shot(&a, dir, "boot");
        if (i == PX_BOOT_END - 1) shot(&a, dir, "logo");
        px_app_boot_step(&a);
    }
    assert(a.page == PX_MENU);
    a.page = PX_BOOT;
    px_app_key(&a, PX_OK);
    assert(a.page == PX_MENU);
    /* Batterieseite, mit und ohne Messwert. */
    a.page = PX_SETTINGS;
    a.setting = 3;
    px_app_key(&a, PX_OK);
    assert(a.page == PX_BATTERY);
    shot(&a, dir, "battery");
    battery_valid = 0;
    shot(&a, dir, "battery_unknown");
    a.page = PX_MENU;
    shot(&a, dir, "menu_unknown");
    battery_valid = 1;
    /* Speicherseite: Oeffnen und Ausloeser fordern eine Pruefung an. */
    px_app_init(&a);
    a.page = PX_SETTINGS;
    a.setting = 4;
    px_app_key(&a, PX_OK);
    assert(a.page == PX_STORAGE && a.sd_request == 1);
    a.sd_request = 0;
    px_app_key(&a, PX_OK);
    assert(a.page == PX_STORAGE && a.sd_request == 1);
    shot(&a, dir, "sd_ok");
    sd_total = 8000; sd_free = 6100;
    shot(&a, dir, "sd_small");
    sd_state = PX_SD_NONE;
    shot(&a, dir, "sd_none");
    sd_state = PX_SD_UNREADABLE;
    shot(&a, dir, "sd_bad");
    sd_state = PX_SD_OK;
    px_app_key(&a, PX_LEFT);
    assert(a.page == PX_SETTINGS);
    /* Display: Helligkeit, Farbe, Name */
    a.setting = 0;
    px_app_key(&a, PX_OK);
    assert(a.page == PX_DISPLAY);
    for (int i = 1; i <= 4; ++i) { px_app_key(&a, PX_OK); assert(a.bright == i % 4); }
    px_app_key(&a, PX_DOWN); px_app_key(&a, PX_OK);
    assert(a.color == 1 && px_accent == px_accents[1]);
    px_app_key(&a, PX_DOWN); px_app_key(&a, PX_OK);
    assert(a.page == PX_NAME);
    px_app_key(&a, PX_UP); px_app_key(&a, PX_RIGHT); px_app_key(&a, PX_DOWN);
    for (int i = 0; i < 20; ++i) px_app_key(&a, PX_RIGHT);
    for (int i = 0; i < 27; ++i) px_app_key(&a, PX_UP);
    assert(a.name[0] == 1 && a.name[1] == PX_NAME_CHARS - 1 && a.pos == PX_NAME_LEN - 1);
    {
        char name[2 * PX_NAME_LEN + 1];
        px_name_text(a.name, name);
        assert(!strcmp(name, "A-     Ä") && px_text_width(name, 1) == px_text_width("A-     A", 1));
    }
    shot(&a, dir, "name");
    px_app_key(&a, PX_OK);
    assert(a.page == PX_DISPLAY);
    shot(&a, dir, "display");
    a.page = PX_BOOT; a.boot = PX_BOOT_END - 1;
    shot(&a, dir, "boot_name");
    { /* jedes Startbild, mit dem laengsten Namen */
        struct px_info in = {0};
        for (int i = 0; i < PX_NAME_LEN; ++i) a.name[i] = 23;
        for (a.boot = 0; a.boot < PX_BOOT_END; ++a.boot) {
            px_app_render(&a, &in, fb);
            for (int k = 0; k < 64; ++k) assert(fb[PX_W * PX_H + k] == 0);
        }
        a.boot = PX_BOOT_END - 1;
        shot(&a, dir, "boot_long");
        for (int i = 0; i < PX_NAME_LEN; ++i) a.name[i] = 0;
    }
    a.page = PX_DISPLAY;
    px_app_key(&a, PX_LEFT);
    assert(a.page == PX_SETTINGS);
    px_accent = px_accents[0];
    /* Umlaute zaehlen als ein Zeichen; kleine Partition wird gemeldet. */
    assert(px_text_width("äöü", 1) == px_text_width("aou", 1));
    /* Zufallstest: 100000 Tasten, Zustand bleibt gueltig. */
    unsigned seed = 1;
    for (int i = 0; i < 100000; ++i) {
        seed = seed * 1103515245u + 12345u;
        px_app_key(&a, (enum px_key)(1 + (seed >> 16) % 6));
        if (a.page == PX_TOUR) px_tour_step(&a);
        assert(a.page <= PX_MENU && a.focus >= 0 && a.focus < 4 && a.setting >= 0 && a.setting < PX_SETTINGS_COUNT);
        assert(a.scroll >= 0 && a.scroll <= PX_INFO_ROWS - PX_INFO_VISIBLE);
        if (i % 997 == 0) shot(&a, dir, "random");
    }
    puts("Host-Test OK");
    return 0;
}
