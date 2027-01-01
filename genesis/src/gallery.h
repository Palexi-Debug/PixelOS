/* Galerie: Fotos aus 0:/PHOTO und Videos aus 0:/VIDEO, per JPEG-Hardware auf 220x164 dekodiert.
 * Fotos ohne Karte liegen im internen Flash und heissen hier "~NNNNNN.jpg".
 * Schreibt nur beim Loeschen (nach Rueckfrage). */
#ifndef PX_GALLERY_H
#define PX_GALLERY_H
#include <appotech/battery.h>
#include <appotech/buttons.h>
#include <appotech/debug.h>
#include <appotech/display.h>
#include <appotech/jpeg.h>
#include <appotech/sd.h>
#include <appotech/soc.h>
#include <appotech/storage.h>
#include <appotech/watchdog.h>
#include <string.h>
#include "app.h"
#include "avi.h"
#include "intern_dev.h"
#include "nv.h"

#define PX_GAL_MAX 512
#define PX_GAL_FILE_MAX (256u * 1024u)
#define PX_GAL_PITCH ((PX_W + 31) & ~31)
#define PX_GAL_BUF __attribute__((section(".extra_bss"), aligned(32)))
static uint8_t px_gal_file[PX_GAL_FILE_MAX + 96] __attribute__((section(".low_bss"), aligned(32)));
static uint8_t px_gal_nv[PX_GAL_PITCH * PX_FULL_H * 3 / 2] PX_GAL_BUF;
static uint16_t px_gal_full[PX_W * PX_FULL_H] PX_GAL_BUF;
static uint16_t px_gal_thumb[PX_PER_PAGE][PX_THUMB_W * PX_THUMB_H] PX_GAL_BUF;
static char px_gal_name[PX_GAL_MAX][13] PX_GAL_BUF;

enum { PX_LOAD_NONE, PX_LOAD_READ, PX_LOAD_READY, PX_LOAD_JPEG };
struct px_gal {
    int open, count, clips, full_index, thumb_index[PX_PER_PAGE];
    /* Bild, das gerade in kleinen Stuecken geladen wird */
    int load, load_index, load_view;
    FIL file;
    size_t size, done;
    uint32_t since;
    /* Wiedergabe */
    int playing;
    FIL movie;
    uint32_t usec, start, frame, at;
};

static void px_gal_service(void) {
    apx_debug_poll(); apx_display_poll(); apx_buttons_poll(); apx_battery_poll(); apx_maintenance();
}

static int px_gal_ext(const char *n, const char *ext) {
    size_t len = strlen(n);
    if (len < 5 || len > 12 || n[0] == '.') return 0;
    const char *e = n + len - 4;
    return e[0] == '.' && (e[1] | 32) == ext[0] && (e[2] | 32) == ext[1] && (e[3] | 32) == ext[2];
}

/* Reihenfolge: erst Fotos, dann Videos, jeweils neueste (hoechster Name) zuerst. */
static int px_gal_before(const char *a, const char *b) {
    int va = px_gal_ext(a, "avi"), vb = px_gal_ext(b, "avi");
    return va != vb ? vb : strcmp(a, b) > 0;
}

/* Neueste zuerst (Namen absteigend); bei mehr als PX_GAL_MAX bleiben die neuesten. */
static void px_gal_insert(struct px_gal *g, const char *name) {
    int i = g->count < PX_GAL_MAX ? g->count : PX_GAL_MAX - 1;
    if (g->count == PX_GAL_MAX && !px_gal_before(name, px_gal_name[i])) return;
    while (i > 0 && px_gal_before(name, px_gal_name[i - 1])) { memcpy(px_gal_name[i], px_gal_name[i - 1], 13); --i; }
    strcpy(px_gal_name[i], name);
    if (g->count < PX_GAL_MAX) ++g->count;
}

static int px_gal_internal(const char *name) { return name[0] == '~'; }
static uint32_t px_gal_number(const char *name) {
    uint32_t n = 0;
    for (const char *p = name + 1; *p >= '0' && *p <= '9'; ++p) n = n * 10 + (uint32_t)(*p - '0');
    return n;
}

