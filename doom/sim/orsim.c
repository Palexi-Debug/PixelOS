/* orsim: fuehrt ein JT5295-Programm (OpenRISC, little endian, ohne Delay-Slots) am PC aus und zaehlt mit.
 * Aufrufe des SDK sind durch "l.nop 0x1nn" ersetzt (sim_sdk.c). Zeit: entweder aus den gezaehlten Takten (Tempo) oder ein
 * Spielschritt je Bild (-lock, damit verschiedene Fassungen dieselben Bilder liefern).
 * Aufruf: orsim [-lock] [-frames N] [-keys DATEI] [-dump ORDNER ab bis schritt] [-hash DATEI] [-prof] [-stat ab] [-takte Befehlsluecke,Datenluecke,Rueckschreiben,Mal,Teilen,Sprung] PROGRAMM.elf KARTENORDNER */
#define _GNU_SOURCE
#include <sys/stat.h>
#include <unistd.h>
#include <elf.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BASE 0x02000000u
#define SIZE 0x00400000u
static uint8_t mem[SIZE + 8];
static uint32_t r[32], pc;
static int flag;
static uint64_t insns, cycles;
static int was_memory; static uint32_t loaded;

/* Caches und Takte: an der Kamera gemessen (port/messen.c, 31.12.2026). Befehle: 8 KB, 1-fach. Daten: 8 KB, 2-fach. Je 16 Byte pro Zeile. */
static struct { uint32_t tag[512]; uint64_t miss; } ic;
static struct { uint32_t tag[256][2]; uint8_t lru[256], dirty[256][2]; uint64_t miss, back; } dc;
static unsigned miss_i = 39, miss_d = 36, back_cost = 26, mul_cost = 14, div_cost = 14, jump_cost = 3;
#define FETCH(a) do { uint32_t l_ = (a) >> 4, s_ = l_ & 511u; if (ic.tag[s_] != l_) { ic.tag[s_] = l_; ++ic.miss; cycles += miss_i; } } while (0)
static inline void data(uint32_t a, int store) {
    uint32_t l = a >> 4, s = l & 255u; unsigned w;
    if (dc.tag[s][0] == l) w = 0; else if (dc.tag[s][1] == l) w = 1;
    else { w = dc.lru[s]; if (dc.dirty[s][w]) { cycles += back_cost; ++dc.back; } dc.tag[s][w] = l; dc.dirty[s][w] = 0; ++dc.miss; cycles += miss_d; }
    dc.lru[s] = (uint8_t)!w; if (store) dc.dirty[s][w] = 1;
}
static struct sym { uint32_t a, n; const char *name; uint64_t cyc, calls, im, dm, bk; } *syms; static int nsyms;
static struct { const char *name; uint32_t v; } sets[8]; static int nsets; /* -set NAME WERT: Variable vor dem Start */
static struct { int frame; const char *name; uint32_t off, v, a; int32_t off2; } pokes[600]; static int npokes; /* -poke BILD NAME VERSATZ WERT: ueber einen Zeiger schreiben */
static uint32_t *hot; static const char *hot_file; /* -hot DATEI: Takte je Befehl */
static uint16_t *owner; /* je Befehl: Funktion */

static int lock, frames, max_frames = 200, prof, stat_from = 0;
static const char *dump_dir, *card; static int d0, d1, d2 = 1;
static FILE *hashes;
static uint64_t lock_ticks = 1000, polls;
static struct { int frame; uint32_t mask; } keys[512]; static int nkeys;
static uint64_t dma_done, stat_ins, stat_cyc, stat_i, stat_d; static uint32_t worst; static int worst_at; static uint64_t last_frame_cyc;

static void die(const char *m, uint32_t a) {
    fprintf(stderr, "orsim: %s %08x bei pc=%08x (%s) nach %llu Befehlen, r9=%08x r1=%08x\n", m, a, pc,
            pc - BASE < SIZE && owner[(pc - BASE) / 4] ? syms[owner[(pc - BASE) / 4]].name : "?", (unsigned long long)insns, r[9], r[1]);
    exit(2);
}
static inline uint8_t *at(uint32_t a, unsigned n) { if (a - BASE > SIZE - n) die("Zugriff ausserhalb", a); if (a & (n - 1)) die("schiefer Zugriff", a); return mem + (a - BASE); }
#define L32(a) (*(uint32_t *)at(a, 4))
#define L16(a) (*(uint16_t *)at(a, 2))
#define L8(a) (*at(a, 1))

