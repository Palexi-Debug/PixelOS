/*
 * plat.c - polling, frame planes and the boot/error text screen.
 *
 * The display takes NV21 planes by DMA (apx_display_blit_nv21): a luma plane and an interleaved V,U plane, 32-byte
 * aligned, pitch BOARD_NV21_PITCH (224 on the Action, 320 on the Silvergear). Two plane sets are used alternately so the engine can start the next frame while the previous
 * one is still being sent. The engine's 8-bit palette frame is turned into planes in i_system_jt5295.c.
 */
#include <stdio.h>
#include <string.h>

#include <appotech/soc.h>
#include <appotech/debug.h>
#include <appotech/battery.h>
extern void apx_battery_defer_conversion(void);   /* sdk/src/battery.c */
#include <appotech/buttons.h>
#include <appotech/display.h>

#include "plat.h"
#include "plat_video.h"
#include "claude_sprite.h"
#include "messen.h"

#define PITCH   BOARD_NV21_PITCH
#define ROWS    BOARD_LCD_HEIGHT

/* The two planes of a set follow each other: a wall column then meets each set of the data cache (8 KB, 2 ways of 16-byte lines) at most twice. With both
 * luma planes first, brightness and colour of the same column pushed each other out. */
static struct { uint8_t y[PITCH * ROWS], vu[PITCH * ROWS / 2u]; } plane[2] DOOM_BUFFER;
static unsigned cur;

/* ------------------------------------------------------------------ polling */

int plat_key_burst __attribute__((section(".data"))) = 1;        /* sim/orsim -lock switches it off: its clock stands still inside plat_poll() */

#if DOOM_MESSEN
static void poll_all(void);
void plat_poll(void) { mess_poll_begin(); poll_all(); mess_poll_end(); }
static void poll_all(void)
#else
void plat_poll(void)
#endif
{
    apx_debug_poll();
    /* A key measurement takes three calls with a pause between them (select, start, collect: 0.15 ms). After a gap, that is while drawing, do it in one
     * go: one step per call took longer than a short press when pictures were slow. */
    static uint32_t polled_at;
    const uint32_t before = apx_ticks(), gap = before - polled_at;
    do apx_buttons_poll(); while (plat_key_burst && gap >= 164u && apx_ticks() - before < 6u);
    polled_at = apx_ticks();
    /* A battery reading takes a few conversions in a row. Do them in one go (0.3 ms, ten times a second), so the keys never find the ADC busy. */
    static uint32_t battery_at;
    if (apx_ticks() - battery_at >= 3277u) {
        battery_at = apx_ticks();
        for (unsigned i = 0; i < 40u; i++) apx_battery_poll();
        apx_battery_defer_conversion();   /* still not done: drop it, the keys come first */
    }
    apx_display_poll();
    apx_maintenance();           /* watchdog feed + the SDK audio poll */
}

/* 0..5, or -1 while unknown; +8 on the cable. The last good level is kept, a single bad reading is no "unknown". */
int plat_battery(void)
{
    static int level = -1;
    struct apx_battery_info b;
    apx_battery_get_info(&b);
    if (b.initialized && b.valid && b.level <= 5) level = (int)b.level;
    return level < 0 ? level : level + (b.external_power ? 8 : 0);
}

uint32_t plat_ms(void)
{
    /* 32768 Hz ticks -> ms without a divide: x * 1000 / 32768 = x * 125 / 4096 */
    const uint32_t t = apx_ticks();
    return (t >> 12) * 125u + (((t & 4095u) * 125u) >> 12);
}

/* ------------------------------------------------------------------ frame planes */

uint8_t *plat_plane_y(void)  { return plane[cur].y; }
uint8_t *plat_plane_vu(void) { return plane[cur].vu; }
/* The set that was sent last: on the display, or still on its way there (plat_wait_shown). */
uint8_t *plat_shown_y(void)  { return plane[cur ^ 1u].y; }
uint8_t *plat_shown_vu(void) { return plane[cur ^ 1u].vu; }

