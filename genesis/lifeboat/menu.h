/* Lifeboat: Seiten, Tasten, Darstellung. Keine Hardwarezugriffe. */
#ifndef PX_LIFEBOAT_MENU_H
#define PX_LIFEBOAT_MENU_H
#include "../src/figure.h"

#ifdef LB_SLOT /* aktualisierbare Recovery, laeuft aus dem Update-Platz */
#define LB_VERSION "Update 11"
#else /* Kern: liegt am Anfang des Flash und wird von der Kamera nie beschrieben */
#define LB_VERSION "1.0"
#endif
#define LB_COUNTDOWN 3
#define LB_MARK "PIXI BIOS  LIFEBOAT" /* steht in jeder Recovery, daran wird die Datei erkannt */
#define LB_OS_MARK "@PixelOS-Version:" /* steht in jedem PixelOS ab 0.9.2 (src/main.c), dahinter die Version */

enum lb_key { LB_UP = 1, LB_DOWN, LB_LEFT, LB_RIGHT, LB_OK, LB_HOME };
enum lb_page { LB_BOOT, LB_MENU, LB_MESSAGE, LB_DIAG, LB_INFO, LB_CONFIRM, LB_FLASHING };
/* Auftrag an die Hardwareschicht. */
enum lb_action { LB_NONE, LB_START, LB_SAFE, LB_REBOOT, LB_ASK_UPDATE, LB_UPDATE, LB_RUN_SLOT, LB_BACKUP, LB_ASK_RESTORE, LB_RESTORE, LB_PROBE,
                 LB_ASK_OS, LB_OS_UPDATE };
enum lb_item { LB_ITEM_START, LB_ITEM_SAFE, LB_ITEM_OS, LB_ITEM_BACKUP, LB_ITEM_RESTORE, LB_ITEM_UPDATE, LB_ITEM_DIAG, LB_ITEM_INFO, LB_ITEM_REBOOT, LB_ITEMS };

struct lb_state {
    enum lb_page page;
    int item, seconds;
    const char *title, *detail; /* Meldung */
    int good;
    int yes, percent; /* Sicherheitsabfrage, Fortschritt */
    int clock; /* 20 je Sekunde, bewegt den kleinen Claude */
    enum lb_action ask; /* was die Sicherheitsabfrage bei JA ausloest */
    int crashes; /* PixelOS so oft hintereinander abgestuerzt */
    int slot; /* gueltige neue Recovery im Update-Platz */
    int os; char os_version[12]; /* PixelOS im Flash; Version leer = unbekannt */
    int usb, pull; /* der PC hat die Karte; fragt gerade, ob sie ausgeworfen ist */
};
struct lb_info {
    const char *build_id;
    int battery_valid, battery_level, external_power, usb_connected;
    int keys_seen, keys_held; /* Bitmaske 0..4: hoch, runter, links, rechts, Ausloeser */
    int probed, card_ok, app_ok, flash_ok; /* Diagnose: Karte, PixelOS im Flash, Flash; gilt erst mit probed */
    char card[12], app[12], volt[12]; /* Anzeige dazu */
};

static void lb_init(struct lb_state *s) { s->page = LB_BOOT; s->item = 0; s->seconds = LB_COUNTDOWN; s->title = s->detail = ""; s->good = 0; s->yes = s->percent = s->slot = s->clock = s->crashes = s->os = s->usb = s->pull = 0; s->os_version[0] = 0; s->ask = LB_NONE;
#ifdef LB_SLOT
    s->page = LB_MENU; /* der Countdown lief schon im Kern */
#endif
}

static void lb_message(struct lb_state *s, const char *title, const char *detail, int good) {
    s->page = LB_MESSAGE; s->title = title; s->detail = detail; s->good = good;
}

static void lb_confirm(struct lb_state *s, enum lb_action ask, const char *detail) {
    s->page = LB_CONFIRM; s->ask = ask; s->detail = detail; s->yes = 0;
}
#ifdef LB_SLOT
/* Die Kamera braucht die Karte, aber der PC hat darauf geschrieben und sie nicht ausgeworfen. */
static void lb_ask_pull(struct lb_state *s, enum lb_action ask) { lb_confirm(s, ask, ""); s->pull = 1; }
#endif

#ifndef LB_SLOT
/* Beim Einschalten: Nach dem zweiten Absturz hintereinander nicht mehr von allein starten. */
static void lb_crashed(struct lb_state *s, int crashes) {
    s->crashes = crashes;
    if (crashes < 2) return;
    s->item = LB_ITEM_SAFE;
    lb_message(s, "Abgestürzt", "Probier \"Sicher starten\"", 0);
}
#endif