static void px_gal_scan_internal(struct px_gal *g) {
    static struct px_int_entry list[PX_INT_SECTORS] PX_GAL_BUF;
    if (!px_dev_open()) return;
    int n = px_int_scan(&px_dev_flash, list);
    px_dev_close();
    for (int i = 0; i < n; ++i) {
        char name[13] = "~000000.jpg";
        uint32_t v = list[i].number;
        for (int k = 6; k > 0; --k, v /= 10) name[k] = (char)('0' + v % 10);
        px_gal_insert(g, name);
    }
}

static int px_gal_scan(struct px_gal *g, const char *path, const char *ext) {
    DIR dir;
    FILINFO file;
    FRESULT r = f_opendir(&dir, path);
    if (r == FR_NO_PATH) return 1;
    if (r != FR_OK) return 0;
    while (f_readdir(&dir, &file) == FR_OK && file.fname[0]) {
        if (!(file.fattrib & AM_DIR) && !px_gal_internal(file.fname) && px_gal_ext(file.fname, ext)) px_gal_insert(g, file.fname);
        px_gal_service();
    }
    f_closedir(&dir);
    return 1;
}

static int px_gal_open(struct px_gal *g) {
    g->open = 1;
    g->count = g->clips = g->playing = g->load = 0;
    g->full_index = -1;
    for (int i = 0; i < PX_PER_PAGE; ++i) g->thumb_index[i] = -1;
    px_gal_scan_internal(g);
    int card = apx_storage_mount() == FR_OK && px_gal_scan(g, "0:/PHOTO", "jpg") && px_gal_scan(g, "0:/VIDEO", "avi");
    if (!card && !g->count) return PX_GAL_NO_CARD;
    for (int i = 0; i < g->count; ++i) g->clips += px_gal_ext(px_gal_name[i], "avi");
    return g->count ? PX_GAL_OK : PX_GAL_EMPTY;
}

static void px_gal_stop(struct px_gal *g) {
    if (!g->playing) return;
    f_close(&g->movie);
    g->playing = 0;
    g->full_index = -1; /* wieder das erste Bild zeigen */
}

/* Laufendes Laden abbrechen (anderes Bild gewaehlt, Seite verlassen, Video, Loeschen). */
static void px_gal_abort(struct px_gal *g) {
    if (g->load == PX_LOAD_READ) f_close(&g->file);
    else if (g->load == PX_LOAD_JPEG) apx_jpeg_shutdown();
    g->load = PX_LOAD_NONE;
}

static void px_gal_close(struct px_gal *g) {
    if (!g->open) return;
    px_gal_stop(g);
    px_gal_abort(g);
    apx_jpeg_shutdown();
    (void)apx_storage_unmount();
    apx_sd_shutdown(); /* naechstes Mal neu erkennen, auch nach Kartenwechsel */
    g->open = 0;
}

/* Liest "size" Bytes ab der aktuellen Position nach px_gal_file und haengt Schutzbytes an. */
static int px_gal_fill(FIL *file, size_t size) {
    size_t done = 0;
    if (size < 4 || size > PX_GAL_FILE_MAX) return 0;
    while (done < size) {
        UINT got = 0, want = size - done > 8192 ? 8192 : (UINT)(size - done);
        if (f_read(file, px_gal_file + done, want, &got) != FR_OK || got != want) return 0;
        done += got;
        px_gal_service();
    }
    memset(px_gal_file + size, 0, 96); /* Schutzbytes hinter dem JPEG */
    return 1;
}

static int px_gal_file_read(void *file, uint32_t at, void *buffer, uint32_t length) {
    UINT got = 0;
    return f_lseek(file, at) != FR_OK || f_read(file, buffer, length, &got) != FR_OK || got != length;
}

/* Naechstes Bild eines Videos: Laenge (0 = kein weiteres), die Datei steht danach auf den Bilddaten. */
static uint32_t px_gal_chunk(FIL *file, uint32_t *at) {
    uint32_t bytes = 0, data = px_avi_next(px_gal_file_read, file, at, &bytes);
    return data && f_lseek(file, data) == FR_OK ? bytes : 0;
}

/* Oeffnet ein Video; *at = erster Block. */
static int px_gal_movie_open(FIL *file, const char *name, uint32_t *usec, uint32_t *at) {
    char path[24] = "0:/VIDEO/";
    strcpy(path + 9, name);
    if (f_open(file, path, FA_READ) != FR_OK) return 0;
    *at = px_avi_movi(px_gal_file_read, file, usec);
    if (*at) return 1;
    f_close(file);
    return 0;
}

