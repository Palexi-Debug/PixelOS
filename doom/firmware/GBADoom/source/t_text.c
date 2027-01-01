/* t_text.c - see t_text.h */
#include "doomdef.h"
#include "r_draw.h"
#include "v_video.h"
#include "global_data.h"
#include "gba_functions.h"
#include "t_text.h"

/* 5x7, five bits per row, ASCII 32..90 (from PixelOS, genesis/src/gfx.h) */
static const byte t_font[59][7] = {
 {0},{4,4,4,4,4,0,4},{10,10,0,0,0,0,0},{10,31,10,10,31,10,0},{4,15,20,14,5,30,4},{24,25,2,4,8,19,3},{8,20,20,8,21,18,13},{4,4,0,0,0,0,0},
 {2,4,8,8,8,4,2},{8,4,2,2,2,4,8},{0,10,4,31,4,10,0},{0,4,4,31,4,4,0},{0,0,0,0,12,4,8},{0,0,0,31,0,0,0},{0,0,0,0,0,12,12},{1,1,2,4,8,16,16},
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{31,2,4,2,1,17,14},{2,6,10,18,31,2,2},{31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},
 {14,17,17,14,17,17,14},{14,17,17,15,1,2,12},{0,12,12,0,12,12,0},{0,12,12,0,12,4,8},{2,4,8,16,8,4,2},{0,0,31,0,31,0,0},{8,4,2,1,2,4,8},{14,17,1,2,4,0,4},
 {14,17,23,21,23,16,14},{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{28,18,17,17,17,18,28},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},
 {17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,17,25,21,19,17,17},{14,17,17,17,17,17,14},
 {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},
 {17,17,10,4,10,17,17},{17,17,17,10,4,4,4},{31,1,2,4,8,16,31},
};

static byte colours[T_COLOURS];

static byte T_Colour(int c)
{
    static const byte rgb[T_COLOURS][3] = { {255,255,255}, {255,200,60}, {255,60,50}, {190,190,190}, {90,240,90}, {90,130,255}, {48,48,48}, {0,0,0} };

    if (!colours[T_WHITE])
        for (int i = 0; i < T_COLOURS; i++)
            colours[i] = V_NearestColour(rgb[i][0], rgb[i][1], rgb[i][2]);
    return colours[c];
}

void T_Rect(int x, int y, int w, int h, int colour)
{
    const byte c = T_Colour(colour);

    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREENWIDTH) w = SCREENWIDTH - x;
    if (y + h > SCREENHEIGHT) h = SCREENHEIGHT - y;
    if (w <= 0 || h <= 0)
        return;

    if (v_direct && y < ST_TOP_ROW)
    {
        if (y + h > ST_TOP_ROW) h = ST_TOP_ROW - y;
        // every colour pair the rectangle touches, so thin strokes get their own colour
        for (int j = y >> 1; j <= (y + h - 1) >> 1; j++)
            for (int i = x & ~1; i < x + w; i += 2)
                *(unsigned short*)(v_vu + ScreenYToOffset(j) + i) = lut_vu[c];
        for (byte* p = v_y + ScreenYToOffset(y) + x; h; h--, p += SCREENPITCH)
            for (int i = 0; i < w; i++)
                p[i] = lut_y[c];
        return;
    }

    v_touch(y + h);
    for (byte* p = _g->screens[0].data + ScreenYToOffset(y) + x; h; h--, p += SCREENPITCH)
        for (int i = 0; i < w; i++)
            p[i] = c;
}

int T_Width(const char* s, int scale)
{
    int n = 0;

    for (; *s; s++)
        if (((byte)*s & 0xc0) != 0x80)
            n++;
    return n ? (n * 6 - 1) * scale : 0;
}

int T_Fit(const char* s)
{
    return T_Width(s, 2) <= SCREENWIDTH - 4 ? 2 : 1;
}