/* Eine Sekunde ist vorbei. */
static enum lb_action lb_second(struct lb_state *s) {
    if (s->page != LB_BOOT) return LB_NONE;
    if (--s->seconds > 0) return LB_NONE;
    s->page = LB_MENU; /* schlaegt der Start fehl, bleibt man in der Recovery */
    if (!s->os && s->slot) return LB_RUN_SLOT; /* ohne PixelOS gleich ins normale Rettungsmenue */
    return LB_START;
}

static enum lb_action lb_key_press(struct lb_state *s, enum lb_key k) {
    switch (s->page) {
    case LB_BOOT: /* jede Taste: Recovery statt Autostart; Runter bzw. Power immer die des Kerns */
        s->page = LB_MENU;
        if (s->slot && k != LB_DOWN && k != LB_HOME) return LB_RUN_SLOT;
        break;
    case LB_MENU:
        if (k == LB_UP) s->item = (s->item + LB_ITEMS - 1) % LB_ITEMS;
        else if (k == LB_DOWN) s->item = (s->item + 1) % LB_ITEMS;
        else if (k == LB_OK) {
            if (s->item == LB_ITEM_START) return LB_START;
            if (s->item == LB_ITEM_SAFE) return LB_SAFE;
            if (s->item == LB_ITEM_OS) return LB_ASK_OS;
            if (s->item == LB_ITEM_RESTORE) return LB_ASK_RESTORE;
            if (s->item == LB_ITEM_UPDATE) return LB_ASK_UPDATE;
            if (s->item == LB_ITEM_REBOOT) return LB_REBOOT;
            if (s->item == LB_ITEM_DIAG) { s->page = LB_DIAG; return LB_PROBE; }
            if (s->item == LB_ITEM_INFO) s->page = LB_INFO;
            else return LB_BACKUP;
        }
        break;
    case LB_CONFIRM: /* Vorauswahl NEIN; nur JA plus Ausloeser startet */
        if (k == LB_UP || k == LB_DOWN) s->yes = !s->yes;
        else if (k == LB_OK && s->yes) { s->yes = 0; return s->ask; }
        else { s->yes = s->pull = 0; s->page = LB_MENU; }
        break;
    case LB_FLASHING: break; /* waehrend des Schreibens wird nichts angenommen */
    case LB_DIAG: /* LINKS wird getestet, zurueck geht es mit Power */
        if (k == LB_HOME) s->page = LB_MENU;
        break;
    default:
        if (k == LB_LEFT || k == LB_HOME || k == LB_OK) s->page = LB_MENU;
    }
    return LB_NONE;
}

#define LB_GREEN PX_RGB(60, 255, 110)
#define LB_GREEN_MID PX_RGB(30, 165, 85)
#define LB_GREEN_DARK PX_RGB(10, 70, 40)

static void lb_center(uint16_t *fb, int y, const char *t, int scale, uint16_t c) { px_text(fb, (PX_W - px_text_width(t, scale)) / 2, y, t, scale, c); }

/* Rettungsring, Mitte bei cx, cy. */
static void lb_ring(uint16_t *fb, int cx, int cy) {
    for (int y = -8; y <= 8; ++y)
        for (int x = -8; x <= 8; ++x) {
            int d = x * x + y * y;
            if (d <= 68 && d >= 14) px_dot(fb, cx + x, cy + y, (x > 2 || x < -2) && (y > 2 || y < -2) ? PX_WHITE : PX_RGB(235, 60, 50));
        }
}

/* Paket mit dem neuen PixelOS, Mitte bei cx, cy. */
static void lb_parcel(uint16_t *fb, int cx, int cy) {
    px_rect(fb, cx - 9, cy - 7, 18, 14, PX_RGB(190, 135, 75));
    px_rect(fb, cx - 9, cy - 7, 18, 4, PX_RGB(220, 170, 105));
    px_rect(fb, cx - 2, cy - 7, 4, 14, LB_GREEN);
}

