/*
 * i_system_jt5295.c - GBADoom's platform layer for the Action kids cameras (Vision and Silvergear).
 *
 * GBADoom keeps everything hardware dependent behind the *_e32 functions declared in i_system_e32.h. They are
 * implemented here, on top of the polled SDK in sdk/.
 *
 * Frame format: the engine renders one palette index per pixel, 220x176, rows BOARD_NV21_PITCH bytes apart: the whole panel, 1:1. The
 * display is fed NV21 planes: luma for every pixel, one V,U pair for 2x2 pixels (taken from the top left one). A level is drawn into the
 * planes directly (see v_video.h); only the status bar and the pages outside a level are palette pictures and converted here.
 */
#include <stdint.h>
#include <string.h>
#include <stdarg.h>
#include <stdio.h>

#include <appotech/soc.h>
#include <appotech/debug.h>
#include <appotech/buttons.h>
#include <appotech/display.h>
#include <appotech/power.h>

#include "doomtype.h"
#include "doomdef.h"
#include "d_event.h"
#include "d_main.h"
#include "v_video.h"
#include "r_main.h"
#include "i_system_e32.h"

#include "plat.h"
#include "plat_input.h"
#include "plat_print.h"
#include "plat_video.h"
#include "messen.h"

/* ------------------------------------------------------------------ framebuffers handed to the engine */

#define FB_BYTES (SCREENPITCH * SCREENHEIGHT)
static unsigned short framebuffer[FB_BYTES / 2u] DOOM_BUFFER;

unsigned short *I_GetBackBuffer(void)  { return framebuffer; }

int  I_GetVideoWidth_e32(void)  { return SCREENWIDTH; }
int  I_GetVideoHeight_e32(void) { return SCREENHEIGHT; }

void I_InitScreen_e32(void)       { }
void I_CreateBackBuffer_e32(void) { }
void I_BlitScreenBmp_e32(void)    { }
void I_CreateWindow_e32(void)     { }
void I_ClearWindow_e32(void)      { memset(framebuffer, 0, sizeof framebuffer); }

/* ------------------------------------------------------------------ palette -> luma / chroma tables */

uint8_t  lut_y[256];
uint16_t lut_vu[256];            /* V in the low byte, U in the high byte (this panel's NV21 is V,U) */
static const byte *lut_source;
static int light_valid;          /* light_y and light_vu fit the palette */

/* Brightness setting: x^1, x^0.87, x^0.75, x^0.65, x^0.56 at 0, 16, .. 256, straight lines in between. Black stays black, white white. */
static int gamma_level;
static const uint16_t gamma_curve[5][17] = {
    { 0, 16, 32, 48, 64, 80, 96, 112, 128, 144, 160, 176, 192, 208, 224, 240, 256 },
    { 0, 23, 42, 60, 77, 93, 109, 125, 140, 155, 170, 185, 199, 214, 228, 242, 256 },
    { 0, 32, 54, 73, 90, 107, 123, 138, 152, 166, 180, 193, 206, 219, 231, 244, 256 },
    { 0, 42, 66, 86, 104, 120, 135, 149, 163, 176, 188, 200, 212, 223, 234, 245, 256 },
    { 0, 54, 80, 100, 118, 133, 148, 161, 173, 185, 196, 207, 218, 228, 237, 246, 256 },
};
static unsigned brighter(unsigned v)
{
    const uint16_t *c = &gamma_curve[gamma_level][v >> 4];
    return c[0] + (((c[1] - c[0]) * (v & 15u)) >> 4);
}
void I_SetGamma_e32(int level)
{
    gamma_level = level < 0 ? 0 : level > 4 ? 4 : level;
    lut_source = 0;
}