static uint32_t ticks(void) {
    if (!lock) return (uint32_t)(cycles * 32768u / 144000000u);
    if (++polls > 400) { polls = 0; lock_ticks += 937; } /* niemand malt: Zeit laeuft trotzdem */
    return (uint32_t)lock_ticks;
}
static int keys_ms; /* -ms: Zeiten in der Tastendatei sind Millisekunden statt Bilder */
static uint32_t held(void) { uint32_t m = 0; for (int i = 0; i < nkeys && keys[i].frame <= (keys_ms ? (int)(cycles / 144000u) : frames); ++i) m = keys[i].mask; return m; }

static void summary(void) {
    int n = frames - stat_from; if (n < 1) n = 1;
    printf("Bilder %d..%d: %.0f Befehle/Bild, %.0f Takte/Bild (%.1f ms), schlimmstes %.1f ms (Bild %d), Cache-Fehler I %.0f D %.0f je Bild\n", stat_from, frames,
           (double)(insns - stat_ins) / n, (double)(cycles - stat_cyc) / n, (double)(cycles - stat_cyc) / n / 144000.0, worst / 144000.0, worst_at, (double)(ic.miss - stat_i) / n, (double)(dc.miss - stat_d) / n);
    if (hot_file) { FILE *f = fopen(hot_file, "w"); for (uint32_t i = 0; i < SIZE / 4; ++i) if (hot[i] > (uint32_t)n) fprintf(f, "%x %.1f\n", BASE + i * 4, (double)hot[i] / n); fclose(f); }
    if (!prof) return;
    for (int k = 0; k < 28; ++k) {
        int b = 0; for (int i = 1; i < nsyms; ++i) if (syms[i].cyc > syms[b].cyc) b = i;
        if (!syms[b].cyc) break;
        printf("%6.2f%%  %9.0f Takte/Bild  Luecken: Befehle %5.0f Daten %5.0f zurueck %5.0f  %s\n", 100.0 * syms[b].cyc / (cycles - stat_cyc), (double)syms[b].cyc / n, (double)syms[b].im / n, (double)syms[b].dm / n, (double)syms[b].bk / n, syms[b].name); syms[b].cyc = 0;
    }
}

static void picture(uint32_t w, uint32_t h, uint32_t y, uint32_t c, uint32_t pitch) {
    { uint64_t t = cycles - last_frame_cyc; if (frames > stat_from && t > worst) { worst = (uint32_t)t; worst_at = frames; } }
    if (frames == stat_from) { stat_ins = insns; stat_cyc = cycles; stat_i = ic.miss; stat_d = dc.miss; for (int i = 0; i < nsyms; ++i) syms[i].cyc = syms[i].im = syms[i].dm = syms[i].bk = 0; }
    uint32_t hash = 2166136261u;
    for (uint32_t j = 0; j < h; ++j) { uint8_t *p = at(y + j * pitch, 1); for (uint32_t i = 0; i < w; ++i) hash = (hash ^ p[i]) * 16777619u; }
    for (uint32_t j = 0; j < h / 2; ++j) { uint8_t *p = at(c + j * pitch, 1); for (uint32_t i = 0; i < w; ++i) hash = (hash ^ p[i]) * 16777619u; }
    if (hashes) fprintf(hashes, "%d %08x\n", frames, hash);
    if (dump_dir && frames >= d0 && frames <= d1 && (frames - d0) % d2 == 0) {
        char n[600]; snprintf(n, sizeof n, "%s/f%05d.ppm", dump_dir, frames); FILE *f = fopen(n, "wb"); if (!f) die("Ordner fehlt", 0);
        fprintf(f, "P6 %u %u 255\n", w, h);
        for (uint32_t j = 0; j < h; ++j) for (uint32_t i = 0; i < w; ++i) {
            int Y = L8(y + j * pitch + i), V = L8(c + j / 2 * pitch + (i & ~1u)) - 128, U = L8(c + j / 2 * pitch + (i | 1)) - 128;
            int p[3] = {Y + V * 1436 / 1024, Y - U * 352 / 1024 - V * 731 / 1024, Y + U * 1815 / 1024};
            for (int k = 0; k < 3; ++k) fputc(p[k] < 0 ? 0 : p[k] > 255 ? 255 : p[k], f);
        }
        fclose(f);
    }
    for (int q = 0; q < npokes; ++q) if (pokes[q].frame == frames) { uint32_t to = L32(pokes[q].a) + pokes[q].off; if (pokes[q].off2 >= 0) to = L32(to) + (uint32_t)pokes[q].off2; L32(to) = pokes[q].v; }
    ++frames; last_frame_cyc = cycles; polls = 0; lock_ticks += 937;
    if (frames >= max_frames) { summary(); exit(0); }
}

