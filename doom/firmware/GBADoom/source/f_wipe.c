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
 *      Mission begin melt/wipe screen special effect.
 *
 *-----------------------------------------------------------------------------
 */

//Most of this code is backported from https://github.com/next-hack/nRF52840Doom


#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "z_zone.h"
#include "doomdef.h"
#include "i_video.h"
#include "v_video.h"
#include "m_random.h"
#include "f_wipe.h"
#include "global_data.h"
#include "i_system_e32.h"

static short wipe_y_lookup[SCREENWIDTH / 2];


#ifdef GBA
    #include <gba.h>
#endif

//
// SCREEN WIPE PACKAGE
//

/* Changed for the JT5295 port: the melt works on the display's planes. The old picture is the one on the display, the new one has been drawn
 * into the other plane set. The old one is melted in place, two pixels wide and two high at a time because of the shared colours. */
extern byte *plat_plane_y(void), *plat_plane_vu(void), *plat_shown_y(void), *plat_shown_vu(void);

static void wipe_slide(unsigned short* old, const unsigned short* new, int y, int dy, int rows)
{
    // what is left of the old picture slides down
    unsigned short* d = old + (rows - 1) * (SCREENPITCH / 2);
    const unsigned short* s = d - dy * (SCREENPITCH / 2);

    for (int j = rows - y - dy; j > 0; j--, d -= SCREENPITCH / 2, s -= SCREENPITCH / 2)
        *d = *s;

    // and uncovers the new one
    s = new + y * (SCREENPITCH / 2);
    d = old + y * (SCREENPITCH / 2);

    for (int j = dy; j; j--, d += SCREENPITCH / 2, s += SCREENPITCH / 2)
        *d = *s;
}

static int wipe_doMelt(int ticks)
{
    boolean done = true;

    while (ticks--)
    {
        for (int i = 0; i < SCREENWIDTH / 2; i++)
        {
            const int y = wipe_y_lookup[i];

            if (y < 0)
            {
                wipe_y_lookup[i]++;
                done = false;
                continue;
            }

            if (y < SCREENHEIGHT)
            {
                int dy = y < 2 ? 2 : y < 32 ? y : 6 + ((y >> 3 & 1) << 1);     // even, and 26 steps as before

                if (y + dy >= SCREENHEIGHT)
                    dy = SCREENHEIGHT - y;

                wipe_slide((unsigned short*)plat_shown_y() + i, (const unsigned short*)plat_plane_y() + i, y, dy, SCREENHEIGHT);
                wipe_slide((unsigned short*)plat_shown_vu() + i, (const unsigned short*)plat_plane_vu() + i, y / 2, dy / 2, SCREENHEIGHT / 2);

                wipe_y_lookup[i] += dy;
                done = false;
            }
        }
    }
    return done;
}

void wipe_initMelt()
{
    // setup initial column positions (y<0 => not ready to scroll yet)
    wipe_y_lookup[0] = -(M_Random() % 16);
    for (int i = 1; i < SCREENWIDTH / 2; i++)
    {
        int r = (M_Random() % 3) - 1;

        wipe_y_lookup[i] = wipe_y_lookup[i - 1] + r;

        if (wipe_y_lookup[i] > 0)
            wipe_y_lookup[i] = 0;
        else if (wipe_y_lookup[i] == -16)
            wipe_y_lookup[i] = -15;
    }
}


int wipe_ScreenWipe(int ticks)
{
    // do a piece of wipe-in
    return wipe_doMelt(ticks);
}
