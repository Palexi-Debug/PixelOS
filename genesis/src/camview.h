/* Kamera: Livebild und Foto ueber den Foto-Dienst des SDK (camera_files).
 * Ein Foto ist 640x480 JPEG in 0:/PHOTO; vorhandene Dateien werden nie ueberschrieben. */
#ifndef PX_CAMVIEW_H
#define PX_CAMVIEW_H
#include <appotech/battery.h>
#include <appotech/buttons.h>
#include <appotech/camera.h>
#include <appotech/camera_files.h>
#include <appotech/debug.h>
#include <appotech/display.h>
#include <appotech/jpeg.h>
#include <string.h>
#include <appotech/sd.h>
#include <appotech/soc.h>
#include <appotech/storage.h>
#include <appotech/watchdog.h>
#include "app.h"
#include "dbg.h"
#include "intern_dev.h"
#define PX_ENH_BUF __attribute__((section(".extra_bss")))
#include "enhance.h"
#include "viewfit.h"
#define PX_OV_BUF __attribute__((section(".extra_bss")))
#include "overlay.h"

#define PX_CAM_PITCH ((PX_W + 31) & ~31)
#define PX_CAM_PREVIEW_BYTES (PX_CAM_PITCH * PX_H * 3 / 2)

struct px_cam { int running, error, number; uint32_t last_frame, second;
    uint32_t review; int hurry; }; /* das Foto ist seit ... zu sehen (0 = nein); Taste gedrueckt: weiter */
/* Eigenes Displaybild: Vorschau waehrend der Aufnahme und das fertige Foto. */
static uint8_t px_cam_view[PX_CAM_PREVIEW_BYTES] __attribute__((section(".extra_bss"), aligned(32)));
#define PX_CAM_VIEW ((struct px_nv){px_cam_view, px_cam_view + PX_CAM_PITCH * PX_H, PX_CAM_PITCH})

static int px_cam_overlay_on; /* px_ov_set() gilt */
static unsigned px_cam_frames;
/* Digitalzoom: 0 = aus, 1 = 1.5x, 2 = 2x. Ausschnitt aus dem 640x480-Sensorbild (Breite durch 32 teilbar). */
static int px_cam_zoom;
static int px_cam_quick; /* Serienbild: eine Aufnahme je Foto, ohne die langsame Verbesserung */
static const struct { uint16_t w, h; } px_cam_crop[3] = {{640, 480}, {416, 312}, {320, 240}};

/* Vergroessert die Mitte des Vorschaubilds an Ort und Stelle: obere Haelfte von oben, untere von unten,
 * so wird keine Zeile gelesen, die schon ueberschrieben ist. unit = 1 (Helligkeit) oder 2 (Farbpaare). */
static void px_cam_scale_plane(uint8_t *p, unsigned pitch, unsigned rows, unsigned unit, unsigned crop) {
    unsigned cw = PX_W * crop / 640, ch = rows * crop / 640, x0 = (PX_W - cw) / 2 & ~1u, y0 = (rows - ch) / 2;
    uint8_t line[PX_W];
    for (unsigned n = 0; n < rows; ++n) {
        unsigned y = n < rows / 2 ? n : rows - 1 - (n - rows / 2);
        memcpy(line, p + (y0 + y * ch / rows) * pitch + x0, cw);
        for (unsigned x = 0; x < PX_W; x += unit) memcpy(p + y * pitch + x, line + (x / unit * cw / PX_W) * unit, unit);
    }
}

/* Hoehe des Livebilds: 164 statt 176 Zeilen, sonst waere es verzerrt (SDK-Patch camera-rows). */
__attribute__((used, externally_visible)) unsigned apx_camera_preview_rows(void) { return PX_VIEW_H; }

/* Wird vom Foto-Dienst fuer jedes Vorschaubild aufgerufen (BT.601, voller Bereich). */
__attribute__((used, externally_visible)) void apx_camera_preview_overlay(uint8_t *luma, uint8_t *vu, unsigned pitch) {
    ++px_cam_frames;
    if (px_cam_zoom) {
        px_cam_scale_plane(luma, pitch, PX_VIEW_H, 1, px_cam_crop[px_cam_zoom].w);
        px_cam_scale_plane(luma + PX_VIEW_H * pitch, pitch, PX_VIEW_H / 2, 2, px_cam_crop[px_cam_zoom].w);
    }
    px_view_open(luma, vu, pitch);
    if (px_cam_overlay_on) px_ov_apply(luma, vu, pitch);
}

