/* PC-Test: Menuelogik, Bilder und Dateipruefung mit einer echten PIXELOS.APX. KEIN Hardwaretest.
 * Aufruf: lifeboat_test PIXELOS.APX Bildordner */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../lifeboat/apxfile.h"
#include "../lifeboat/menu.h"
#include "../lifeboat/slot.h"
#include "../lifeboat/restore.h"
static uint32_t sram[12];
#define PX_SESSION_BASE (uintptr_t)(sram + 5)
#include "../src/session.h"

static uint8_t *file;
static uint32_t size;
static uint16_t fb[PX_W * PX_H + 64];

static int reader(void *ctx, uint32_t offset, void *buffer, uint32_t length) {
    (void)ctx;
    if (offset > size || length > size - offset) return -1;
    memcpy(buffer, file + offset, length);
    return 0;
}

static void shot(const struct lb_state *s, const struct lb_info *in, const char *dir, const char *name) {
    char path[512];
    lb_render(s, in, fb);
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

/* Jeder Menuepunkt tut, was drauf steht. */
static void test_items(void) {
    static const enum lb_action want[LB_ITEMS] = {LB_START, LB_SAFE, LB_ASK_OS, LB_BACKUP, LB_ASK_RESTORE, LB_ASK_UPDATE, LB_PROBE, LB_NONE, LB_REBOOT};
    static const enum lb_page page[LB_ITEMS] = {LB_MENU, LB_MENU, LB_MENU, LB_MENU, LB_MENU, LB_MENU, LB_DIAG, LB_INFO, LB_MENU};
    for (int i = 0; i < LB_ITEMS; ++i) {
        struct lb_state s;
        lb_init(&s);
        lb_key_press(&s, LB_OK);
        s.item = i;
        assert(lb_key_press(&s, LB_OK) == want[i] && s.page == page[i]);
    }
}

/* Update-Menue: Abfrage steht auf Nein, neue Recovery startet per Taste, Runter bleibt beim Kern. */
static void test_update(const struct lb_info *in, const char *dir) {
    struct lb_state s;
    lb_init(&s);
    lb_key_press(&s, LB_OK);
    s.item = LB_ITEM_UPDATE;
    assert(lb_key_press(&s, LB_OK) == LB_ASK_UPDATE);
    lb_confirm(&s, LB_UPDATE, "0123456789abcdef");
    shot(&s, in, dir, "lb_confirm");
    assert(lb_key_press(&s, LB_OK) == LB_NONE && s.page == LB_MENU); /* Vorauswahl Nein */
    s.page = LB_CONFIRM; lb_key_press(&s, LB_DOWN);
    assert(lb_key_press(&s, LB_LEFT) == LB_NONE && s.page == LB_MENU && !s.yes);
    s.page = LB_CONFIRM; lb_key_press(&s, LB_DOWN);
    assert(lb_key_press(&s, LB_OK) == LB_UPDATE);
    lb_confirm(&s, LB_RESTORE, "BACKUP/PIXI0001.BIN");
    shot(&s, in, dir, "lb_restore");
    assert(lb_key_press(&s, LB_OK) == LB_NONE && s.page == LB_MENU); /* Vorauswahl Nein */
    lb_confirm(&s, LB_RESTORE, "BACKUP/PIXI0001.BIN"); lb_key_press(&s, LB_DOWN);
    assert(lb_key_press(&s, LB_OK) == LB_RESTORE);
    /* Absturz: einmal = Hinweis und normaler Start, ab zweimal kein Autostart */
    lb_init(&s); lb_crashed(&s, 0); assert(s.page == LB_BOOT && !s.crashes);
    lb_crashed(&s, 1); s.slot = s.os = 1; assert(s.page == LB_BOOT); shot(&s, in, dir, "lb_boot_crash");
    lb_init(&s); lb_crashed(&s, 2); shot(&s, in, dir, "lb_crash2");
    for (int i = 0; i < 10; ++i) assert(lb_second(&s) == LB_NONE);
    assert(lb_key_press(&s, LB_OK) == LB_NONE && s.page == LB_MENU && lb_key_press(&s, LB_OK) == LB_SAFE);
    s.page = LB_FLASHING; s.title = "Schreibe"; s.detail = "KABEL UND KARTE NICHT ZIEHEN"; s.percent = 47;
    assert(lb_key_press(&s, LB_OK) == LB_NONE && lb_key_press(&s, LB_HOME) == LB_NONE && s.page == LB_FLASHING);
    shot(&s, in, dir, "lb_flashing");
    lb_init(&s); s.slot = s.os = 1;
    shot(&s, in, dir, "lb_boot_slot");
    assert(lb_key_press(&s, LB_OK) == LB_RUN_SLOT);
    lb_init(&s); s.slot = 1;
    assert(lb_key_press(&s, LB_DOWN) == LB_NONE && s.page == LB_MENU);
    lb_init(&s); s.slot = 1;
    assert(lb_key_press(&s, LB_HOME) == LB_NONE && s.page == LB_MENU);
}

/* PixelOS fehlt: gelbe Meldung, dann von selbst ins normale Rettungsmenue; Update fragt nach und zeigt beide Versionen. */
static void test_os(const struct lb_info *in, const char *dir) {
    struct lb_state s;
    lb_init(&s); s.slot = 1;
    shot(&s, in, dir, "lb_boot_missing");
    assert(lb_second(&s) == LB_NONE && lb_second(&s) == LB_NONE && lb_second(&s) == LB_RUN_SLOT && s.page == LB_MENU);
    lb_init(&s); /* auch keine Recovery: der Kern meldet selbst, dass PixelOS fehlt */
    assert(lb_second(&s) == LB_NONE && lb_second(&s) == LB_NONE && lb_second(&s) == LB_START);
    lb_init(&s); s.slot = 1; s.os = 1;
    assert(lb_second(&s) == LB_NONE && lb_second(&s) == LB_NONE && lb_second(&s) == LB_START);
    s.page = LB_MENU; s.item = LB_ITEM_OS; s.os = 0; shot(&s, in, dir, "lb_menu_missing");
    assert(lb_key_press(&s, LB_OK) == LB_ASK_OS);
    lb_confirm(&s, LB_OS_UPDATE, "0.9.2"); shot(&s, in, dir, "lb_os_first");
    s.os = 1; strcpy(s.os_version, "0.9.2");
    lb_confirm(&s, LB_OS_UPDATE, "1.0.0"); shot(&s, in, dir, "lb_os_update");
    assert(lb_key_press(&s, LB_OK) == LB_NONE && s.page == LB_MENU); /* Vorauswahl Nein */
    lb_confirm(&s, LB_OS_UPDATE, "1.0.0"); lb_key_press(&s, LB_DOWN);
    assert(lb_key_press(&s, LB_OK) == LB_OS_UPDATE);
    s.page = LB_INFO; shot(&s, in, dir, "lb_info");
}

static uint8_t nor[0x200000];
static const struct lb_area *area; /* nur hier darf geschrieben werden */
static int fail_after = -1; /* Stromausfall nach so vielen Schreibvorgaengen */
static int erases;
static int powered(void) { if (fail_after == 0) return 0; if (fail_after > 0) --fail_after; return 1; }
static int nor_read(uint32_t a, void *b, size_t n) { memcpy(b, nor + a, n); return 0; }
static int nor_program(uint32_t a, const void *b, size_t n) {
    assert(a >= area->start && a + n <= area->end && a / 256 == (a + n - 1) / 256);
    if (!powered()) return -1;
    for (size_t i = 0; i < n; ++i) nor[a + i] &= ((const uint8_t *)b)[i];
    return 0;
}
static int nor_erase(uint32_t a) {
    assert(a >= area->start && a < area->end && a % 4096 == 0);
    if (!powered()) return -1;
    ++erases;
    memset(nor + a, 0xff, 4096);
    return 0;
}

/* Beide Plaetze gegen nachgebildeten Flash: schreiben, pruefen, Stromausfall an jeder Stelle, nichts ausserhalb. */
static int changed_reader(void *ctx, uint32_t offset, void *buffer, uint32_t length) { /* andere Fassung: jedes Byte anders */
    if (reader(ctx, offset, buffer, length)) return -1;
    for (uint32_t i = 0; i < length; ++i) ((uint8_t *)buffer)[i] ^= 0x55;
    return 0;
}
static void test_slot(const struct lb_area *a) {
    static const struct lb_flash f = {nor_read, nor_program, nor_erase};
    static uint8_t before[0x200000];
    char v[LB_VERSION_MAX];
    uint32_t sectors = (size + 4095) / 4096;
    area = a;
    for (size_t i = 0; i < sizeof nor; ++i) nor[i] = (uint8_t)(i * 11 + i / 4096);
    memcpy(before, nor, sizeof nor);
    assert(lb_slot_length(&f, a) == 0 && lb_slot_peek(&f, a, v, 0) == 0 && !v[0]); /* Altdaten zaehlen nicht */
    assert(lb_slot_write(&f, a, reader, 0, size, "0.9.2", 0) && lb_slot_length(&f, a) == size);
    assert(lb_slot_peek(&f, a, v, 0) == size && !strcmp(v, "0.9.2"));
    assert(!memcmp(nor + lb_slot_data(a), file, size));
    nor[lb_slot_data(a) + 100] ^= 1; assert(lb_slot_length(&f, a) == 0); nor[lb_slot_data(a) + 100] ^= 1;
    memset(nor + a->start + 12, 0xff, LB_VERSION_MAX); /* Kopf von Update 5: ohne Version, aber gueltig */
    assert(lb_slot_length(&f, a) == size && lb_slot_peek(&f, a, v, 0) == size && !v[0]);
    erases = 0; /* dasselbe noch einmal: nur der Kopf wird neu geschrieben */
    assert(lb_slot_write(&f, a, reader, 0, size, "0.9.2", 0) && erases == 1 && lb_slot_length(&f, a) == size);
    fail_after = 0; /* Ausfall vor dem ersten Loeschen: der alte Stand bleibt gueltig */
    assert(!lb_slot_write(&f, a, changed_reader, 0, size, "1.0.0", 0));
    fail_after = -1;
    assert(lb_slot_length(&f, a) == size);
    /* Ausfall an wirklich jeder spaeteren Stelle, immer vom selben alten Stand aus: der Platz gilt als leer, der naechste Versuch gelingt. */
    static uint8_t old[0x60000];
    memcpy(old, nor + a->start, a->end - a->start);
    int cuts = 0;
    for (int cut = 1;; ++cut) {
        memcpy(nor + a->start, old, a->end - a->start);
        fail_after = cut;
        int done = lb_slot_write(&f, a, changed_reader, 0, size, "1.0.0", 0);
        fail_after = -1;
        if (!done) { assert(lb_slot_peek(&f, a, v, 0) == 0 && lb_slot_length(&f, a) == 0); ++cuts; }
        if (done || cut % 16 == 0) {
            assert(lb_slot_write(&f, a, changed_reader, 0, size, "1.0.0", 0) && lb_slot_length(&f, a) == size);
            assert(lb_slot_peek(&f, a, v, 0) == size && !strcmp(v, "1.0.0"));
            for (uint32_t i = 0; i < size; ++i) assert(nor[lb_slot_data(a) + i] == (uint8_t)(file[i] ^ 0x55));
        }
        if (done) break;
    }
    assert(cuts == (int)(sectors + (size + 255) / 256 + 1)); /* jeder Sektor, jede Seite und der Kopf */
    printf("%s: %d Stromausfaelle durchgespielt\n", a->magic, cuts);
    assert(!lb_slot_write(&f, a, reader, 0, lb_slot_max(a) + 1, "", 0) && !lb_slot_write(&f, a, reader, 0, 0, "", 0));
    assert(!memcmp(nor, before, a->start) && !memcmp(nor + a->end, before + a->end, sizeof nor - a->end));
}

/* Backup gegen nachgebildeten Flash: Inhalt stimmt, der Flash bleibt unveraendert, jeder Fehler wird bemerkt. */
static uint8_t card[LB_BACKUP_BYTES];
static uint32_t card_size, card_limit = sizeof card;
static int last_percent, percent_ok = 1;
static void on_percent(int p) { if (p < last_percent || p > 100) percent_ok = 0; last_percent = p; }
static int card_write(void *ctx, const void *b, uint32_t n) { (void)ctx; if (card_size + n > card_limit) return -1; memcpy(card + card_size, b, n); card_size += n; return 0; }
static int card_read(void *ctx, uint32_t at, void *b, uint32_t n) { (void)ctx; if (at + n > card_size) return -1; memcpy(b, card + at, n); return 0; }
static int no_program(uint32_t a, const void *b, size_t n) { (void)a; (void)b; (void)n; assert(0); return -1; }
static int no_erase(uint32_t a) { (void)a; assert(0); return -1; }
static void test_backup(void) {
    static const struct lb_flash f = {nor_read, no_program, no_erase};
    uint32_t crc;
    for (size_t i = 0; i < sizeof nor; ++i) nor[i] = (uint8_t)(i * 7 + i / 999);
    assert(lb_backup_copy(&f, card_write, 0, &crc, on_percent) && last_percent == 50);
    assert(lb_backup_check(&f, card_read, 0, crc, on_percent) && last_percent == 100 && percent_ok);
    assert(card_size == sizeof nor && !memcmp(card, nor, sizeof nor));
    card[1234567] ^= 1; assert(!lb_backup_check(&f, card_read, 0, crc, 0)); card[1234567] ^= 1;
    assert(!lb_backup_check(&f, card_read, 0, crc ^ 1, 0));
    card_size -= 4096; assert(!lb_backup_check(&f, card_read, 0, crc, 0));
    card_size = 0; card_limit = 1000000; assert(!lb_backup_copy(&f, card_write, 0, &crc, 0)); /* Karte voll */
}

/* Zurueckspielen: genau Einstellungen und Fotos, sonst nichts; jeder Abbruch laesst sich wiederholen. */
static int back_erases;
static int back_program(uint32_t a, const void *b, size_t n) {
    assert(a >= LB_RESTORE_START && a + n <= LB_RESTORE_END && a / 256 == (a + n - 1) / 256);
    if (!powered()) return -1;
    for (size_t i = 0; i < n; ++i) nor[a + i] &= ((const uint8_t *)b)[i];
    return 0;
}
static int back_erase(uint32_t a) {
    assert(a >= LB_RESTORE_START && a < LB_RESTORE_END && a % 4096 == 0);
    if (!powered()) return -1;
    ++back_erases;
    memset(nor + a, 0xff, 4096);
    return 0;
}
static void test_restore(void) {
    static const struct lb_flash f = {nor_read, back_program, back_erase};
    static uint8_t before[0x200000];
    assert(lb_backup_number("PIXI0012.BIN") == 12 && lb_backup_number("pixi9999.bin") == 9999);
    assert(!lb_backup_number("PIXI0000.BIN") && !lb_backup_number("PIXI012.BIN") && !lb_backup_number("PIXI00123.BIN") && !lb_backup_number("") &&
           !lb_backup_number("PIXI0012.BINX") && !lb_backup_number("PIXI0012.TXT") && !lb_backup_number("._PIXI0012.BIN"));
    for (size_t i = 0; i < sizeof card; ++i) card[i] = i % 8192 < 5000 ? (uint8_t)(i * 13 + i / 777) : 0xff;
    card_size = sizeof card;
    assert(!lb_restore_fits(card_read, 0)); /* Originalfirmware */
    memcpy(card + LB_RESTORE_START, "PXS1", 4);
    assert(lb_restore_fits(card_read, 0));
    for (size_t i = 0; i < sizeof nor; ++i) nor[i] = (uint8_t)(i * 5 + i / 333);
    memcpy(before, nor, sizeof nor);
    for (int cut = 0; cut < 3000; cut += 211) { fail_after = cut; int done = lb_restore_write(&f, card_read, 0, 0); fail_after = -1; if (cut < 200) assert(!done); }
    last_percent = 0; percent_ok = 1;
    assert(lb_restore_write(&f, card_read, 0, on_percent) && last_percent == 100 && percent_ok);
    assert(!memcmp(nor + LB_RESTORE_START, card + LB_RESTORE_START, LB_RESTORE_END - LB_RESTORE_START));
    assert(!memcmp(nor, before, LB_RESTORE_START) && !memcmp(nor + LB_RESTORE_END, before + LB_RESTORE_END, sizeof nor - LB_RESTORE_END));
    back_erases = 0;
    assert(lb_restore_write(&f, card_read, 0, 0) && !back_erases); /* gleich: kein Verschleiss */
    card_size = 0x150000; assert(!lb_restore_write(&f, card_read, 0, 0));
}

/* Merkzettel: Absturz zaehlen, sauberes Ende, Muell nach dem Einschalten, sicherer Start genau einmal. */
static void test_session(void) {
    char build[17];
    memset(sram, 0xa5, sizeof sram);
    assert(px_session_crashes(build) == 0 && !build[0] && !px_session_safe());
    px_session_begin("e22d1e466d54b4f7"); px_session_end();
    assert(px_session_crashes(build) == 0);
    px_session_begin("e22d1e466d54b4f7");
    assert(px_session_crashes(build) == 1 && !strcmp(build, "e22d1e466d54b4f7"));
    assert(px_session_crashes(build) == 0); /* danach nicht gestartet */
    for (int i = 1; i <= 3; ++i) { px_session_begin("abc"); assert(px_session_crashes(build) == i && !strcmp(build, "abc")); }
    px_session_begin("abc"); px_session_stable(); assert(px_session_crashes(build) == 1); /* lief laenger als eine Minute */
    px_session_ask_safe(1); assert(px_session_safe() && !px_session_safe());
    char number[9];
    assert(px_hand_take(number) == PX_H_NONE && !number[0]);
    px_hand_put(PX_H_OS, "ABCD1234"); assert(px_hand_take(number) == PX_H_OS && !strcmp(number, "ABCD1234") && px_hand_take(number) == PX_H_NONE);
    px_hand_put(PX_H_BACK, "00000000"); sram[1] ^= 1; assert(px_hand_take(number) == PX_H_NONE);
    for (int i = 0; i < 200000; ++i) { for (int k = 0; k < 4; ++k) sram[k] = (uint32_t)rand() << 16 ^ (uint32_t)rand(); if (i & 1) sram[0] = PX_HAND_MARK | (i % 6u); assert(px_hand_take(number) == PX_H_NONE); }
}

/* Schnelle Pruefsumme = alte Pruefsumme. */
static void test_crc(void) {
    for (uint32_t n = 0; n < 3000; n += 37) {
        uint32_t c = ~0x1234u;
        for (uint32_t i = 0; i < n; ++i) { c ^= file[i]; for (int k = 0; k < 8; ++k) c = c >> 1 ^ (0xedb88320u & -(c & 1u)); }
        assert(px_crc32(0x1234u, file, n) == ~c);
    }
}

int main(int argc, char **argv) {
    assert(argc == 3);
    FILE *f = fopen(argv[1], "rb");
    assert(f);
    fseek(f, 0, SEEK_END);
    size = (uint32_t)ftell(f);
    rewind(f);
    file = malloc(size);
    assert(file && fread(file, 1, size, f) == size);
    fclose(f);

    char build[25];
    assert(px_apx_verify(reader, 0, "action-vision", 0, build, 0) == PX_APX_OK && build[0]);
    assert(px_apx_verify(reader, 0, "silvergear-3222882", 0, build, 0) == PX_APX_BOARD);
    file[size - 5] ^= 1; assert(px_apx_verify(reader, 0, "action-vision", 0, build, 0) == PX_APX_CRC); file[size - 5] ^= 1;
    file[12] ^= 1; assert(px_apx_verify(reader, 0, "action-vision", 0, build, 0) == PX_APX_FORMAT); file[12] ^= 1;
    file[0] ^= 1; assert(px_apx_verify(reader, 0, "action-vision", 0, build, 0) == PX_APX_FORMAT); file[0] ^= 1;
    uint32_t full = size;
    size = full / 2; assert(px_apx_verify(reader, 0, "action-vision", 0, build, 0) == PX_APX_IO);
    size = 40; assert(px_apx_verify(reader, 0, "action-vision", 0, build, 0) == PX_APX_IO);
    size = full;

    struct lb_state s;
    struct lb_info in = {"HOSTTEST", 1, 3, 1, 1, 5, 8, 1, 1, 1, 1, "7.9 GB", "OK", "4.05 V"};
    lb_init(&s); s.os = 1; strcpy(s.os_version, "0.9.2");
    shot(&s, &in, argv[2], "lb_boot");
    assert(lb_second(&s) == LB_NONE && lb_second(&s) == LB_NONE && lb_second(&s) == LB_START && s.page == LB_MENU);
    lb_init(&s);
    assert(lb_key_press(&s, LB_OK) == LB_NONE && s.page == LB_MENU); /* Taste bricht Autostart ab */
    assert(lb_second(&s) == LB_NONE);
    shot(&s, &in, argv[2], "lb_menu");
    assert(lb_key_press(&s, LB_OK) == LB_START);
    lb_key_press(&s, LB_DOWN);
    assert(lb_key_press(&s, LB_OK) == LB_SAFE);
    s.item = LB_ITEM_DIAG;
    assert(lb_key_press(&s, LB_OK) == LB_PROBE && s.page == LB_DIAG);
    lb_key_press(&s, LB_LEFT);
    assert(s.page == LB_DIAG);
    shot(&s, &in, argv[2], "lb_diag");
    struct lb_info other = {"HOSTTEST", 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, "", "", ""};
    shot(&s, &other, argv[2], "lb_diag_wait");
    other = in; other.keys_seen = 31; other.keys_held = 0;
    shot(&s, &other, argv[2], "lb_diag_ok");
    strcpy(other.app, "kaputt"); other.app_ok = 0; other.external_power = other.usb_connected = 0;
    shot(&s, &other, argv[2], "lb_diag_bad");
    lb_key_press(&s, LB_HOME);
    assert(s.page == LB_MENU);
    s.item = LB_ITEM_BACKUP;
    assert(lb_key_press(&s, LB_OK) == LB_BACKUP);
    /* Alle Seiten in jedem Zustand zeichnen, nichts daneben. */
    for (int page = 0; page <= LB_FLASHING; ++page)
        for (int t = 0; t < 1200; ++t) {
            s.page = (enum lb_page)page; s.item = t % LB_ITEMS; s.clock = t; s.percent = t % 101; s.good = t & 1; s.title = "Titel"; s.detail = "Text"; s.seconds = 1 + t % 3;
            lb_render(&s, &in, fb);
            for (int i = 0; i < 64; ++i) assert(!fb[PX_W * PX_H + i]);
        }
    for (int i = 0; i < LB_ITEMS; ++i) { char n[24]; snprintf(n, sizeof n, "lb_menu%d", i); s.page = LB_MENU; s.item = i; s.clock = 7 + i; shot(&s, &in, argv[2], n); }
    lb_message(&s, "Backup fertig", "BACKUP/PIXI0001.BIN", 1); shot(&s, &in, argv[2], "lb_good");
    lb_message(&s, "Keine Karte", "oder Format nicht lesbar", 0); shot(&s, &in, argv[2], "lb_bad");
    s.page = LB_MENU; s.item = 0;
    /* Zufallstest */
    unsigned seed = 7;
    for (int i = 0; i < 100000; ++i) {
        seed = seed * 1103515245u + 12345u;
        enum lb_action a = lb_key_press(&s, (enum lb_key)(1 + (seed >> 16) % 6));
        assert(s.item >= 0 && s.item < LB_ITEMS);
        assert(a == LB_NONE || s.item == LB_ITEM_OS || s.item == LB_ITEM_START || s.item == LB_ITEM_SAFE || s.item == LB_ITEM_RESTORE || s.item == LB_ITEM_REBOOT || s.item == LB_ITEM_DIAG || s.item == LB_ITEM_UPDATE || s.item == LB_ITEM_BACKUP);
    }
    test_items();
    test_update(&in, argv[2]);
    test_os(&in, argv[2]);
    if (size <= lb_slot_max(&lb_rec)) test_slot(&lb_rec);
    if (size <= lb_slot_max(&lb_os)) test_slot(&lb_os);
    test_backup();
    test_restore();
    test_session();
    test_crc();
    /* PixelOS erkennt man an der Kennung mit Version; eine Recovery enthaelt nur die Kennung ohne Version. */
    char version[PX_VERSION_MAX];
    enum px_apx os = px_apx_verify(reader, 0, "action-vision", LB_OS_MARK, build, version);
    const char *named = strstr(argv[1], "PIXELOS-"); /* PIXELOS-1.0.3.APX: die Version steht im Namen */
    if (named && strchr(named, '.') != strstr(named, ".APX")) assert(os == PX_APX_OK && !strncmp(version, named + 8, strlen(version)) && !strcmp(named + 8 + strlen(version), ".APX"));
    else assert(os == PX_APX_KIND || (os == PX_APX_OK && !version[0]));
    /* Nur eine echte Recovery wird als Recovery angenommen. */
    int recovery = strstr(argv[1], "RECOVERY") != 0;
    assert(px_apx_verify(reader, 0, "action-vision", LB_MARK, build, 0) == (recovery ? PX_APX_OK : PX_APX_KIND));
    free(file);
    puts("Lifeboat-Test OK");
    return 0;
}