static int px_gal_read_internal(const char *name, size_t *bytes) {
    if (!px_dev_open()) return 0;
    *bytes = px_int_load(&px_dev_flash, px_gal_number(name), px_gal_file, PX_GAL_FILE_MAX);
    px_dev_close();
    if (!*bytes) return 0;
    memset(px_gal_file + *bytes, 0, 96);
    return 1;
}

/* JPEG in px_gal_file nach px_gal_nv (220x164, NV21). */
static int px_gal_jpeg(size_t bytes) {
    if (apx_jpeg_decode_start(px_gal_file, bytes, px_gal_nv, sizeof px_gal_nv, PX_W, PX_FULL_H)) return 0;
    struct apx_jpeg_info info;
    uint32_t start = apx_ticks();
    do {
        apx_jpeg_poll();
        px_gal_service();
        apx_jpeg_get_info(&info);
        if ((uint32_t)(apx_ticks() - start) > 3u * 32768u) { apx_jpeg_shutdown(); return 0; }
    } while (info.state == APX_JPEG_DECODING);
    return info.state == APX_JPEG_DONE;
}

/* Datei oeffnen; interne Fotos sind klein und kommen gleich ganz. Ergebnis 0 = geht nicht. */
static int px_gal_load_start(struct px_gal *g, const char *name) {
    g->done = 0;
    g->since = apx_ticks();
    if (px_gal_internal(name)) {
        if (!px_gal_read_internal(name, &g->size)) return 0;
        g->load = PX_LOAD_READY;
        return 1;
    }
    if (px_gal_ext(name, "avi")) {
        uint32_t at;
        if (!px_gal_movie_open(&g->file, name, 0, &at)) return 0;
        g->size = px_gal_chunk(&g->file, &at);
    } else {
        char path[24] = "0:/PHOTO/";
        strcpy(path + 9, name);
        if (f_open(&g->file, path, FA_READ) != FR_OK) return 0;
        g->size = f_size(&g->file);
    }
    g->load = PX_LOAD_READ;
    if (g->size >= 4 && g->size <= PX_GAL_FILE_MAX) return 1;
    px_gal_abort(g);
    return 0;
}

/* Ein kleines Stueck weiterladen, damit Tasten und Bewegung fluessig bleiben. 0 = noch nicht fertig, 1 = Bild in px_gal_nv, -1 = Fehler. */
static int px_gal_load_step(struct px_gal *g) {
    if (g->load == PX_LOAD_READ) {
        UINT got = 0, want = g->size - g->done > 8192 ? 8192 : (UINT)(g->size - g->done);
        if (f_read(&g->file, px_gal_file + g->done, want, &got) != FR_OK || got != want) { px_gal_abort(g); return -1; }
        g->done += got;
        if (g->done < g->size) return 0;
        f_close(&g->file);
        memset(px_gal_file + g->size, 0, 96); /* Schutzbytes hinter dem JPEG */
        g->load = PX_LOAD_READY;
        return 0;
    }
    if (g->load == PX_LOAD_READY) {
        g->load = PX_LOAD_NONE;
        if (apx_jpeg_decode_start(px_gal_file, g->size, px_gal_nv, sizeof px_gal_nv, PX_W, PX_FULL_H)) return -1;
        g->load = PX_LOAD_JPEG;
        return 0;
    }
    struct apx_jpeg_info info;
    apx_jpeg_poll(); /* bricht nach 2 s selbst ab */
    apx_jpeg_get_info(&info);
    if (info.state == APX_JPEG_DECODING) return 0;
    if (info.state != APX_JPEG_DONE) { px_gal_abort(g); return -1; }
    g->load = PX_LOAD_NONE;
    return 1;
}

static int px_gal_play(struct px_gal *g, int index) {
    px_gal_abort(g);
    if (!px_gal_movie_open(&g->movie, px_gal_name[index], &g->usec, &g->at)) return 0;
    g->playing = 1;
    g->frame = 0;
    g->start = apx_ticks();
    return 1;
}