void plat_wait_shown(void)
{
    const uint32_t t0 = apx_ticks();
    while (apx_display_status() == APX_DISPLAY_BUSY && !apx_deadline_expired(t0 + 3277u)) plat_poll();
}

void plat_display_init(void)
{
    while (apx_display_status() != APX_DISPLAY_READY) {
        plat_poll();
        if (apx_display_status() == APX_DISPLAY_ERROR) { printf("display init failed\n"); break; }
    }
    plat_display_clear();
}

void plat_display_clear(void)
{
    for (unsigned i = 0; i < 2; i++) {
        memset(plane[i].y, 0, sizeof plane[i].y);
        memset(plane[i].vu, 128, sizeof plane[i].vu);
    }
}

/* Queue the current plane set and switch to the other one. Waits (polling) while the previous DMA is still running. */
int plat_present(void)
{
#if DOOM_MESSEN
    if (mess_no_present) { cur ^= 1u; return 1; }
#endif
    uint32_t t0 = apx_ticks();
    while (apx_display_blit_nv21(0, 0, BOARD_LCD_WIDTH, BOARD_LCD_HEIGHT, plane[cur].y, plane[cur].vu, PITCH) != 0) {
        plat_poll();
        if (apx_deadline_expired(t0 + 3277u)) {    /* 100 ms: drop the frame rather than hang */
            if (apx_display_status() == APX_DISPLAY_ERROR) apx_display_init();
            return 0;
        }
    }
    cur ^= 1u;
    /* Queued is not sent: every apx_display_poll() gives the display one of eight commands, the ninth starts the DMA. Do that here (0.3 ms), so the
     * transfer (11.7 ms) runs beside the next picture. Left to the next plat_present(), it cost its full time in every picture. */
    const uint32_t sent = apx_display_dma_transfers();
    for (unsigned i = 0; i < 16u && apx_display_dma_transfers() == sent; i++) apx_display_poll();
    return 1;
}

/* The set sent last once more, after it has been changed. */
void plat_present_again(void)
{
    cur ^= 1u;
    if (!plat_present()) cur ^= 1u;
}

/* ------------------------------------------------------------------ text screen */

/* 5x7 glyphs, column-major, bit 0 = top row. ASCII 0x20..0x5A, lower case is folded to upper case. */
static const uint8_t font[59][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},{0x00,0x56,0x36,0x00,0x00},
    {0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},
};

/* Draw at 2x scale into the current luma plane. colour: luma value (255 white, 0 black). */
static void draw_text(unsigned x, unsigned y, const char *s, uint8_t colour)
{
    uint8_t *p = plane[cur].y;
    for (; *s; s++, x += 12) {
        unsigned c = (unsigned char)*s;
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c < 0x20 || c > 0x5A) c = '?';
        const uint8_t *g = font[c - 0x20];
        for (unsigned col = 0; col < 5; col++)
            for (unsigned row = 0; row < 7; row++)
                if (g[col] & (1u << row))
                    for (unsigned dy = 0; dy < 2; dy++)
                        for (unsigned dx = 0; dx < 2; dx++) {
                            unsigned px = x + col * 2 + dx, py = y + row * 2 + dy;
                            if (px < BOARD_LCD_WIDTH && py < ROWS) p[py * PITCH + px] = colour;
                        }
    }
}

void plat_status(const char *l1, const char *l2, const char *l3, int error)
{
    memset(plane[cur].y, error ? 0x30 : 0, PITCH * ROWS);
    memset(plane[cur].vu, 128, PITCH * ROWS / 2u);
    if (error) {               /* red-ish tint for errors: V high, U low */
        for (unsigned i = 0; i < PITCH * ROWS / 2u; i += 2) { plane[cur].vu[i] = 200; plane[cur].vu[i + 1] = 100; }
    }
    const char *lines[3] = { l1, l2, l3 };
    for (unsigned i = 0; i < 3; i++)
        if (lines[i]) draw_text(BOARD_TEXT_X, BOARD_TEXT_Y + i * BOARD_TEXT_STEP, lines[i], 255);
    plat_present();
}

