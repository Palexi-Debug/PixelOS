/* Prueft eine .apx-Datei komplett (Kopf, Board, CRC aller Segmente), ohne sie zu starten.
 * Format: appotech-sdk/tools/pack_app.py. Keine Hardwarezugriffe (auch auf dem PC testbar). */
#ifndef PX_APXFILE_H
#define PX_APXFILE_H
#include <stdint.h>
#include <string.h>

enum px_apx { PX_APX_OK, PX_APX_IO, PX_APX_FORMAT, PX_APX_BOARD, PX_APX_CRC, PX_APX_KIND };
typedef int (*px_reader)(void *ctx, uint32_t offset, void *buffer, uint32_t length); /* 0 = ok */

static uint32_t px_le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static uint32_t px_crc32(uint32_t crc, const uint8_t *data, uint32_t length) {
    static const uint32_t half[16] = { /* je 4 Bit auf einmal statt einzeln */
        0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
        0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c};
    crc = ~crc;
    while (length--) {
        crc ^= *data++;
        crc = crc >> 4 ^ half[crc & 15];
        crc = crc >> 4 ^ half[crc & 15];
    }
    return ~crc;
}

#ifndef LB_BUF /* main.c legt grosse Puffer in den Zusatzspeicher */
#define LB_BUF
#endif
#define PX_VERSION_MAX 12 /* mit Nullbyte */
/* must: Text, der im Programm vorkommen muss (0 = egal). Sein erstes Zeichen darf darin nur einmal vorkommen.
 * version (darf 0 sein): bekommt den Text, der im Programm direkt dahinter steht. */
static enum px_apx px_apx_verify(px_reader read, void *ctx, const char *board, const char *must, char build_id[25], char version[PX_VERSION_MAX]) {
    uint32_t want = must ? (uint32_t)strlen(must) : 0, found = 0;
    int taking = 0, taken = 0; /* gerade beim Abschreiben der Version */
    if (version) version[0] = 0;
    static uint8_t head[96 + 8 * 8 + 20 * 16] LB_BUF, block[4096] LB_BUF;
    build_id[0] = 0;
    if (read(ctx, 0, head, 96)) return PX_APX_IO;
    uint32_t bytes = px_le32(head + 8), windows = px_le32(head + 16), segments = px_le32(head + 20);
    if (px_le32(head) != 0x41585041u || px_le32(head + 4) != 1 || !windows || windows > 8 || !segments || segments > 16 ||
        bytes != 96 + 8 * windows + 20 * segments) return PX_APX_FORMAT;
    if (read(ctx, 96, head + 96, bytes - 96)) return PX_APX_IO;
    uint32_t expected = px_le32(head + 84);
    memset(head + 84, 0, 4);
    if (px_crc32(0, head, bytes) != expected) return PX_APX_FORMAT;
    if (strncmp((const char *)head + 24, board, 32)) return PX_APX_BOARD;
    memcpy(build_id, head + 56, 24);
    build_id[24] = 0;
    for (uint32_t s = 0; s < segments; ++s) {
        const uint8_t *e = head + 96 + 8 * windows + 20 * s;
        uint32_t length = px_le32(e + 4), crc = 0, offset = px_le32(e + 16);
        for (uint32_t done = 0; done < length;) {
            uint32_t n = length - done > sizeof block ? (uint32_t)sizeof block : length - done;
            if (read(ctx, offset + done, block, n)) return PX_APX_IO;
            crc = px_crc32(crc, block, n);
            for (uint32_t i = 0; i < n && (found < want || taking); ++i) {
                char c = (char)block[i];
                if (taking) {
                    if (c <= 32 || c > 126 || taken == PX_VERSION_MAX - 1) taking = 0;
                    else { version[taken++] = c; version[taken] = 0; }
                    continue;
                }
                found = c == must[found] ? found + 1 : c == must[0] ? 1 : 0;
                taking = want && found == want && version;
            }
            done += n;
        }
        if (crc != px_le32(e + 12)) return PX_APX_CRC;
        taking = 0;
        if (found < want) found = 0; /* nicht ueber Segmentgrenzen hinweg */
    }
    return found < want ? PX_APX_KIND : PX_APX_OK;
}
#endif
