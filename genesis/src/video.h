/* Videoaufnahme ohne Ton: 320x240 vom Sensor, per JPEG-Hardware je Bild kodiert, MJPEG-AVI in 0:/VIDEO.
 * Nutzt waehrend der Aufnahme die Puffer der Galerie (beide laufen nie gleichzeitig). */
#ifndef PX_VIDEO_H
#define PX_VIDEO_H
#include <appotech/camera.h>
#include <appotech/jpeg.h>
#include "avi_file.h"
#include "camview.h"
#include "dbg.h"
#include "gallery.h"

#define PX_REC_W 320
#define PX_REC_H 240
#define PX_REC_BYTES (PX_REC_W * PX_REC_H * 3 / 2)
#define PX_REC_JPEG ((uint8_t *)px_gal_full)
#define PX_REC_JPEG_MAX (sizeof px_gal_full & ~31u)
#define PX_REC_SIZES ((uint32_t *)px_gal_thumb)
#define PX_REC_MAX_FRAMES (sizeof px_gal_thumb / 4)
_Static_assert(2 * PX_REC_BYTES <= PX_GAL_FILE_MAX, "Aufnahmepuffer");

struct px_rec {
    struct px_avi_file avi;
    uint32_t start, synced, slowest; /* zuletzt gesichert, laengste Sicherung */
    int capturing, ready, encoding, shown, number; /* Puffer: 0 = keiner, sonst Nummer + 1 */
    uint32_t every, last; /* Zeitraffer: Abstand in Ticks (0 = normales Video), letztes Bild */
};

#define PX_REC_SYNC (2u * 32768u) /* so viel geht bei Stromausfall oder gezogener Karte hoechstens verloren */
#define PX_REC_FULL "KARTE VOLL"
static char px_rec_name[] = "0:/VIDEO/PV000000.AVI";
static uint8_t px_rec_header[PX_AVI_HEADER] __attribute__((section(".extra_bss")));

static uint8_t *px_rec_buffer(int slot) { return px_gal_file + (slot - 1) * PX_REC_BYTES; }

/* Ergebnis 0 = Aufnahme laeuft, sonst Meldung. */
static const char *px_rec_start(struct px_rec *r) {
    const uint32_t off = 0;
    const char *message = "AUFNAHME GEHT NICHT";
    if (apx_storage_mount() != FR_OK) { message = "KEINE KARTE"; goto fail; }
    FRESULT result = f_mkdir("0:/VIDEO");
    if (result != FR_OK && result != FR_EXIST) goto fail;
    do {
        if (r->number >= 999999) goto fail;
        for (int i = 0, v = ++r->number; i < 6; ++i, v /= 10) px_rec_name[16 - i] = (char)('0' + v % 10);
        result = f_open(&r->avi.file, px_rec_name, FA_WRITE | FA_CREATE_NEW);
        px_cam_service();
    } while (result == FR_EXIST);
    if (result != FR_OK) goto fail;
    if (!px_avi_begin(&r->avi, PX_REC_W, PX_REC_H, r->every ? 100000u : 80000u /* so schnell ist sie etwa */, px_rec_header)) {
        f_close(&r->avi.file);
        (void)f_unlink(px_rec_name);
        message = PX_REC_FULL;
        goto fail;
    }
    (void)px_cam_command(1, &off, sizeof off); /* Vorschau des Foto-Dienstes anhalten */
    apx_jpeg_set_encode_quality(75);
    r->start = r->synced = apx_ticks();
    r->slowest = 0;
    r->capturing = r->ready = r->encoding = r->shown = 0;
    return 0;
fail:
    (void)apx_storage_unmount();
    apx_sd_shutdown();
    return message;
}

