/* Bessere Fotos (0.5): mehrere Aufnahmen mitteln, Helligkeit/Kontrast, etwas Farbe, nachschaerfen.
 * Arbeitet auf NV21 (Helligkeit w*h, dahinter Farbpaare w*h/2). Nur Rechnen, am PC testbar. */
#ifndef PX_ENHANCE_H
#define PX_ENHANCE_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define PX_ENH_WIDTH 640u
#ifndef PX_ENH_BUF
#define PX_ENH_BUF
#endif

/* PixelOS wird auf Groesse uebersetzt; die Rechenschleifen hier muessen aber schnell sein. */
#define PX_HOT __attribute__((optimize("O3"), noinline))

static uint8_t px_clip(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

PX_HOT static int px_mean(const uint8_t *p, size_t n) {
    uint32_t sum = 0, count = 0;
    for (size_t i = 0; i < n; i += 16) { sum += p[i]; ++count; }
    return count ? (int)(sum / count) : 0;
}

/* Kopiert ein Rechteck (Zeilenbreite pitch) in ein dichtes Bild w x h; Ziel darf vor der Quelle im selben Puffer liegen. */
PX_HOT static void px_cut(uint8_t *out, const uint8_t *in, unsigned pitch, unsigned x, unsigned y, unsigned w, unsigned h) {
    for (unsigned r = 0; r < h; ++r) memmove(out + r * w, in + (y + r) * pitch + x, w); /* auch an Ort und Stelle */
}

PX_HOT static uint32_t px_sad(const uint8_t *a, const uint8_t *b, int w, int h, int dx, int dy, int margin, int step) {
    uint32_t sum = 0;
    for (int y = margin; y < h - margin; y += step)
        for (int x = margin; x < w - margin; x += step) {
            int d = a[y * w + x] - b[(y + dy) * w + x + dx];
            sum += (uint32_t)(d < 0 ? -d : d);
        }
    return sum;
}

PX_HOT static void px_quarter(const uint8_t *in, unsigned w, unsigned h, uint8_t *out) {
    for (unsigned y = 0; y < h / 4; ++y)
        for (unsigned x = 0; x < w / 4; ++x) {
            const uint8_t *p = in + y * 4 * w + x * 4;
            out[y * (w / 4) + x] = (uint8_t)((p[0] + p[2] + p[2 * w] + p[2 * w + 2] + 2) / 4);
        }
}

/* Wie weit ist cur gegen ref verschoben? Ergebnis in Viertelpixeln: cur(x + qx/4, y + qy/4) entspricht ref(x, y).
 * Erst grob auf Viertelgroesse (bis 27 Pixel), dann genau. 0 = nicht zuverlaessig, Aufnahme weglassen. */
static int px_align(const uint8_t *ref, const uint8_t *cur, unsigned w, unsigned h, int *qx, int *qy) {
    static uint8_t a[160 * 120] PX_ENH_BUF, b[160 * 120] PX_ENH_BUF;
    if (w > 640 || h > 480 || w < 96 || h < 96) return 0;
    px_quarter(ref, w, h, a);
    px_quarter(cur, w, h, b);
    uint32_t best = 0xffffffffu;
    int cx = 0, cy = 0;
    for (int dy = -7; dy <= 7; ++dy)
        for (int dx = -7; dx <= 7; ++dx) {
            uint32_t s = px_sad(a, b, (int)w / 4, (int)h / 4, dx, dy, 8, 3);
            if (s < best) { best = s; cx = dx; cy = dy; }
        }
    if (cx == -7 || cx == 7 || cy == -7 || cy == 7) return 0;
    best = 0xffffffffu;
    int fx = 0, fy = 0, step = w > 400 ? 9 : 5;
    for (int dy = cy * 4 - 3; dy <= cy * 4 + 3; ++dy)
        for (int dx = cx * 4 - 3; dx <= cx * 4 + 3; ++dx) {
            uint32_t s = px_sad(ref, cur, (int)w, (int)h, dx, dy, 32, step);
            if (s < best) { best = s; fx = dx; fy = dy; }
        }
    uint32_t samples = ((h - 64 + (unsigned)step - 1) / (unsigned)step) * ((w - 64 + (unsigned)step - 1) / (unsigned)step);
    if (best > samples * 14) return 0; /* passt schlecht (Bewegung, Unschaerfe): lieber weglassen als Geisterbilder */
    int q[2] = {fx * 4, fy * 4};
    for (int axis = 0; axis < 2; ++axis) { /* Parabel durch drei Werte: Bruchteil eines Pixels */
        int ex = axis == 0, ey = axis == 1;
        int32_t l = (int32_t)px_sad(ref, cur, (int)w, (int)h, fx - ex, fy - ey, 32, step);
        int32_t r = (int32_t)px_sad(ref, cur, (int)w, (int)h, fx + ex, fy + ey, 32, step);
        int32_t den = l - 2 * (int32_t)best + r;
        if (den <= 0) continue;
        int32_t n = 2 * (l - r), part = (n + (n < 0 ? -den / 2 : den / 2)) / den;
        q[axis] += part > 2 ? 2 : part < -2 ? -2 : (int)part;
    }
    *qx = q[0];
    *qy = q[1];
    return 1;
}

static int px_round4(int q) { return (q + (q < 0 ? -2 : 2)) / 4; }
static int px_round8(int q) { return (q + (q < 0 ? -4 : 4)) / 8; } /* fuer die halb so grossen Farbpaare */

/* Weiche Grenze: bis limit/2 zaehlt die Abweichung d voll, darueber immer weniger, ab limit nicht mehr.
 * Eine harte Grenze erzeugte auf echten Fotos scharfkantige Geisterraender. */
static int px_soft(int d, int limit) {
    int a = d < 0 ? -d : d;
    if (a >= limit) return 0;
    if (2 * a <= limit) return d;
    return d * (limit - a) * 2 / limit;
}

/* Rechnet die k-te Aufnahme (k >= 2), um dx Bytes und dy Zeilen verschoben, in das Mittel ein. */
PX_HOT static void px_merge(uint8_t *base, const uint8_t *next, int w, int h, int dx, int dy, int k, int limit) {
    int8_t step[511];
    for (int d = -255; d <= 255; ++d) {
        int s = px_soft(d, limit);
        step[d + 255] = (int8_t)((s + (s < 0 ? -(k / 2) : k / 2)) / k);
    }
    for (int y = dy < 0 ? -dy : 0; y < (dy > 0 ? h - dy : h); ++y) {
        uint8_t *row = base + y * w;
        const uint8_t *other = next + (y + dy) * w + dx;
        for (int x = dx < 0 ? -dx : 0; x < (dx > 0 ? w - dx : w); ++x) row[x] = (uint8_t)(row[x] + step[other[x] - row[x] + 255]);
    }
}

/* Rauschen glaetten, Kanten behalten: Mittel aus den vier Nachbarn, die weniger als limit abweichen.
 * unit = 1 fuer Helligkeit, 2 fuer Farbpaare (Nachbar gleicher Farbe liegt zwei Byte weiter). */
PX_HOT static void px_smooth(uint8_t *p, unsigned w, unsigned h, unsigned unit, int limit) {
    static uint8_t lines[3][PX_ENH_WIDTH] PX_ENH_BUF;
    static const uint16_t recip[6] = {0, 65535, 32768, 21846, 16384, 13108};
    if (w > PX_ENH_WIDTH || h < 3 || w <= 2 * unit) return;
    uint8_t *above = lines[0], *here = lines[1];
    memcpy(above, p, w);
    for (unsigned y = 1; y + 1 < h; ++y) {
        uint8_t *row = p + y * w;
        memcpy(here, row, w);
        const uint8_t *below = row + w;
        for (unsigned x = unit; x + unit < w; ++x) {
            int c = here[x], sum = 0, n = 0;
            const int v[5] = {above[x], here[x - unit], c, here[x + unit], below[x]};
            for (int i = 0; i < 5; ++i)
                if (v[i] - c <= limit && c - v[i] <= limit) { sum += v[i]; ++n; }
            row[x] = (uint8_t)(((uint32_t)sum * recip[n] + 32768u) >> 16);
        }
        uint8_t *swap = above;
        above = here;
        here = swap;
    }
}

/* Spreizt den genutzten Helligkeitsbereich (vorsichtig, hoechstens 1,5-fach) und hebt dunkle Bilder an. */
PX_HOT static void px_levels(uint8_t *luma, size_t n) {
    uint32_t hist[256] = {0}, total = 0;
    uint8_t lut[256];
    for (size_t i = 0; i < n; i += 4) { ++hist[luma[i]]; ++total; }
    int low = 0, high = 255;
    for (uint32_t sum = hist[0]; low < 255 && sum <= total / 100;) sum += hist[++low];
    for (uint32_t sum = hist[255]; high > 0 && sum <= total / 100;) sum += hist[--high];
    int black = low < 40 ? low : 40, span = high - black < 1 ? 1 : high - black;
    int base = black / 2; /* dunkle Stellen nicht ganz auf Schwarz ziehen */
    int gain = (245 - base) * 256 / span;
    gain = gain < 256 ? 256 : gain > 384 ? 384 : gain;
    uint32_t sum = 0;
    for (int i = 0; i < 256; ++i) {
        lut[i] = px_clip(i < black ? i * base / black : base + ((i - black) * gain >> 8));
        sum += hist[i] * lut[i];
    }
    int mean = total ? (int)(sum / total) : 0, lift = mean < 110 ? (110 - mean) * 2 : 0;
    if (lift > 96) lift = 96;
    for (int i = 0; i < 256; ++i) lut[i] = (uint8_t)(lut[i] + lut[i] * (255 - lut[i]) / 255 * lift / 256);
    for (size_t i = 0; i < n; ++i) luma[i] = lut[luma[i]];
}

/* Farbe um ein Achtel kraeftiger. */
PX_HOT static void px_saturate(uint8_t *vu, size_t n) {
    for (size_t i = 0; i < n; ++i) { int d = vu[i] - 128; vu[i] = px_clip(128 + d + d / 8); }
}

/* Unscharf maskieren mit den vier Nachbarn. Kleine Unterschiede (Rauschen) bleiben, die Aenderung ist begrenzt. */
PX_HOT static void px_sharpen(uint8_t *luma, unsigned w, unsigned h, int strength) {
    static uint8_t above[PX_ENH_WIDTH] PX_ENH_BUF, here[PX_ENH_WIDTH] PX_ENH_BUF;
    if (w > PX_ENH_WIDTH || w < 3 || h < 3) return;
    memcpy(above, luma, w);
    for (unsigned y = 1; y + 1 < h; ++y) {
        uint8_t *row = luma + y * w;
        memcpy(here, row, w);
        for (unsigned x = 1; x + 1 < w; ++x) {
            int d = 4 * here[x] - here[x - 1] - here[x + 1] - above[x] - row[w + x];
            if (d > -12 && d < 12) continue;
            int add = d * strength / 32;
            row[x] = px_clip(here[x] + (add > 32 ? 32 : add < -32 ? -32 : add));
        }
        memcpy(above, here, w);
    }
}
#endif