static FILE *files[4];
static int slot(void) { int i = 0; while (i < 4 && files[i]) ++i; if (i == 4) die("zu viele Dateien", 0); return i; }
/* Strom weg: nach so vielen Schreibschritten (Stueck einer Datei, anlegen, loeschen, umbenennen) endet der Lauf */
static int cut_steps = -1;
static const char *copies; /* jede fertig gespeicherte Datei auch hierhin, durchgezaehlt */
static void step(void) { if (cut_steps >= 0 && cut_steps-- == 0) { fflush(NULL); printf("orsim: Strom weg\n"); exit(9); } }
static const char *on_card(char out[700], uint32_t a) { const char *p = (char *)at(a, 1); if (!strncmp(p, "0:/", 3)) p += 3; snprintf(out, 700, "%s/%s", card, p); return out; }
static void sys(unsigned n) {
    char f1[700], f2[700];
    switch (n) {
    case 0x100: r[11] = ticks(); break;
    case 0x101: fputc((int)r[3], stdout); break;
    case 0x102: r[11] = held(); break;
    case 0x103: /* Bild; -1 solange das vorige noch unterwegs ist (11,8 ms gemessen; ab hier laeuft die Uebertragung nebenher) */
        if (!lock && cycles < dma_done) { r[11] = (uint32_t)-1; break; }
        { uint32_t w = r[3], h = r[4], y = r[5], c = r[6], p = r[7]; dma_done = cycles + 1610000ull; picture(w, h, y, c, p); r[11] = 0; } break;
    case 0x104: { char n2[700]; const char *p = (char *)at(r[3], 1); if (!strncmp(p, "0:/", 3)) p += 3; snprintf(n2, sizeof n2, "%s/%s", card, p);
        int i = 0; while (i < 4 && files[i]) ++i; if (i == 4) die("zu viele Dateien", 0);
        files[i] = fopen(n2, "rb"); if (!files[i]) { r[11] = 0; break; } fseek(files[i], 0, SEEK_END); r[12] = (uint32_t)ftell(files[i]); rewind(files[i]); r[11] = (uint32_t)i + 1; } break;
    case 0x105: r[11] = (uint32_t)fread(at(r[4], 1), 1, r[5], files[r[3] - 1]); cycles += r[5] * 144ull / 5; break; /* 5 MB/s */
    case 0x106: fclose(files[r[3] - 1]); files[r[3] - 1] = 0; r[11] = 0; break;
    case 0x107: fseek(files[r[3] - 1], (long)r[4], SEEK_SET); r[11] = 0; break;
    case 0x108: printf("orsim: Programm endet mit %u\n", r[3]); summary(); exit((int)r[3]);
    case 0x109: r[11] = !lock && cycles < dma_done; break;
    case 0x10a: step(); r[11] = (uint32_t)fwrite(at(r[4], 1), 1, r[5], files[r[3] - 1]); cycles += r[5] * 144ull / 2; break; /* 2 MB/s */
    case 0x10b: step(); r[11] = (uint32_t)remove(on_card(f1, r[3])); break;
    case 0x10c: step(); on_card(f1, r[3]); on_card(f2, r[4]); r[11] = access(f2, F_OK) == 0 ? (uint32_t)-1 : (uint32_t)rename(f1, f2); if (copies) { static int nr; char c[1500]; snprintf(c, sizeof c, "cp '%s' '%s/%05d'", f2, copies, nr++); if (system(c)) die("Kopie", 0); } break; /* wie FatFs: Ziel darf es nicht geben */
    case 0x10d: r[11] = (uint32_t)mkdir(on_card(f1, r[3]), 0777); break;
    case 0x10e: { step(); int i = slot(); files[i] = fopen(on_card(f1, r[3]), "wb"); r[11] = files[i] ? (uint32_t)i + 1 : 0; } break;
    default: die("unbekannter Aufruf", n);
    }
}