/* Every dot of the letters, grown by "grow" pixels on each side. */
static void T_Dots(int x, int y, const char* s, int scale, int colour, int grow)
{
    const int size = scale + 2 * grow;

    for (; *s; s++, x += 6 * scale)
    {
        int c = (byte)*s;

        if (c == 0xc3 && s[1])
        {
            const int code = (byte)*++s | 0x20;         /* small and capital letters */

            c = code == 0xa4 ? 'A' : code == 0xb6 ? 'O' : code == 0xbc ? 'U' : '?';
            if (c != '?')
            {
                T_Rect(x + scale - grow, y - 2 * scale - grow, size, size, colour);
                T_Rect(x + 3 * scale - grow, y - 2 * scale - grow, size, size, colour);
            }
        }
        if (c >= 'a' && c <= 'z')
            c -= 32;
        if (c < 32 || c > 90)
            c = '?';

        for (int row = 0; row < 7; row++)
            for (int col = 0; col < 5; col++)
                if (t_font[c - 32][row] & (16 >> col))
                    T_Rect(x + col * scale - grow, y + row * scale - grow, size, size, colour);
    }
}

/* One dot of a palette colour in the status bar (it is always drawn into the palette picture). */
static void T_Dot(int x, int y, byte c)
{
    if ((unsigned)x < SCREENWIDTH && y >= ST_TOP_ROW && y < SCREENHEIGHT)
        ((byte*)_g->screens[0].data)[ScreenYToOffset(y) + x] = c;
}

void T_Plain(int x, int y, const char* s, int scale, int colour)
{
    T_Dots(x, y, s, scale, colour, 0);
}

void T_Draw(int x, int y, const char* s, int scale, int colour)
{
    T_Dots(x, y, s, scale, T_BLACK, 1);
    T_Dots(x, y, s, scale, colour, 0);
}

/* Letters like the ones stamped into DOOM's status bar: lit from above, one palette colour per row. */
void T_Metal(int x, int y, const char* s, const byte ramp[7], int shadow)
{
    T_Dots(x + 1, y + 1, s, 1, shadow, 0);
    for (; *s; s++, x += 6)
    {
        int c = (byte)*s;

        if (c == 0xc3 && s[1])
        {
            const int code = (byte)*++s | 0x20;

            c = code == 0xa4 ? 'A' : code == 0xb6 ? 'O' : 'U';
            T_Dot(x + 1, y - 2, ramp[0]);
            T_Dot(x + 3, y - 2, ramp[0]);
        }
        if (c >= 'a' && c <= 'z')
            c -= 32;
        if (c < 32 || c > 90)
            c = '?';
        for (int row = 0; row < 7; row++)
            for (int col = 0; col < 5; col++)
                if (t_font[c - 32][row] & (16 >> col))
                    T_Dot(x + col, y + row, ramp[row]);
    }
}

/* For lines too long at scale 2: as tall, but the columns are 2,1,2,1,2 pixels wide, so upright strokes stay thick. */
void T_Narrow(int x, int y, const char* s, int colour)
{
    static const byte left[5] = { 0, 2, 3, 5, 6 };

    for (int grow = 1; grow >= 0; grow--)
        for (int i = 0; s[i]; i++)
        {
            int c = (byte)s[i];

            if (c >= 'a' && c <= 'z')
                c -= 32;
            if (c < 32 || c > 90)
                c = '?';
            for (int row = 0; row < 7; row++)
                for (int col = 0; col < 5; col++)
                    if (t_font[c - 32][row] & (16 >> col))
                        T_Rect(x + i * 9 + left[col] - grow, y + row * 2 - grow, 2 - (col & 1) + 2 * grow, 2 + 2 * grow, grow ? T_BLACK : colour);
        }
}

void T_Centre(int y, const char* s, int colour)
{
    const int scale = T_Fit(s);

    T_Draw((SCREENWIDTH - T_Width(s, scale)) / 2, y, s, scale, colour);
}