/* In jeder Runde waehrend der Wiedergabe. Zeigt das faellige Bild direkt als NV21. Ergebnis 0 = Ende. */
static int px_gal_play_step(struct px_gal *g) {
    if (apx_display_status() != APX_DISPLAY_READY) return 1;
    uint32_t due = (uint32_t)((uint64_t)(apx_ticks() - g->start) * 1000000u / 32768u / g->usec);
    if (g->frame > due) return 1;
    uint32_t bytes = px_gal_chunk(&g->movie, &g->at);
    while (bytes && g->frame < due) { /* zu langsam: Bilder ueberspringen, damit das Tempo stimmt */
        ++g->frame;
        bytes = px_gal_chunk(&g->movie, &g->at);
    }
    if (!bytes || !px_gal_fill(&g->movie, bytes)) return 0;
    ++g->frame;
    if (px_gal_file[0] != 0xff || px_gal_file[1] != 0xd8) return 1; /* Originalfirmware: leerer Block = voriges Bild bleibt stehen */
    if (!px_gal_jpeg(bytes)) return 0;
    (void)apx_display_blit_nv21(0, 0, PX_W, PX_FULL_H, px_gal_nv, px_gal_nv + PX_GAL_PITCH * PX_FULL_H, PX_GAL_PITCH);
    return 1;
}

/* Geloeschten Eintrag aus der Liste nehmen, ohne die Karte neu zu lesen. */
static void px_gal_forget(struct px_gal *g, int index) {
    g->clips -= px_gal_ext(px_gal_name[index], "avi");
    --g->count;
    memmove(px_gal_name[index], px_gal_name[index + 1], (size_t)(g->count - index) * sizeof px_gal_name[0]);
    for (int i = 0; i < PX_PER_PAGE; ++i) if (g->thumb_index[i] >= index) g->thumb_index[i] = -1; /* dahinter ist alles verrutscht */
    g->full_index = -1;
}

/* Loescht genau diesen Eintrag. Ergebnis 1 = geloescht. */
static int px_gal_delete(struct px_gal *g, int index) {
    char path[24];
    if (index < 0 || index >= g->count) return 0;
    px_gal_stop(g);
    px_gal_abort(g);
    if (px_gal_internal(px_gal_name[index])) {
        if (!px_dev_open()) return 0;
        int ok = px_int_delete(&px_dev_flash, px_gal_number(px_gal_name[index]));
        px_dev_close();
        return ok;
    }
    strcpy(path, px_gal_ext(px_gal_name[index], "avi") ? "0:/VIDEO/" : "0:/PHOTO/");
    strcpy(path + 9, px_gal_name[index]);
    return f_unlink(path) == FR_OK;
}

/* Laedt je Aufruf nur ein kleines Stueck. Ergebnis 1 = Bild fertig, 2 = sonst etwas an der Anzeige geaendert. */
static int px_gal_step(struct px_gal *g, const struct px_app *a, struct px_info *in) {
    if (in->gallery_state != PX_GAL_OK) return 0;
    int want = -1, field = 0;
    if (a->view) { if (g->full_index != a->sel) want = a->sel; }
    else {
        int first = a->sel / PX_PER_PAGE * PX_PER_PAGE;
        unsigned old = 0;
        for (int i = PX_PER_PAGE - 1; i >= 0; --i) {
            if (first + i < g->count && g->thumb_index[i] == first + i) continue;
            old |= 1u << i; /* gehoert noch zur vorigen Seite */
            if (first + i < g->count) { want = first + i; field = i; }
        }
        if ((in->thumb_ok | in->thumb_bad) & old) { in->thumb_ok &= ~old; in->thumb_bad &= ~old; return 2; }
    }
    if (g->load && (g->load_index != want || g->load_view != a->view)) px_gal_abort(g);
    if (want < 0) return 0;
    int r;
    if (g->load) r = px_gal_load_step(g);
    else { g->load_index = want; g->load_view = a->view; r = px_gal_load_start(g, px_gal_name[want]) ? 0 : -1; }
    if (!r) return 0;
    if (a->view) {
        if (r > 0) px_nv_full(px_gal_nv, PX_GAL_PITCH, px_gal_full);
        in->full_ok = r > 0;
        in->internal = px_gal_internal(px_gal_name[want]);
        g->full_index = want;
    } else {
        if (r > 0) { px_nv_thumb(px_gal_nv, PX_GAL_PITCH, px_gal_thumb[field]); in->thumb_ok |= 1u << field; }
        else in->thumb_bad |= 1u << field;
        g->thumb_index[field] = want;
    }
    return 1;
}
#endif
