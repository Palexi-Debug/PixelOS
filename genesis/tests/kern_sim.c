/* kern_sim: startet ein fertiges Flash-Abbild am PC, so wie die Kamera beim Einschalten: Startblock aus dem Flash laden und den
 * echten Maschinencode ausfuehren (Kern, Recovery, PixelOS, DOOM). Nachgebildet sind Flash-Chip, Display, Tasten, Akku und der
 * Strom-Chip und der JPEG-Entpacker auf Register-Ebene; Karte (ein FAT-Abbild) und USB an den Funktionen des SDK. Kein Ersatz fuer den Hardwaretest:
 * Zeiten, Interrupts, Kamera und USB-Uebertragung stimmen nicht.
 * Bricht ab, sobald etwas ausserhalb der erlaubten Flash-Bereiche geschrieben wird.
 * Aufruf: kern_sim FLASH.bin KARTE.img ABLAUF.txt BILDORDNER NAME=PROGRAMM.elf ...
 * Ablauf: warte MS | taste NAME | power [MS] | log TEXT | bild NAME | schnitt N | kartenschnitt N | aus | an | kabel 0/1 | gegenstelle ladegeraet/windows/linux | karte 0/1 | auswerfen | geschrieben N (so viele Bloecke hat der PC geschrieben) | uhr SEKUNDEN (seit 2000) | pc BEFEHL ($K = Karte) | absturz | gleich ADRESSE DATEI | sichern DATEI | nicht TEXT */
#include <elf.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <jpeglib.h>

#define BASE 0x02000000u
#define SIZE 0x00400000u
#define FLASH 0x200000u
#define CORE_END 0x0ac000u
static uint8_t mem[SIZE], sram[0x8000], flash[FLASH], first[FLASH];
static uint32_t r[32], pc, spr[0x10000];
static int flag, on, cable = 1, card_in = 1, host = 2, told; /* host: 0 Ladegeraet, 1 Windows, 2 Linux und Mac. told: so weit kam der letzte PC, das vergisst der USB-Teil beim Abziehen nicht von selbst */
static void usb_talk(void) { if (cable && host > told) told = host; }
static uint64_t cycles, fed, insns;
static FILE *card; static uint32_t card_sectors;
static const char *shots;

/* ---- Programme und ihre Funktionen */
struct sym { uint32_t a; char name[40]; };
static struct prog { const char *name; uint8_t *elf; struct sym *f; int n; uint32_t card, maint, ejected, written; } progs[12], *run; static int nprogs;
enum { H_NONE, H_LOG, H_SDINIT, H_SDREAD, H_SDWRITE, H_ZERO, H_ONE, H_DISKREAD, H_DISKWRITE, H_USB, H_SPOKEN, H_SETUP, H_UNPLUG };
static uint8_t hook[SIZE / 4];
static uint8_t touched[FLASH / 4096];
static uint32_t flash_ops, cut_at; /* 0 = kein Stromausfall geplant */
static uint32_t card_ops, card_cut; /* dasselbe fuer geschriebene Kartenbloecke */

static char logbuf[1 << 20]; static size_t loglen, logmark;
static void out(const char *s) { fputs(s, stdout); for (; *s && loglen < sizeof logbuf - 1; ++s) logbuf[loglen++] = *s; logbuf[loglen] = 0; }
static const char *where(uint32_t a) {
    static char t[80]; const struct sym *b = 0;
    for (int i = 0; run && i < run->n; ++i) if (run->f[i].a <= a && (!b || run->f[i].a > b->a)) b = &run->f[i];
    snprintf(t, sizeof t, "%s:%s+%x", run ? run->name : "?", b ? b->name : "?", b ? a - b->a : a); return t;
}
static void die(const char *m, uint32_t a) {
    fflush(stdout); fprintf(stderr, "\nkern_sim FEHLER: %s %08x bei %08x (%s) r9=%s\n", m, a, pc, where(pc), "");
    fprintf(stderr, "  Aufrufer: %s\n", where(r[9])); exit(2);
}
static inline uint8_t *at(uint32_t a, unsigned n) {
    if (a & (n - 1)) die("schiefer Zugriff", a);
    if (a - BASE <= SIZE - n) return mem + (a - BASE);
    if (a <= sizeof sram - n) return sram + a;
    static uint8_t tables[0x1000]; if (a - 0x66000u <= sizeof tables - n) return tables + (a - 0x66000u); /* Tabellen des JPEG-Entpackers */
    die("Zugriff ausserhalb", a); return 0;
}
#define L32(a) (*(uint32_t *)at(a, 4))
#define L16(a) (*(uint16_t *)at(a, 2))
#define L8(a) (*at(a, 1))

