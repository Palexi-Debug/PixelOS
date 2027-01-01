/* Emacs style mode select   -*- C++ -*-
 *-----------------------------------------------------------------------------
 *
 *
 *  PrBoom: a Doom port merged with LxDoom and LSDLDoom
 *  based on BOOM, a modified and improved DOOM engine
 *  Copyright (C) 1999 by
 *  id Software, Chi Hoang, Lee Killough, Jim Flynn, Rand Phares, Ty Halderman
 *  Copyright (C) 1999-2000 by
 *  Jess Haas, Nicolas Kalkhof, Colin Phipps, Florian Schulze
 *  Copyright 2005, 2006 by
 *  Florian Schulze, Colin Phipps, Neil Stevens, Andrey Budko
 *
 *  This program is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU General Public License
 *  as published by the Free Software Foundation; either version 2
 *  of the License, or (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
 *  02111-1307, USA.
 *
 * DESCRIPTION:
 *  Gamma correction LUT stuff.
 *  Color range translation support
 *  Functions to draw patches (by post) directly to screen.
 *  Functions to blit a block to the screen.
 *
 *-----------------------------------------------------------------------------
 */

#include "doomdef.h"
#include "r_main.h"
#include "r_draw.h"
#include "m_bbox.h"
#include "w_wad.h"   /* needed for color translation lump lookup */
#include "v_video.h"
#include "i_video.h"
#include "lprintf.h"

#include "global_data.h"
#include "gba_functions.h"
#include "i_system_e32.h"

/*
 * V_DrawBackground tiles a 64x64 patch over the entire screen, providing the
 * background for the Help and Setup screens, and plot text betwen levels.
 * cphipps - used to have M_DrawBackground, but that was used the framebuffer
 * directly, so this is my code from the equivalent function in f_finale.c
 */
void V_DrawBackground(const char* flatname)
{
    /* erase the entire screen to a tiled background */
    const byte *src;
    int         lump;

    byte *dest = _g->screens[0].data;

    // killough 4/17/98:
    src = W_CacheLumpNum(lump = _g->firstflat + R_FlatNumForName(flatname));

    v_touch(SCREENHEIGHT);

    for(unsigned int y = 0; y < SCREENHEIGHT; y++)
        for(unsigned int x = 0; x < SCREENWIDTH; x+=64)
            memcpy(&dest[ScreenYToOffset(y) + x], &src[(y&63) * 64], SCREENWIDTH-x < 64 ? SCREENWIDTH-x : 64);
}



/*
 * V_DrawPatch - a patch in 320x200 coordinates, scaled to the screen.
 *
 * Changed for the JT5295 port: 320 columns do not fit 220, and leaving out every third one makes the menu text and the small numbers
 * unreadable. Every screen column is mixed from the two patch columns it covers instead, and the mixed colour is looked up in the palette.
 */
unsigned char v_bar_dirty = 2;

byte v_direct;
byte *v_y, *v_vu;
byte light_y[LIGHT_MAPS * 256] __attribute__((section(".doom_buffer"), aligned(32)));
unsigned short light_vu[LIGHT_MAPS * 256] __attribute__((section(".doom_buffer"), aligned(32)));

void V_Put(int x, int y, int c)
{
    const int row = ScreenYToOffset(y);

    if (v_direct && y < ST_TOP_ROW)
    {
        v_y[row + x] = lut_y[c];
        if (!((x | y) & 1))
            *(unsigned short*)(v_vu + (row >> 1) + x) = lut_vu[c];
    }
    else
        _g->screens[0].data[row + x] = c;
}

/* Palette entries as 8 bits per channel with two spare bits each, so four parts of them can be added without spilling over. */
static unsigned int palette_rgb[256];
/* Nearest palette entry for 5 bits per channel, filled when first asked for. */
static byte* nearest_store;              /* 32 KB in the scratch memory, 0 = not looked up yet */

static void V_InitMix(void)
{
    const byte* pal = W_CacheLumpName("PLAYPAL");

    for (int i = 0; i < 256; i++)
        palette_rgb[i] = (pal[i*3] << 20) | (pal[i*3+1] << 10) | pal[i*3+2];
}

