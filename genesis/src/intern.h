/* Fotos im internen SPI-Flash (ohne Karte). Schreibt ausschliesslich in PX_INT_START..PX_INT_END.
 * Davor liegt Lifeboat, dahinter Overlay-Tabelle und Protokolle des SDK. Nur reine Logik, am PC testbar.
 * Jede Datei beginnt an einer Sektorgrenze; der Kopf wird zuletzt geschrieben, ein Abbruch hinterlaesst
 * also nur freie Sektoren. */
#ifndef PX_INTERN_H
#define PX_INTERN_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define PX_INT_START 0x100000u
#define PX_INT_END 0x1a0000u /* 0x1a0000..0x1f0000 (Platz fuer 5 Fotos) bleibt fuer ein Lifeboat-Backup frei */
#define PX_INT_MAX 10 /* hoechstens so viele Fotos ohne Karte */
#define PX_INT_SECTOR 4096u
#define PX_INT_SECTORS ((PX_INT_END - PX_INT_START) / PX_INT_SECTOR)
#define PX_INT_FILE_MAX (256u * 1024u)
#define PX_INT_HEAD 16u
#ifndef PX_INT_BUF
#define PX_INT_BUF
#endif

struct px_flash {
    int (*read)(uint32_t address, void *buffer, size_t length);
    int (*program)(uint32_t address, const void *buffer, size_t length); /* innerhalb einer 256-B-Seite */
    int (*erase)(uint32_t address); /* ein Sektor */
};
struct px_int_head { uint8_t magic[4]; uint32_t number, length, crc; };
struct px_int_entry { uint32_t number, length, sector; };

static uint32_t px_int_crc(const uint8_t *p, size_t n) {
    uint32_t c = 0xffffffffu;
    while (n--) {
        c ^= *p++;
        for (int i = 0; i < 8; ++i) c = c >> 1 ^ (0xedb88320u & (0u - (c & 1u)));
    }
    return ~c;
}

static uint32_t px_int_span(uint32_t length) { return (length + PX_INT_HEAD + PX_INT_SECTOR - 1) / PX_INT_SECTOR; }

/* Alle Dateien, in Flash-Reihenfolge. Ergebnis: Anzahl, -1 = Lesefehler. */
static int px_int_scan(const struct px_flash *f, struct px_int_entry *out) {
    int count = 0;
    for (uint32_t s = 0; s < PX_INT_SECTORS; ++s) {
        struct px_int_head h;
        if (f->read(PX_INT_START + s * PX_INT_SECTOR, &h, sizeof h)) return -1;
        if (memcmp(h.magic, "PXF1", 4) || !h.length || h.length > PX_INT_FILE_MAX || s + px_int_span(h.length) > PX_INT_SECTORS) continue;
        out[count].number = h.number;
        out[count].length = h.length;
        out[count].sector = s;
        ++count;
        s += px_int_span(h.length) - 1;
    }
    return count;
}

static int px_int_find(const struct px_flash *f, uint32_t number, struct px_int_entry *found) {
    static struct px_int_entry list[PX_INT_SECTORS] PX_INT_BUF;
    int n = px_int_scan(f, list);
    for (int i = 0; i < n; ++i)
        if (list[i].number == number) { *found = list[i]; return 1; }
    return 0;
}

/* Speichert data. Ergebnis: Nummer (> 0), 0 = kein Platz, -1 = Fehler. */
static int px_int_save(const struct px_flash *f, const uint8_t *data, uint32_t length) {
    static struct px_int_entry list[PX_INT_SECTORS] PX_INT_BUF;
    if (!length || length > PX_INT_FILE_MAX) return -1;
    int n = px_int_scan(f, list);
    if (n < 0) return -1;
    if (n >= PX_INT_MAX) return 0;
    uint32_t need = px_int_span(length), number = 1, start = 0;
    for (int i = 0; i < n; ++i) {
        if (list[i].number >= number) number = list[i].number + 1;
        /* Eintraege sind nach Sektor sortiert: erste passende Luecke */
        if (start + need > list[i].sector && start < list[i].sector + px_int_span(list[i].length))
            start = list[i].sector + px_int_span(list[i].length);
    }
    if (start + need > PX_INT_SECTORS) return 0;
    uint32_t base = PX_INT_START + start * PX_INT_SECTOR;
    for (uint32_t i = 0; i < need; ++i)
        if (f->erase(base + i * PX_INT_SECTOR)) return -1;
    for (uint32_t done = 0; done < length;) {
        uint32_t at = PX_INT_HEAD + done, chunk = 256 - at % 256;
        uint8_t check[256];
        if (chunk > length - done) chunk = length - done;
        if (f->program(base + at, data + done, chunk) || f->read(base + at, check, chunk) || memcmp(check, data + done, chunk)) return -1;
        done += chunk;
    }
    struct px_int_head h = {{'P', 'X', 'F', '1'}, number, length, px_int_crc(data, length)}, check;
    if (f->program(base, &h, sizeof h) || f->read(base, &check, sizeof check) || memcmp(&check, &h, sizeof h)) return -1;
    return (int)number;
}

/* Ergebnis: Laenge, 0 = fehlt oder beschaedigt. */
static uint32_t px_int_load(const struct px_flash *f, uint32_t number, uint8_t *out, uint32_t capacity) {
    struct px_int_entry e;
    struct px_int_head h;
    if (!px_int_find(f, number, &e) || e.length > capacity) return 0;
    uint32_t base = PX_INT_START + e.sector * PX_INT_SECTOR;
    if (f->read(base, &h, sizeof h) || f->read(base + PX_INT_HEAD, out, e.length)) return 0;
    return px_int_crc(out, e.length) == h.crc ? e.length : 0;
}

/* Kopfsektor zuerst: danach ist die Datei weg, auch wenn der Rest abbricht. */
static int px_int_delete(const struct px_flash *f, uint32_t number) {
    struct px_int_entry e;
    if (!px_int_find(f, number, &e)) return 0;
    for (uint32_t i = 0; i < px_int_span(e.length); ++i)
        if (f->erase(PX_INT_START + (e.sector + i) * PX_INT_SECTOR)) return i > 0;
    return 1;
}
#endif