/* The loading picture: DOOM in red, and PixelOS's Claude walks along the bar (port/claude_sprite.h). */
static int loading;
static const char *loading_what;

static void fill(unsigned x, unsigned y, unsigned w, unsigned h, const uint8_t c[3])
{
    for (unsigned r = y; r < y + h; r++) {
        memset(plane[cur].y + r * PITCH + x, c[0], w);
        for (unsigned i = x & ~1u; !(r & 1u) && i < x + w; i += 2) {
            plane[cur].vu[r / 2u * PITCH + i] = c[2];
            plane[cur].vu[r / 2u * PITCH + i + 1u] = c[1];
        }
    }
}

static void big_text(unsigned x, unsigned y, const char *s, unsigned scale, const uint8_t c[3])
{
    for (; *s; s++, x += 6 * scale)
        for (unsigned col = 0; col < 5; col++)
            for (unsigned row = 0; row < 7; row++)
                if (font[*s - 0x20][col] & (1u << row)) fill(x + col * scale, y + row * scale, scale, scale, c);
}

/* x0 even */
static void draw_claude(unsigned x0, unsigned y0, unsigned frame)
{
    const uint8_t *p = claude_walk[frame % CLAUDE_FRAMES];
    for (unsigned y = 0, i = 0; y < CLAUDE_H; y++)
        for (unsigned x = 0; x < CLAUDE_W; x++, i++) {
            const unsigned colour = p[i >> 2] >> (i & 3u) * 2u & 3u;
            if (!colour || x0 + x >= BOARD_LCD_WIDTH) continue;
            const uint8_t *c = claude_colour[colour];
            plane[cur].y[(y0 + y) * PITCH + x0 + x] = c[0];
            uint8_t *vu = &plane[cur].vu[(y0 + y) / 2u * PITCH + ((x0 + x) & ~1u)];
            if (!((x | (y0 + y)) & 1u) || vu[0] == 128) { vu[0] = c[2]; vu[1] = c[1]; }
        }
}

static void draw_loading(unsigned percent)
{
    static const uint8_t red[3] = { 76, 98, 226 }, amber[3] = { 168, 48, 178 }, dark[3] = { 45, 128, 128 }, grey[3] = { 190, 128, 128 };
    const unsigned left = 20u, width = 180u, floor = 140u;
    static unsigned step;

    memset(plane[cur].y, 16, PITCH * ROWS);
    memset(plane[cur].vu, 128, PITCH * ROWS / 2u);
    big_text(42, 24, "DOOM", 6, red);
    fill(42, 74, 136, 2, amber);
    fill(left, floor, width, 8, dark);
    fill(left, floor, 2u + (percent * (width - 2u) / 100u & ~1u), 8, amber);
    draw_text((BOARD_LCD_WIDTH - (unsigned)strlen(loading_what) * 12u) / 2u, 156, loading_what, grey[0]);

    const unsigned x0 = (left + percent * (width - CLAUDE_W) / 100u) & ~1u, y0 = floor - CLAUDE_H;
    draw_claude(x0, y0, step++ / 2u);
    plat_present();
    plat_wait_shown();   /* the card is read next: not beside the transfer */
}

void plat_loading(const char *what)
{
    loading = what != 0;
    loading_what = what;
    if (loading) draw_loading(0);
}

void plat_progress(unsigned percent)
{
    if (percent > 100) percent = 100;
    if (loading) draw_loading(percent);
}

