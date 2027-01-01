/* Kleinstes MJPEG-AVI: fester 224-Byte-Kopf, '00dc'-Bloecke, Index am Ende. */
#ifndef PX_AVI_H
#define PX_AVI_H
#include <stdint.h>
#include <string.h>

#define PX_AVI_HEADER 224u

static void px_le32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static void px_tag(uint8_t *p, const char *t) { memcpy(p, t, 4); }

/* movi = Bytes aller '00dc'-Bloecke inklusive Kopf und Fuellbyte. */
static void px_avi_header(uint8_t h[PX_AVI_HEADER], unsigned width, unsigned height, uint32_t frames,
                          uint32_t usec_per_frame, uint32_t max_frame, uint32_t movi, int index) {
    memset(h, 0, PX_AVI_HEADER);
    px_tag(h, "RIFF"); px_le32(h + 4, PX_AVI_HEADER - 8 + movi + (index ? 8 + frames * 16 : 0)); px_tag(h + 8, "AVI ");
    px_tag(h + 12, "LIST"); px_le32(h + 16, 192); px_tag(h + 20, "hdrl");
    px_tag(h + 24, "avih"); px_le32(h + 28, 56);
    px_le32(h + 32, usec_per_frame); px_le32(h + 44, index ? 0x10 : 0 /* hat Index */);
    px_le32(h + 48, frames); px_le32(h + 56, 1); px_le32(h + 60, max_frame);
    px_le32(h + 64, width); px_le32(h + 68, height);
    px_tag(h + 88, "LIST"); px_le32(h + 92, 116); px_tag(h + 96, "strl");
    px_tag(h + 100, "strh"); px_le32(h + 104, 56); px_tag(h + 108, "vids"); px_tag(h + 112, "MJPG");
    px_le32(h + 128, usec_per_frame); px_le32(h + 132, 1000000); /* Rate/Scale = Bilder pro s */
    px_le32(h + 140, frames); px_le32(h + 144, max_frame); px_le32(h + 148, 0xffffffffu);
    h[160] = (uint8_t)width; h[161] = (uint8_t)(width >> 8); h[162] = (uint8_t)height; h[163] = (uint8_t)(height >> 8);
    px_tag(h + 164, "strf"); px_le32(h + 168, 40); px_le32(h + 172, 40);
    px_le32(h + 176, width); px_le32(h + 180, height);
    h[184] = 1; h[186] = 24; px_tag(h + 188, "MJPG"); px_le32(h + 192, width * height * 3);
    px_tag(h + 212, "LIST"); px_le32(h + 216, 4 + movi); px_tag(h + 220, "movi");
}

static void px_avi_index(uint8_t e[16], uint32_t offset, uint32_t bytes) {
    px_tag(e, "00dc"); px_le32(e + 4, 0x10); px_le32(e + 8, offset); px_le32(e + 12, bytes);
}

/* ---------- Lesen: eigene Videos und die der Originalfirmware (grosser Kopf, Fuellbloecke, Ton dazwischen) ---------- */
typedef int (*px_avi_reader)(void *ctx, uint32_t at, void *buffer, uint32_t length); /* 0 = gelesen */
static uint32_t px_avi_get(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
/* Hinter einen Block springen; 0 = unsinnige Laenge. */
static uint32_t px_avi_after(uint32_t at, uint32_t size) { return size < 0x40000000u && at < 0x80000000u ? at + 8 + size + (size & 1) : 0; }

/* Ergebnis: Stelle des ersten Blocks in "movi", 0 = kein lesbares AVI. */
static uint32_t px_avi_movi(px_avi_reader read, void *ctx, uint32_t *usec) {
    uint8_t h[36];
    if (read(ctx, 0, h, 36) || memcmp(h, "RIFF", 4) || memcmp(h + 8, "AVI ", 4)) return 0;
    uint32_t u = px_avi_get(h + 32), at = 12;
    if (usec) *usec = u >= 10000 && u <= 1000000 ? u : 100000;
    for (int i = 0; i < 32 && at; ++i) {
        if (read(ctx, at, h, 12)) return 0;
        if (!memcmp(h, "LIST", 4) && !memcmp(h + 8, "movi", 4)) return at + 12;
        at = px_avi_after(at, px_avi_get(h + 4));
    }
    return 0;
}

/* Naechstes Bild ab *at: Ergebnis Stelle der Daten (0 = Ende), *bytes Laenge, *at steht danach dahinter. */
static uint32_t px_avi_next(px_avi_reader read, void *ctx, uint32_t *at, uint32_t *bytes) {
    uint8_t h[8];
    for (int i = 0; i < 64; ++i) {
        if (read(ctx, *at, h, 8)) return 0;
        uint32_t data = *at + 8, next = px_avi_after(*at, px_avi_get(h + 4));
        int image = !memcmp(h, "00dc", 4);
        if (!next || (!image && memcmp(h, "01wb", 4) && memcmp(h, "JUNK", 4))) return 0;
        *at = next;
        if (image) { *bytes = px_avi_get(h + 4); return data; }
    }
    return 0;
}
#endif
