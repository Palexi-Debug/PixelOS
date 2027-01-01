/* Zeichnet die laufende Figur von PixelOS und schreibt sie als port/claude_sprite.h.
 * gcc -I ../../PixelOS-repo/genesis/src claude_sprite.c -o claude_sprite && ./claude_sprite > ../firmware/port/claude_sprite.h */
#include <stdio.h>
#include <string.h>
#pragma GCC diagnostic ignored "-Wunused-function"
#include "gfx.h"
#include "figure.h"
#define KEY 0x07e1
#define FRAMES 8
static uint16_t f[FRAMES][PX_W * PX_H + 64];
int main(void) {
    int x0 = 999, y0 = 999, x1 = 0, y1 = 0, n = 0; uint16_t pal[16];
    for (int k = 0; k < FRAMES; ++k) {
        for (int i = 0; i < PX_W * PX_H; ++i) f[k][i] = KEY;
        px_actor(f[k], 100, 80, PX_EYES_SHADES, 0, 1, PX_ARMS_DOWN, k);
        for (int i = 0; i < PX_W * PX_H; ++i) if (f[k][i] != KEY) {
            int x = i % PX_W, y = i / PX_W, c = 0;
            if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
            while (c < n && pal[c] != f[k][i]) ++c;
            if (c == n) pal[n++] = f[k][i];
        }
    }
    x1 += (x1 - x0 + 1) & 1;
    printf("/* Erzeugt von tools/claude_sprite.c aus der Figur von PixelOS. Nicht von Hand aendern. */\n#define CLAUDE_W %du\n#define CLAUDE_H %du\n#define CLAUDE_FRAMES %du\n", x1 - x0 + 1, y1 - y0 + 1, FRAMES);
    printf("static const uint8_t claude_colour[][3] = { { 0, 0, 0 }");  /* Y, U, V */
    for (int c = 0; c < n; ++c) {
        double r = (pal[c] >> 11) * 255 / 31, g = ((pal[c] >> 5) & 63) * 255 / 63, b = (pal[c] & 31) * 255 / 31;
        printf(", { %d, %d, %d }", (int)(.299 * r + .587 * g + .114 * b), (int)(128 - .169 * r - .331 * g + .5 * b), (int)(128 + .5 * r - .419 * g - .081 * b));
    }
    printf(" };\nstatic const uint8_t claude_walk[CLAUDE_FRAMES][CLAUDE_W * CLAUDE_H / 4u] = { /* 2 Bit je Punkt */\n");
    if (n > 3 || (x1 - x0 + 1) * (y1 - y0 + 1) % 4) return 1;
    for (int k = 0; k < FRAMES; ++k) {
        printf("{");
        int byte = 0, i = 0;
        for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) {
            int c = 0; uint16_t v = f[k][y * PX_W + x];
            if (v != KEY) { while (pal[c] != v) ++c; ++c; }
            byte |= c << i % 4 * 2;
            if (++i % 4 == 0) { printf("%d,", byte); byte = 0; }
        }
        printf("},\n");
    }
    printf("};\n");
}