/* Going back: Claude walks home to PixelOS, in its colours. part: 0..100 of the way. */
void plat_draw_home(unsigned part)
{
    static const uint8_t ground[3] = { 12, 130, 126 }, green[3] = { 159, 100, 43 }, grass[3] = { 70, 112, 90 }, wall[3] = { 178, 96, 150 },
        roof[3] = { 98, 105, 220 }, door[3] = { 50, 118, 150 }, light[3] = { 225, 50, 145 }, grey[3] = { 45, 128, 128 };
    const unsigned floor = 130u, house = 164u;

    memset(plane[cur].y, ground[0], PITCH * ROWS);
    for (unsigned i = 0; i < PITCH * ROWS / 2u; i += 2) { plane[cur].vu[i] = ground[2]; plane[cur].vu[i + 1u] = ground[1]; }
    big_text(26, 18, "PIXELOS", 4, green);
    draw_text(26, 54, "BIS BALD, DOOM", 190);

    for (unsigned i = 0; i < 16u; i++) fill(house - 4u + i * 3u / 2u & ~1u, floor - 33u - i, (52u - i * 3u) & ~1u, 1, roof);
    fill(house, floor - 32u, 44, 32, wall);
    fill(house + 6u, floor - 20u, 12, 20, door);
    fill(house + 26u, floor - 24u, 12, 12, light);
    fill(house + 31u, floor - 24u, 2, 12, wall);
    fill(0, floor, BOARD_LCD_WIDTH, 4, grass);
    for (unsigned x = 6; x < BOARD_LCD_WIDTH; x += 26u) fill(x, floor - 2u, 2, 2, grass);

    for (unsigned i = 0; i < 14u; i++) fill(10u + i * 14u, 152, 12, 6, i * 100u < part * 14u ? green : grey);
    if (part) draw_claude(part * (house - CLAUDE_W - 2u) / 100u & ~1u, floor - CLAUDE_H, part / 5u);
}

/* ------------------------------------------------------------------ message box over the game frame */

void plat_overlay_show(const char *l1, const char *l2, int percent)
{
    const unsigned bw = 264u, bh = 72u;
    const unsigned bx = ((BOARD_LCD_WIDTH - bw) / 2u) & ~1u, by = ((BOARD_LCD_HEIGHT - bh) / 2u) & ~1u;
    uint8_t *y = plane[cur].y, *vu = plane[cur].vu;

    for (unsigned r = by; r < by + bh; r++) {
        const int border_row = (r < by + 2u || r >= by + bh - 2u);
        memset(y + r * PITCH + bx, border_row ? 255 : 0x10, bw);
        if (!border_row) {
            y[r * PITCH + bx] = y[r * PITCH + bx + 1] = 255;
            y[r * PITCH + bx + bw - 1u] = y[r * PITCH + bx + bw - 2u] = 255;
        }
    }
    for (unsigned r = by / 2u; r < (by + bh) / 2u; r++) memset(vu + r * PITCH + bx, 128, bw);   /* neutral chroma */

    if (l1) draw_text(bx + 12u, by + 10u, l1, 255);
    if (l2) draw_text(bx + 12u, by + 30u, l2, 200);
    if (percent >= 0) {
        if (percent > 100) percent = 100;
        const unsigned x0 = bx + 12u, w = bw - 24u, y0 = by + 54u, h = 9u;
        for (unsigned r = y0; r < y0 + h; r++)
            for (unsigned x = x0; x < x0 + w; x++) {
                const int edge = (r == y0 || r == y0 + h - 1u || x == x0 || x == x0 + w - 1u);
                y[r * PITCH + x] = (edge || (x - x0 - 1u) < (unsigned)percent * (w - 2u) / 100u) ? 255 : 0x10;
            }
    }
    if (plat_present()) {           /* the set that was just shown becomes the base of the next redraw */
        memcpy(plane[cur].y, plane[cur ^ 1u].y, sizeof plane[0].y);
        memcpy(plane[cur].vu, plane[cur ^ 1u].vu, sizeof plane[0].vu);
    }
}