static uint32_t px_cam_command(unsigned command, const void *input, size_t length) {
    static uint8_t out[APXD_MAX_PAYLOAD]; /* im RUNTIME-Bereich ist mehr Platz als in .extra_bss */
    size_t size = 0;
    return apx_camera_command(command, input, length, out, &size);
}

static void px_cam_start(struct px_cam *c) {
    px_cam_overlay_on = 0; /* frame[] enthaelt noch eine normale Seite, Oberflaeche neu zeichnen */
    px_cam_frames = 0;
    c->last_frame = c->second = apx_ticks();
    c->error = apx_camera_files_init();
    c->running = 1; /* auch bei Fehler, damit stop() aufraeumt */
}

/* Ergebnis 0 = noch nicht moeglich (Display uebertraegt), spaeter erneut versuchen. */
static int px_cam_stop(struct px_cam *c) {
    c->review = 0;
    if (!c->running) return 1;
    if (apx_camera_files_suspend()) return 0;
    px_cam_overlay_on = 0;
    c->running = c->error = 0;
    return 1;
}

/* Ergebnis 1 = seit dem letzten Aufruf ist ein Fehler aufgetreten. */
static int px_cam_poll(struct px_cam *c) {
    if (!c->running || c->error) return 0;
    unsigned before = px_cam_frames;
    apx_camera_files_poll();
    if (px_cam_frames != before) c->last_frame = apx_ticks();
    struct apx_camera_info info;
    apx_camera_get_info(&info);
    if (info.state == APX_CAMERA_ERROR) c->error = (int)info.error;
    else if ((uint32_t)(apx_ticks() - c->last_frame) > 3u * 32768u) c->error = APX_CAMERA_TIMEOUT;
    return c->error != 0;
}

/* Einmal je Sekunde: Bilder pro Sekunde, sonst -1. */
static int px_cam_fps(struct px_cam *c) {
    static unsigned last;
    if ((uint32_t)(apx_ticks() - c->second) < 32768u) return -1;
    int fps = (int)(px_cam_frames - last);
    last = px_cam_frames;
    c->second = apx_ticks();
    return fps < 0 ? 0 : fps;
}

static void px_cam_service(void) {
    apx_debug_poll(); apx_display_poll(); apx_buttons_poll(); apx_battery_poll(); apx_maintenance();
}

/* Ohne Karte: fertiges JPEG aus dem Foto-Dienst holen und in den internen Flash schreiben. */
static const char *px_cam_keep(const uint8_t *jpeg, uint32_t length) {
    static char done[] = "INTERN GESPEICHERT";
    if (!px_dev_open()) return "INTERN NICHT BEREIT";
    int r = px_int_save(&px_dev_flash, jpeg, length);
    px_dev_close();
    return r > 0 ? done : r ? "FEHLER BEIM SPEICHERN" : "INTERN VOLL";
}

/* Zweiter Bildpuffer: 0x020e0000..0x0217ffff liegt zwischen unseren LOW_RAM-Puffern (pixelos.ld prueft das)
 * und dem Laufzeitbereich und ist sonst ungenutzt (siehe auch linker/large.ld im SDK). */
#define px_cam_raw ((uint8_t *)APX_RAM_BASE)
#define px_cam_extra ((uint8_t *)0x020e0000u)
#define PX_CAM_RAW_BYTES (640u * 480u * 3u / 2u)
#define PX_CAM_DARK 70 /* mittlere Helligkeit, darunter gilt das Bild als dunkel */

/* Ein volles Sensorbild (640x480) holen. Die Vorschau muss aus sein. */
static int px_cam_grab(uint8_t *into) {
    struct apx_camera_info cam;
    uint32_t start = apx_ticks();
    if (apx_camera_scaled_start(into, PX_CAM_RAW_BYTES, 640, 480, 640)) return 0;
    do {
        apx_camera_poll();
        px_cam_service();
        apx_camera_get_info(&cam);
    } while (cam.state == APX_CAMERA_CAPTURING && (uint32_t)(apx_ticks() - start) < 3u * 32768u);
    return cam.state == APX_CAMERA_DONE;
}