static unsigned int V_Nearest(unsigned int key)
{
    const int r = (key >> 10) << 3, g = ((key >> 5) & 31) << 3, b = (key & 31) << 3;
    int best = INT_MAX, found = 0;

    for (int i = 1; i < 256; i++)           /* entry 0 is black, and so is 247 */
    {
        const unsigned int c = palette_rgb[i];
        const int dr = (int)(c >> 20) - r - 4, dg = (int)((c >> 10) & 255) - g - 4, db = (int)(c & 255) - b - 4;
        const int d = dr*dr*3 + dg*dg*6 + db*db;

        if (d < best) { best = d; found = i; }
    }

    return found;
}

/* The palette entry closest to a colour. */
unsigned int V_NearestColour(int r, int g, int b)
{
    if (!palette_rgb[4])
        V_InitMix();
    return V_Nearest(((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));
}

/* a and b mixed, w quarters of b. */
static inline unsigned int V_Mix(unsigned int a, unsigned int b, unsigned int w)
{
    if (a == b || !w) return a;
    if (w == 4) return b;

    const unsigned int c = palette_rgb[a] * (4 - w) + palette_rgb[b] * w;
    const unsigned int key = ((c >> 15) & 0x7c00) | ((c >> 10) & 0x3e0) | ((c >> 5) & 31);
    const unsigned int hit = nearest_store[key];

    return hit ? hit : (nearest_store[key] = V_Nearest(key));
}

#define PATCH_ROWS 200
#define CLEAR 0xffff            /* no pixel */

/* The same straight into the display picture. The colours are mixed there as brightness and V,U: no search for a palette entry (searching anew in
 * every picture took the menu in a level down to 9 pictures per second, too slow even for the keys), and edges mix with the picture below. */
static void V_MixDirect(int x, int y, unsigned int a, unsigned int b, unsigned int w)
{
    const int row = ScreenYToOffset(y);
    byte* const py = v_y + row + x;

    *py = ((a == CLEAR ? *py : lut_y[a]) * (4 - w) + (b == CLEAR ? *py : lut_y[b]) * w) / 4;
    if ((x | y) & 1)
        return;

    unsigned short* const pvu = (unsigned short*)(v_vu + (row >> 1) + x);
    const unsigned int ca = a == CLEAR ? *pvu : lut_vu[a], cb = b == CLEAR ? *pvu : lut_vu[b];

    *pvu = ((ca & 255) * (4 - w) + (cb & 255) * w) / 4 | (((ca >> 8) * (4 - w) + (cb >> 8) * w) / 4) << 8;
}

static void V_UnpackColumn(unsigned short* out, const patch_t* patch, int col, int rows)
{
    for (int i = 0; i < rows; i++)
        out[i] = CLEAR;

    if (col >= patch->width)
        return;

    const column_t* column = (const column_t *)((const byte*)patch + patch->columnofs[col]);

    while (column->topdelta != 0xff)
    {
        const byte* source = (const byte*)column + 3;

        for (int i = 0; i < column->length && column->topdelta + i < rows; i++)
            out[column->topdelta + i] = source[i];

        column = (const column_t *)((const byte *)column + column->length + 4);
    }
}

void V_DrawPatch(int x, int y, int scrn, const patch_t* patch)
{
    static unsigned short unpacked[2][PATCH_ROWS];
    int have[2] = { -1, -1 };

    if (!palette_rgb[4])
        V_InitMix();
    nearest_store = V_Scratch(SCRATCH_PAGES);

    y -= patch->topoffset;
    x -= patch->leftoffset;

    const int DX  = (SCREENWIDTH<<FRACBITS) / 320;
    const int DXI = (320<<FRACBITS) / SCREENWIDTH;
    const int DY  = ((SCREENHEIGHT<<FRACBITS)+(FRACUNIT-1)) / 200;
    const int DYI = (200<<FRACBITS) / SCREENHEIGHT;

    const int rows = patch->height < PATCH_ROWS ? patch->height : PATCH_ROWS;
    const int left = (x * DX) >> FRACBITS;
    int right = ((x + patch->width) * DX) >> FRACBITS;
    int top = (y * DY) >> FRACBITS;
    int bottom = ((y + rows) * DY) >> FRACBITS;

    if (right > SCREENWIDTH) right = SCREENWIDTH;
    if (top < 0) top = 0;
    if (bottom > SCREENHEIGHT) bottom = SCREENHEIGHT;

    v_touch(bottom);

    for (int dc_x = left < 0 ? 0 : left; dc_x < right; dc_x++)
    {
        const int pos = (dc_x - left) * DXI;
        const int col = pos >> FRACBITS;
        const int part = (pos & 0xffff) >> 8;                   /* how far into the first column, of 256 */
        const int first = 256 - part, second = part + 116 > 256 ? 256 : part + 116;     /* 320/220 = 372/256 */
        const unsigned int w = (second * 4 + (first + second) / 2) / (first + second);
        const unsigned short *a, *b;

        if (have[col & 1] != col) { V_UnpackColumn(unpacked[col & 1], patch, col, rows); have[col & 1] = col; }
        if (have[~col & 1] != col + 1) { V_UnpackColumn(unpacked[~col & 1], patch, col + 1, rows); have[~col & 1] = col + 1; }
        a = unpacked[col & 1];
        b = unpacked[~col & 1];

        byte* dest = _g->screens[scrn].data + ScreenYToOffset(top) + dc_x;

        for (int dy = top, sy = top * DYI - (y << FRACBITS); dy < bottom; dy++, sy += DYI, dest += SCREENPITCH)
        {
            const int row = sy < 0 ? 0 : sy >> FRACBITS;

            if (row >= rows)
                break;

            const unsigned int pa = a[row], pb = b[row];

            if (pa == CLEAR && pb == CLEAR)
                continue;

            if (v_direct && dy < ST_TOP_ROW)
            {
                V_MixDirect(dc_x, dy, pa, pb, w);
                continue;
            }
            *dest = V_Mix(pa == CLEAR ? *dest : pa, pb == CLEAR ? *dest : pb, w);
        }
    }
}


// CPhipps - some simple, useful wrappers for that function, for drawing patches from wads

// CPhipps - GNU C only suppresses generating a copy of a function if it is
// static inline; other compilers have different behaviour.
// This inline is _only_ for the function below

void V_DrawNumPatch(int x, int y, int scrn, int lump,
         int cm, enum patch_translation_e flags)
{
    V_DrawPatch(x, y, scrn, W_CacheLumpNum(lump));
}

//
// V_SetPalette
//
// CPhipps - New function to set the palette to palette number pal.
// Handles loading of PLAYPAL and calls I_SetPalette

void V_SetPalette(int pal)
{
	I_SetPalette(pal);
}

/* Changed for the JT5295 port: the brightness setting. It used to pick another PLAYPAL, but the trimmed WAD has only one more, and the walls
 * became brighter on top while the floors did not. Now it is a curve over all colours (port/i_system_jt5295.c). */
void V_SetPalLump(int index)
{
    _g->pallete_lump = W_CacheLumpName("PLAYPAL");
    I_SetGamma_e32(index);
}

//
// V_FillRect
//
// CPhipps - New function to fill a rectangle with a given colour
void V_FillRect(int x, int y, int width, int height, byte colour)
{
    byte* dest = _g->screens[0].data + ScreenYToOffset(y) + x;

    if (v_direct)
    {
        for (int j = y; j < y + height && j < ST_TOP_ROW; j++)
            for (int i = x; i < x + width; i++)
                V_Put(i, j, colour);
        return;
    }

    v_touch(y + height);

    while (height--)
    {
        memset(dest, colour, width);
        dest += SCREENPITCH;
    }
}



static void V_PlotPixel(int x, int y, int color)
{
    V_Put(x, y, color);
}

//
// WRAP_V_DrawLine()
//
// Draw a line in the frame buffer.
// Classic Bresenham w/ whatever optimizations needed for speed
//
// Passed the frame coordinates of line, and the color to be drawn
// Returns nothing
//
void V_DrawLine(fline_t* fl, int color)
{
    int x0 = fl->a.x;
    int x1 = fl->b.x;

    int y0 = fl->a.y;
    int y1 = fl->b.y;

    int dx =  D_abs(x1-x0);
    int sx = x0<x1 ? 1 : -1;

    int dy = -D_abs(y1-y0);
    int sy = y0<y1 ? 1 : -1;

    int err = dx + dy;

    while(true)
    {
        V_PlotPixel(x0, y0, color);

        if (x0==x1 && y0==y1)
            break;

        int e2 = 2*err;

        if (e2 >= dy)
        {
            err += dy;
            x0 += sx;
        }

        if (e2 <= dx)
        {
            err += dx;
            y0 += sy;
        }
    }
}
