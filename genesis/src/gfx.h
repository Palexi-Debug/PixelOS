/* Zeichnen in einen 220x176-RGB565-Puffer. Keine Hardwarezugriffe (auch auf dem PC testbar). */
#ifndef PX_GFX_H
#define PX_GFX_H
#include <stdint.h>

#define PX_W 220
#define PX_H 176
#define PX_RGB(r,g,b) ((uint16_t)((((r)>>3)<<11) | (((g)>>2)<<5) | ((b)>>3)))
#define PX_BG     PX_RGB(8, 12, 16)
#define PX_PANEL  PX_RGB(28, 36, 44)
#define PX_TEXT   PX_RGB(240, 244, 248)
#define PX_DIM    PX_RGB(130, 140, 150)
#define PX_GREEN  px_accent /* Oberflaechenfarbe, waehlbar unter Display */
static const uint16_t px_accents[4] = {PX_RGB(40, 230, 110), PX_RGB(255, 210, 40), PX_RGB(70, 170, 255), PX_RGB(255, 110, 190)};
static uint16_t px_accent = PX_RGB(40, 230, 110);
#define PX_AMBER  PX_RGB(255, 180, 40)
#define PX_RED    PX_RGB(255, 70, 60)

/* 5x7, je Zeile 5 Bit; ASCII 32..90; a..z stehen in px_lower. */
static const uint8_t px_font[59][7] = {
 {0},{4,4,4,4,4,0,4},{10,10,0,0,0,0,0},{10,31,10,10,31,10,0},{4,15,20,14,5,30,4},{24,25,2,4,8,19,3},{8,20,20,8,21,18,13},{4,4,0,0,0,0,0},
 {2,4,8,8,8,4,2},{8,4,2,2,2,4,8},{0,10,4,31,4,10,0},{0,4,4,31,4,4,0},{0,0,0,0,12,4,8},{0,0,0,31,0,0,0},{0,0,0,0,0,12,12},{1,1,2,4,8,16,16},
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{31,2,4,2,1,17,14},{2,6,10,18,31,2,2},{31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},
 {14,17,17,14,17,17,14},{14,17,17,15,1,2,12},{0,12,12,0,12,12,0},{0,12,12,0,12,4,8},{2,4,8,16,8,4,2},{0,0,31,0,31,0,0},{8,4,2,1,2,4,8},{14,17,1,2,4,0,4},
 {14,17,23,21,23,16,14},{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{28,18,17,17,17,18,28},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},
 {17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,17,25,21,19,17,17},{14,17,17,17,17,17,14},
 {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},
 {17,17,10,4,10,17,17},{17,17,17,10,4,4,4},{31,1,2,4,8,16,31},
};

static const uint8_t px_lower[26][7] = {
 {0,0,14,1,15,17,15},{16,16,22,25,17,17,30},{0,0,14,16,16,17,14},{1,1,13,19,17,17,15},{0,0,14,17,31,16,14},{6,9,8,28,8,8,8},{15,17,17,15,1,14,0},
 {16,16,22,25,17,17,17},{4,0,12,4,4,4,14},{2,0,6,2,2,18,12},{16,16,18,20,24,20,18},{12,4,4,4,4,4,14},{0,0,26,21,21,17,17},{0,0,22,25,17,17,17},
 {0,0,14,17,17,17,14},{30,17,17,30,16,16,0},{15,17,17,15,1,1,0},{0,0,22,25,16,16,16},{0,0,14,16,14,1,30},{8,8,28,8,8,9,6},{0,0,17,17,17,19,13},
 {0,0,17,17,17,10,4},{0,0,17,17,21,21,10},{0,0,17,10,4,10,17},{17,17,17,15,1,14,0},{0,0,31,2,4,8,31},
};

#define PX_KEY PX_RGB(255, 0, 255) /* durchsichtig ueber dem Livebild */
typedef uint32_t __attribute__((may_alias)) px_two; /* zwei Pixel */

static void px_rect(uint16_t *fb, int x, int y, int w, int h, uint16_t c) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > PX_W) w = PX_W - x;
    if (y + h > PX_H) h = PX_H - y;
    const px_two two = (px_two)c << 16 | c;
    for (uint16_t *row = fb + y * PX_W + x; h > 0; --h, row += PX_W) { /* zwei Pixel auf einmal */
        uint16_t *p = row;
        int n = w;
        if (n > 0 && ((uintptr_t)p & 2)) { *p++ = c; --n; }
        for (; n > 1; n -= 2, p += 2) *(px_two *)(void *)p = two;
        if (n > 0) *p = c;
    }
}

/* Umlaute in UTF-8 (erstes Byte 0xC3). */
static const struct { uint8_t code, rows[7]; } px_umlaut[] = {
    {0xa4,{10,0,14,1,15,17,15}}, {0xb6,{10,0,14,17,17,17,14}}, {0xbc,{10,0,17,17,17,19,13}},
    {0x9f,{12,18,18,22,17,17,22}},
};

static int px_text_width(const char *s, int scale) {
    int n = 0;
    for (; *s; ++s)
        if (((uint8_t)*s & 0xc0) != 0x80) ++n; /* Folgebytes nicht mitzaehlen */
    return n ? (n * 6 - 1) * scale : 0;
}

static const uint8_t px_open[7] = {14,8,8,8,8,8,14}, px_close[7] = {14,2,2,2,2,2,14}, px_tilde[7] = {0,0,8,21,2,0,0};

static void px_text(uint16_t *fb, int x, int y, const char *s, int scale, uint16_t color) {
    for (; *s; ++s, x += 6 * scale) {
        int c = (uint8_t)*s;
        const uint8_t *special = 0;
        if (c == 0xc3 && s[1]) {
            uint8_t code = (uint8_t)*++s;
            c = '?';
            for (unsigned i = 0; i < sizeof px_umlaut / sizeof px_umlaut[0]; ++i)
                if (px_umlaut[i].code == code) special = px_umlaut[i].rows;
            /* Grosse Umlaute: normaler Buchstabe, Punkte darueber. */
            if (code == 0x84 || code == 0x96 || code == 0x9c) {
                c = code == 0x84 ? 'A' : code == 0x96 ? 'O' : 'U';
                px_rect(fb, x + scale, y - 2 * scale, scale, scale, color);
                px_rect(fb, x + 3 * scale, y - 2 * scale, scale, scale, color);
            }
        }
        if (c == '_') { px_rect(fb, x, y + 6 * scale, 5 * scale, scale, color); continue; }
        const uint8_t *glyph = c >= 'a' && c <= 'z' ? px_lower[c - 'a'] : px_font[(c < 32 || c > 90 ? '?' : c) - 32];
        if (c == '[') glyph = px_open;
        else if (c == ']') glyph = px_close;
        else if (c == '~') glyph = px_tilde;
        if (special) glyph = special;
        int drop = c == 'g' || c == 'p' || c == 'q' || c == 'y' ? 2 : 0; /* Unterlaengen */
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
                if (glyph[row] & (16 >> col))
                    px_rect(fb, x + col * scale, y + (row + drop) * scale, scale, scale, color);
    }
}
#endif
