/* PC-Test: Videodatei schreiben mit dem echten FatFs auf einer nachgebildeten Karte. Volle Karte und Stromausfall an jeder Stelle.
 * Bauen: siehe docs/BAUEN.md. Mit Ordner als Argument legt er Beispielvideos zum Abspielen ab. KEIN Hardwaretest. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/avi_file.h"
#include <diskio.h>

#define SECTORS 70000u
static uint8_t disk[SECTORS * 512], copy[SECTORS * 512];
static long writes, cut = -1; /* nach so vielen Bloecken ist der Strom weg */
DSTATUS disk_initialize(BYTE d) { (void)d; return 0; }
DSTATUS disk_status(BYTE d) { (void)d; return 0; }
DRESULT disk_read(BYTE d, BYTE *b, LBA_t s, UINT n) { (void)d; assert(s + n <= SECTORS); memcpy(b, disk + s * 512, n * 512u); return RES_OK; }
DRESULT disk_write(BYTE d, const BYTE *b, LBA_t s, UINT n) {
    (void)d; assert(s + n <= SECTORS);
    for (UINT i = 0; i < n; ++i, ++writes) { if (cut >= 0 && writes >= cut) return RES_ERROR; memcpy(disk + (s + i) * 512, b + i * 512, 512); }
    return RES_OK;
}
DRESULT disk_ioctl(BYTE d, BYTE c, void *b) { (void)d; if (c == GET_SECTOR_COUNT) *(LBA_t *)b = SECTORS; return RES_OK; }
void *ff_memalloc(UINT n) { return malloc(n); }
void ff_memfree(void *p) { free(p); }
void ff_appotech_progress(void) {}

static FATFS fs;
static uint32_t sizes[6000];
static uint8_t header[PX_AVI_HEADER], *jpeg[8]; static uint32_t jpeg_size[8]; static int jpegs;
static void nothing(void) {}
static int reader(void *f, uint32_t at, void *b, uint32_t n) { UINT got = 0; return f_lseek(f, at) != FR_OK || f_read(f, b, n, &got) != FR_OK || got != n; }

static void mount(void) { memset(&fs, 0, sizeof fs); assert(f_mount(&fs, "0:", 1) == FR_OK); }
/* Nimmt auf wie video.h; Ergebnis von px_avi_finish. sync = nach wie vielen Bildern gesichert wird. */
static struct px_avi_file a;
static uint32_t synced; /* so viele Bilder waren sicher auf der Karte, als der Strom ausfiel */
static int record(const char *name, uint32_t frames, uint32_t sync) {
    static uint8_t buffer[40000];
    synced = 0;
    if (f_open(&a.file, name, FA_WRITE | FA_CREATE_NEW) != FR_OK || !px_avi_begin(&a, 320, 240, 80000, header)) return -1;
    for (uint32_t i = 0; i < frames; ++i) {
        memcpy(buffer, jpeg[i % (uint32_t)jpegs], jpeg_size[i % (uint32_t)jpegs]);
        if (!px_avi_add(&a, buffer, jpeg_size[i % (uint32_t)jpegs], sizes)) break;
        if (i % sync == sync - 1) { if (f_sync(&a.file) != FR_OK) break; synced = a.frames; }
    }
    return px_avi_finish(&a, 320, 240, 81000, sizes, nothing, header);
}
/* Wie die Galerie: alle Bilder lesen und mit dem Original vergleichen. Ergebnis Anzahl, -1 = nicht lesbar. */
static int play(const char *name) {
    static uint8_t buffer[40000]; FIL f; uint32_t usec, at, bytes, data; int n = 0; UINT got;
    if (f_open(&f, name, FA_READ) != FR_OK) return -1;
    if (!(at = px_avi_movi(reader, &f, &usec))) { f_close(&f); return -1; }
    while ((data = px_avi_next(reader, &f, &at, &bytes)) != 0) {
        if (bytes != jpeg_size[n % jpegs] || f_lseek(&f, data) != FR_OK || f_read(&f, buffer, bytes, &got) != FR_OK || got != bytes) break;
        assert(!memcmp(buffer, jpeg[n % jpegs], bytes)); ++n;
    }
    f_close(&f); return n;
}
static void out(const char *name, const char *dir, const char *as) {
    char p[500]; static uint8_t b[4096]; FIL f; UINT got; FILE *o;
    if (!dir) return;
    snprintf(p, sizeof p, "%s/%s", dir, as); assert(f_open(&f, name, FA_READ) == FR_OK && (o = fopen(p, "wb")) != 0);
    while (f_read(&f, b, sizeof b, &got) == FR_OK && got) fwrite(b, 1, got, o);
    fclose(o); f_close(&f);
}
static void fill(uint32_t leave) { /* Karte bis auf so viele Cluster fuellen */
    FIL f; DWORD empty; FATFS *p; assert(f_getfree("0:", &empty, &p) == FR_OK && empty > leave);
    assert(f_open(&f, "0:/VOLL.BIN", FA_WRITE | FA_CREATE_ALWAYS) == FR_OK);
    FSIZE_t size = (FSIZE_t)(empty - leave) * p->csize * 512; assert(f_lseek(&f, size) == FR_OK && f_tell(&f) == size && f_close(&f) == FR_OK);
}