static void add_prog(char *arg) {
    struct prog *p = &progs[nprogs++]; char *eq = strchr(arg, '='); *eq = 0; p->name = arg;
    FILE *f = fopen(eq + 1, "rb"); if (!f) { perror(eq + 1); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); p->elf = malloc((size_t)n); if (fread(p->elf, 1, (size_t)n, f) != (size_t)n) exit(1); fclose(f);
    Elf32_Ehdr *h = (void *)p->elf; Elf32_Shdr *sh = (void *)(p->elf + h->e_shoff);
    for (int i = 0; i < h->e_shnum; ++i) if (sh[i].sh_type == SHT_SYMTAB) {
        Elf32_Sym *s = (void *)(p->elf + sh[i].sh_offset); const char *str = (char *)p->elf + sh[sh[i].sh_link].sh_offset; int c = (int)(sh[i].sh_size / sizeof *s);
        p->f = calloc((size_t)c, sizeof *p->f);
        for (int k = 0; k < c; ++k) {
            const char *nm = str + s[k].st_name;
            if (!strcmp(nm, "ejected") || !strcmp(nm, "ejected.lto_priv.0")) p->ejected = s[k].st_value;
            if (!strcmp(nm, "blocks_written") || !strcmp(nm, "blocks_written.lto_priv.0")) p->written = s[k].st_value;
            if (!strcmp(nm, "card") || !strcmp(nm, "card.lto_priv.0")) p->card = s[k].st_value;
            if (!strcmp(nm, "apx_maintenance")) p->maint = s[k].st_value;
            if (ELF32_ST_TYPE(s[k].st_info) == STT_FUNC) { p->f[p->n].a = s[k].st_value; snprintf(p->f[p->n++].name, 40, "%s", nm); }
        }
    }
}
/* Sprung auf den Programmanfang: welches Programm liegt da, und stimmt es Byte fuer Byte? */
static void identify(void) {
    static const struct { const char *name; int h; } want[] = {{"log_put", H_LOG}, {"apx_sd_init", H_SDINIT}, {"apx_sd_read", H_SDREAD}, {"sd_read", H_SDREAD},
        {"apx_sd_write", H_SDWRITE}, {"sd_write", H_SDWRITE}, {"disk_read", H_DISKREAD}, {"disk_write", H_DISKWRITE}, {"sync_wait", H_ZERO}, {"apx_usb_init", H_ZERO}, {"apx_usb_poll", H_USB}, {"apx_usb_receive", H_ZERO}, {"apx_usb_send", H_ZERO}, {"apx_usb_high_speed", H_ZERO}, {"apx_usb_configured", H_SETUP}, {"px_usb_spoken", H_SPOKEN}, {"apx_usb_unplugged", H_UNPLUG}, {"apx_usb_tx_idle", H_ONE}};
    char t[160];
    run = 0;
    for (int i = 0; i < nprogs && !run; ++i) {
        Elf32_Ehdr *h = (void *)progs[i].elf; Elf32_Phdr *ph = (void *)(progs[i].elf + h->e_phoff); int same = 1;
        for (int k = 0; k < h->e_phnum; ++k) if (ph[k].p_type == PT_LOAD && ph[k].p_filesz)
            if (memcmp(mem + (ph[k].p_vaddr - BASE), progs[i].elf + ph[k].p_offset, ph[k].p_filesz)) same = 0;
        if (same) run = &progs[i];
    }
    if (!run) die("unbekanntes oder beschaedigtes Programm im Speicher", pc);
    snprintf(t, sizeof t, "SIM: %s startet (%s)\n", run->name, pc == 0x02180000u ? "vom Starter" : "nach dem Einschalten"); out(t);
    memset(hook, 0, sizeof hook);
    for (int i = 0; i < run->n; ++i) for (unsigned w = 0; w < sizeof want / sizeof *want; ++w) {
        size_t l = strlen(want[w].name); const char *nm = run->f[i].name;
        if (!strncmp(nm, want[w].name, l) && (!nm[l] || !strncmp(nm + l, ".lto_priv", 9))) hook[(run->f[i].a - BASE) / 4] = (uint8_t)want[w].h;
    }
}