/* Volle Bilder ausrichten und mitteln (dunkel 4, sonst 2). Ergebnis in px_cam_raw. */
static int px_cam_stack(int *mean) {
    if (!px_cam_grab(px_cam_raw)) { apx_camera_stop(); return 0; }
    *mean = px_mean(px_cam_raw, 640 * 480);
    int want = px_cam_quick ? 1 : *mean < PX_CAM_DARK ? 4 : 2, got = 1;
    for (int i = 1; i < want && px_cam_grab(px_cam_extra); ++i) {
        int qx, qy;
        if (!px_align(px_cam_raw, px_cam_extra, 640, 480, &qx, &qy)) continue;
        ++got;
        px_merge(px_cam_raw, px_cam_extra, 640, 480, px_round4(qx), px_round4(qy), got, *mean < PX_CAM_DARK ? 36 : 28);
        px_merge(px_cam_raw + 640 * 480, px_cam_extra + 640 * 480, 640, 240, px_round8(qx) * 2, px_round8(qy), got, 20);
        px_cam_service();
    }
    apx_camera_stop();
    return got;
}

/* Foto aufnehmen, verbessern und per JPEG-Hardware auf 640x480 kodieren. Ergebnis: JPEG-Laenge in out, 0 = Fehler. */
static uint32_t px_cam_take(uint8_t *out, uint32_t capacity) {
    unsigned cw = px_cam_crop[px_cam_zoom].w, ch = px_cam_crop[px_cam_zoom].h;
    struct apx_jpeg_info jpeg;
    uint32_t bytes = 0, begin = apx_ticks();
    int mean = 0, got;
    got = px_cam_stack(&mean);
    if (got && px_cam_zoom) { /* Mitte ausschneiden, die Hardware vergroessert beim Kodieren */
        px_cut(px_cam_raw, px_cam_raw, 640, (640 - cw) / 2, (480 - ch) / 2, cw, ch);
        px_cut(px_cam_raw + cw * ch, px_cam_raw + 640 * 480, 640, (640 - cw) / 2, (480 - ch) / 4, cw, ch / 2);
    }
    if (!got) return 0;
    uint8_t *color = px_cam_raw + cw * ch;
    int dark = mean < PX_CAM_DARK;
    if (dark && !px_cam_quick) { /* erst Rauschen glaetten, dann aufhellen */
        px_smooth(px_cam_raw, cw, ch, 1, 14);
        px_cam_service();
        px_smooth(color, cw, ch / 2, 2, 24);
        px_cam_service();
    }
    px_levels(px_cam_raw, cw * ch);
    px_saturate(color, cw * ch / 2);
    px_cam_service();
    if (!dark) px_sharpen(px_cam_raw, cw, ch, px_cam_zoom ? 6 : 4);
    px_cam_service();
    px_dbg_num("PX foto helligkeit=", (uint32_t)mean);
    px_dbg_num(" aufnahmen=", (uint32_t)got);
    px_dbg_ms(" bearbeiten=", apx_ticks() - begin);
    px_dbg_text("\n");
    (void)apx_dma_clean(px_cam_raw, cw * ch * 3 / 2);
    if (!apx_jpeg_encode_start(px_cam_raw, color, cw, ch, cw, 640, 480, 8, out, capacity)) {
        uint32_t start = apx_ticks();
        do {
            apx_jpeg_poll();
            px_cam_service();
            apx_jpeg_get_info(&jpeg);
        } while (jpeg.state == APX_JPEG_ENCODING && (uint32_t)(apx_ticks() - start) < 3u * 32768u);
        if (jpeg.state == APX_JPEG_DONE) bytes = jpeg.bytes;
    }
    apx_jpeg_shutdown();
    return bytes;
}

/* Macht ein Foto und speichert es. Blockiert kurz. Ergebnis: Meldung fuer das Display. */
/* Ein fertiges JPEG unter der naechsten freien Nummer auf die Karte schreiben. 1 = gespeichert. */
static int px_cam_write(struct px_cam *c, const uint8_t *jpeg, uint32_t length, char *name, char *done, const char **message) {
    while (c->number < 999999) {
        int n = ++c->number;
        for (int i = 0, v = n; i < 6; ++i, v /= 10) name[16 - i] = done[19 - i] = (char)('0' + v % 10);
        FIL file;
        UINT written = 0;
        FRESULT r = f_open(&file, name, FA_WRITE | FA_CREATE_NEW);
        if (r == FR_EXIST) { px_cam_service(); continue; }
        if (r != FR_OK) break;
        int ok = f_write(&file, jpeg, length, &written) == FR_OK && written == length;
        ok = f_close(&file) == FR_OK && ok;
        if (ok) { *message = done; return 1; }
        (void)f_unlink(name);
        *message = "KARTE VOLL?";
        break;
    }
    return 0;
}