/* Eine Taste der gemalten Kamera: leer = noch nie, dunkel = war schon, hell = gerade gedrueckt. key 0..3 mit Pfeil. */
static void lb_diag_key(uint16_t *fb, const struct lb_info *in, int key, int x, int y, int w, int h) {
    int held = in->keys_held >> key & 1, seen = in->keys_seen >> key & 1;
    px_rect(fb, x, y, w, h, held || seen ? LB_GREEN : LB_GREEN_MID);
    if (!held) px_rect(fb, x + 1, y + 1, w - 2, h - 2, seen ? LB_GREEN_DARK : 0);
    uint16_t c = held ? 0 : seen ? LB_GREEN : LB_GREEN_MID;
    for (int i = 0; key < 4 && i < 4; ++i) {
        int cx = x + w / 2, cy = y + h / 2, n = 1 + i * 2;
        if (key == 0) px_rect(fb, cx - i, cy - 2 + i, n, 1, c);
        else if (key == 1) px_rect(fb, cx - i, cy + 2 - i, n, 1, c);
        else if (key == 2) px_rect(fb, cx - 2 + i, cy - i, 1, n, c);
        else px_rect(fb, cx + 2 - i, cy - i, 1, n, c);
    }
}

/* Diagnose: die Kamera von hinten zum Durchdruecken, rechts was die Pruefung gefunden hat, unten Farben fuers Display. */
static void lb_diag(uint16_t *fb, const struct lb_state *s, const struct lb_info *in) {
    static const uint16_t bar[8] = {PX_RGB(255, 0, 0), PX_RGB(0, 255, 0), PX_RGB(0, 0, 255), PX_RGB(255, 255, 0),
                                    PX_RGB(0, 255, 255), PX_RGB(255, 0, 255), PX_RGB(255, 255, 255), PX_RGB(128, 128, 128)};
    static const char *const label[6] = {"Karte", "PixelOS", "Flash", "Akku", "Strom", "USB"};
    const char *value[6] = {in->card, in->app, in->flash_ok ? "OK" : "Fehler", in->battery_valid ? in->volt : "?",
                            in->external_power ? "Kabel" : "Akku", in->usb_connected ? "verbunden" : "nicht dran"};
    int ok[6] = {in->card_ok, in->app_ok, in->flash_ok, in->battery_valid && (in->external_power || in->battery_level > 1), 1, 1};
    int bad = 0, keys = (in->keys_seen & 31) == 31, held = in->keys_held;
    for (int i = 0; i < 6; ++i) {
        int y = 26 + i * 20, wait = i < 3 && !in->probed;
        if (!wait && !ok[i]) bad = 1;
        px_rect(fb, 138, y + 1, 5, 5, wait ? LB_GREEN_DARK : ok[i] ? LB_GREEN : PX_AMBER);
        px_text(fb, 148, y, label[i], 1, LB_GREEN_MID);
        px_text(fb, 148, y + 9, wait ? "prüfe..." : value[i], 1, wait ? LB_GREEN_MID : ok[i] ? LB_GREEN : PX_AMBER);
    }
    lb_diag_key(fb, in, 4, 94, 31, 24, 10);
    px_rect(fb, 6, 40, 124, 88, LB_GREEN_MID);
    px_rect(fb, 8, 42, 120, 84, 0);
    px_rect(fb, 13, 48, 62, 72, LB_GREEN_MID);
    px_rect(fb, 14, 49, 60, 70, PX_RGB(10, 16, 44));
    lb_diag_key(fb, in, 0, 95, 62, 15, 15);
    lb_diag_key(fb, in, 1, 95, 94, 15, 15);
    lb_diag_key(fb, in, 2, 79, 78, 15, 15);
    lb_diag_key(fb, in, 3, 111, 78, 15, 15);
    /* Er schaut dahin, wo gedrueckt wird; sind alle Tasten durch, freut er sich. */
    int all = keys && in->probed && !bad;
    px_rect(fb, 14, 111, 60, 8, LB_GREEN_DARK);
    px_actor(fb, 29, 79, all ? PX_EYES_HAPPY : held & 1 ? PX_EYES_UP : held & 2 ? PX_EYES_CLOSED : held & 16 ? PX_EYES_SHOCK : PX_EYES_GLASSES,
             held & 4 ? -3 : held & 8 ? 3 : 0, 0, all ? PX_ARMS_WAVE : PX_ARMS_DOWN, s->clock);
    px_text(fb, 8, 135, !keys ? "Drück alle Tasten" : !in->probed ? "Prüfe..." : bad ? "Orange anschauen" : "Alles in Ordnung!", 1,
            keys && bad ? PX_AMBER : LB_GREEN);
    for (int i = 0; i < 8; ++i) px_rect(fb, 6 + i * 26, 150, 26, 9, bar[i]);
}