static inline uint8_t clamp8(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

void I_SetPallete_e32(const byte *pallete)
{
    if (!pallete) return;
    lut_source = pallete;
    light_valid = 0;
    v_bar_dirty = 2;
    for (unsigned i = 0; i < 256; i++) {
        const int r = brighter(pallete[i * 3 + 0]), g = brighter(pallete[i * 3 + 1]), b = brighter(pallete[i * 3 + 2]);
        /* full-range BT.601 */
        const uint8_t y = clamp8((77 * r + 150 * g + 29 * b) >> 8);
        const uint8_t u = clamp8(128 + ((-43 * r - 85 * g + 128 * b) >> 8));
        const uint8_t v = clamp8(128 + ((128 * r - 107 * g - 21 * b) >> 8));
        lut_y[i] = y;
        lut_vu[i] = (uint16_t)(v | (u << 8));
    }
}

/* Time per frame, measured on the camera: drawing, converting and waiting for the previous picture to leave. */
static uint32_t frame_begin;
void plat_frame_begin(void) { frame_begin = apx_ticks(); }
#if DOOM_STATS
static uint32_t stat_frames, stat_t0, stat_tics, stat_draw, stat_draw_max, stat_convert, stat_wait;
#endif

/* Four pixels at a time: one load, four table look-ups, one store per plane. */
static inline __attribute__((always_inline)) void convert_row(const uint32_t *s, uint32_t *dy, uint32_t *dc)
{
    for (unsigned x = SCREENWIDTH / 4u; x; x--) {
        const uint32_t w = *s++;
        const unsigned a = w & 0xffu, c = (w >> 16) & 0xffu;
        *dy++ = lut_y[a] | (uint32_t)lut_y[(w >> 8) & 0xffu] << 8 | (uint32_t)lut_y[c] << 16 | (uint32_t)lut_y[w >> 24] << 24;
        if (dc) *dc++ = lut_vu[a] | (uint32_t)lut_vu[c] << 16;
    }
}

/* The level view goes to the planes: rows 0..ST_TOP_ROW of the set that is not on its way to the display. */
void I_BeginDirect_e32(void)
{
    if (!light_valid) {
        light_valid = 1;
        for (unsigned i = 0; i < LIGHT_MAPS * 256u; i++) {
            const unsigned c = colormaps[i];
            light_y[i] = lut_y[c];
            light_vu[i] = lut_vu[c];
        }
    }
    v_y = plat_plane_y();
    v_vu = plat_plane_vu();
    v_direct = 1;
}

/* The status bar's colours: one V,U pair covers 2x2 pixels, and letters one pixel wide lost theirs whenever they missed the sampled corner.
 * Here all four count, the bright ones more: the black shadow beside a red letter does not wash it out. Most of the bar is grey and takes the short way. */
static void bar_colours(const byte *s, uint16_t *vu)
{
    for (unsigned x = 0; x < SCREENWIDTH; x += 2, s += 2, vu++) {
        const byte p[4] = { s[0], s[1], s[SCREENPITCH], s[SCREENPITCH + 1] };
        const unsigned first = lut_vu[p[0]];
        if (first == lut_vu[p[1]] && first == lut_vu[p[2]] && first == lut_vu[p[3]]) { *vu = (uint16_t)first; continue; }
        unsigned all = 0, v = 0, u = 0;
        for (unsigned i = 0; i < 4; i++) {
            const unsigned weight = lut_y[p[i]] + 1u, c = lut_vu[p[i]];
            all += weight;
            v += weight * (c & 255u);
            u += weight * (c >> 8);
        }
        *vu = (uint16_t)(v / all | u / all << 8);
    }
}

/* Rows [from,to) of a palette picture into the current planes. */
static void convert(const byte *picture, unsigned from, unsigned to)
{
    const byte *s = picture + from * SCREENPITCH;
    uint8_t *py = plat_plane_y() + from * BOARD_NV21_PITCH, *pvu = plat_plane_vu() + from / 2u * BOARD_NV21_PITCH;

    for (unsigned y = from; y < to; y += 2) {
        convert_row((const uint32_t *)s, (uint32_t *)py, (uint32_t *)pvu);
        convert_row((const uint32_t *)(s + SCREENPITCH), (uint32_t *)(py + BOARD_NV21_PITCH), 0);
        if (y >= ST_TOP_ROW && v_direct) bar_colours(s, (uint16_t *)pvu);
        s += 2 * SCREENPITCH;
        py += 2 * BOARD_NV21_PITCH;
        pvu += BOARD_NV21_PITCH;
    }
}

void I_PrepareMelt_e32(const byte *picture)
{
    convert(picture, v_direct ? ST_TOP_ROW : 0, SCREENHEIGHT);
    plat_wait_shown();              /* the old picture is about to be changed where it is */
    v_bar_dirty = 2;
}

void I_ShowMelt_e32(void)
{
    plat_present_again();
    plat_wait_shown();
}

/* The limiter: a finished picture waits here for its turn. Turns are 1/limit s apart without rounding drift. A picture that is late starts a new
 * count, there is no catching up. The next picture starts right after this one, so its moment in the game is as evenly spaced as its display. */
unsigned plat_fps_limit __attribute__((section(".data")));

static void wait_turn(void)
{
    static uint32_t due, part;
    static unsigned limit;
    if (limit != plat_fps_limit) { limit = plat_fps_limit; due = apx_ticks(); part = 0; }
    if (!limit) return;
    while (!apx_deadline_expired(due)) plat_poll();
    const uint32_t now = apx_ticks();
    if (now - due > 32768u / limit / 4u) { due = now; part = 0; }
    part += 32768u % limit;
    due += 32768u / limit + part / limit;
    part %= limit;
}

void I_FinishUpdate_e32(const byte *srcBuffer, const byte *pallete, const unsigned int width, const unsigned int height)
{
    (void)width; (void)height;
    if (!srcBuffer) return;
    mess_mark(M_LEISTE);
    if (pallete && pallete != lut_source) I_SetPallete_e32(pallete);

#if DOOM_STATS
    const uint32_t t0 = apx_ticks();
#endif
    /* The status bar only when something was drawn there: both plane sets keep it. */
    const unsigned from = v_direct ? ST_TOP_ROW : 0, to = v_bar_dirty ? SCREENHEIGHT : ST_TOP_ROW;
    if (v_bar_dirty) v_bar_dirty--;
    convert(srcBuffer, from, to);
#if DOOM_STATS
    const uint32_t t1 = apx_ticks();
#endif
    mess_mark(M_WARTEN);
    wait_turn();
    plat_present();
    mess_mark(M_SPIEL);
#if DOOM_MESSEN
    mess_frame();
#endif

#if DOOM_STATS
    const uint32_t t2 = apx_ticks(), draw = t0 - frame_begin;
    stat_frames++;
    stat_draw += draw; stat_convert += t1 - t0; stat_wait += t2 - t1;
    if (draw > stat_draw_max) stat_draw_max = draw;
    const uint32_t now = plat_ms();
    if (now - stat_t0 >= 5000u) {
        /* tenths of a millisecond: ticks * 10000 / 32768 */
#define TENTHS(t) ((unsigned)((t) / stat_frames * 625u / 2048u))
        printf("stats: %u fps*10, draw %u (max %u), convert %u, wait %u (0.1 ms)\n", (unsigned)(stat_frames * 10000u / (now - stat_t0)),
               TENTHS(stat_draw), (unsigned)(stat_draw_max * 625u / 2048u), TENTHS(stat_convert), TENTHS(stat_wait));
        stat_frames = stat_draw = stat_draw_max = stat_convert = stat_wait = 0; stat_t0 = now;
    }
#endif
}

/* ------------------------------------------------------------------ time: 35 tics per second from the 32.768 kHz counter */

static volatile unsigned time_resync;
void plat_time_resync(void) { time_resync = 1; }

static uint32_t last, acc;      /* acc: 35ths of the running step, 32768 = a whole one */

/* How much of the running step has passed, 0..65536. */
int I_GetTimeFrac_e32(void)
{
    const uint32_t part = acc + (apx_ticks() - last) * 35u;
    return part >= 32768u ? 65536 : (int)(part * 2u);
}

int I_GetTime_e32(void)
{
    static int tics;
    static uint32_t last_poll;

    const uint32_t now = apx_ticks();
    if (time_resync) { time_resync = 0; last = now; acc = 0; }      /* skip the time a blocking job (printing) took */
    /* Poll the SDK about once a millisecond: USB, buttons (20 ms debounce, wants a poll at least every 5 ms), display DMA. */
    if (now - last_poll >= 33u) { last_poll = now; plat_poll(); }

    acc += (now - last) * 35u;        /* ticks * 35; one tic = 32768 */
    last = now;
    while (acc >= 32768u) { acc -= 32768u; tics++; }
#if DOOM_STATS
    stat_tics = (uint32_t)tics;
#endif
    return tics;
}

/* ------------------------------------------------------------------ input
 *
 * The key mapping is per board (input_action.c, input_silvergear.c): they build a mask of GBADoom's virtual keys and pass it to
 * plat_post_keys(), which posts the events for what changed since the previous call.
 */
static uint16_t keys_prev;

/* Development hook: tools/keys.py writes a bit mask (bit 0 = KEYD_A ... bit 9 = KEYD_SELECT) and the magic word, which makes the
 * game drivable from the host (menus, level start, movement) without touching the camera. Compiled in with DOOM_STATS. */
#if DOOM_STATS
volatile uint32_t doom_host_keys_magic;
volatile uint32_t doom_host_keys;
#define HOST_KEYS_MAGIC 0x5359454bu    /* "KEYS" */
uint16_t plat_host_keys(void)
{
    return doom_host_keys_magic == HOST_KEYS_MAGIC ? (uint16_t)(doom_host_keys & 0x3ffu) : 0;
}
#else
uint16_t plat_host_keys(void) { return 0; }
#endif

void plat_keys_reset(void) { keys_prev = 0; }

void plat_post_keys(uint16_t keys)
{
    const uint16_t changed = keys ^ keys_prev;
    if (!changed) return;
    for (unsigned k = KEYD_A; k <= KEYD_SELECT; k++) {
        if (changed & KBIT(k)) {
            event_t ev;
            ev.type = (keys & KBIT(k)) ? ev_keydown : ev_keyup;
            ev.data1 = (int)k;
            D_PostEvent(&ev);
        }
    }
    keys_prev = keys;
}

void I_StartWServEvents_e32(void) { }
void I_PollWServEvents_e32(void)  { }

/* ------------------------------------------------------------------ errors and exit */

void I_Error(const char *error, ...)
{
    char msg[96];
    va_list ap;
    va_start(ap, error);
    vsnprintf(msg, sizeof msg, error, ap);
    va_end(ap);
    printf("I_Error: %s\n", msg);

    /* Show the message on screen in 3 lines of up to 17 characters. */
    char l[3][18];
    memset(l, 0, sizeof l);
    for (unsigned i = 0; i < 51 && msg[i]; i++) l[i / 17][i % 17] = msg[i];
    plat_status(l[0], l[1][0] ? l[1] : 0, l[2][0] ? l[2] : 0, 1);
    for (;;) plat_poll();      /* never wfi: keeps USB alive so the camera can still be recovered */
}

void I_Quit_e32(void)
{
    for (;;) plat_poll();
}

/* Restart after the last map of the (single map) WAD; the SDK's graceful reboot restarts the image. */
extern void plat_quit(void);
void I_Reboot_console(void)
{
    plat_quit();
    for (;;) plat_poll();
}

/* ------------------------------------------------------------------ zone memory (GBADoom/source/z_zone.c) */
unsigned char doom_zone_storage[256 * 1024] DOOM_BUFFER;