static void boot(void) { /* wie der Chip: Startblock laut Kopf laden, Einsprung aus dem Startcode nehmen */
    uint32_t to, sectors, hi, lo;
    memcpy(&to, flash + 0x20, 4); memcpy(&sectors, flash + 0x28, 4); memcpy(&hi, flash + 0x528, 4); memcpy(&lo, flash + 0x52c, 4);
    memset(mem, 0xA5, SIZE); memset(spr, 0, sizeof spr); memset(r, 0, sizeof r);
    if (to - BASE > SIZE || sectors * 512 > SIZE - (to - BASE)) { fprintf(stderr, "Kopf unsinnig\n"); exit(2); }
    memcpy(mem + (to - BASE), flash + 0x2200, sectors * 512);
    spr[0x8858] = 0x1123; spr[0x885c] = 0x112a8800; spr[0x9800] = 0x701; spr[0x9808] = 0x3fff;
    uint32_t stack = 0x4e00; memcpy(sram + 0x1e6c, &stack, 4); uint32_t cal = 1000; memcpy(sram + 0x1fec, &cal, 4);
    r[1] = 0x4d00; r[9] = 0; pc = hi << 16 | (lo & 0xffff); on = 1; fed = cycles; told = 0;
}
static void power_off(void) { on = 0; memset(sram, 0x5a, sizeof sram); out("SIM: Strom weg\n"); }

/* ---- Flash-Chip */
static struct { int cs, n, wel; uint8_t cmd; uint32_t addr; uint8_t page[256]; int np; } spi = {.cs = 1};
static int alive(void) { if (cut_at && ++flash_ops >= cut_at) { cut_at = 0; power_off(); return 0; } return on; }
static void flash_done(void) { /* CS geht hoch: Auftrag ausfuehren */
    if (spi.cmd == 6 && spi.n == 1) spi.wel = 1;
    if ((spi.cmd == 0x20 && spi.n == 4) || (spi.cmd == 2 && spi.n > 4)) {
        if (!spi.wel) die("Flash: ohne Freigabe", spi.addr);
        if (spi.addr < CORE_END) die("SCHREIBT IN DEN KERN", spi.addr);
        if (spi.addr >= 0x1f0000u) die("SCHREIBT HINTER DIE RECOVERY", spi.addr);
        spi.wel = 0; touched[spi.addr / 4096] = 1;
        if (alive()) {
            if (spi.cmd == 0x20) memset(flash + (spi.addr & ~4095u), 0xff, 4096);
            else for (int i = 0; i < spi.np; ++i) flash[(spi.addr & ~255u) | ((spi.addr + (uint32_t)i) & 255)] &= spi.page[i];
        } else if (spi.cmd == 2) for (int i = 0; i < spi.np / 2; ++i) flash[(spi.addr & ~255u) | ((spi.addr + (uint32_t)i) & 255)] &= spi.page[i]; /* halbe Seite */
        else memset(flash + (spi.addr & ~4095u), 0xff, 2048); /* halb geloescht */
    }
}
static uint8_t flash_byte(uint8_t v) {
    if (spi.cs) return 0xff;
    if (!spi.n++) { spi.cmd = v; spi.addr = 0; spi.np = 0; return 0xff; }
    if (spi.cmd == 5) return (uint8_t)(spi.wel << 1);
    if (spi.cmd == 0x9f) { static const uint8_t id[3] = {0x5e, 0x40, 0x15}; return id[(spi.n - 2) % 3]; }
    if (spi.n <= 4) { spi.addr = spi.addr << 8 | v; return 0xff; }
    if (spi.cmd == 3) return flash[spi.addr++ & (FLASH - 1)];
    if (spi.cmd == 2 && spi.np < 256) spi.page[spi.np++] = v;
    return 0xff;
}