int main(int argc, char **argv) {
    const char *elf = 0;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "-lock")) { lock = 1; sets[nsets].name = "plat_key_burst"; sets[nsets++].v = 0; }
        else if (!strcmp(argv[i], "-ms")) keys_ms = 1;
        else if (!strcmp(argv[i], "-frames")) max_frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-prof")) prof = 1;
        else if (!strcmp(argv[i], "-kopien")) copies = argv[++i];
        else if (!strcmp(argv[i], "-schnitt")) cut_steps = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-set")) { sets[nsets].name = argv[++i]; sets[nsets++].v = (uint32_t)atoi(argv[++i]); }
        else if (!strcmp(argv[i], "-poke")) { pokes[npokes].frame = atoi(argv[++i]); pokes[npokes].name = argv[++i]; { char *rest; pokes[npokes].off = (uint32_t)strtol(argv[++i], &rest, 0); pokes[npokes].off2 = *rest == ':' ? atoi(rest + 1) : -1; } /* VERSATZ oder VERSATZ:VERSATZ2 (noch ein Zeiger) */ pokes[npokes++].v = (uint32_t)atoll(argv[++i]); }
        else if (!strcmp(argv[i], "-hot")) hot_file = argv[++i];
        else if (!strcmp(argv[i], "-stat")) stat_from = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-takte")) { if (sscanf(argv[++i], "%u,%u,%u,%u,%u,%u", &miss_i, &miss_d, &back_cost, &mul_cost, &div_cost, &jump_cost) < 1) return 1; }
        else if (!strcmp(argv[i], "-hash")) hashes = fopen(argv[++i], "w");
        else if (!strcmp(argv[i], "-dump")) { dump_dir = argv[++i]; d0 = atoi(argv[++i]); d1 = atoi(argv[++i]); d2 = atoi(argv[++i]); }
        else if (!strcmp(argv[i], "-keys")) { FILE *f = fopen(argv[++i], "r"); char l[100]; if (!f) die("Tastendatei fehlt", 0);
            while (fgets(l, sizeof l, f)) { char k[20]; int n; if (sscanf(l, "%d %19s", &n, k) != 2 || l[0] == '#') continue; uint32_t m = 0;
                for (char *p = k; *p; ++p) m |= *p == 'S' ? 1 : *p == 'D' ? 2 : *p == 'U' ? 4 : *p == 'L' ? 8 : *p == 'R' ? 16 : *p == 'P' ? 32 : 0;
                keys[nkeys].frame = n; keys[nkeys++].mask = m; } fclose(f); }
        else if (!elf) elf = argv[i]; else card = argv[i];
    }
    if (!elf || !card) { fprintf(stderr, "orsim [Optionen] PROGRAMM.elf KARTENORDNER\n"); return 1; }
    FILE *f = fopen(elf, "rb"); if (!f) { perror(elf); return 1; }
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); uint8_t *e = malloc((size_t)n); if (fread(e, 1, (size_t)n, f) != (size_t)n) return 1; fclose(f);
    Elf32_Ehdr *h = (void *)e; Elf32_Phdr *ph = (void *)(e + h->e_phoff);
    memset(mem, 0xA5, SIZE); /* nichts darf sich auf geloeschten Speicher verlassen */
    for (int i = 0; i < h->e_phnum; ++i) if (ph[i].p_type == PT_LOAD) { if (!ph[i].p_memsz) continue; uint8_t *d = at(ph[i].p_vaddr & ~3u, 1); if (ph[i].p_filesz) { memset(d, 0, ph[i].p_memsz); memcpy(d, e + ph[i].p_offset, ph[i].p_filesz); } else memset(d, 0, ph[i].p_memsz); }
    owner = calloc(SIZE / 4, 2); hot = calloc(SIZE / 4, 4);
    Elf32_Shdr *sh = (void *)(e + h->e_shoff);
    for (int i = 0; i < h->e_shnum; ++i) if (sh[i].sh_type == SHT_SYMTAB) {
        Elf32_Sym *s = (void *)(e + sh[i].sh_offset); const char *str = (char *)e + sh[sh[i].sh_link].sh_offset; int c = (int)(sh[i].sh_size / sizeof *s);
        syms = calloc((size_t)c + 1, sizeof *syms); nsyms = 1; syms[0].name = "(ohne Namen)";
        for (int k = 0; k < c; ++k) for (int q = 0; q < npokes; ++q) if (!strcmp(str + s[k].st_name, pokes[q].name)) pokes[q].a = s[k].st_value;
        for (int k = 0; k < c; ++k) for (int q = 0; q < nsets; ++q) if (!strcmp(str + s[k].st_name, sets[q].name)) L32(s[k].st_value) = sets[q].v;
        for (int k = 0; k < c; ++k) if (ELF32_ST_TYPE(s[k].st_info) == STT_FUNC && s[k].st_size && s[k].st_value - BASE < SIZE) {
            syms[nsyms] = (struct sym){s[k].st_value, s[k].st_size, str + s[k].st_name, 0, 0};
            for (uint32_t a = s[k].st_value; a < s[k].st_value + s[k].st_size; a += 4) owner[(a - BASE) / 4] = (uint16_t)nsyms; ++nsyms; }
    }
    pc = h->e_entry;
    for (;;) {
        if (pc - BASE >= SIZE) die("Sprung ins Leere", pc);
        uint64_t before = cycles, bi = ic.miss, bd = dc.miss, bb = dc.back;
        FETCH(pc);
        uint32_t w = *(uint32_t *)(mem + (pc - BASE)), op = w >> 26, D = w >> 21 & 31, A = w >> 16 & 31, B = w >> 11 & 31, next = pc + 4;
        int32_t imm = (int16_t)w, simm = (int16_t)((w >> 10 & 0xf800) | (w & 0x7ff)); uint32_t here = pc;
        ++insns; ++cycles;
        { int memory = op >= 0x21 && op <= 0x26 || op >= 0x35 && op <= 0x37;
          if (was_memory && (memory || (loaded && (A == loaded || (B == loaded && op >= 0x35))))) ++cycles;
          was_memory = memory; loaded = op >= 0x21 && op <= 0x26 ? D : 0; }
        switch (op) {
        case 0x00: next = pc + (uint32_t)((int32_t)(w << 6) >> 4); cycles += jump_cost; break;
        case 0x01: r[9] = pc + 4; next = pc + (uint32_t)((int32_t)(w << 6) >> 4); cycles += jump_cost; break;
        case 0x03: if (!flag) { next = pc + (uint32_t)((int32_t)(w << 6) >> 4); cycles += jump_cost; } break;
        case 0x04: if (flag) { next = pc + (uint32_t)((int32_t)(w << 6) >> 4); cycles += jump_cost; } break;
        case 0x05: if ((w & 0xffff) >= 0x100) sys(w & 0xffff); break;
        case 0x06: if (w & 0x10000) die("l.macrc", w); r[D] = w << 16; break;
        case 0x11: next = r[B]; cycles += jump_cost; break;
        case 0x12: { uint32_t t = r[B]; r[9] = pc + 4; next = t; cycles += jump_cost; } break;
        case 0x21: { uint32_t a = r[A] + (uint32_t)imm; data(a, 0); r[D] = L32(a); ++cycles; } break;
        case 0x23: { uint32_t a = r[A] + (uint32_t)imm; data(a, 0); r[D] = L8(a); ++cycles; } break;
        case 0x24: { uint32_t a = r[A] + (uint32_t)imm; data(a, 0); r[D] = (uint32_t)(int8_t)L8(a); ++cycles; } break;
        case 0x25: { uint32_t a = r[A] + (uint32_t)imm; data(a, 0); r[D] = L16(a); ++cycles; } break;
        case 0x26: { uint32_t a = r[A] + (uint32_t)imm; data(a, 0); r[D] = (uint32_t)(int16_t)L16(a); ++cycles; } break;
        case 0x27: r[D] = r[A] + (uint32_t)imm; break;
        case 0x29: r[D] = r[A] & (w & 0xffff); break;
        case 0x2a: r[D] = r[A] | (w & 0xffff); break;
        case 0x2b: r[D] = r[A] ^ (uint32_t)imm; break;
        case 0x2e: { unsigned n = w & 31; switch (w >> 6 & 3) { case 0: r[D] = r[A] << n; break; case 1: r[D] = r[A] >> n; break; case 2: r[D] = (uint32_t)((int32_t)r[A] >> n); break; default: die("l.rori", w); } } break;
        case 0x2f: { uint32_t a = r[A], b = (uint32_t)imm; int32_t x = (int32_t)a, y = imm;
            switch (D) { case 0: flag = a == b; break; case 1: flag = a != b; break; case 2: flag = a > b; break; case 3: flag = a >= b; break; case 4: flag = a < b; break; case 5: flag = a <= b; break;
            case 10: flag = x > y; break; case 11: flag = x >= y; break; case 12: flag = x < y; break; case 13: flag = x <= y; break; default: die("unbekannter Vergleich", w); } } break;
        case 0x35: { uint32_t a = r[A] + (uint32_t)simm; data(a, 1); ++cycles; L32(a) = r[B]; } break;
        case 0x36: { uint32_t a = r[A] + (uint32_t)simm; data(a, 1); ++cycles; L8(a) = (uint8_t)r[B]; } break;
        case 0x37: { uint32_t a = r[A] + (uint32_t)simm; data(a, 1); ++cycles; L16(a) = (uint16_t)r[B]; } break;
        case 0x38: { uint32_t a = r[A], b = r[B];
            switch (w & 0x3cf) {
            case 0x000: r[D] = a + b; break;
            case 0x002: r[D] = a - b; break;
            case 0x003: r[D] = a & b; break;
            case 0x004: r[D] = a | b; break;
            case 0x005: r[D] = a ^ b; break;
            case 0x008: r[D] = a << (b & 31); break;
            case 0x048: r[D] = a >> (b & 31); break;
            case 0x088: r[D] = (uint32_t)((int32_t)a >> (b & 31)); break;
            case 0x306: r[D] = a * b; cycles += mul_cost; break;
            case 0x309: if (!b) die("durch 0", 0); r[D] = (uint32_t)((int64_t)(int32_t)a / (int32_t)b); cycles += div_cost; break;
            case 0x30a: if (!b) die("durch 0", 0); r[D] = a / b; cycles += div_cost; break;
            default: die("unbekannter Rechenbefehl", w);
            } } break;
        case 0x39: { uint32_t a = r[A], b = r[B]; int32_t x = (int32_t)a, y = (int32_t)b;
            switch (D) { case 0: flag = a == b; break; case 1: flag = a != b; break; case 2: flag = a > b; break; case 3: flag = a >= b; break; case 4: flag = a < b; break; case 5: flag = a <= b; break;
            case 10: flag = x > y; break; case 11: flag = x >= y; break; case 12: flag = x < y; break; case 13: flag = x <= y; break; default: die("unbekannter Vergleich", w); } } break;
        default: die("unbekannter Befehl", w);
        }
        r[0] = 0;
        { struct sym *o = &syms[owner[(here - BASE) / 4]]; o->cyc += cycles - before; o->im += ic.miss - bi; o->dm += dc.miss - bd; o->bk += dc.back - bb; }
        if (frames >= stat_from) hot[(here - BASE) / 4] += (uint32_t)(cycles - before);
        pc = next;
    }
}
