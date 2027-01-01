/* AVI-Datei schreiben, nur FatFs, keine Hardware (tests/video_test.c prueft das mit einer nachgebildeten Karte).
 * Der Kopf steht von Anfang an vorlaeufig in der Datei und px_avi_sync() sichert unterwegs: Faellt der Strom aus oder wird
 * die Karte gezogen, bleibt alles bis zur letzten Sicherung abspielbar. Bei voller Karte fehlt hoechstens der Index. */
#ifndef PX_AVI_FILE_H
#define PX_AVI_FILE_H
#include <ff.h>
#include "avi.h"

struct px_avi_file { FIL file; uint32_t frames, movi, max_frame; };

static int px_avi_put(FIL *f, const void *data, UINT bytes) {
    UINT written = 0;
    return f_write(f, data, bytes, &written) == FR_OK && written == bytes;
}
/* Alles hinter dem letzten ganzen Bild abschneiden; die Datei steht danach dort. */
static int px_avi_cut(struct px_avi_file *a) {
    return f_lseek(&a->file, PX_AVI_HEADER + a->movi) == FR_OK && f_truncate(&a->file) == FR_OK;
}

/* Datei ist frisch angelegt und leer. */
static int px_avi_begin(struct px_avi_file *a, unsigned width, unsigned height, uint32_t usec, uint8_t header[PX_AVI_HEADER]) {
    a->frames = a->movi = a->max_frame = 0;
    px_avi_header(header, width, height, 0, usec, 0, 0, 0);
    px_le32(header + 216, 0); /* Laenge noch unbekannt: bis zum Ende der Datei */
    return px_avi_put(&a->file, header, PX_AVI_HEADER) && f_sync(&a->file) == FR_OK;
}

/* Ein Bild anhaengen. jpeg braucht Platz fuer ein Fuellbyte dahinter. */
static int px_avi_add(struct px_avi_file *a, uint8_t *jpeg, uint32_t bytes, uint32_t *sizes) {
    uint8_t head[8];
    uint32_t padded = bytes + (bytes & 1);
    px_tag(head, "00dc");
    px_le32(head + 4, bytes);
    if (bytes & 1) jpeg[bytes] = 0;
    if (!px_avi_put(&a->file, head, 8) || !px_avi_put(&a->file, jpeg, padded)) return 0;
    sizes[a->frames++] = bytes;
    a->movi += 8 + padded;
    if (bytes > a->max_frame) a->max_frame = bytes;
    return 1;
}

static int px_avi_write_index(struct px_avi_file *a, const uint32_t *sizes, void (*service)(void)) {
    uint8_t entry[16];
    uint32_t offset = 4;
    px_tag(entry, "idx1");
    px_le32(entry + 4, a->frames * 16);
    if (!px_avi_put(&a->file, entry, 8)) return 0;
    for (uint32_t i = 0; i < a->frames; ++i) {
        px_avi_index(entry, offset, sizes[i]);
        if (!px_avi_put(&a->file, entry, 16)) return 0;
        offset += 8 + sizes[i] + (sizes[i] & 1);
        if (!(i & 31)) service();
    }
    return 1;
}

/* Index und endgueltiger Kopf, dann schliessen. Ergebnis 1 = Video ist ganz (ohne Platz auch ohne Index). */
static int px_avi_finish(struct px_avi_file *a, unsigned width, unsigned height, uint32_t usec, const uint32_t *sizes,
                         void (*service)(void), uint8_t header[PX_AVI_HEADER]) {
    int ok = px_avi_cut(a), index = ok && px_avi_write_index(a, sizes, service);
    if (ok && !index) ok = px_avi_cut(a);
    px_avi_header(header, width, height, a->frames, usec, a->max_frame, a->movi, index);
    ok = ok && f_lseek(&a->file, 0) == FR_OK && px_avi_put(&a->file, header, PX_AVI_HEADER);
    return f_close(&a->file) == FR_OK && ok;
}
#endif
