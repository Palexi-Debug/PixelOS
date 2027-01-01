/* Was sich PixelOS zwischen zwei Runden der Hauptschleife merkt. Alle Teile (run_*.h) arbeiten damit.
 * Nur was mehrere Teile brauchen, steht hier; der Rest liegt in der Funktion, die es benutzt. */
#ifndef PX_STATE_H
#define PX_STATE_H

#define TICKS_PER_SECOND 32768u
#define PX_DIM_TICKS (15u * TICKS_PER_SECOND)
#define BUFFER __attribute__((section(".extra_bss"), aligned(32)))

/* Bild */
static uint16_t frame[PX_W * PX_H] BUFFER;  /* neues Bild */
static uint16_t shown[PX_W * PX_H] BUFFER;  /* Bild auf dem Display */
static struct px_out out; /* laufende Uebertragung */
static int dirty = 1, valid, visible; /* neu malen; shown stimmt; Licht ist an */
static int drawn; /* frame ist fertig gemalt und wartet, bis das Display frei ist */
static int sent;  /* wird gerade uebertragen */
static uint32_t sending, begun; /* gemalt ab; dasselbe fuer das Bild, das gerade uebertragen wird */
static int lit; /* am Display eingestellte Helligkeit (nach dem Start: Werkswert) */
static struct { uint32_t frames, rows, draw, compare, total, worst, pause; } stat; /* Messwerte der letzten Sekunde */

/* Bedienung */
static struct px_app app;
static struct px_info info = { .build_id = APX_BUILD_ID, .build_date = __DATE__ };
static struct px_power_key power;
static uint32_t second, step, claude_step; /* letzter Takt: Sekunde, Startbild, alles was sich bewegt */

/* Einstellungen */
static struct px_prefs kept;
static uint32_t changed_at; /* seitdem nicht gespeichert, 0 = alles gemerkt */

/* Kamera und Galerie */
static struct px_cam cam;
static struct px_rec rec;
static struct px_gal gallery;
static uint32_t count_start; /* Selbstausloeser laeuft seit */
static int photo_wait; /* Foto angekuendigt, wartet bis der Hinweis zu sehen ist */

/* Akku */
static struct px_rest rest;

/* PC */
static int asked, back; /* schon nach USB gefragt; Update per Knopf ist durch, die App wartet auf die Karte */
static struct px_order order;

/* Das Display ist bereit und uebertraegt nichts. */
static int px_lcd_free(void) { return !px_out_busy(&out) && apx_display_status() == APX_DISPLAY_READY; }
/* Alles Gemalte ist auch zu sehen: jetzt darf etwas laenger dauern. */
static int px_all_shown(void) { return !dirty && !drawn && px_lcd_free(); }
#endif