/* ---- Bild */
static uint8_t rgb[220 * 176 * 3]; static int pictures, win_x, win_y;
static void picture(void) {
    uint32_t y = spr[0xc828], c = spr[0xc830], pitch = spr[0xc82c] * 4, w = (spr[0xc810] & 0xffff) + 1, h = (spr[0xc810] >> 16) + 1;
    for (uint32_t j = 0; j < h; ++j) for (uint32_t i = 0; i < w; ++i) {
        int Y = L8(y + j * pitch + i), V = L8(c + j / 2 * pitch + (i & ~1u)) - 128, U = L8(c + j / 2 * pitch + (i | 1)) - 128;
        int p[3] = {Y + V * 1436 / 1024, Y - U * 352 / 1024 - V * 731 / 1024, Y + U * 1815 / 1024};
        uint32_t X = (uint32_t)win_x + i, Z = (uint32_t)win_y + j; if (X >= 220 || Z >= 176) continue;
        for (int k = 0; k < 3; ++k) rgb[(Z * 220 + X) * 3 + (uint32_t)k] = (uint8_t)(p[k] < 0 ? 0 : p[k] > 255 ? 255 : p[k]);
    }
    ++pictures;
}
static struct { int half; uint32_t index, value; uint32_t regs[256]; } lcd;
static void lcd_byte(uint8_t v) {
    lcd.value = lcd.value << 8 | v; if (!(lcd.half ^= 1)) {
        uint32_t w = lcd.value & 0xffff;
        if (!lcd.index) { lcd.index = w ? w : 0x100; if ((w & 0xff) == 0x22) lcd.index = 0; }
        else { lcd.regs[lcd.index & 0xff] = w; lcd.index = 0; }
        /* Querformat 220x176: Startpunkt aus den Fenstergrenzen, je nach Drehrichtung (Register 3) */
        if (lcd.regs[3] == 0x1018) { win_x = 219 - (int)lcd.regs[0x38]; win_y = (int)lcd.regs[0x37]; }
        else { win_x = (int)lcd.regs[0x39]; win_y = 175 - (int)lcd.regs[0x36]; }
    }
}

/* ---- JPEG-Entpacker: Bild aus dem Speicher holen, auf Zielgroesse bringen, als NV21 ablegen */
static uint64_t jpeg_done;
static void jpeg_decode(void) {
    uint32_t scan = spr[0xc020] + spr[0xc02c] / 8, from = scan & ~31u, end = scan, w = spr[0xc078] >> 16, h = spr[0xc078] & 0xffff, pitch = spr[0xc0c0] & 0xffff;
    while (!(L8(from) == 0xff && L8(from + 1) == 0xd8)) { if (from <= BASE) die("JPEG ohne Anfang", scan); from -= 32; }
    while (!(L8(end) == 0xff && L8(end + 1) == 0xd9)) ++end;
    struct jpeg_decompress_struct d; struct jpeg_error_mgr err; d.err = jpeg_std_error(&err); jpeg_create_decompress(&d);
    jpeg_mem_src(&d, at(from, 1), end + 2 - from); jpeg_read_header(&d, TRUE); d.out_color_space = JCS_YCbCr; jpeg_start_decompress(&d);
    if (d.output_width != spr[0xc00c] >> 16 || d.output_height != (spr[0xc00c] & 0xffff)) die("JPEG-Groesse", spr[0xc00c]);
    uint32_t W = d.output_width, H = d.output_height; uint8_t *all = malloc(W * H * 3);
    while (d.output_scanline < H) { JSAMPROW row = all + d.output_scanline * W * 3; jpeg_read_scanlines(&d, &row, 1); }
    jpeg_finish_decompress(&d); jpeg_destroy_decompress(&d);
    for (uint32_t y = 0; y < h; ++y) for (uint32_t x = 0; x < w; ++x) {
        const uint8_t *p = all + (y * H / h * W + x * W / w) * 3; L8(spr[0xc010] + y * pitch + x) = p[0];
        if (!((x | y) & 1)) { L8(spr[0xc014] + y / 2 * pitch + x) = p[2]; L8(spr[0xc014] + y / 2 * pitch + x + 1) = p[1]; }
    }
    free(all); jpeg_done = cycles + 144000u * 40;
}

/* ---- Dauerstrom-Bereich: E0 liest den Sekundenzaehler (4 Byte), alles andere wie bisher */
static struct { int n; uint8_t cmd; } pm;

