/* PixelOS-Kern: Seiten, Tasten, Darstellung. Keine Hardwarezugriffe. */
#ifndef PX_APP_H
#define PX_APP_H
#include "gfx.h"
#include "snake.h"
#include "memo.h"
#include "date.h"

#define PX_VERSION "1.1.1"
#define PX_VERSION_CODE 115 /* gemerkt: nach einem Update freut sich Claude */
#define PX_CODENAME "FOUNDATION"

enum px_key { PX_UP = 1, PX_DOWN, PX_LEFT, PX_RIGHT, PX_OK, PX_HOME };
/* Reihenfolge der ersten vier = Kacheln im Menue. */
#include "measure.h"
enum px_page { PX_CAMERA, PX_GALLERY, PX_GAMES, PX_SETTINGS, PX_SYSINFO, PX_LIFEBOAT, PX_BATTERY, PX_STORAGE, PX_USB, PX_SNAKE, PX_DISPLAY, PX_NAME, PX_DOOM, PX_MEMO, PX_CLOCK, PX_ABOUT, PX_TOUR, PX_MENU, PX_BOOT };
enum px_sd_state { PX_SD_UNCHECKED, PX_SD_CHECKING, PX_SD_OK, PX_SD_NONE, PX_SD_UNREADABLE };

/* Messwerte und Build-Angaben, die nur die Hardwareschicht kennt. */
struct px_info {
    const char *build_id, *build_date;
    uint32_t uptime_s, cpu_hz;
    int usb_connected, usb_high_speed;
    int battery_ready;                 /* Treiber gestartet */
    int battery_valid, battery_level;  /* Stufe 0..5, nur gueltig wenn battery_valid */
    uint32_t battery_mv;
    int external_power;
    enum px_sd_state sd_state;
    uint32_t sd_card_mb, sd_total_mb, sd_free_mb; /* MB = 1 000 000 Byte, wie auf der Verpackung */
    const char *sd_format;
    int camera_error;
    int camera_fps;
    const char *camera_message;
    int delete_failed, usb_error, internal, countdown, timer, zoom, anim;
    int video, recording;
    uint32_t record_s;
    /* Galerie */
    int gallery_state, full_ok;
    unsigned thumb_ok, thumb_bad; /* Bit je Feld der aktuellen Seite */
    const uint16_t *thumbs;       /* PX_PER_PAGE Bilder PX_THUMB_W x PX_THUMB_H */
    const uint16_t *full;         /* PX_W x PX_FULL_H */
    int lapse, lapse_frames;      /* Zeitraffer: Abstand 0..2, aufgenommene Bilder */
    uint32_t ram_used_kb, stack_used_b; /* 0 = unbekannt; Stapel: bisher hoechster Stand */
    int safe;  /* Sicherer Start aus der Recovery */
    int light; /* Beleuchtung: 0 voll, 1 per Timer gedimmt, 2 ueber die Display-Spannung */
    const char *launch_error; /* warum DOOM oder das Rettungsmenue nicht starten konnte, sonst 0 */
    int bye; /* Power wird gehalten: Schritte seit dem Druecken, sonst 0 */
    int usb_busy; /* der PC hat gerade erst geschrieben */
    int help; /* Tastenhilfe der Kamera zeigen */
    int rtc_ok; uint32_t rtc_s; /* Uhr gestellt, Sekunden seit 1.1.2000 (date.h) */
    int battery_rest; /* Minuten, auf 5 gerundet; 1 = gleich leer, 0 = unbekannt (battery_time.h) */
};

#define PX_PER_PAGE 6
#define PX_THUMB_W 68
#define PX_THUMB_H 50
#define PX_FULL_H 164
enum px_gallery_state { PX_GAL_LOADING, PX_GAL_OK, PX_GAL_EMPTY, PX_GAL_NO_CARD };

#ifndef PX_NAME_LEN
#define PX_NAME_LEN 8
#define PX_NAME_CHARS 41 /* Leerzeichen, A-Z, ÄÖÜ, 0-9, Bindestrich */
#endif
/* Zustand des kleinen Claude, Verhalten in claude.h. */
struct px_claude { int scene, t, page, bright, since, clock, idle, wait, quiet, chased, code, startle, told, miss, party, shades, from;
    int kind, last, last_t, came, usb, floor; /* Art des Besuchs, vorige Szene, Seite geoeffnet, USB lief, Boden */
    int here, busy, join; /* ist er auf dieser Seite dabei, laeuft Countdown/Zeitraffer, macht er dabei mit */
    int due, meet, gone, rest, knock, si_x, si_y, note_x; /* Silicon: angemeldet, Schritt des Treffens, Schritt des Abschieds, Pause, Rechts-Druecke */
    uint32_t rng, shots; /* shots: gemachte Fotos, fuer die Andenken */ };

/* Anleitung (tour.h): steht noch aus, Seite, Schritte seit dem Umblaettern, gedrueckte Pfeile, geschafft, letzter Pfeil. */
struct px_tour { int due, step, t, keys, done, last; };
enum px_party { PX_PARTY_NONE, PX_PARTY_UPDATE, PX_PARTY_TOUR, PX_PARTY_MEMO }; /* warum es Konfetti gibt */

struct px_app { enum px_page page; int focus, setting, scroll, boot, sd_request, reboot, shutter, photos, sel, view, video, recording, clips, playing;
    int confirm, del, usb_write, usb_request, usb_on;
    int backup; /* Backup fuer die App laeuft: Prozent + 1, sonst 0 */
    int game, launch; /* Zeile in SPIELE (enum px_game); DOOM oder Rettungsmenue starten (ersetzt PixelOS im Speicher), -1 = ging nicht */
    int timer, zoom, lapse; struct px_snake snake; struct px_memo memo;
    int bright, color, row, pos;  /* Display: 0 = voll .. 3 = dunkel, Farbe 0..3, Zeile, Stelle im Namen */
    uint8_t name[PX_NAME_LEN];
    struct px_date date; int field, touched, clock_set, clock_error; /* Uhr stellen: Feld, schon geaendert, 1 = bitte stellen, ging nicht */
    int help, helped; /* Tastenhilfe der Kamera: noch so viele Schritte, schon gezeigt (Bit je Modus) */
    int roll, hold, glide; /* Abspann: Lage in Pixeln, Pause nach HOCH, Rest vom Tastendruck */
    struct px_meas meas; /* Akku-Messung */
    struct px_tour tour;
    struct px_claude claude; };

enum px_game { PX_GAME_SNAKE, PX_GAME_MEMO, PX_GAME_DOOM, PX_GAME_COUNT };

/* Videos stehen in der Galerie hinter den Fotos. */
static int px_is_clip(const struct px_app *a, int index) { return index >= a->photos - a->clips; }

/* Startanimation: Terminal tippt, Ladebalken (11 Schritte je s), dann Logo und Claude (20 je s). */
#define PX_BOOT_TYPE 34   /* Schritte zum Tippen der Zeilen (6 Zeichen je Schritt) */
#define PX_BOOT_BAR 14    /* Ladebalken */
#define PX_BOOT_LOGO (PX_BOOT_TYPE + PX_BOOT_BAR)
#define PX_BOOT_END (PX_BOOT_LOGO + 90)

#define PX_SETTINGS_COUNT 9
#define PX_SETTINGS_VISIBLE 6
#define PX_INFO_ROWS 23
#define PX_INFO_VISIBLE 12

static const char *const px_names[] = {"KAMERA", "GALERIE", "SPIELE", "OPTIONEN", "Systeminfo", "Rettungsmenü", "Batterie", "Speicher", "USB-Modus", "SNAKE", "Display", "Name", "DOOM", "MEMORY", "Uhr stellen", "Über PixelOS", "Anleitung"};
static const char *const px_setting_names[PX_SETTINGS_COUNT] = {"Display", "Datum und Uhr", "USB-Modus", "Batterie", "Speicher", "Systeminfo", "Rettungsmenü", "Anleitung", "Über PixelOS"};
static const uint8_t px_setting_pages[PX_SETTINGS_COUNT] = {PX_DISPLAY, PX_CLOCK, PX_USB, PX_BATTERY, PX_STORAGE, PX_SYSINFO, PX_LIFEBOAT, PX_TOUR, PX_ABOUT};