/* Zeigt das gerade aufgenommene Foto (liegt noch in px_cam_raw) im weissen Rahmen. frame: Zeichenflaeche. */
static int px_cam_show(uint16_t *frame, const char *text, int bad) {
    unsigned cw = px_cam_crop[px_cam_zoom].w, ch = px_cam_crop[px_cam_zoom].h;
    uint32_t start = apx_ticks();
    while (apx_display_status() == APX_DISPLAY_BUSY && (uint32_t)(apx_ticks() - start) < 32768u / 5) px_cam_service();
    if (apx_display_status() != APX_DISPLAY_READY) return 0;
    struct px_nv view = PX_CAM_VIEW;
    px_review_frame(frame, text, bad);
    px_ov_set(frame);
    px_cam_overlay_on = 0; /* die Oberflaeche des Livebilds ist damit ueberschrieben */
    px_view_scale(view, PX_REVIEW_X, PX_REVIEW_Y, PX_REVIEW_W, PX_REVIEW_H, px_cam_raw, px_cam_raw + cw * ch, cw, cw, ch);
    px_ov_apply(view.luma, view.vu, view.pitch);
    return !apx_display_blit_nv21(0, 0, PX_W, PX_H, view.luma, view.vu, view.pitch);
}

/* Livebild weiter. Ergebnis 1 = es war ein Foto zu sehen. */
static int px_cam_review_end(struct px_cam *c) {
    const uint32_t on = 1;
    if (!c->review) return 0;
    c->review = 0;
    px_cam_overlay_on = 0;
    (void)px_cam_command(1, &on, sizeof on);
    c->last_frame = apx_ticks();
    return 1;
}

/* Macht ein Foto (shots > 1: Serienbild) und speichert. Blockiert kurz. Ergebnis: Meldung fuer das Display. */
static const char *px_cam_photo(struct px_cam *c, uint8_t *buffer, int shots, uint16_t *frame) {
    static char name[] = "0:/PHOTO/PX000000.JPG";
    static char done[] = "GESPEICHERT PX000000";
    const uint32_t off = 0, on = 1;
    const char *message = "FEHLER BEIM SPEICHERN";
    int saved = 0, seen = 0;
    int card = apx_storage_mount() == FR_OK;
    if (card) {
        FRESULT made = f_mkdir("0:/PHOTO");
        if (made != FR_OK && made != FR_EXIST) goto finish;
    }
    (void)px_cam_command(1, &off, sizeof off); /* Vorschau anhalten */
    apx_jpeg_set_encode_quality(card ? 0 : 80); /* intern etwas kleiner, damit 10 Fotos eher passen */
    px_cam_quick = shots > 1;
    while (saved < shots) {
        uint32_t length = px_cam_take(buffer, PX_INT_FILE_MAX);
        if (!length) { message = "KEIN BILD"; seen = 0; break; }
        static char part[] = "BILD 1 VON 3";
        part[5] = (char)('1' + saved);
        seen = px_cam_show(frame, shots > 1 ? part : "SPEICHERT...", 0);
        if (card) {
            if (!px_cam_write(c, buffer, length, name, done, &message)) break;
        } else {
            message = px_cam_keep(buffer, length);
            if (!strstr(message, "GESPEICHERT")) break;
        }
        ++saved;
    }
    px_cam_quick = 0;
    apx_jpeg_set_encode_quality(0);
    if (shots > 1 && saved == shots) message = card ? "SERIE GESPEICHERT" : "SERIE INTERN GESPEICHERT";
finish:
    if (apx_storage_unmount() != FR_OK && card && saved) message = "FEHLER BEIM SPEICHERN";
    apx_sd_shutdown(); /* naechstes Mal neu erkennen, auch nach Kartenwechsel */
    if (seen) seen = px_cam_show(frame, message, !strstr(message, "GESPEICHERT"));
    if (seen) c->review = apx_ticks() | 1u; /* main.c beendet das nach gut einer Sekunde oder mit einer Taste */
    else (void)px_cam_command(1, &on, sizeof on); /* Livebild weiter */
    c->hurry = 0;
    c->last_frame = apx_ticks();
    struct apx_button_event drop;
    while (apx_buttons_next(&drop)) {}
    return message;
}
#endif