int main(int argc, char **argv) { /* KARTE.img (leer, FAT32) [ORDNER] BILD.jpg ... */
    assert(argc >= 4);
    const char *dir = argv[2];
    FILE *f = fopen(argv[1], "rb"); assert(f); assert(fread(disk, 1, sizeof disk, f) == sizeof disk); fclose(f);
    for (int i = 3; i < argc && jpegs < 8; ++i, ++jpegs) {
        f = fopen(argv[i], "rb"); assert(f); jpeg[jpegs] = malloc(40000); jpeg_size[jpegs] = (uint32_t)fread(jpeg[jpegs], 1, 39999, f); assert(feof(f)); fclose(f);
    }
    memcpy(copy, disk, sizeof disk);
    mount(); assert(record("0:/A.AVI", 100, 25) == 1 && play("0:/A.AVI") == 100); out("0:/A.AVI", dir, "ganz.avi");
    /* Volle Karte: jede Groesse vom ersten Bild bis dorthin, wo nur noch der Index nicht mehr passt */
    int no_index = 0, least = 1 << 30, most = 0;
    for (uint32_t leave = 1; leave < 260; ++leave) {
        memcpy(disk, copy, sizeof disk); mount(); fill(leave);
        int ok = record("0:/B.AVI", 6000, 25), n = play("0:/B.AVI");
        assert(ok == 1 && n == (int)a.frames);
        FILINFO info; assert(f_stat("0:/B.AVI", &info) == FR_OK);
        int index = info.fsize == PX_AVI_HEADER + a.movi + 8 + 16 * a.frames; assert(index || info.fsize == PX_AVI_HEADER + a.movi);
        no_index += !index; if (n < least) least = n;
        if (n > most) most = n;
        if (leave == 200) out("0:/B.AVI", dir, "voll.avi");
        if (!index && n) out("0:/B.AVI", dir, "voll-ohne-index.avi");
    }
    printf("Volle Karte: 259 Faelle, %d bis %d Bilder, %d ohne Index, alle abspielbar\n", least, most, no_index); assert(no_index);
    /* Strom weg oder Karte gezogen nach jedem Block */
    memcpy(disk, copy, sizeof disk); mount(); writes = 0; assert(record("0:/C.AVI", 60, 10) == 1);
    long all = writes; int lost = 0, start = 0;
    for (long c = 0; c <= all; ++c) {
        cut = -1; memcpy(disk, copy, sizeof disk); mount(); writes = 0; cut = c;
        int ok = record("0:/C.AVI", 60, 10); uint32_t safe = synced;
        cut = -1; mount();
        int n = play("0:/C.AVI");
        if (n < 0) { assert(!safe); ++start; continue; } /* noch vor dem ersten Bild */
        assert(n >= (int)safe && (!ok || n == 60)); if (60 - n > lost) lost = 60 - n;
        if (c == all / 2) out("0:/C.AVI", dir, "stromausfall.avi");
    }
    printf("Stromausfall: %ld Stellen, davon %d vor der ersten Sicherung, sonst immer alles Gesicherte lesbar\n", all + 1, start);
    puts("Video-Test OK"); return 0;
}