/* Ein Zeichen bzw. der ganze Name als UTF-8 (ohne Leerzeichen am Ende). */
static int px_char_text(int c, char *out) {
    static const char *const chars[PX_NAME_CHARS] = {" ", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P",
        "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z", "Ä", "Ö", "Ü", "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "-"};
    int n = 0;
    while (chars[c % PX_NAME_CHARS][n]) { out[n] = chars[c % PX_NAME_CHARS][n]; ++n; }
    out[n] = 0;
    return n;
}
static void px_name_text(const uint8_t *name, char *out) {
    int last = PX_NAME_LEN, n = 0;
    while (last > 0 && !name[last - 1]) --last;
    out[0] = 0;
    for (int i = 0; i < last; ++i) n += px_char_text(name[i], out + n);
}

static void px_app_init(struct px_app *a) { a->page = PX_MENU; a->focus = a->setting = a->scroll = a->boot = a->sd_request = a->reboot = a->shutter = a->photos = a->sel = a->view = a->video = a->recording = a->clips = a->playing = 0;
    a->confirm = a->del = a->usb_write = a->usb_request = a->usb_on = a->backup = 0;
    a->timer = a->zoom = a->lapse = a->game = a->launch = 0;
    a->bright = a->color = a->row = a->pos = 0;
    for (int i = 0; i < PX_NAME_LEN; ++i) a->name[i] = 0;
    a->date = (struct px_date){{1, 1, 2027, 12, 0}, 0};
    a->field = a->touched = a->clock_set = a->clock_error = a->roll = a->hold = a->glide = a->help = a->helped = 0;
    a->tour = (struct px_tour){0};
    a->claude = (struct px_claude){0};
    a->claude.page = PX_MENU;
    a->snake.best = 0; a->snake.rng = 0; px_snake_reset(&a->snake);
    a->memo.best = 0; a->memo.rng = 0; px_memo_reset(&a->memo); }

static void px_boot_done(struct px_app *a);
static void px_tour_open(struct px_app *a);
static void px_tour_key(struct px_app *a, enum px_key k);

/* Ein Animationsschritt des Startbildschirms. */
static void px_app_boot_step(struct px_app *a) { if (a->page == PX_BOOT && ++a->boot >= PX_BOOT_END) px_boot_done(a); }

/* ---------- Ueber PixelOS: Abspann, laeuft von selbst und bleibt am Ende stehen ---------- */
struct px_credit { int kind; const char *text; }; /* 0 Text, 1 Ueberschrift, 2 Name, 3 ganz gross, 4 Pause */
static const struct px_credit px_credits[] = {
    {3, "PIXELOS"}, {1, PX_VERSION " GENESIS"}, {4, ""},
    {0, "Ein eigenes System für eine"}, {0, "10-Euro-Kinderkamera"}, {4, ""},
    {1, "IDEE, WÜNSCHE UND KAMERATESTS"}, {2, "Palexi-Debug"}, {4, ""},
    {1, "PROGRAMM UND ANIMATIONEN"}, {2, "Claude"}, {4, ""},
    {1, "ERSTE BERICHTE UND RAT"}, {2, "ChatGPT / Codex"}, {4, ""},
    {1, "SDK, WERKZEUG UND DOOM-PORT"}, {2, "matu6968"}, {4, ""},
    {1, "DOOM"}, {2, "id Software"}, {0, "PrBoom"}, {0, "GBADoom von doomhack"}, {4, ""},
    {1, "BAUSTEINE"}, {0, "FatFs von ChaN"}, {0, "TinyUSB"}, {0, "picolibc"}, {4, ""},
    {1, "ES SPIELEN MIT"}, {0, "der kleine Claude"}, {0, "Silicon aus DamageAI"}, {0, "eine Katze"}, {0, "eine Schlange mit Apfel"}, {0, "ein Papierflieger"}, {4, ""},
    {1, "DER WEG"}, {0, "Hello World"}, {0, "0.1  das erste Menü"}, {0, "0.3  das erste Foto"}, {0, "0.4  Snake"},
    {0, "0.6  Zeitraffer"}, {0, "0.8  Claude zieht ein"}, {0, "0.9  DOOM läuft"}, {0, "1.0  ist da"}, {0, "1.1  plaudert mit dem PC"}, {4, ""},
    {1, "DIE KAMERA"}, {0, "ein Chip mit 144 MHz"}, {0, "4 MB Arbeitsspeicher"}, {0, "2 MB Flash"}, {0, "38720 Pixel"}, {0, "6 Tasten, 0 Ton"}, {4, ""},
    {1, "UND TROTZDEM"}, {0, "DOOM mit bis zu 70 Bildern"}, {0, "in der Sekunde"}, {4, ""},
    {0, "Schön, dass du bis hier"}, {0, "gelesen hast."}, {4, ""}, {4, ""}, {4, ""}, {4, ""}, {4, ""}, {4, ""},
    {3, "Großer Dank"}, {3, "an alle!"}, /* bleibt stehen */
};
#define PX_CREDITS ((int)(sizeof px_credits / sizeof px_credits[0]))
#define PX_ABOUT_RATE 13 /* Schritte je s */
#define PX_ABOUT_KEY 24  /* so weit schiebt eine Taste */
#define PX_ABOUT_START 34 /* hier beginnt der Name */
#define PX_ABOUT_END 122 /* darunter stehen die beiden Figuren */
static int px_credit_height(int kind) { static const int h[5] = {12, 13, 20, 28, 16}; return h[kind]; }
static int px_about_length(void) { int n = 0; for (int i = 0; i < PX_CREDITS; ++i) n += px_credit_height(px_credits[i].kind); return n; }
static int px_about_end(void) { return PX_ABOUT_START + px_about_length() - 2 * 28 - 44; } /* der Dank steht dann ab Zeile 44 */
static void px_about_clamp(struct px_app *a) { int end = px_about_end(); a->roll = a->roll < 0 ? 0 : a->roll > end ? end : a->roll; }
/* Ein Schritt je Takt (13 je s, siehe main.c), immer genau ein Pixel: jede Pause dazwischen saehe man als Ruckeln.
 * Tasten springen nicht, sie schieben: glide = noch so viele Pixel, 4 je Schritt. */
static void px_about_step(struct px_app *a) {
    if (a->glide) {
        int d = a->glide > 4 ? 4 : a->glide < -4 ? -4 : a->glide, was = a->roll;
        a->glide -= d; a->roll += d;
        px_about_clamp(a);
        if (a->roll == was) a->glide = 0; /* Anfang oder Ende erreicht */
    } else if (a->hold > 0) --a->hold;
    else { ++a->roll; px_about_clamp(a); }
}

#define PX_HELP_STEPS 60 /* 3 s */
static void px_cam_mode(struct px_app *a, int mode) {
    if (mode == a->video) return;
    a->video = mode;
    if (mode && a->timer == 3) a->timer = 0; /* Serienbild gibt es nur bei Fotos */
    if (!(a->helped >> mode & 1)) { a->helped |= 1 << mode; a->help = PX_HELP_STEPS; } /* beim ersten Mal zeigen, was die Tasten hier tun */
}

/* Solange noch nichts geaendert ist, laeuft die Anzeige beim Stellen mit. */
static void px_clock_follow(struct px_app *a, const struct px_info *in) {
    if (a->page == PX_CLOCK && !a->touched && in->rtc_ok) a->date = px_date_split(in->rtc_s);
}

static void px_app_key(struct px_app *a, enum px_key k) {
    if (a->backup) return; /* dauert nicht lange, nicht unterbrechen */
    if (a->page == PX_USB && a->usb_on && a->usb_write) { /* der PC darf schreiben: nur mit Rueckfrage beenden */
        if (a->confirm) { a->confirm = 0; if (k == PX_OK) a->page = PX_SETTINGS; }
        else if (k == PX_LEFT || k == PX_HOME) a->confirm = 1;
        return;
    }
    if (a->meas.on) { px_me_key(&a->meas, k == PX_OK); a->page = PX_BATTERY; return; } /* Messung laeuft: jede Taste fragt erst nach */
    if (a->page == PX_TOUR) { px_tour_key(a, k); return; } /* dort heisst POWER ueberspringen */
    if (a->page == PX_BOOT) { px_boot_done(a); return; } /* jede Taste ueberspringt */
    if (k == PX_HOME) { a->page = PX_MENU; a->confirm = a->meas.ask = 0; return; } /* Power kurz: von ueberall ins Menue */
    switch (a->page) {
    case PX_MENU: /* Kachelraster 2x2, Richtungstasten wie erwartet; am Rand bleibt der Fokus stehen. */
        if (k == PX_LEFT) a->focus &= ~1;
        else if (k == PX_RIGHT) a->focus |= 1;
        else if (k == PX_UP) a->focus &= ~2;
        else if (k == PX_DOWN) a->focus |= 2;
        else if (k == PX_OK) { a->page = (enum px_page)a->focus; a->help = PX_HELP_STEPS; a->helped = 1 << a->video; a->setting = 0; a->photos = a->sel = a->view = a->clips = a->playing = 0; }
        break;
    case PX_SETTINGS:
        if (k == PX_LEFT) a->page = PX_MENU;
        else if (k == PX_UP) a->setting = (a->setting + PX_SETTINGS_COUNT - 1) % PX_SETTINGS_COUNT;
        else if (k == PX_DOWN) a->setting = (a->setting + 1) % PX_SETTINGS_COUNT;
        else if (k == PX_OK) {
            a->page = (enum px_page)px_setting_pages[a->setting];
            a->row = a->scroll = a->field = a->touched = a->clock_error = a->roll = a->hold = a->glide = 0;
            if (a->page == PX_STORAGE || a->page == PX_SYSINFO) a->sd_request = 1; /* Karte: freier Platz */
            if (a->page == PX_TOUR) px_tour_open(a);
        }
        break;
    case PX_CLOCK:
        if (k == PX_OK) { a->clock_set = a->touched; a->page = PX_SETTINGS; } /* nichts geaendert: Uhr in Ruhe lassen */
        else if (k == PX_UP || k == PX_DOWN) { px_date_turn(&a->date, a->field, k == PX_UP ? 1 : -1); a->touched = 1; a->clock_error = 0; }
        else if (k == PX_RIGHT) { if (a->field < PX_DT_FIELDS - 1) ++a->field; }
        else if (k == PX_LEFT) { if (a->field) --a->field; else a->page = PX_SETTINGS; } /* ganz links: zurueck, ohne zu stellen */
        break;
    case PX_ABOUT:
        if (k == PX_LEFT) a->page = PX_SETTINGS;
        else if (k == PX_UP || k == PX_DOWN) { a->glide = k == PX_UP ? -PX_ABOUT_KEY : PX_ABOUT_KEY; a->hold = k == PX_UP ? PX_ABOUT_RATE * 2 : 0; }
        break;
    case PX_DISPLAY:
        if (k == PX_LEFT) a->page = PX_SETTINGS;
        else if (k == PX_UP) a->row = (a->row + 2) % 3;
        else if (k == PX_DOWN) a->row = (a->row + 1) % 3;
        else if (k == PX_OK && a->row == 0) a->bright = (a->bright + 1) % 4;
        else if (k == PX_OK && a->row == 1) { a->color = (a->color + 1) % 4; px_accent = px_accents[a->color]; }
        else if (k == PX_OK) { a->page = PX_NAME; a->pos = 0; }
        break;
    case PX_NAME:
        if (k == PX_OK) a->page = PX_DISPLAY;
        else if (k == PX_UP) a->name[a->pos] = (uint8_t)((a->name[a->pos] + 1) % PX_NAME_CHARS);
        else if (k == PX_DOWN) a->name[a->pos] = (uint8_t)((a->name[a->pos] + PX_NAME_CHARS - 1) % PX_NAME_CHARS);
        else if (k == PX_LEFT && a->pos > 0) --a->pos;
        else if (k == PX_RIGHT && a->pos < PX_NAME_LEN - 1) ++a->pos;
        break;
    case PX_SYSINFO:
        if (k == PX_LEFT) a->page = PX_SETTINGS;
        else if (k == PX_UP && a->scroll > 0) --a->scroll;
        else if (k == PX_DOWN && a->scroll < PX_INFO_ROWS - PX_INFO_VISIBLE) ++a->scroll;
        break;
    case PX_USB:
        if (k == PX_LEFT) a->page = PX_SETTINGS;
        else if (a->usb_on) break; /* aktiv: nur beenden */
        else if (k == PX_UP) a->usb_write = (a->usb_write + 2) % 3; /* 0 lesen, 1 schreiben, 2 nur laden */
        else if (k == PX_DOWN) a->usb_write = (a->usb_write + 1) % 3;
        else if (k == PX_OK) { if (a->usb_write == 2) a->page = PX_MENU; else a->usb_request = 1; }
        break;
    case PX_GALLERY:
        if (a->confirm) { /* Loeschen nur mit Ausloeser, jede andere Taste bricht ab */
            a->confirm = 0;
            if (k == PX_OK) a->del = 1;
        } else if (a->view) { /* Einzelbild */
            if (k == PX_UP) { a->playing = 0; a->confirm = 1; break; }
            if (k == PX_OK && px_is_clip(a, a->sel)) { a->playing = !a->playing; break; }
            a->playing = 0;
            if (k == PX_OK || k == PX_DOWN || (k == PX_LEFT && a->sel == 0)) a->view = 0;
            else if (k == PX_LEFT) --a->sel;
            else if (k == PX_RIGHT && a->sel + 1 < a->photos) ++a->sel;
        } else { /* Raster 3x2; hoch/runter wechselt am Rand die Seite */
            if (k == PX_LEFT) { if (a->sel > 0) --a->sel; else a->page = PX_MENU; }
            else if (k == PX_RIGHT) { if (a->sel + 1 < a->photos) ++a->sel; }
            else if (k == PX_UP) { if (a->sel >= 3) a->sel -= 3; }
            else if (k == PX_DOWN) {
                if (a->sel + 3 < a->photos) a->sel += 3;
                else if (a->sel / PX_PER_PAGE < (a->photos - 1) / PX_PER_PAGE) a->sel = a->photos - 1;
            } else if (k == PX_OK && a->photos) a->view = 1;
        }
        break;
    case PX_CAMERA:
        a->help = 0;
        if (k == PX_OK) a->shutter = 1;
        else if (a->recording) break; /* waehrend der Aufnahme nur Stopp (oder Power) */
        else if (k == PX_RIGHT) px_cam_mode(a, a->video < 2 ? a->video + 1 : 2); /* Foto, Video, Zeitraffer, wie in der Leiste */
        else if (k == PX_UP) {
            if (a->video == 2) a->lapse = (a->lapse + 1) % 3; /* 2, 5, 30 s */
            else a->timer = (a->timer + 1) % (a->video ? 3 : 4); /* aus, 3 s, 10 s, Serie */
        }
        else if (k == PX_DOWN && !a->video) a->zoom = (a->zoom + 1) % 3; /* 1x, 1.5x, 2x */
        else if (k == PX_LEFT) { if (a->video) px_cam_mode(a, a->video - 1); else a->page = PX_MENU; }
        break;
    case PX_GAMES:
        if (k == PX_LEFT) a->page = PX_MENU;
        else if (k == PX_UP || k == PX_DOWN) a->game = (a->game + (k == PX_UP ? PX_GAME_COUNT - 1 : 1)) % PX_GAME_COUNT;
        else if (k == PX_OK && a->game == PX_GAME_DOOM) { a->page = PX_DOOM; a->launch = 1; }
        else if (k == PX_OK && a->game == PX_GAME_MEMO) { px_memo_reset(&a->memo); a->page = PX_MEMO; }
        else if (k == PX_OK) { px_snake_reset(&a->snake); a->page = PX_SNAKE; }
        break;
    case PX_DOOM: /* sichtbar beim Laden und bei Fehlern */
        if (k == PX_LEFT) a->page = PX_GAMES;
        else if (k == PX_OK) a->launch = 1;
        break;
    case PX_SNAKE: {
        struct px_snake *s = &a->snake;
        if (k == PX_OK) {
            if (s->state == PX_SN_OVER) px_snake_reset(s);
            s->state = s->state == PX_SN_RUN ? PX_SN_WAIT : PX_SN_RUN; /* Start und Pause */
        } else if (s->state == PX_SN_RUN) {
            px_snake_turn(s, k == PX_RIGHT ? 1 : k == PX_LEFT ? -1 : 0, k == PX_DOWN ? 1 : k == PX_UP ? -1 : 0);
        } else if (k == PX_LEFT) a->page = PX_GAMES;
        break;
    }
    case PX_MEMO: {
        struct px_memo *m = &a->memo;
        if (m->state != PX_ME_RUN) { /* laedt noch oder gewonnen */
            if (k == PX_LEFT) a->page = PX_GAMES;
            else if (k == PX_OK && m->state == PX_ME_WON) px_memo_reset(m);
        } else if (k == PX_OK) px_memo_pick(m);
        else px_memo_move(m, k == PX_RIGHT ? 1 : k == PX_LEFT ? -1 : 0, k == PX_DOWN ? 1 : k == PX_UP ? -1 : 0);
        break;
    }
    case PX_STORAGE:
        if (k == PX_OK) { a->sd_request = 1; break; }
        if (k == PX_LEFT) a->page = PX_SETTINGS;
        break;
    case PX_BATTERY:
        if (k == PX_OK || a->meas.ask) px_me_key(&a->meas, k == PX_OK);
        else if (k == PX_LEFT) { a->page = PX_SETTINGS; a->meas.note = 0; }
        break;
    case PX_LIFEBOAT:
        if (k == PX_OK) { if (a->launch < 0) a->reboot = 1; else a->launch = 1; } /* ging nicht: neu starten, im Kern steckt noch ein Notfall-Menue */
        if (k == PX_LEFT) a->page = PX_SETTINGS;
        break;
    default:
        if (k == PX_LEFT) a->page = PX_MENU;
    }
}

static char *px_put(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *px_num(char *p, uint32_t v, int digits) {
    char t[11]; int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v || n < digits);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}

/* "17:59" */
static char *px_time(char *p, uint32_t s) { return px_num(px_put(px_num(p, s / 3600u % 24u, 2), ":"), s / 60u % 60u, 2); }

/* Akku-Symbol, 22x12 mal scale. Ohne gueltigen Messwert: Fragezeichen. */
static void px_battery(uint16_t *fb, int x, int y, int scale, const struct px_info *in, uint16_t bg) {
    /* Am Kabel auf Wunsch voll anzeigen (der echte Stand ist beim Laden nicht messbar verlaesslich). */
    int level = in->external_power ? 5 : in->battery_level;
    uint16_t c = !in->battery_valid ? PX_AMBER : level <= 1 ? PX_RED : PX_GREEN;
    px_rect(fb, x, y, 20 * scale, 12 * scale, PX_TEXT);
    px_rect(fb, x + 20 * scale, y + 3 * scale, 2 * scale, 6 * scale, PX_TEXT);
    px_rect(fb, x + scale, y + scale, 18 * scale, 10 * scale, bg);
    if (!in->battery_valid) px_text(fb, x + 10 * scale - 5 * scale / 2, y + 3 * scale - scale / 2, "?", scale, c);
    else for (int i = 0; i < level && i < 5; ++i)
        px_rect(fb, x + (3 + i * 3) * scale, y + 2 * scale, 2 * scale, 8 * scale, c);
}

/* Blitz = externe Versorgung. */
static void px_bolt(uint16_t *fb, int x, int y) {
    static const uint8_t rows[10] = {3, 6, 12, 24, 31, 6, 12, 24, 16, 0};
    for (int r = 0; r < 10; ++r)
        for (int c = 0; c < 5; ++c)
            if (rows[r] & (16 >> c)) px_rect(fb, x + c, y + r, 1, 1, PX_AMBER);
}

/* Akku niedrig (Stufe 1) warnt, leer (Stufe 0) sperrt Aufnahmen; am Kabel nie. */
static int px_battery_low(const struct px_info *in) { return in->battery_valid && !in->external_power && in->battery_level <= 1; }
static int px_battery_empty(const struct px_info *in) { return in->battery_valid && !in->external_power && in->battery_level == 0; }

static void px_status(uint16_t *fb, const struct px_info *in) {
    if (px_battery_low(in)) {
        px_rect(fb, 147, 4, 34, 14, PX_RED);
        px_text(fb, 152, 7, "AKKU", 1, PX_TEXT);
    }
    px_battery(fb, 192, 5, 1, in, PX_PANEL);
    if (in->external_power) px_bolt(fb, 183, 6);
}

static void px_header(uint16_t *fb, const char *title) {
    px_rect(fb, 0, 0, PX_W, 22, PX_PANEL);
    px_rect(fb, 0, 22, PX_W, 2, PX_GREEN);
    px_text(fb, 8, 4, title, 2, PX_TEXT);
}

static void px_footer(uint16_t *fb, const char *hint) { px_text(fb, 8, 165, hint, 1, PX_DIM); }

static void px_icon(uint16_t *fb, int i, int x, int y, uint16_t c, uint16_t bg) {
    if (i == PX_CAMERA) {
        px_rect(fb, x, y + 5, 32, 21, c); px_rect(fb, x + 9, y, 14, 5, c);
        px_rect(fb, x + 10, y + 9, 13, 13, bg); px_rect(fb, x + 13, y + 12, 7, 7, c);
    } else if (i == PX_GALLERY) {
        px_rect(fb, x, y + 1, 32, 25, c); px_rect(fb, x + 3, y + 4, 26, 19, bg);
        px_rect(fb, x + 21, y + 7, 5, 5, c);
        for (int r = 0; r < 9; ++r) px_rect(fb, x + 11 - r, y + 14 + r, 1 + 2 * r, 1, c);
    } else if (i == PX_GAMES) {
        px_rect(fb, x, y + 6, 32, 17, c);
        px_rect(fb, x + 7, y + 9, 3, 11, bg); px_rect(fb, x + 3, y + 13, 11, 3, bg);
        px_rect(fb, x + 20, y + 15, 4, 4, bg); px_rect(fb, x + 25, y + 10, 4, 4, bg);
    } else { /* drei Regler */
        for (int r = 0; r < 3; ++r) {
            px_rect(fb, x, y + 4 + r * 9, 32, 3, c);
            px_rect(fb, x + 6 + (r * 11) % 22, y + 2 + r * 9, 5, 7, c);
        }
    }
}

static char *px_size(char *p, uint32_t mb);

static void px_info_row(int row, const struct px_info *in, const char **label, char *v) {
    v[0] = 0;
    const char *card = in->sd_state == PX_SD_NONE ? "Keine Karte" : in->sd_state == PX_SD_UNREADABLE ? "Nicht lesbar" :
                       in->sd_state == PX_SD_CHECKING ? "Lese..." : "Nicht geprüft";
    switch (row) {
    case 0: *label = "Version"; px_put(v, in->safe ? PX_VERSION " SICHERER START" : PX_VERSION " Genesis"); break;
    case 1: *label = "Karte frei"; if (in->sd_state == PX_SD_OK) px_size(v, in->sd_free_mb); else px_put(v, card); break;
    case 2: *label = "Karte gesamt"; if (in->sd_state == PX_SD_OK) px_size(v, in->sd_total_mb); else px_put(v, card); break;
    case 3: *label = "RAM im Chip"; px_put(v, "4 MB laut SDK"); break;
    case 4: *label = "Programm-RAM"; if (in->ram_used_kb) px_put(px_num(v, in->ram_used_kb, 1), " von 896 KB"); else px_put(v, "Unbekannt"); break;
    case 5: *label = "Batterie";
        if (!in->battery_valid) px_put(v, "Unbekannt");
        else {
            char *p = px_num(v, (uint32_t)in->battery_level, 1); p = px_put(p, "/5, ");
            p = px_num(p, in->battery_mv / 1000, 1); p = px_put(p, "."); p = px_num(p, in->battery_mv / 10 % 100, 2); px_put(p, " V");
        }
        break;
    case 6: {
        *label = "Laufzeit";
        char *p = px_num(v, in->uptime_s / 3600u, 1); p = px_put(p, ":");
        p = px_num(p, in->uptime_s / 60u % 60u, 2); p = px_put(p, ":");
        px_num(p, in->uptime_s % 60u, 2);
        break;
    }
    case 7: *label = "USB"; px_put(v, !in->usb_connected ? "Nicht verbunden" : in->usb_high_speed ? "High Speed" : "Full Speed"); break;
    case 8: *label = "Build-ID"; px_put(v, in->build_id); break;
    case 9: *label = "Build-Datum"; px_put(v, in->build_date); break;
    case 10: *label = "SDK"; px_put(v, "AppoTech 9d2445c"); break;
    case 11: *label = "Board (PCB)"; px_put(v, "XYX-001-5295G_V03"); break;
    case 12: *label = "Profil"; px_put(v, "action-vision"); break;
    case 13: *label = "CPU"; px_put(v, "JT5295 / OR1K"); break;
    case 14: *label = "Takt (ca.)"; px_put(px_num(v, in->cpu_hz / 1000000u, 1), " MHz"); break;
    case 15: *label = "Flash"; px_put(v, "2 MB, 5E4015"); break;
    case 16: *label = "Display"; px_put(v, "ILI9225G 220x176"); break;
    case 17: *label = "Sensor"; px_put(v, "640x480"); break;
    case 18: *label = "Licht"; px_put(v, in->light == 1 ? "Timer, 200 Hz" : in->light == 2 ? "Display-Spannung" : "Voll an"); break;
    case 19: *label = "Bootquelle"; px_put(v, "Flash -> RAM"); break;
    case 20: *label = "Recovery"; px_put(v, "Lifeboat"); break;
    case 21: {
        *label = "Uhr";
        if (!in->rtc_ok) { px_put(v, "Nicht gestellt"); break; }
        struct px_date d = px_date_split(in->rtc_s);
        char *p = px_put(px_num(v, (uint32_t)d.f[PX_DT_DAY], 2), ".");
        p = px_put(px_num(p, (uint32_t)d.f[PX_DT_MONTH], 2), ".");
        p = px_put(px_num(p, (uint32_t)d.f[PX_DT_YEAR], 4), " ");
        px_num(px_put(px_time(p, in->rtc_s), ":"), (uint32_t)d.second, 2);
        break;
    }
    default: *label = "Stapel max"; if (in->stack_used_b) px_put(px_num(v, (in->stack_used_b + 1023) / 1024, 1), " von 16 KB"); else px_put(v, "Unbekannt"); break;
    }
}

/* Megabyte als "14.8 GB" bzw. "512 MB". */
static char *px_size(char *p, uint32_t mb) {
    if (mb < 1000) return px_put(px_num(p, mb, 1), " MB");
    p = px_put(px_num(p, mb / 1000, 1), ".");
    return px_put(px_num(p, mb % 1000 / 100, 1), " GB");
}

static void px_center(uint16_t *fb, int y, const char *s, int scale, uint16_t c) { px_text(fb, (PX_W - px_text_width(s, scale)) / 2, y, s, scale, c); }

static void px_storage_render(const struct px_info *in, uint16_t *fb) {
    if (in->sd_state == PX_SD_OK) {
        char line[40];
        px_put(px_size(line, in->sd_free_mb), " frei");
        px_center(fb, 46, line, 2, PX_GREEN);
        char *p = px_size(px_put(line, "von "), in->sd_total_mb);
        px_put(px_size(px_put(p, ", belegt "), in->sd_total_mb - in->sd_free_mb), "");
        px_center(fb, 70, line, 1, PX_TEXT);
        /* Balken: belegter Anteil. */
        int used = in->sd_total_mb ? (int)((uint64_t)(in->sd_total_mb - in->sd_free_mb) * 188 / in->sd_total_mb) : 0;
        px_rect(fb, 14, 90, 192, 16, PX_TEXT);
        px_rect(fb, 15, 91, 190, 14, PX_PANEL);
        px_rect(fb, 16, 92, used, 12, PX_GREEN);
        px_put(px_put(px_size(px_put(line, "Karte "), in->sd_card_mb), ", "), in->sd_format);
        px_center(fb, 118, line, 1, PX_DIM);
        /* Partition deutlich kleiner als die Karte: offen sagen. */
        if (in->sd_card_mb > in->sd_total_mb + in->sd_card_mb / 20) {
            px_put(px_size(line, in->sd_card_mb - in->sd_total_mb), " außerhalb des Dateisystems");
            px_center(fb, 130, line, 1, PX_AMBER);
        }
    } else {
        const char *head = in->sd_state == PX_SD_NONE ? "Keine Karte" : in->sd_state == PX_SD_UNREADABLE ? "Nicht lesbar" : "Lese Karte...";
        px_center(fb, 66, head, 2, in->sd_state == PX_SD_NONE || in->sd_state == PX_SD_UNREADABLE ? PX_AMBER : PX_TEXT);
        if (in->sd_state == PX_SD_NONE) px_center(fb, 92, "Karte einlegen, dann Auslöser", 1, PX_TEXT);
        if (in->sd_state == PX_SD_UNREADABLE) px_center(fb, 92, "Format wird nicht erkannt", 1, PX_TEXT);
    }
    px_center(fb, 146, "Es wird nur gelesen", 1, PX_DIM);
    px_footer(fb, "AUSLÖSER: NEU LADEN  LINKS: ZURÜCK");
}

#include "claude.h"

/* Zeilen des Abspanns; Kopfzeile und Figuren kommen danach darueber. */
static void px_about_render(const struct px_app *a, uint16_t *fb) {
    if (a->roll >= px_about_end()) { /* Konfetti fuer alle */
        static const uint16_t col[4] = {PX_AMBER, PX_PINK, PX_BLUE, PX_RGB(80, 220, 120)};
        for (int k = 0; k < 40; ++k) {
            int fall = (a->claude.clock * (1 + k % 3) + k * 31) % 110 + 16;
            px_rect(fb, (k * 53 + 7 + (fall / 9 & 1) * 3) % PX_W, fall, fall / 5 & 1 ? 4 : 2, fall / 5 & 1 ? 2 : 4, col[k & 3]);
        }
    }
    for (int i = 0, y = PX_ABOUT_START - a->roll; i < PX_CREDITS; ++i) {
        const struct px_credit *c = &px_credits[i];
        int scale = c->kind == 3 ? 3 : c->kind == 2 ? 2 : 1;
        if (y > 2 && y < PX_ABOUT_END) px_center(fb, y, c->text, scale, c->kind == 3 ? PX_GREEN : c->kind == 1 ? PX_DIM : PX_TEXT);
        y += px_credit_height(c->kind);
    }
    px_rect(fb, 0, PX_ABOUT_END, PX_W, PX_H - PX_ABOUT_END, PX_BG);
}

static void px_clock_render(const struct px_app *a, const struct px_info *in, uint16_t *fb) {
    static const char *const days[7] = {"MONTAG", "DIENSTAG", "MITTWOCH", "DONNERSTAG", "FREITAG", "SAMSTAG", "SONNTAG"};
    static const uint8_t at[PX_DT_FIELDS] = {20, 74, 128, 65, 119}, row[PX_DT_FIELDS] = {31, 31, 31, 78, 78};
    for (int i = 0; i < PX_DT_FIELDS; ++i) {
        char v[8];
        int digits = i == PX_DT_YEAR ? 4 : 2;
        px_num(v, (uint32_t)a->date.f[i], digits);
        px_text(fb, at[i], row[i], v, 3, i == a->field ? PX_GREEN : PX_TEXT);
        px_rect(fb, at[i], row[i] + 24, digits * 18 - 3, 3, i == a->field ? PX_GREEN : PX_PANEL);
    }
    px_text(fb, 56, 31, ".", 3, PX_TEXT); px_text(fb, 110, 31, ".", 3, PX_TEXT); px_text(fb, 101, 78, ":", 3, PX_TEXT);
    int unset = !in->rtc_ok && !a->touched;
    px_center(fb, 65, a->clock_error ? "NICHT GESPEICHERT, BITTE NOCHMAL" : unset ? "BITTE STELLEN" : days[px_date_weekday(px_date_join(&a->date))], 1,
              a->clock_error ? PX_RED : unset ? PX_AMBER : PX_DIM);
    px_center(fb, 112, "HOCH/RUNTER: ÄNDERN", 1, PX_TEXT);
    px_center(fb, 124, "LINKS/RECHTS: FELD", 1, PX_TEXT);
    px_footer(fb, a->touched ? "AUSLÖSER: STELLEN" : "AUSLÖSER: FERTIG");
}


#define PX_TERM px_accent /* Startbildschirm in der gewaehlten Farbe */
#define PX_TERM_DIM ((uint16_t)((px_accent >> 1) & 0x7bef))

/* Simples Logo: Kamera aus 16x11 Bloecken. */
static const uint16_t px_logo[11] = {0x07e0, 0x0ff0, 0xffff, 0x8001, 0x83c1, 0x8661, 0x8421, 0x8661, 0x83c1, 0x8001, 0xffff};

#include "memo_draw.h"

/* Start, t 0..89: Claude schiebt den Namen herein und schaltet mit der Fernbedienung alles auf Weiss. */
static void px_boot_claude(const struct px_app *a, uint16_t *fb, int t) {
    char name[2 * PX_NAME_LEN + 1], line[2 * PX_NAME_LEN + 16];
    px_name_text(a->name, name);
    px_put(px_put(line, name[0] ? "HALLO " : "GENESIS "), name[0] ? name : PX_VERSION);
    int width = px_text_width(line, 2), end = (PX_W - (width + 45)) / 2;
    int x = t < 47 ? end + (230 - end) * (47 - t) / 27 : end;
    int bx = x + width + 8, by = 138;
    px_text(fb, x, 148, line, 2, PX_WHITE);
    if (t < 47) { /* schieben */
        int step = t / 2 & 1;
        struct px_turned push = px_turned_still;
        push.near = 4; push.far = 5; push.near_len = 2; push.far_len = 3; push.foot = 0; push.duck = 1;
        for (int i = 0; i < 4; ++i) { push.leg[i][0] = (i ^ step) & 1 ? 2 : -2; push.leg[i][1] = (i ^ step) & 1; }
        px_turn(fb, bx + 4, by, -1, PX_EYES_SHY, &push);
    } else if (t >= 48 && t < 64) { /* Fernbedienung zum Logo */
        px_buddy(fb, bx, by, PX_EYES_OPEN, -2, 8, 8);
        px_rect(fb, bx - 9, by + 2, 8, 8, PX_CLAUDE);
        px_rect(fb, bx - 12, by - 9, 8, 13, PX_RGB(150, 155, 165));
        px_rect(fb, bx - 10, by - 7, 3, 3, PX_RED);
        px_rect(fb, bx - 10, by - 2, 1, 1, 0);
        px_rect(fb, bx - 7, by - 2, 1, 1, 0);
        px_rect(fb, bx - 10, by + 1, 1, 1, 0);
        px_arm_down(fb, bx, by, 1);
    } else {
        px_buddy(fb, bx, by, t >= 68 ? PX_EYES_HAPPY : PX_EYES_OPEN, 0, 8, 8);
        px_arms(fb, bx, by, t >= 68 ? PX_ARMS_WAVE : PX_ARMS_DOWN, t);
    }
    if (t >= 52 && t < 60) /* Funksignal */
        for (int k = 0; k < 3; ++k) {
            int p = t - 52 + k * 2;
            if (p <= 9) px_rect(fb, bx - 10 + (110 - (bx - 10)) * p / 10, 127 - 64 * p / 10, 3, 3, PX_RED);
        }
}

static void px_boot_render(const struct px_app *a, const struct px_info *in, uint16_t *fb) {
    int wipe = 0; /* bis zu dieser Zeile ist schon auf Weiss geschaltet */
    px_rect(fb, 0, 0, PX_W, PX_H, 0);
    if (a->boot < PX_BOOT_LOGO) {
        static const char *const text[] = {"PIXI BIOS  PIXELOS " PX_VERSION, "> CPU JT5295 OR1K ........ OK", "> DISPLAY 220X176 ........ OK",
            "> TASTEN ................. OK", "> BATTERIE ............... OK", "> USB TINYUSB ............ OK", "> LIFEBOAT ............... OK", "> STARTE PIXELOS"};
        int chars = a->boot * 6, x = 6, y = 8; /* x,y: Cursor */
        for (int i = 0; i < 8 && chars > 0; ++i) {
            const char *s = i == 4 && !in->battery_ready ? "> BATTERIE ............. FEHLER" : text[i];
            char line[40];
            int n = 0;
            while (s[n] && n < chars && n < 39) { line[n] = s[n]; ++n; }
            line[n] = 0;
            y = 8 + i * 15 + (i ? 4 : 0);
            px_text(fb, 6, y, line, 1, i ? PX_TERM : PX_TERM_DIM);
            x = 6 + 6 * n;
            chars -= n + 2;
        }
        if ((a->boot / 4) % 2 == 0) px_rect(fb, x + 1, y, 5, 7, PX_TERM); /* Cursor */
        if (a->boot >= PX_BOOT_TYPE) {
            int done = a->boot - PX_BOOT_TYPE + 1;
            px_rect(fb, 6, 148, 208, 14, PX_TERM_DIM);
            px_rect(fb, 8, 150, 204, 10, 0);
            for (int i = 0; i < done && i < PX_BOOT_BAR; ++i) px_rect(fb, 10 + i * 200 / PX_BOOT_BAR, 152, 200 / PX_BOOT_BAR - 3, 6, PX_TERM);
        }
    } else {
        int t = a->boot - PX_BOOT_LOGO; /* 0..89 */
        for (int r = 0; r < 11 && r <= t; ++r) {
            int shift = t - r < 6 ? (6 - (t - r)) * 14 * (r & 1 ? 1 : -1) : 0; /* Zeilen fliegen von links und rechts ein */
            for (int c = 0; c < 16; ++c)
                if (px_logo[r] & (0x8000 >> c)) px_rect(fb, 62 + c * 6 + shift, 30 + r * 6, 5, 5, PX_TERM);
        }
        if (t >= 14) {
            static const char name[] = "PIXELOS";
            char line[8];
            int n = 0;
            while (name[n] && n <= t - 14) { line[n] = name[n]; ++n; }
            line[n] = 0;
            px_text(fb, 48, 114, line, 3, PX_TERM);
            if (n < 7) px_rect(fb, 48 + n * 18, 114, 14, 21, PX_TERM);
        }
        if (t > 56) wipe = (t - 56) * 16 < PX_H ? (t - 56) * 16 : PX_H;
        for (int k = 0; k < wipe * PX_W; ++k)
            if (fb[k] == PX_TERM) fb[k] = PX_WHITE;
        if (t >= 20) px_boot_claude(a, fb, t);
    }
    /* Roehrenmonitor: jede zweite Zeile dunkler, bis Claude umschaltet */
    for (int y = 1; y < PX_H; y += 2)
        if (y >= wipe)
            for (int x = 0; x < PX_W; ++x) fb[y * PX_W + x] = (uint16_t)((fb[y * PX_W + x] >> 1) & 0x7bef);
}

/* Oberflaeche ueber dem Livebild: PX_KEY = durchsichtig. Oben das ganze Foto, darunter nur die schmale Leiste. */
#define PX_CAM_BAR 164
static void px_badge(uint16_t *fb, int y, const char *s, uint16_t c) { /* rechts oben */
    int w = px_text_width(s, 1) + 8;
    px_rect(fb, PX_W - 4 - w, y, w, 13, PX_BG);
    px_text(fb, PX_W - w, y + 3, s, 1, c);
}

static void px_small_arrow(uint16_t *fb, int x, int y, int way) { /* 0 hoch, 1 runter, 2 links, 3 rechts */
    for (int i = 0; i < 4; ++i)
        if (way < 2) px_rect(fb, x + 3 - i, way ? y + 3 - i : y + i, 2 * i + 1, 1, PX_GREEN);
        else px_rect(fb, way == 2 ? x + i : x + 3 - i, y + 3 - i, 1, 2 * i + 1, PX_GREEN);
}

static void px_camera_help(uint16_t *fb, int mode) {
    static const char *const up[3] = {"TIMER", "TIMER", "ABSTAND"}, *const left[3] = {"MENÜ", "FOTO", "VIDEO"}, *const right[3] = {"VIDEO", "RAFFER", 0};
    px_rect(fb, 36, 46, 148, 70, PX_BG);
    px_center(fb, 54, up[mode], 1, PX_TEXT);
    px_small_arrow(fb, 107, 66, 0);
    px_text(fb, 74 - px_text_width(left[mode], 1), 76, left[mode], 1, PX_TEXT);
    px_small_arrow(fb, 80, 76, 2);
    px_rect(fb, 104, 74, 13, 11, PX_RED);
    if (right[mode]) { px_small_arrow(fb, 136, 76, 3); px_text(fb, 146, 76, right[mode], 1, PX_TEXT); }
    if (!mode) { px_small_arrow(fb, 107, 89, 1); px_center(fb, 99, "ZOOM", 1, PX_TEXT); }
}

static void px_camera_bar(uint16_t *fb, const struct px_info *in) {
    static const char *const modes[3] = {"FOTO", "VIDEO", "RAFFER"};
    px_rect(fb, 0, PX_CAM_BAR, PX_W, PX_H - PX_CAM_BAR, PX_BG);
    if (in->recording || in->countdown) px_text(fb, 8, PX_CAM_BAR + 3, in->recording ? "AUSLÖSER: STOPP" : "AUSLÖSER: ABBRECHEN", 1, PX_TEXT);
    else for (int i = 0, x = 4; i < 3; ++i) {
        int w = px_text_width(modes[i], 1) + 8;
        if (i == in->video) px_rect(fb, x, PX_CAM_BAR, w, 12, PX_GREEN);
        px_text(fb, x + 4, PX_CAM_BAR + 3, modes[i], 1, i == in->video ? 0 : PX_GREY);
        x += w + 4;
    }
    if (px_battery_low(in)) { px_rect(fb, 152, PX_CAM_BAR, 31, 12, PX_RED); px_text(fb, 156, PX_CAM_BAR + 3, "AKKU", 1, PX_TEXT); }
    if (in->external_power) px_bolt(fb, 187, PX_CAM_BAR + 1);
    if (!in->battery_valid) { px_text(fb, 202, PX_CAM_BAR + 3, "?", 1, PX_AMBER); return; }
    int level = in->external_power ? 5 : in->battery_level;
    px_rect(fb, 195, PX_CAM_BAR + 2, 19, 8, PX_TEXT);
    px_rect(fb, 214, PX_CAM_BAR + 4, 2, 4, PX_TEXT);
    px_rect(fb, 196, PX_CAM_BAR + 3, 17, 6, PX_BG);
    for (int i = 0; i < level && i < 5; ++i) px_rect(fb, 197 + i * 3, PX_CAM_BAR + 4, 2, 4, level <= 1 ? PX_RED : PX_GREEN);
}

static void px_camera_overlay(uint16_t *fb, const struct px_info *in) {
    px_rect(fb, 0, 0, PX_W, PX_H, PX_KEY);
    px_camera_bar(fb, in);
    if (in->recording) { /* wie ein Camcorder: rote Ecken und grosse Zeit */
        char line[16], *p;
        for (int i = 0; i < 4; ++i) {
            int right = i & 1, low = i & 2;
            px_rect(fb, right ? PX_W - 20 : 4, low ? PX_CAM_BAR - 6 : 4, 16, 2, PX_RED);
            px_rect(fb, right ? PX_W - 6 : 4, low ? PX_CAM_BAR - 18 : 4, 2, 14, PX_RED);
        }
        if (in->video == 2) px_num(px_put(line, "BILD "), (uint32_t)in->lapse_frames, 1);
        else {
            p = px_num(line, in->record_s / 60, 2); p = px_put(p, ":");
            px_num(p, in->record_s % 60, 2);
        }
        px_rect(fb, 12, 12, 10, 10, PX_RED);
        px_text(fb, 28, 12, line, 2, 0);
        px_text(fb, 27, 11, line, 2, PX_WHITE);
    } else {
        int y = 4;
        if (in->video == 2) px_badge(fb, y, in->lapse == 0 ? "ALLE 2 S" : in->lapse == 1 ? "ALLE 5 S" : "ALLE 30 S", PX_AMBER);
        else if (in->timer) { px_badge(fb, y, in->timer == 1 ? "3 S" : in->timer == 2 ? "10 S" : "SERIE", PX_AMBER); y += 16; }
        if (in->zoom && !in->video) px_badge(fb, y, in->zoom == 1 ? "1.5X" : "2X", PX_GREEN);
    }
    if (in->countdown) {
        char line[4];
        px_num(line, (uint32_t)in->countdown, 1);
        px_rect(fb, 85, 60, 50, 44, PX_BG);
        px_center(fb, 68, line, 4, PX_AMBER);
    } else if (in->help && !in->recording && !in->camera_message) px_camera_help(fb, in->video);
    if (in->camera_message) {
        px_rect(fb, 0, PX_CAM_BAR - 16, PX_W, 16, PX_BG);
        px_center(fb, PX_CAM_BAR - 12, in->camera_message, 1, PX_AMBER);
    }
}

/* Nach dem Ausloesen: weisser Rand wie bei einem Sofortbild, in der Mitte (PX_KEY) das Foto. */
#define PX_REVIEW_X 8
#define PX_REVIEW_Y 8
#define PX_REVIEW_W 204
#define PX_REVIEW_H 152
static void px_review_frame(uint16_t *fb, const char *text, int bad) {
    px_rect(fb, 0, 0, PX_W, PX_H, PX_WHITE);
    px_rect(fb, PX_REVIEW_X, PX_REVIEW_Y, PX_REVIEW_W, PX_REVIEW_H, PX_KEY);
    px_center(fb, 165, text, 1, bad ? PX_RED : 0);
}

static void px_copy(uint16_t *fb, int x, int y, const uint16_t *src, int w, int h) {
    for (int r = 0; r < h; ++r)
        for (int c = 0; c < w; ++c) fb[(y + r) * PX_W + x + c] = src[r * w + c];
}

static void px_gallery_render(const struct px_app *a, const struct px_info *in, uint16_t *fb) {
    char line[24];
    if (in->gallery_state != PX_GAL_OK) {
        const char *s = in->gallery_state == PX_GAL_NO_CARD ? "KEINE KARTE" : in->gallery_state == PX_GAL_EMPTY ? "KEINE FOTOS" : "LESE KARTE...";
        px_header(fb, "GALERIE");
        px_status(fb, in);
        px_center(fb, 80, s, 2, PX_AMBER);
        px_footer(fb, "LINKS ODER POWER: MENÜ");
        return;
    }
    char *p = px_num(line, (uint32_t)a->sel + 1, 1);
    p = px_put(p, "/");
    px_num(p, (uint32_t)a->photos, 1);
    if (a->view) {
        if (in->full_ok && in->full) px_copy(fb, 0, 0, in->full, PX_W, PX_FULL_H);
        else px_center(fb, 74, "NICHT LESBAR", 2, PX_RED);
        px_rect(fb, 0, PX_FULL_H, PX_W, PX_H - PX_FULL_H, PX_PANEL);
        px_text(fb, 6, 167, line, 1, PX_GREEN);
        px_text(fb, 48, 167, "RUNTER: ZURÜCK HOCH: LÖSCHEN", 1, PX_TEXT);
        if (in->internal) {
            px_rect(fb, 4, 4, 41, 13, PX_PANEL);
            px_text(fb, 6, 7, "INTERN", 1, PX_AMBER);
        }
        if (a->confirm) {
            px_rect(fb, 30, 54, 160, 66, PX_RED);
            px_rect(fb, 32, 56, 156, 62, PX_BG);
            px_center(fb, 64, "LÖSCHEN?", 2, PX_TEXT);
            px_center(fb, 90, "AUSLÖSER: JA", 1, PX_RED);
            px_center(fb, 104, "ANDERE TASTE: NEIN", 1, PX_TEXT);
        } else if (px_is_clip(a, a->sel)) {
            const char *s = a->playing ? "AUSLÖSER: STOPP" : "AUSLÖSER: ABSPIELEN";
            px_rect(fb, 0, PX_FULL_H - 13, PX_W, 13, PX_PANEL);
            px_center(fb, PX_FULL_H - 10, s, 1, PX_GREEN);
        }
        return;
    }
    int pages = (a->photos + PX_PER_PAGE - 1) / PX_PER_PAGE, page = a->sel / PX_PER_PAGE;
    p = px_num(line, (uint32_t)page + 1, 1);
    p = px_put(p, "/");
    px_num(p, (uint32_t)pages, 1);
    px_rect(fb, 0, 0, PX_W, 22, PX_PANEL);
    int w = px_text_width(line, 1) + 12;
    px_rect(fb, 4, 3, w, 17, PX_GREEN); /* Seitenanzeige mit gruenem Rand */
    px_rect(fb, 6, 5, w - 4, 13, PX_BG);
    px_text(fb, 10, 8, line, 1, PX_TEXT);
    px_text(fb, w + 12, 4, "GALERIE", 2, PX_TEXT);
    px_status(fb, in);
    px_rect(fb, 0, 22, PX_W, 2, PX_GREEN);
    for (int i = 0; i < PX_PER_PAGE; ++i) {
        int index = page * PX_PER_PAGE + i, x = 4 + i % 3 * 72, y = 38 + i / 3 * 60;
        if (index >= a->photos) break;
        if (index == a->sel) px_rect(fb, x - 3, y - 3, PX_THUMB_W + 6, PX_THUMB_H + 6, PX_GREEN);
        px_rect(fb, x, y, PX_THUMB_W, PX_THUMB_H, PX_PANEL);
        if ((in->thumb_ok >> i & 1) && in->thumbs) px_copy(fb, x, y, in->thumbs + i * PX_THUMB_W * PX_THUMB_H, PX_THUMB_W, PX_THUMB_H);
        else if (in->thumb_bad >> i & 1) px_text(fb, x + 31, y + 21, "?", 1, PX_AMBER);
        if (px_is_clip(a, index)) { /* Abspiel-Dreieck unten links */
            px_rect(fb, x + 2, y + PX_THUMB_H - 15, 13, 13, PX_BG);
            for (int r = 0; r < 9; ++r) px_rect(fb, x + 5, y + PX_THUMB_H - 13 + r, r < 5 ? 2 * r + 1 : 2 * (8 - r) + 1, 1, PX_GREEN);
        }
    }
    px_footer(fb, in->delete_failed ? "NICHT GELÖSCHT" : "AUSLÖSER: ÖFFNEN     POWER: MENÜ");
}

#include "tour.h"

static void px_page_render(const struct px_app *a, const struct px_info *in, uint16_t *fb) {
    px_rect(fb, 0, 0, PX_W, PX_H, PX_BG);
    if (a->page == PX_BOOT) { px_boot_render(a, in, fb); return; }
    if (a->page == PX_MENU) {
        px_header(fb, "PIXELOS");
        px_text(fb, 176 - px_text_width(PX_VERSION, 1), 8, PX_VERSION, 1, PX_GREEN);
        if (in->rtc_ok) { char now[8]; px_time(now, in->rtc_s); px_text(fb, 104, 8, now, 1, PX_TEXT); }
        px_status(fb, in);
        for (int i = 0; i < 4; ++i) {
            int x = 6 + (i % 2) * 106, y = 30 + (i / 2) * 66;
            uint16_t bg = PX_PANEL, fg = i == a->focus ? PX_GREEN : PX_TEXT;
            if (i == a->focus) px_rect(fb, x, y, 102, 62, PX_GREEN);
            px_rect(fb, x + 3, y + 3, 96, 56, bg);
            px_icon(fb, i, x + 35, y + 10, fg, bg);
            px_text(fb, x + (102 - px_text_width(px_names[i], 1)) / 2, y + 45, px_names[i], 1, fg);
        }
        px_footer(fb, "PFEILE: WÄHLEN  AUSLÖSER: ÖFFNEN");
        return;
    }
    if (a->page == PX_GALLERY) { px_gallery_render(a, in, fb); return; }
    if (a->page == PX_TOUR) { px_tour_render(a, in, fb); return; }
    if (a->page == PX_MEMO) { px_memo_render(&a->memo, in, fb); return; }
    if (a->page == PX_ABOUT) px_about_render(a, fb);
    px_header(fb, px_names[a->page]);
    px_status(fb, in);
    if (a->page == PX_ABOUT) px_footer(fb, "LINKS: ZURÜCK");
    else if (a->page == PX_CLOCK) px_clock_render(a, in, fb);
    else if (a->page == PX_SETTINGS) {
        int top = a->setting < PX_SETTINGS_VISIBLE ? 0 : a->setting - PX_SETTINGS_VISIBLE + 1;
        for (int i = top; i < top + PX_SETTINGS_VISIBLE; ++i) {
            int y = 29 + (i - top) * 18;
            if (i == a->setting) px_rect(fb, 6, y - 2, 208, 18, PX_PANEL);
            px_text(fb, 14, y, px_setting_names[i], 2, i == a->setting ? PX_GREEN : PX_TEXT);
        }
        px_rect(fb, 216, 27, 2, 108, PX_PANEL); /* Balken: es gibt mehr Zeilen */
        px_rect(fb, 216, 27 + top * 108 / PX_SETTINGS_COUNT, 2, PX_SETTINGS_VISIBLE * 108 / PX_SETTINGS_COUNT, PX_DIM);
        px_mascot(fb, 150, 130, in->anim, &a->claude);
        px_footer(fb, "AUSLÖSER: ÖFFNEN  LINKS: ZURÜCK");
    } else if (a->page == PX_DISPLAY) {
        static const char *const rows[3] = {"Helligkeit", "Farbe", "Name"};
        static const char *const colors[4] = {"Grün", "Gelb", "Blau", "Pink"};
        for (int i = 0; i < 3; ++i) {
            int y = 32 + i * 24;
            if (i == a->row) px_rect(fb, 6, y - 3, 208, 20, PX_PANEL);
            px_text(fb, 12, y + 3, rows[i], 1, i == a->row ? PX_GREEN : PX_TEXT);
        }
        for (int i = 0; i < 4; ++i) px_rect(fb, 100 + i * 20, 32, 16, 13, i < 4 - a->bright ? PX_GREEN : PX_DIM);
        px_rect(fb, 100, 56, 13, 13, PX_GREEN);
        px_text(fb, 120, 59, colors[a->color], 1, PX_TEXT);
        char name[2 * PX_NAME_LEN + 1];
        px_name_text(a->name, name);
        px_text(fb, 100, 83, name[0] ? name : "-", 1, PX_TEXT);
        /* Graustufen und Farben zum Vergleichen der Helligkeit */
        for (int i = 0; i < 8; ++i) px_rect(fb, 14 + i * 24, 108, 24, 22, PX_RGB(i * 36, i * 36, i * 36));
        for (int i = 0; i < 4; ++i) px_rect(fb, 14 + i * 48, 132, 48, 16, px_accents[i]);
        px_footer(fb, "AUSLÖSER: ÄNDERN  LINKS: ZURÜCK");
    } else if (a->page == PX_NAME) {
        for (int i = 0; i < PX_NAME_LEN; ++i) {
            int x = 14 + i * 24;
            char one[3];
            px_char_text(a->name[i], one);
            px_text(fb, x + 4, 66, one, 3, i == a->pos ? PX_GREEN : PX_TEXT);
            px_rect(fb, x + 2, 92, 20, 3, i == a->pos ? PX_GREEN : PX_PANEL);
        }
        px_center(fb, 112, "HOCH/RUNTER: BUCHSTABE", 1, PX_TEXT);
        px_center(fb, 126, "LINKS/RECHTS: STELLE", 1, PX_TEXT);
        px_footer(fb, "AUSLÖSER: FERTIG");
    } else if (a->page == PX_SYSINFO) {
        for (int i = 0; i < PX_INFO_VISIBLE; ++i) {
            const char *label; char value[24];
            px_info_row(a->scroll + i, in, &label, value);
            px_text(fb, 6, 31 + i * 11, label, 1, PX_DIM);
            px_text(fb, 90, 31 + i * 11, value, 1, PX_TEXT);
        }
        px_footer(fb, "HOCH/RUNTER: MEHR  LINKS: ZURÜCK");
    } else if (a->page == PX_STORAGE) {
        px_storage_render(in, fb);
    } else if (a->page == PX_BATTERY) {
        px_battery(fb, 66, 40, 4, in, PX_BG);
        char line[32];
        if (!in->battery_valid) px_put(line, "Kann nicht lesen");
        else { char *p = px_put(line, "Stufe "); p = px_num(p, (uint32_t)in->battery_level, 1); p = px_put(p, " von 5, ");
               p = px_num(p, in->battery_mv / 1000, 1); p = px_put(p, "."); p = px_num(p, in->battery_mv / 10 % 100, 2); px_put(p, " V"); }
        const struct px_meas *m = &a->meas;
        px_center(fb, m->on ? 104 : 123, line, 1, m->on ? PX_TEXT : PX_DIM);
        if (m->on) {
            static const char *const load[4] = {"Display hell", "Display dunkel", "Kamera", "Laden"};
            char *p = px_num(px_put(line, "Messung läuft: "), m->s / 3600u, 1);
            p = px_num(px_put(p, ":"), m->s / 60u % 60u, 2); px_num(px_put(p, ":"), m->s % 60u, 2);
            px_center(fb, 27, line, 1, PX_GREEN);
            px_center(fb, 118, load[px_me_phase(m)], 1, PX_DIM);
        } else {
            char rest[24];
            int min = in->battery_valid && !in->external_power ? in->battery_rest : 0;
            if (min >= 60) px_put(px_num(px_put(px_num(px_put(rest, "NOCH "), (uint32_t)min / 60u, 1), ":"), (uint32_t)min % 60u, 2), " STD");
            else if (min >= 5) px_put(px_num(px_put(rest, "NOCH "), (uint32_t)min, 1), " MIN");
            else px_put(rest, min ? "GLEICH LEER" : in->external_power ? "AM KABEL" : "AUF AKKU");
            px_center(fb, 100, rest, 2, min && in->battery_level <= 1 ? PX_RED : PX_TEXT);
            px_center(fb, 136, min >= 5 ? "GESCHÄTZT, BEI GEMISCHTER NUTZUNG" : "", 1, PX_DIM);
            if (m->note) px_center(fb, 27, m->note, 1, PX_AMBER);
        }
        if (m->ask) {
            px_rect(fb, 14, 40, 192, 78, PX_AMBER);
            px_rect(fb, 16, 42, 188, 74, PX_BG);
            px_center(fb, 49, m->on ? "BEENDEN?" : "AKKU MESSEN?", 2, PX_TEXT);
            if (!m->on) {
                px_center(fb, 69, in->external_power ? "SCHREIBT DAS LADEN MIT" : "DAUERT, BIS DER AKKU LEER IST", 1, PX_AMBER);
                px_center(fb, 80, in->external_power ? "KARTE MUSS DRIN SEIN" : "VORHER VOLL LADEN, KARTE REIN", 1, PX_AMBER);
            }
            px_center(fb, 93, m->on ? "AUSLÖSER: JA, BEENDEN" : "AUSLÖSER: START", 1, PX_GREEN);
            px_center(fb, 104, "ANDERE TASTE: NEIN", 1, PX_TEXT);
        }
        px_footer(fb, m->on ? "TASTE: BEENDEN" : "AUSLÖSER: MESSEN  LINKS: ZURÜCK");
    } else if (a->page == PX_USB) {
        if (a->backup) {
            char line[12];
            px_center(fb, 46, "BACKUP", 2, PX_GREEN);
            px_center(fb, 72, "DIE APP WARTET SCHON DARAUF", 1, PX_TEXT);
            px_rect(fb, 20, 90, 180, 14, PX_PANEL);
            px_rect(fb, 22, 92, 176 * (a->backup - 1) / 100, 10, PX_GREEN);
            px_put(px_num(line, (uint32_t)(a->backup - 1), 1), " %");
            px_center(fb, 109, line, 1, PX_TEXT);
            px_center(fb, 124, "KABEL UND KARTE DRIN LASSEN", 1, PX_AMBER);
        } else if (a->usb_on) {
            px_center(fb, 50, "USB AKTIV", 2, PX_GREEN);
            px_center(fb, 82, a->usb_write ? "LESEN UND SCHREIBEN" : "NUR LESEN", 1, PX_TEXT);
            if (a->usb_write) {
                px_center(fb, 100, "FERTIG? AM PC AUSWERFEN!", 1, PX_AMBER);
            }
            if (a->confirm) {
                px_rect(fb, 14, 46, 192, 74, PX_RED);
                px_rect(fb, 16, 48, 188, 70, PX_BG);
                px_center(fb, 56, in->usb_busy ? "PC SCHREIBT!" : "AUSGEWORFEN?", 2, in->usb_busy ? PX_RED : PX_TEXT);
                px_center(fb, 78, in->usb_busy ? "ERST AM PC ZU ENDE KOPIEREN" : "SONST GEHEN DATEIEN KAPUTT", 1, PX_AMBER);
                px_center(fb, 93, "AUSLÖSER: JA, BEENDEN", 1, PX_RED);
                px_center(fb, 106, "ANDERE TASTE: NEIN", 1, PX_TEXT);
            }
            px_footer(fb, "LINKS: BEENDEN");
        } else {
            static const char *const choice[3] = {"NUR LESEN", "LESEN UND SCHREIBEN", "NUR LADEN"};
            for (int i = 0; i < 3; ++i) {
                int y = 44 + i * 24;
                if (i == a->usb_write) px_rect(fb, 6, y - 5, 208, 21, PX_PANEL);
                px_center(fb, y, choice[i], 1, i == a->usb_write ? PX_GREEN : PX_TEXT);
            }
            px_center(fb, 118, "WAS SOLL DER PC DÜRFEN?", 1, PX_DIM);
            if (in->usb_error) px_center(fb, 138, "KEINE KARTE", 2, PX_RED);
            px_footer(fb, "AUSLÖSER: STARTEN  LINKS: ZURÜCK");
        }
    } else if (a->page == PX_GAMES) {
        static const char *const games[PX_GAME_COUNT] = {"SNAKE", "MEMORY", "DOOM"};
        px_rect(fb, 6, 31 + a->game * 25, 208, 22, PX_PANEL);
        for (int i = 0; i < PX_GAME_COUNT; ++i) px_center(fb, 35 + i * 25, games[i], 2, i != a->game ? PX_TEXT : i == PX_GAME_DOOM ? PX_RED : PX_GREEN);
        if (a->game) px_center(fb, 112, a->game == PX_GAME_MEMO ? "MIT DEINEN FOTOS" : "STARTET VON DER SD-KARTE", 1, PX_DIM);
        px_footer(fb, "AUSLÖSER: SPIELEN  LINKS: ZURÜCK");
    } else if (a->page == PX_DOOM) {
        px_rect(fb, 0, 0, PX_W, PX_H, 0);
        for (int i = 3; i >= 0; --i) px_text(fb, (PX_W - px_text_width("DOOM", 6)) / 2, 22 + i, "DOOM", 6, i ? PX_AMBER : PX_RED);
        if (in->launch_error) {
            px_center(fb, 84, in->launch_error, 1, PX_TEXT);
            px_footer(fb, "AUSLÖSER: NOCHMAL  LINKS: ZURÜCK");
        } else px_center(fb, 154, "WIRD GELADEN...", 1, PX_TEXT);
    } else if (a->page == PX_SNAKE) {
        const struct px_snake *s = &a->snake;
        char line[32], *p;
        px_rect(fb, 0, 0, PX_W, PX_H, PX_BG);
        p = px_put(line, "PUNKTE "); p = px_num(p, (uint32_t)s->score, 1);
        px_text(fb, 6, 7, line, 1, PX_TEXT);
        p = px_put(line, "BESTE "); px_num(p, (uint32_t)s->best, 1);
        px_text(fb, 100, 7, line, 1, PX_DIM);
        px_rect(fb, 0, 21, PX_W, 1, PX_GREEN);
        px_rect(fb, 0, 22 + PX_SN_H * 10, PX_W, 1, PX_GREEN);
        px_rect(fb, s->food % PX_SN_W * 10 + 1, 22 + s->food / PX_SN_W * 10 + 1, 8, 8, PX_RED);
        for (int i = 0; i < s->len; ++i)
            px_rect(fb, s->body[i] % PX_SN_W * 10 + 1, 22 + s->body[i] / PX_SN_W * 10 + 1, 8, 8, i ? PX_GREEN : PX_AMBER);
        if (s->state != PX_SN_RUN) {
            px_rect(fb, 30, 66, 160, 44, PX_PANEL);
            px_center(fb, 74, s->state == PX_SN_OVER ? "VORBEI" : "SNAKE", 2, s->state == PX_SN_OVER ? PX_RED : PX_GREEN);
            px_center(fb, 96, "AUSLÖSER: START", 1, PX_TEXT);
        }
        px_center(fb, 166, s->state == PX_SN_RUN ? "AUSLÖSER: PAUSE   POWER: MENÜ" : "LINKS: ZURÜCK     POWER: MENÜ", 1, PX_DIM);
    } else if (a->page == PX_CAMERA) {
        /* Nur beim Start und bei Fehlern sichtbar, sonst liegt das Livebild darueber. */
        char line[24];
        if (in->camera_error) px_num(px_put(line, "FEHLER "), (uint32_t)in->camera_error, 1);
        else px_put(line, "STARTET...");
        px_text(fb, (PX_W - px_text_width(line, 2)) / 2, 76, line, 2, in->camera_error ? PX_RED : PX_TEXT);
        px_footer(fb, "LINKS: ZURÜCK");
    } else {
        int rescue = a->page == PX_LIFEBOAT, bad = rescue && in->launch_error;
        const char *head = rescue ? "RETTUNGSMENÜ" : "PLATZHALTER";
        px_text(fb, (PX_W - px_text_width(head, 2)) / 2, 66, head, 2, PX_AMBER);
        const char *sub = bad ? in->launch_error : rescue && a->launch > 0 ? "WIRD GELADEN..." : rescue ? "UPDATES, BACKUP UND HILFE" : "NOCH NICHT IMPLEMENTIERT";
        px_text(fb, (PX_W - px_text_width(sub, 1)) / 2, 92, sub, 1, PX_TEXT);
        if (bad) px_center(fb, 106, "NEU STARTEN, DANN GLEICH RUNTER", 1, PX_TEXT);
        px_footer(fb, bad ? "AUSLÖSER: NEUSTART  LINKS: ZURÜCK" : rescue ? "AUSLÖSER: ÖFFNEN  LINKS: ZURÜCK" : "LINKS: ZURÜCK");
    }
}
static void px_app_render(const struct px_app *a, const struct px_info *in, uint16_t *fb) {
    px_page_render(a, in, fb);
    px_claude_draw(a, in, fb);
}
#endif