/* ---- Register */
static uint32_t held_button, akku = 500; static int held_power;
static uint32_t ticks(void) { return (uint32_t)(cycles * 32768u / 144000000u); }
static uint32_t rtc_base = 93784, rtc_in; /* Uhr im Chip, zaehlt auch ausgeschaltet; am Anfang nicht gestellt */
static uint32_t rd(uint32_t a) {
    switch (a) {
    case 0x9804: return ticks() & 0x3fff;
    case 0x9248: return 3; /* SPI immer fertig */
    case 0xa804: return spr[a] | 0x80000008u; /* Display fertig */
    case 0xc80c: return 1;
    case 0xc040: return jpeg_done && cycles >= jpeg_done ? 0x40 : 0;
    case 0x9170: return spr[a] & ~0x40u;
    case 0x9178: { unsigned ch = spr[0x9170] & 15; return ch == 3 ? held_button : ch == 9 ? akku : ch == 11 ? 246 : 0; }
    case 0x88e0: return (spr[a] & ~8u & ~(1u << 21)) | (cable ? 1u << 21 : 0);
    case 0x88ec: return pm.cmd == 0xe0 && pm.n > 1 && pm.n < 6 ? (rtc_base + (uint32_t)(cycles / 144000000u)) >> (8 * (5 - pm.n)) & 255 : 0x20;
    case 0x8004: return (spr[a] & ~1u) | (held_power ? 1 : 0);
    case 0x908c: return 2;
    case 0x880c: return 0x18 | (spr[a] & 7);
    default: return spr[a & 0xffff];
    }
}
static void wr(uint32_t a, uint32_t v) {
    if (a >= 0x10000) die("Register", a);
    uint32_t old = spr[a]; spr[a] = v;
    if (a == 0x88ec) { if (!pm.n++) pm.cmd = (uint8_t)v; else if (pm.cmd == 0xf0) { rtc_in = rtc_in << 8 | (v & 255); if (pm.n == 5) rtc_base = rtc_in - (uint32_t)(cycles / 144000000u); } } else if (a == 0x88e0 && !(v & 0x100)) pm.n = 0;
    if (a == 0x880c) {
        if (v == 0x39) { out("SIM: Neustart\n"); boot(); identify(); return; }
        fed = v == 0x5500 ? UINT64_MAX : cycles;
    } else if (a == 0x9000) {
        int cs = v >> 14 & 1; if (cs != spi.cs) { spi.cs = cs; if (cs) flash_done(); else spi.n = 0; }
    } else if (a == 0x9250) spr[a] = flash_byte((uint8_t)v);
    else if (a == 0x9258 && v) { if (!(spr[0x900c] & 0x80)) die("SPI-DMA sendet", v); uint32_t n = (spr[0x9254] + 1) * 4; for (uint32_t i = 0; i < n; ++i) L8(v + i) = flash_byte(0xff); cycles += n * 8; }
    else if (a == 0xc000) { if ((v & 0x20000040u) == 0x20000040u && !(v & 128)) jpeg_decode(); else if (!v) jpeg_done = 0; }
    else if (a == 0xa858) lcd_byte((uint8_t)v);
    else if (a == 0xa800 && v == 0x13 && old != 0x13) picture();
}

static void call(int h) {
    switch (h) {
    case H_LOG: { char t[2] = {(char)r[3], 0}; out(t); r[11] = 0; } break;
    case H_SDINIT: if (!run->card) die("card fehlt", 0);
        if (!card_in) { r[11] = (uint32_t)-1; break; }
        L32(run->card) = card_sectors; L32(run->card + 4) = 0; L32(run->card + 72) = 1; L32(run->card + 76) = 1; L32(run->card + 80) = 0; r[11] = 0; break;
    case H_SDREAD: case H_SDWRITE: case H_DISKREAD: case H_DISKWRITE: {
        int disk = h == H_DISKREAD || h == H_DISKWRITE, writes = h == H_SDWRITE || h == H_DISKWRITE;
        uint32_t s = disk ? r[5] : r[3], b = r[4], n = disk ? r[6] : r[5];
        if (!card_in) { r[11] = disk ? 1u : (uint32_t)-1; break; }
        fseek(card, (long)s * 512, SEEK_SET);
        for (uint32_t i = 0; i < n * 512; i += 512) { uint8_t t[512]; if (writes) { if (++card_ops == card_cut) { card_cut = 0; power_off(); return; } for (int k = 0; k < 512; ++k) t[k] = L8(b + i + (uint32_t)k); if (fwrite(t, 1, 512, card) != 512) die("Karte schreiben", s); }
            else { if (fread(t, 1, 512, card) != 512) die("Karte lesen", s); for (int k = 0; k < 512; ++k) L8(b + i + (uint32_t)k) = t[k]; } }
        cycles += n * 512 * 29ull; r[11] = 0; } break;
    case H_USB: if (run->maint) { pc = run->maint; return; } break; /* die USB-Abfrage fuettert nebenbei den Wachhund */
    case H_ZERO: r[11] = 0; break;
    case H_ONE: r[11] = (uint32_t)cable; break;
    case H_SPOKEN: usb_talk(); r[11] = (uint32_t)(told > 0); break; /* ein PC hat mit der Kamera geredet */
    case H_SETUP: usb_talk(); r[11] = (uint32_t)(told > 1); break; /* und hat sie ganz eingerichtet */
    case H_UNPLUG: told = 0; break;
    }
    pc = r[9];
}