/* Bullauge neben dem Menue: der kleine Claude im Rettungsboot, seine Laune passt zum gewaehlten Punkt. */
static void lb_window(uint16_t *fb, int item, int t) {
    static const uint8_t star[9][2] = {{152, 34}, {170, 42}, {160, 56}, {188, 62}, {176, 74}, {205, 46}, {150, 80}, {200, 84}, {164, 92}};
    int bob = px_wave[t / 6 & 7], x = 163, y = 109 + bob, blink = t % 90 < 4;
    px_rect(fb, 142, 23, 72, 135, LB_GREEN_MID);
    px_rect(fb, 144, 25, 68, 131, PX_RGB(10, 16, 44));
    for (int i = 0; i < 9; ++i) px_rect(fb, star[i][0], star[i][1], 1 + ((t / 16 + i) % 5 == 0), 1, PX_WHITE);
    px_rect(fb, 191, 30, 10, 14, PX_RGB(255, 236, 170)); px_rect(fb, 189, 32, 14, 10, PX_RGB(255, 236, 170)); /* Mond */
    px_rect(fb, 187, 31, 9, 9, PX_RGB(10, 16, 44));
    enum px_eyes eyes = PX_EYES_OPEN;
    enum px_arms arms = PX_ARMS_DOWN;
    if (item == LB_ITEM_START) { eyes = PX_EYES_HAPPY; arms = PX_ARMS_WAVE; }
    else if (item == LB_ITEM_DIAG) eyes = PX_EYES_GLASSES;
    else if (item == LB_ITEM_SAFE) arms = PX_ARMS_UP;
    else if (item == LB_ITEM_RESTORE) { eyes = PX_EYES_UP; arms = PX_ARMS_UP; }
    else if (item == LB_ITEM_BACKUP) { eyes = PX_EYES_HAPPY; arms = PX_ARMS_UP; }
    else if (item == LB_ITEM_OS) { eyes = PX_EYES_HAPPY; arms = PX_ARMS_UP; }
    else if (item == LB_ITEM_UPDATE || item == LB_ITEM_INFO) eyes = PX_EYES_UP;
    else if (item == LB_ITEM_REBOOT) eyes = PX_EYES_CLOSED;
    if (blink && eyes == PX_EYES_OPEN) eyes = PX_EYES_CLOSED;
    px_buddy(fb, x, y, eyes, 0, 8, 8);
    px_arms(fb, x, y, arms, t);
    if (item == LB_ITEM_SAFE) lb_ring(fb, x + 15, y - 9);
    else if (item == LB_ITEM_RESTORE) px_sprite(fb, x + 7, y - 17 - (31 - t % 32), px_polaroid, 15, 0, PX_H); /* kommt von oben zurueck */
    else if (item == LB_ITEM_BACKUP) px_sprite(fb, x + 7, y - 17, px_polaroid, 15, 0, PX_H); /* bringt die Daten in Sicherheit */
    else if (item == LB_ITEM_OS) lb_parcel(fb, x + 15, y - 9);
    else if (item == LB_ITEM_UPDATE) px_spark(fb, x + 15, y - 10, t, PX_CLAUDE);
    else if (item == LB_ITEM_INFO) px_text(fb, x + 13, y - 11, "?", 1, PX_WHITE);
    else if (item == LB_ITEM_REBOOT) { px_sprite(fb, x + 6, y - 11, px_cap, 13, 0, PX_H); px_zzz(fb, x + 30, y - 8, t); }
    px_boat(fb, 148, 132 + bob);
    px_sea(fb, 144, 68, 143, 156, t);
}