/* In jeder Runde aufrufen. Ergebnis 0 = laeuft, sonst Grund zum Beenden. */
static const char *px_rec_poll(struct px_rec *r) {
    apx_camera_poll();
    apx_jpeg_poll();
    struct apx_camera_info cam;
    apx_camera_get_info(&cam);
    if (cam.state == APX_CAMERA_ERROR) return "KAMERAFEHLER";
    if (r->capturing && cam.state == APX_CAMERA_DONE) { r->ready = r->capturing; r->capturing = 0; r->shown = 0; }

    if (r->encoding) {
        struct apx_jpeg_info jpeg;
        apx_jpeg_get_info(&jpeg);
        if (jpeg.state == APX_JPEG_ERROR) return "KODIERFEHLER";
        if (jpeg.state == APX_JPEG_DONE) {
            if (!px_avi_add(&r->avi, PX_REC_JPEG, jpeg.bytes, PX_REC_SIZES)) return PX_REC_FULL;
            r->encoding = 0;
            uint32_t now = apx_ticks();
            if ((uint32_t)(now - r->synced) >= PX_REC_SYNC) {
                if (f_sync(&r->avi.file) != FR_OK) return "KARTENFEHLER";
                r->synced = apx_ticks();
                if (r->synced - now > r->slowest) r->slowest = r->synced - now;
            }
            if (r->avi.frames >= PX_REC_MAX_FRAMES) return "MAXIMALE LÄNGE";
        }
    }

    /* Vorschau: das ganze Bild verkleinert als Kopie, damit die Oberflaeche nicht mit aufgenommen wird. */
    if (r->ready && !r->shown && apx_display_status() == APX_DISPLAY_READY) {
        const uint8_t *src = px_rec_buffer(r->ready);
        struct px_nv view = PX_CAM_VIEW;
        px_view_scale(view, 0, 0, PX_W, PX_VIEW_H, src, src + PX_REC_W * PX_REC_H, PX_REC_W, PX_REC_W, PX_REC_H);
        ++px_cam_frames;
        if (px_cam_overlay_on) px_ov_apply(view.luma, view.vu, view.pitch);
        (void)apx_display_blit_nv21(0, 0, PX_W, PX_H, view.luma, view.vu, view.pitch);
        r->shown = 1;
    }

    /* Zeitraffer: Vorschau laeuft weiter, gespeichert wird nur alle paar Sekunden ein Bild. */
    if (r->ready && !r->encoding && r->every && r->avi.frames && (uint32_t)(apx_ticks() - r->last) < r->every) r->ready = 0;
    if (r->ready && !r->encoding) {
        r->last = apx_ticks();
        const uint8_t *src = px_rec_buffer(r->ready);
        if (apx_jpeg_encode_start(src, src + PX_REC_W * PX_REC_H, PX_REC_W, PX_REC_H, PX_REC_W, PX_REC_W, PX_REC_H, 8,
                                  PX_REC_JPEG, PX_REC_JPEG_MAX)) return "KODIERFEHLER";
        r->encoding = r->ready;
        r->ready = 0;
    }

    if (!r->capturing && !r->ready) {
        int slot = r->encoding == 1 ? 2 : 1; /* nie in den Puffer, der gerade kodiert wird */
        if (apx_camera_scaled_start(px_rec_buffer(slot), PX_REC_BYTES, PX_REC_W, PX_REC_H, PX_REC_W)) return "KAMERAFEHLER";
        r->capturing = slot;
    }
    return 0;
}

/* Schreibt Index und Kopf, schliesst die Datei und startet das Livebild wieder. */
static const char *px_rec_stop(struct px_rec *r, struct px_cam *c, const char *reason) {
    static char done[] = "VIDEO PV000000";
    const uint32_t on = 1;
    uint32_t ticks = apx_ticks() - r->start, frames = r->avi.frames;
    apx_camera_stop();
    apx_jpeg_shutdown();
    uint32_t usec = r->every ? 100000u /* Zeitraffer: 10 Bilder je Sekunde abspielen */ : frames ? (uint32_t)((uint64_t)ticks * 1000000u / 32768u / frames) : 100000u;
    int ok = px_avi_finish(&r->avi, PX_REC_W, PX_REC_H, usec, PX_REC_SIZES, px_cam_service, px_rec_header);
    if (!frames) (void)f_unlink(px_rec_name); /* kein einziges Bild: keine leere Datei liegen lassen */
    ok = (apx_storage_unmount() == FR_OK) && ok;
    apx_sd_shutdown();
    apx_jpeg_set_encode_quality(0); /* Fotos wieder in voller Qualitaet */
    (void)px_cam_command(1, &on, sizeof on);
    c->last_frame = apx_ticks();
    for (int i = 0, v = r->number; i < 6; ++i, v /= 10) done[13 - i] = (char)('0' + v % 10);
    px_dbg_num("PX video bilder=", frames);
    px_dbg_num(" bilder_pro_10s=", ticks ? (uint32_t)((uint64_t)frames * 327680u / ticks) : 0);
    px_dbg_num(" max_bytes=", r->avi.max_frame);
    px_dbg_ms(" sichern_max=", r->slowest);
    px_dbg_text("\n");
    if (!ok) return "FEHLER BEIM SPEICHERN";
    if (reason && !strcmp(reason, PX_REC_FULL) && frames) return "KARTE VOLL: VIDEO GESPEICHERT";
    return reason ? reason : done;
}
#endif