/* ---- Ablauf */
static char *script[1000]; static int lines, line; static uint64_t until, limit; static int phase;
static uint64_t ms(uint64_t n) { return n * 144000u; }
static void save(const char *name) {
    char p[600]; snprintf(p, sizeof p, "%s/%s.ppm", shots, name); FILE *f = fopen(p, "wb"); if (!f) { perror(p); exit(1); }
    fprintf(f, "P6 220 176 255\n"); fwrite(rgb, 1, sizeof rgb, f); fclose(f);
}
static void finish(void) {
    printf("\nBeschriebene Flash-Bereiche:"); int n = 0;
    for (uint32_t i = 0; i < FLASH / 4096; ++i) if (touched[i]) { uint32_t j = i; while (j < FLASH / 4096 && touched[j]) ++j; printf(" %06x..%06x", i * 4096, j * 4096); i = j; ++n; }
    if (!n) printf(" keine");
    if (memcmp(first, flash, CORE_END)) { printf("\nKERN VERAENDERT\n"); exit(2); }
    printf("\nKern unveraendert. %d Bilder, %.1f s Kamerazeit.\nAblauf OK\n", pictures, (double)cycles / 144e6); exit(0);
}
static void step(void) {
    while (cycles >= until) {
        if (phase == 1) { held_button = 1023; held_power = 0; phase = 0; until = cycles + ms(200); ++line; return; } /* loslassen */
        if (line >= lines) finish();
        char *s = script[line], *arg = strchr(s, ' '); if (arg) while (*arg == ' ') ++arg;
        size_t l = strcspn(s, " ");
#define IS(t) (l == strlen(t) && !strncmp(s, t, l))
        if (IS("warte")) until = cycles + ms((uint64_t)atoi(arg));
        else if (IS("taste")) {
            static const struct { const char *n; uint32_t v; } k[] = {{"OK", 0}, {"RUNTER", 306}, {"HOCH", 484}, {"LINKS", 658}, {"RECHTS", 817}};
            held_button = 5000; for (int i = 0; i < 5; ++i) if (!strcmp(arg, k[i].n)) held_button = k[i].v;
            if (held_button == 5000) die("Taste?", 0);
            phase = 1; until = cycles + ms(120); return;
        } else if (IS("power")) { held_power = 1; phase = 1; until = cycles + ms(arg ? (uint64_t)atoi(arg) : 120); return; }
        else if (IS("log")) {
            char *hit = strstr(logbuf + logmark, arg);
            if (!hit) { if (!limit) limit = cycles + ms(60000); if (cycles > limit || !on) { save("fehler"); fprintf(stderr, "\nkern_sim FEHLER: \"%s\" kam nicht (bei %s)\n", arg, where(pc)); exit(2); } until = cycles + ms(5); return; }
            logmark = (size_t)(hit - logbuf) + strlen(arg); limit = 0;
        } else if (IS("nicht")) { if (strstr(logbuf + logmark, arg)) { fprintf(stderr, "\nkern_sim FEHLER: \"%s\" darf nicht kommen\n", arg); exit(2); } }
        else if (IS("bild")) save(arg);
        else if (IS("kartenschnitt")) { card_cut = (uint32_t)atoi(arg); card_ops = 0; }
        else if (IS("schnitt")) { cut_at = (uint32_t)atoi(arg); flash_ops = 0; }
        else if (IS("aus")) power_off();
        else if (IS("an")) { if (on) die("ist schon an", 0); out("SIM: Einschalten\n"); held_button = 1023; boot(); identify(); }
        else if (IS("kabel")) cable = atoi(arg);
        else if (IS("gegenstelle")) host = !strcmp(arg, "windows") ? 1 : !strcmp(arg, "ladegeraet") ? 0 : 2;
        else if (IS("akku")) akku = (uint32_t)atoi(arg); /* Rohwert von Kanal 9 */
        else if (IS("geschrieben")) { if (!run || !run->written) die("blocks_written fehlt", 0); uint32_t v = (uint32_t)atoi(arg); for (int k = 0; k < 4; ++k) L8(run->written + (uint32_t)k) = (uint8_t)(v >> (8 * k)); }
        else if (IS("uhr")) rtc_base = (uint32_t)atoi(arg) - (uint32_t)(cycles / 144000000u);
        else if (IS("karte")) card_in = atoi(arg);
        else if (IS("auswerfen")) { if (!run || !run->ejected) die("ejected fehlt", 0); L8(run->ejected) = 1; } /* der PC wirft die Karte aus */
        else if (IS("pc")) { int r = system(arg); if (r) { fprintf(stderr, "\nkern_sim FEHLER: \"%s\" ergab %d\n", arg, r); exit(2); } } /* der PC arbeitet mit dem Abbild der Karte */
        else if (IS("absturz")) { pc = 0; out("SIM: Absturz ausgeloest\n"); wr(0x880c, 0x39); }
        else if (IS("sichern")) { FILE *f = fopen(arg, "wb"); if (!f || fwrite(flash, 1, FLASH, f) != FLASH) { perror(arg); exit(1); } fclose(f); }
        else if (IS("gleich")) { uint32_t a = (uint32_t)strtoul(arg, &arg, 0); while (*arg == ' ') ++arg; FILE *f = fopen(arg, "rb"); if (!f) { perror(arg); exit(1); } int c; uint32_t n = 0; while ((c = fgetc(f)) != EOF) if (flash[a + n++] != c) { fprintf(stderr, "\nkern_sim FEHLER: Flash %x ungleich %s\n", a + n - 1, arg); exit(2); } fclose(f); }
        else { fprintf(stderr, "Ablauf: %s?\n", s); exit(1); }
        ++line;
    }
}