static void lb_render(const struct lb_state *s, const struct lb_info *in, uint16_t *fb) {
    static const char *const items[LB_ITEMS] = {"PixelOS starten", "Sicher starten", "PixelOS-Update", "Backup auf Karte", "Backup zurück",
                                                "Recovery-Update", "Diagnose", "Systeminfo", "Neu starten"};
    px_rect(fb, 0, 0, PX_W, PX_H, 0);
    px_text(fb, 6, 5, LB_MARK, 1, LB_GREEN);
#ifndef LB_SLOT /* der Kern ist nur die Reserve, wenn die eigentliche Recovery fehlt: deutlich anders aussehen */
    if (s->page != LB_BOOT) px_text(fb, 214 - px_text_width("NOTFALL " LB_VERSION, 1), 5, "NOTFALL " LB_VERSION, 1, PX_AMBER);
    else
#endif
    px_text(fb, 214 - px_text_width(LB_VERSION, 1), 5, LB_VERSION, 1, LB_GREEN_MID);
    px_rect(fb, 0, 18, PX_W, 1, LB_GREEN_MID);
    const char *hint = "Links: Zurück";
    if (s->page == LB_BOOT) {
        static const uint16_t logo[11] = {0x07e0, 0x0ff0, 0xffff, 0x8001, 0x83c1, 0x8661, 0x8421, 0x8661, 0x83c1, 0x8001, 0xffff};
        for (int r = 0; r < 11; ++r)
            for (int c = 0; c < 16; ++c)
                if (logo[r] & (0x8000 >> c)) px_rect(fb, 70 + c * 5, 28 + r * 5, 4, 4, LB_GREEN);
        char line[] = "> PIXELOS STARTET IN ?";
        line[sizeof line - 2] = (char)('0' + s->seconds);
        const char *say = s->os ? line : "> PIXELOS FEHLT";
        px_text(fb, 6, 96, say, 1, s->os ? LB_GREEN : PX_AMBER);
        px_rect(fb, 10 + px_text_width(say, 1), 96, 5, 7, s->os ? LB_GREEN : PX_AMBER); /* Cursor */
        px_rect(fb, 6, 112, 208, 14, LB_GREEN_MID);
        px_rect(fb, 8, 114, 204, 10, 0);
        for (int i = 0; i <= LB_COUNTDOWN - s->seconds; ++i) px_rect(fb, 10 + i * 50, 116, 46, 6, LB_GREEN);
        px_text(fb, 6, 136, "> TASTE: RECOVERY", 1, LB_GREEN_MID);
        if (s->slot) px_text(fb, 6, 150, "> RUNTER: NOTFALL", 1, LB_GREEN_DARK);
        if (s->crashes) px_text(fb, 6, 163, "> LETZTES MAL ABGESTÜRZT", 1, PX_AMBER);
        hint = "";
    } else if (s->page == LB_MENU) {
        for (int i = 0; i < LB_ITEMS; ++i) {
            int y = 24 + i * 15;
            if (i == s->item) px_rect(fb, 6, y, 132, 14, LB_GREEN_DARK);
            if (i == s->item) px_text(fb, 10, y + 4, ">", 1, LB_GREEN);
            px_text(fb, 20, y + 4, items[i], 1, i == LB_ITEM_OS && !s->os ? PX_AMBER : LB_GREEN);
        }
        lb_window(fb, s->item, s->clock);
        hint = "Auslöser: Wählen";
        if (s->usb) px_text(fb, 214 - px_text_width("Karte am PC", 1), 165, "Karte am PC", 1, LB_GREEN);
#ifdef LB_SLOT
    } else if (s->page == LB_CONFIRM && s->pull) {
        lb_center(fb, 30, "AUSGEWORFEN?", 2, PX_AMBER);
        lb_center(fb, 54, "Der PC benutzt die Karte noch.", 1, LB_GREEN);
        lb_center(fb, 66, "Wirf sie erst am PC aus,", 1, LB_GREEN);
        lb_center(fb, 78, "sonst gehen Dateien kaputt.", 1, LB_GREEN);
        for (int i = 0; i < 2; ++i) {
            int y = 100 + i * 24;
            if (i == s->yes) px_rect(fb, 40, y - 5, 140, 21, LB_GREEN_DARK);
            lb_center(fb, y, !i ? "ZURÜCK" : "JA, WEITER", 1, LB_GREEN);
        }
        hint = "Hoch/Runter  Auslöser: OK";
#endif
    } else if (s->page == LB_CONFIRM) {
        int back = s->ask == LB_RESTORE, os = s->ask == LB_OS_UPDATE;
        const char *now = !s->os ? "fehlt" : s->os_version[0] ? s->os_version : "da";
        lb_center(fb, 30, back ? "ZURÜCKSPIELEN?" : os ? "PIXELOS-UPDATE?" : "WIRKLICH FLASHEN?", 2, PX_AMBER);
        if (os) {
            px_text(fb, 62, 54, "Jetzt", 1, LB_GREEN_MID); px_text(fb, 110, 54, now, 1, LB_GREEN);
            px_text(fb, 62, 66, "Neu", 1, LB_GREEN_MID); px_text(fb, 110, 66, s->detail, 1, LB_GREEN);
        } else {
            lb_center(fb, 54, back ? s->detail : "Neue Recovery:", 1, LB_GREEN);
            lb_center(fb, 66, back ? "Ersetzt interne Fotos" : s->detail, 1, LB_GREEN);
        }
        lb_center(fb, 78, back ? "und Einstellungen" : os ? "Fotos und Einstellungen bleiben" : "Der Kern bleibt unberührt", 1, back ? LB_GREEN : LB_GREEN_MID);
        for (int i = 0; i < 2; ++i) {
            int y = 100 + i * 24;
            if (i == s->yes) px_rect(fb, 40, y - 5, 140, 21, LB_GREEN_DARK);
            lb_center(fb, y, !i ? "NEIN" : back ? "JA, ERSETZEN" : os ? "JA, INSTALLIEREN" : "JA, FLASHEN", 1, LB_GREEN);
        }
        hint = "Hoch/Runter  Auslöser: OK";
    } else if (s->page == LB_FLASHING) {
        char line[5] = "   %";
        int p = s->percent, step = p & 1, x = 8 + p * 174 / 100;
        line[2] = (char)('0' + p % 10);
        if (p >= 10) line[1] = (char)('0' + p / 10 % 10);
        if (p >= 100) line[0] = '1';
        lb_center(fb, 26, s->title, 2, LB_GREEN);
        lb_center(fb, 46, line, 3, LB_GREEN);
        /* Er traegt die Daten auf dem Balken entlang. */
        px_actor(fb, x, 78, p >= 100 ? PX_EYES_HAPPY : PX_EYES_OPEN, p >= 100 ? 0 : 3, p < 100, PX_ARMS_UP, step * 2);
        px_rect(fb, x + 5, 71, 20, 6, PX_WHITE); px_rect(fb, x + 6, 72, 18, 3, PX_BLUE);
        px_rect(fb, 6, 110, 208, 18, LB_GREEN_MID);
        px_rect(fb, 8, 112, 204, 14, 0);
        px_rect(fb, 10, 114, p * 2, 10, LB_GREEN);
        lb_center(fb, 138, "NICHT AUSSCHALTEN", 1, PX_AMBER);
        lb_center(fb, 150, s->detail, 1, PX_AMBER);
        hint = "";
    } else if (s->page == LB_MESSAGE) {
        int bob = px_wave[s->clock / 6 & 7];
        lb_center(fb, 38, s->title, 2, s->good ? PX_GREEN : PX_AMBER);
        lb_center(fb, 64, s->detail, 1, LB_GREEN);
        px_actor(fb, 95, 105 + bob, s->good ? PX_EYES_HAPPY : PX_EYES_SAD, 0, 0, s->good ? PX_ARMS_WAVE : PX_ARMS_DOWN, s->clock);
        px_boat(fb, 80, 128 + bob);
        px_sea(fb, 0, PX_W, 139, 160, s->clock);
    } else if (s->page == LB_DIAG) {
        lb_diag(fb, s, in);
        hint = "Power kurz: Zurück";
    } else {
        static const char *const rows[][2] = {{"Version", LB_VERSION}, {"Board", "action-vision"}, {"CPU", "JT5295 / OR1K"},
                                              {"Speicher", "2 MB, 5E4015"}, {"BootROM", "Auslöser + Einschalten"}, {"Kern", "nur am PC änderbar"}};
        for (int i = 0; i < 6; ++i) {
            px_text(fb, 10, 34 + i * 13, rows[i][0], 1, LB_GREEN_MID);
            px_text(fb, 80, 34 + i * 13, rows[i][1], 1, LB_GREEN);
        }
        px_text(fb, 10, 112, "Build-ID", 1, LB_GREEN_MID);
        px_text(fb, 80, 112, in->build_id, 1, LB_GREEN);
        px_text(fb, 10, 125, "PixelOS", 1, LB_GREEN_MID);
        px_text(fb, 80, 125, !s->os ? "fehlt" : s->os_version[0] ? s->os_version : "im Flash", 1, s->os ? LB_GREEN : PX_AMBER);
    }
    px_text(fb, 8, 165, hint, 1, LB_GREEN_MID);
    /* Roehrenmonitor: jede zweite Zeile dunkler */
    for (int y = 1; y < PX_H; y += 2)
        for (int x = 0; x < PX_W; ++x) fb[y * PX_W + x] = (uint16_t)((fb[y * PX_W + x] >> 1) & 0x7bef);
}
#endif