int main(int argc, char **argv) {
    if (argc < 6) { fprintf(stderr, "kern_sim FLASH.bin KARTE.img ABLAUF.txt BILDORDNER NAME=PROGRAMM.elf ...\n"); return 1; }
    FILE *f = fopen(argv[1], "rb"); if (!f || fread(flash, 1, FLASH, f) != FLASH) { perror(argv[1]); return 1; } fclose(f);
    memcpy(first, flash, FLASH);
    card = fopen(argv[2], "r+b"); if (!card) { perror(argv[2]); return 1; } setvbuf(card, 0, _IONBF, 0); fseek(card, 0, SEEK_END); card_sectors = (uint32_t)(ftell(card) / 512);
    f = fopen(argv[3], "r"); if (!f) { perror(argv[3]); return 1; } char l[300];
    while (fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; if (*l && *l != '#' && lines < 1000) script[lines++] = strdup(l); } fclose(f);
    shots = argv[4]; for (int i = 5; i < argc; ++i) add_prog(argv[i]);
    held_button = 1023; memset(sram, 0x5a, sizeof sram);
    for (;;) {
        if (!(++insns & 1023)) { step(); if (on && fed != UINT64_MAX && cycles > fed && cycles - fed > ms(2500)) { { char t[300]; snprintf(t, sizeof t, "SIM: Wachhund bei %s", where(pc)); snprintf(t + strlen(t), 120, ", gerufen von %s\n", where(r[9])); out(t); } wr(0x880c, 0x39); } }
        if (!on) { cycles += 1000; continue; }
        if (pc == 0x02180000u) identify();
        uint32_t w;
        if (pc - BASE < SIZE) { int h = hook[(pc - BASE) / 4]; if (h && run) { call(h); continue; } w = *(uint32_t *)(mem + (pc - BASE)); }
        else if (pc < 0x100) { die("CPU-Ausnahme", pc); return 2; }
        else { die("Sprung ins Leere", pc); return 2; }
        if (pc & 3) die("schiefer Sprung", pc);
        uint32_t op = w >> 26, D = w >> 21 & 31, A = w >> 16 & 31, B = w >> 11 & 31, next = pc + 4;
        int32_t imm = (int16_t)w, simm = (int16_t)((w >> 10 & 0xf800) | (w & 0x7ff));
        ++cycles;
        switch (op) {
        case 0x00: next = pc + (uint32_t)((int32_t)(w << 6) >> 4); if (next == pc) { until = until < cycles ? until : cycles; } break;
        case 0x01: r[9] = pc + 4; next = pc + (uint32_t)((int32_t)(w << 6) >> 4); break;
        case 0x03: if (!flag) next = pc + (uint32_t)((int32_t)(w << 6) >> 4); break;
        case 0x04: if (flag) next = pc + (uint32_t)((int32_t)(w << 6) >> 4); break;
        case 0x05: break;
        case 0x06: if (w & 0x10000) die("l.macrc", w); r[D] = w << 16; break;
        case 0x11: next = r[B]; break;
        case 0x12: { uint32_t t = r[B]; r[9] = pc + 4; next = t; } break;
        case 0x21: r[D] = L32(r[A] + (uint32_t)imm); break;
        case 0x23: r[D] = L8(r[A] + (uint32_t)imm); break;
        case 0x24: r[D] = (uint32_t)(int8_t)L8(r[A] + (uint32_t)imm); break;
        case 0x25: r[D] = L16(r[A] + (uint32_t)imm); break;
        case 0x26: r[D] = (uint32_t)(int16_t)L16(r[A] + (uint32_t)imm); break;
        case 0x27: r[D] = r[A] + (uint32_t)imm; break;
        case 0x29: r[D] = r[A] & (w & 0xffff); break;
        case 0x2a: r[D] = r[A] | (w & 0xffff); break;
        case 0x2b: r[D] = r[A] ^ (uint32_t)imm; break;
        case 0x2d: r[D] = rd(r[A] | (w & 0xffff)); break;
        case 0x2e: { unsigned n = w & 31; switch (w >> 6 & 3) { case 0: r[D] = r[A] << n; break; case 1: r[D] = r[A] >> n; break; case 2: r[D] = (uint32_t)((int32_t)r[A] >> n); break; default: die("l.rori", w); } } break;
        case 0x30: { uint32_t was = pc; wr(r[A] | (uint32_t)(simm & 0xffff), r[B]); if (pc != was || !on) continue; } break;
        case 0x35: L32(r[A] + (uint32_t)simm) = r[B]; break;
        case 0x36: L8(r[A] + (uint32_t)simm) = (uint8_t)r[B]; break;
        case 0x37: L16(r[A] + (uint32_t)simm) = (uint16_t)r[B]; break;
        case 0x38: { uint32_t a = r[A], b = r[B];
            switch (w & 0x3cf) {
            case 0x000: r[D] = a + b; break; case 0x002: r[D] = a - b; break; case 0x003: r[D] = a & b; break; case 0x004: r[D] = a | b; break;
            case 0x005: r[D] = a ^ b; break; case 0x008: r[D] = a << (b & 31); break; case 0x048: r[D] = a >> (b & 31); break;
            case 0x088: r[D] = (uint32_t)((int32_t)a >> (b & 31)); break; case 0x306: r[D] = a * b; break;
            case 0x309: if (!b) die("durch 0", 0); r[D] = (uint32_t)((int64_t)(int32_t)a / (int32_t)b); break;
            case 0x30a: if (!b) die("durch 0", 0); r[D] = a / b; break;
            default: die("unbekannter Rechenbefehl", w); } } break;
        case 0x2f: case 0x39: { uint32_t a = r[A], b = op == 0x2f ? (uint32_t)imm : r[B]; int32_t x = (int32_t)a, y = (int32_t)b;
            switch (D) { case 0: flag = a == b; break; case 1: flag = a != b; break; case 2: flag = a > b; break; case 3: flag = a >= b; break; case 4: flag = a < b; break; case 5: flag = a <= b; break;
            case 10: flag = x > y; break; case 11: flag = x >= y; break; case 12: flag = x < y; break; case 13: flag = x <= y; break; default: die("unbekannter Vergleich", w); } } break;
        default: die("unbekannter Befehl", w);
        }
        r[0] = 0;
        pc = next;
    }
}
