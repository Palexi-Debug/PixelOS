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
 *      Status bar code.
 *      Does the face/direction indicator animatin.
 *      Does palette indicators as well (red pain/berserk, bright pickup)
 *
 *-----------------------------------------------------------------------------*/

#include "doomdef.h"
#include "doomstat.h"
#include "m_random.h"
#include "i_video.h"
#include "w_wad.h"
#include "st_stuff.h"
#include "st_lib.h"
#include "r_main.h"
#include "am_map.h"
#include "s_sound.h"
#include "sounds.h"
#include "dstrings.h"
#include "r_draw.h"

#include "global_data.h"
#include "t_text.h"

#include "gba_functions.h"

//
// STATUS BAR CODE
//

static void ST_Stop(void);

// Respond to keyboard input events,
//  intercept cheats.
boolean ST_Responder(const event_t *ev)
{
  // Filter automap on/off.
  if (ev->type == ev_keyup && (ev->data1 & 0xffff0000) == AM_MSGHEADER)
    {
      switch(ev->data1)
        {
        case AM_MSGENTERED:
          break;

        case AM_MSGEXITED:
          break;
        }
    }

  return false;
}

static int ST_calcPainOffset(void)
{
  static int lastcalc;
  static int oldhealth = -1;
  int health = _g->player.health > 100 ? 100 : _g->player.health;

  if (health != oldhealth)
    {
      lastcalc = ST_FACESTRIDE * (((100 - health) * ST_NUMPAINFACES) / 101);
      oldhealth = health;
    }
  return lastcalc;
}

//
// This is a not-very-pretty routine which handles
//  the face states and their timing.
// the precedence of expressions is:
//  dead > evil grin > turned head > straight ahead
//

static void ST_updateFaceWidget(void)
{
    int         i;
	angle_t     badguyangle;
	angle_t     diffang;
    static int  lastattackdown = -1;
    static int  priority = 0;
    boolean     doevilgrin;

    if (priority < 10)
    {
        // dead
        if (!_g->player.health)
        {
            priority = 9;
            _g->st_faceindex = ST_DEADFACE;
            _g->st_facecount = 1;
        }
    }

    if (priority < 9)
    {
        if (_g->player.bonuscount)
        {
            // picking up bonus
            doevilgrin = false;

            for (i=0;i<NUMWEAPONS;i++)
            {
                if (_g->oldweaponsowned[i] != _g->player.weaponowned[i])
                {
                    doevilgrin = true;
                    _g->oldweaponsowned[i] = _g->player.weaponowned[i];
                }
            }
            if (doevilgrin)
            {
                // evil grin if just picked up weapon
                priority = 8;
                _g->st_facecount = ST_EVILGRINCOUNT;
                _g->st_faceindex = ST_calcPainOffset() + ST_EVILGRINOFFSET;
            }
        }

    }
	
	//Restore the face looking at enemies direction in this SVN... Cause it's handy! ~Kippykip
	if (priority < 8)
    {
        if (_g->player.damagecount && _g->player.attacker && _g->player.attacker != _g->player.mo)
		{
			// being attacked
			priority = 7;

			// haleyjd 10/12/03: classic DOOM problem of missing OUCH face
			// was due to inversion of this test:
			// if(plyr->health - st_oldhealth > ST_MUCHPAIN)
            if(_g->st_oldhealth - _g->player.health > ST_MUCHPAIN)
			{
				_g->st_facecount = ST_TURNCOUNT;
				_g->st_faceindex = ST_calcPainOffset() + ST_OUCHOFFSET;
			}
			else
			{
                badguyangle = R_PointToAngle2(_g->player.mo->x,
                _g->player.mo->y,
                _g->player.attacker->x,
                _g->player.attacker->y);

                if (badguyangle > _g->player.mo->angle)
				{
					// whether right or left
                    diffang = badguyangle - _g->player.mo->angle;
					i = diffang > ANG180;
				}
				else
				{
					// whether left or right
                    diffang = _g->player.mo->angle - badguyangle;
					i = diffang <= ANG180;
				} // confusing, aint it?


				_g->st_facecount = ST_TURNCOUNT;
				_g->st_faceindex = ST_calcPainOffset();

				if (diffang < ANG45)
				{
					// head-on
					_g->st_faceindex += ST_RAMPAGEOFFSET;
				}
				else if (i)
				{
					// turn face right
					_g->st_faceindex += ST_TURNOFFSET;
				}
				else
				{
					// turn face left
					_g->st_faceindex += ST_TURNOFFSET+1;
				}
			}
		}
    }

    if (priority < 7)
    {
        if (_g->player.damagecount)
        {
            // haleyjd 10/12/03: classic DOOM problem of missing OUCH face
            // was due to inversion of this test:
            // if(plyr->health - st_oldhealth > ST_MUCHPAIN)
            if(_g->st_oldhealth - _g->player.health > ST_MUCHPAIN)
            {
                priority = 7;
                _g->st_facecount = ST_TURNCOUNT;
                _g->st_faceindex = ST_calcPainOffset() + ST_OUCHOFFSET;
            }
            else
            {
                priority = 6;
                _g->st_facecount = ST_TURNCOUNT;
                _g->st_faceindex = ST_calcPainOffset() + ST_RAMPAGEOFFSET;
            }

        }
    }

    if (priority < 6)
    {
        // rapid firing
        if (_g->player.attackdown)
        {
            if (lastattackdown==-1)
                lastattackdown = ST_RAMPAGEDELAY;
            else if (!--lastattackdown)
            {
                priority = 5;
                _g->st_faceindex = ST_calcPainOffset() + ST_RAMPAGEOFFSET;
                _g->st_facecount = 1;
                lastattackdown = 1;
            }
        }
        else
            lastattackdown = -1;

    }

    if (priority < 5)
    {
        // invulnerability
        if ((_g->player.cheats & CF_GODMODE)
                || _g->player.powers[pw_invulnerability])
        {
            priority = 4;

            _g->st_faceindex = ST_GODFACE;
            _g->st_facecount = 1;

        }

    }

    // look left or look right if the facecount has timed out
    if (!_g->st_facecount)
    {
        _g->st_faceindex = ST_calcPainOffset() + (_g->st_randomnumber % 3);
        _g->st_facecount = ST_STRAIGHTFACECOUNT;
        priority = 0;
    }

    _g->st_facecount--;

}

static void ST_updateWidgets(void)
{
    const static int  largeammo = 1994; // means "n/a"
    int         i;

    if (weaponinfo[_g->player.readyweapon].ammo == am_noammo)
        _g->w_ready.num = &largeammo;
    else
        _g->w_ready.num = &_g->player.ammo[weaponinfo[_g->player.readyweapon].ammo];


    // update keycard multiple widgets
    for (i=0;i<3;i++)
    {
        _g->keyboxes[i] = _g->player.cards[i] ? i : -1;

        //jff 2/24/98 select double key
        //killough 2/28/98: preserve traditional keys by config option

        if (_g->player.cards[i+3])
            _g->keyboxes[i] = i+3;
    }

    // refresh everything if this is him coming back to life
    ST_updateFaceWidget();
}

void ST_Ticker(void)
{
  _g->st_randomnumber = M_Random();
  ST_updateWidgets();
  _g->st_oldhealth = _g->player.health;
}


static void ST_doPaletteStuff(void)
{
    int         palette;
    int cnt = _g->player.damagecount;

    if (_g->player.powers[pw_strength])
    {
        // slowly fade the berzerk out
        int bzc = 12 - (_g->player.powers[pw_strength]>>6);
        if (bzc > cnt)
            cnt = bzc;
    }

    if (cnt)
    {
        palette = (cnt+7)>>3;
        if (palette >= NUMREDPALS)
            palette = NUMREDPALS-1;

        /* cph 2006/08/06 - if in the menu, reduce the red tint - navigating to
       * load a game can be tricky if the screen is all red */
        if (_g->menuactive) palette >>=1;

        palette += STARTREDPALS;
    }
    else
        if (_g->player.bonuscount)
        {
            palette = (_g->player.bonuscount+7)>>3;
            if (palette >= NUMBONUSPALS)
                palette = NUMBONUSPALS-1;
            palette += STARTBONUSPALS;
        }
        else
            if (_g->player.powers[pw_ironfeet] > 4*32 || _g->player.powers[pw_ironfeet] & 8)
                palette = RADIATIONPAL;
            else
                palette = 0;

    if (palette != _g->st_palette) {
        V_SetPalette(_g->st_palette = palette); // CPhipps - use new palette function
    }
}


/* Changed for the JT5295 port: DOOM's metal status bar, rebuilt for 220 pixels from the graphics of the WAD (STBAR, the red numbers, faces, key cards).
 *   ammo 0..43 | health 44..95 | face 96..125 | armour 126..177 | keys, battery, weapons 178..219
 * The letters are the 5x7 font, the small ones of the WAD cannot be read on this panel. The lower the health, the more blood runs down the bar. */
extern int plat_battery(void);
#define ST_ROWS 32
static int st_battery = -2, st_weapon = -1, st_blood = -1;
static byte st_metal[ST_ROWS][SCREENWIDTH];         // the empty bar, blood included
static byte st_grey[7], st_edge, st_light, st_dim, st_dark, st_black, st_gore[4];

static byte* ST_At(int x, int y)
{
    return (byte*)_g->screens[0].data + ScreenYToOffset(ST_TOP_ROW + y) + x;
}

static void ST_Fill(int x, int y, int w, int h, byte c)
{
    for (; h; h--, y++)
        memset(ST_At(x, y), c, w);
}

static void ST_Colours(void)
{
    for (int i = 0; i < 7; i++)
    {
        st_grey[i] = V_NearestColour(225 - 17 * i, 225 - 17 * i, 225 - 17 * i);
    }
    st_edge = V_NearestColour(107, 107, 107);
    st_light = V_NearestColour(155, 155, 155);
    st_dim = V_NearestColour(83, 83, 83);
    st_dark = V_NearestColour(39, 39, 39);
    st_black = V_NearestColour(0, 0, 0);
    st_gore[0] = V_NearestColour(67, 0, 0);
    st_gore[1] = V_NearestColour(115, 0, 0);
    st_gore[2] = V_NearestColour(155, 0, 0);
    st_gore[3] = V_NearestColour(235, 80, 80);
}

/* A plate of STBAR from column "from" on. Its lower third carries the English words: the grain runs downwards, so the rows above are mirrored there. */
static void ST_Plate(int x, int w, int from)
{
    const patch_t* bar = W_CacheLumpName("STBAR");

    for (int i = 0; i < w; i++)
    {
        const column_t* column = (const column_t*)((const byte*)bar + bar->columnofs[from + i % 40]);
        byte plain[ST_ROWS];

        while (column->topdelta != 0xff)
        {
            for (int k = 0; k < column->length; k++)
                if (column->topdelta + k < ST_ROWS)
                    plain[column->topdelta + k] = ((const byte*)column)[3 + k];
            column = (const column_t*)((const byte*)column + column->length + 4);
        }
        for (int y = 0; y < ST_ROWS; y++)
            *ST_At(x + i, y) = plain[y < 3 ? 3 : y < 21 ? y : 41 - y];
    }
    // light from the upper left, a black gap to the next plate
    ST_Fill(x, 0, w - 1, 1, st_light);
    ST_Fill(x, 0, 1, ST_ROWS, st_light);
    ST_Fill(x, ST_ROWS - 1, w - 1, 1, st_dark);
    ST_Fill(x + w - 2, 1, 1, ST_ROWS - 1, st_dark);
    ST_Fill(x + w - 1, 0, 1, ST_ROWS, st_black);
}

/* A recess: dark above and left, light below and right. */
static void ST_Socket(int x, int y, int w, int h, byte inside)
{
    ST_Fill(x, y, w, h, st_black);
    ST_Fill(x + 1, y + h - 1, w - 1, 1, st_edge);
    ST_Fill(x + w - 1, y + 1, 1, h - 1, st_edge);
    ST_Fill(x + 1, y + 1, w - 2, h - 2, inside);
}

/* 0: clean .. 5: dead. A ragged edge above the numbers, long drops only on the gaps between the plates. */
static int ST_BloodStage(void)
{
    const int health = _g->player.health;

    return health <= 0 ? 5 : health >= 81 ? 0 : health > 60 ? 1 : health > 40 ? 2 : health > 20 ? 3 : 4;
}

static void ST_Blood(int stage)
{
    static const struct { byte x, reach; } drop[] = {
        {3,14},{11,3},{40,24},{44,30},{49,12},{70,3},{91,20},{95,28},{99,9},{122,11},{126,26},{131,15},{155,3},{173,18},{177,31},{188,9},{207,6},{216,22} };

    if (!stage)
        return;
    for (int x = 0; x < SCREENWIDTH; x++)
    {
        const unsigned a = (x / 5 * 2654435761u) >> 30, b = ((x / 5 + 1) * 2654435761u) >> 30;     // a wavy edge, the same in every picture
        const int len = 1 + (int)((a * (5 - x % 5) + b * (x % 5)) * stage) / 15;

        for (int y = 0; y < len; y++)
            *ST_At(x, y) = st_gore[y == len - 1 ? 0 : y ? 1 : 2];
    }
    for (unsigned i = 0; i < sizeof drop / sizeof *drop; i++)
    {
        const int len = drop[i].reach * stage / 5;

        for (int y = 0; y < len; y++)
        {
            const int bulb = len > 6 && y >= len - 5 && y < len - 1;       // the drop at its end

            for (int k = bulb ? -1 : 0; k < (bulb ? 3 : 2); k++)
                if (drop[i].x + k >= 0 && drop[i].x + k < SCREENWIDTH)
                    *ST_At(drop[i].x + k, y) = st_gore[y == len - 1 || k == 2 ? 0 : k == 1 ? 1 : 2];
        }
        if (len > 6)
            *ST_At(drop[i].x, len - 4) = st_gore[3];
    }
}

static void ST_Empty(int stage)
{
    static const struct { byte x, w, from; } plate[] = { {0, 44, 4}, {44, 52, 54}, {126, 52, 190}, {178, 42, 8} };

    ST_Colours();
    for (int i = 0; i < 4; i++)
        ST_Plate(plate[i].x, plate[i].w, plate[i].from);

    // the face looks out of a hole; it glows when things get tight
    for (int y = 0; y < ST_ROWS; y++)
    {
        const int glow = stage < 3 ? 27 : 27 + y * (stage - 2);

        ST_Fill(96, y, 30, 1, V_NearestColour(glow, stage < 3 ? 27 : 10, stage < 3 ? 27 : 10));
    }
    ST_Fill(96, 0, 29, 1, st_black);
    ST_Fill(96, 0, 1, ST_ROWS, st_black);
    ST_Fill(125, 0, 1, ST_ROWS, st_light);

    ST_Blood(stage);

    for (int i = 0; i < 3; i++)
        ST_Socket(180, 2 + i * 10, 9, 9, st_dark);
    ST_Fill(218, 4, 2, 4, st_light);
    ST_Socket(191, 1, 27, 10, st_black);
    for (int i = 0; i < 6; i++)
        ST_Socket(190 + i % 3 * 10, 12 + i / 3 * 10, 9, 9, st_dark);

    for (int y = 0; y < ST_ROWS; y++)
        memcpy(st_metal[y], ST_At(0, y), SCREENWIDTH);
}

/* A red number of the WAD, its reds twice as bright (this panel is small and dark), on a black shadow. */
static void ST_Figure(int x, int y, const patch_t* patch)
{
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < patch->width; i++)
            for (const column_t* column = (const column_t*)((const byte*)patch + patch->columnofs[i]); column->topdelta != 0xff;
                 column = (const column_t*)((const byte*)column + column->length + 4))
                for (int k = 0; k < column->length; k++)
                {
                    const byte c = ((const byte*)column)[3 + k];

                    *ST_At(x + i + !pass, y + column->topdelta + k + !pass) = !pass ? st_black : c >= 176 && c < 189 ? 176 + (c - 176) / 2 : c;
                }
}

/* Letters by meaning: 0 plain, 1 warning, 2 green armour, 3 blue armour. */
static void ST_Label(int x, int w, const char* label, int kind)
{
    static const byte ramp[3][7] = { {169,170,171,172,173,174,175}, {112,112,113,113,114,115,116}, {192,192,193,193,194,195,196} };

    T_Metal(x + (w - 1 - T_Width(label, 1)) / 2, ST_TOP_ROW + 23, label, kind ? ramp[kind - 1] : st_grey, T_BLACK);
}

static void ST_drawValue(int x, int w, int value, boolean percent, const char* label, int kind)
{
    char text[8];
    const int n = sprintf(text, "%d", value < 0 ? 0 : value > 999 ? 999 : value), width = n * 11 + (percent ? 13 : 0);
    int at = x + (w - width) / 2;

    for (int i = 0; i < n; i++, at += 11)
        ST_Figure(at, 4, _g->tallnum[text[i] - '0']);
    if (percent)
        ST_Figure(at - 1, 4, _g->tallpercent);
    ST_Label(x, w, label, kind);
}

static void ST_drawBattery(void)
{
    const int level = st_battery < 0 ? -1 : st_battery & 7, charging = st_battery >= 8;

    if (level < 0)
        T_Plain(202, ST_TOP_ROW + 2, "?", 1, T_WHITE);
    for (int i = 0; i < level; i++)
        T_Rect(193 + i * 5, ST_TOP_ROW + 3, 4, 6, level == 1 && !charging ? T_RED : charging ? T_AMBER : T_GREEN);
    if (!level)
        T_Rect(193, ST_TOP_ROW + 3, 1, 6, T_RED);
}

static int ST_Slot(void)        // the weapon in hand as its place 0..5, else -1
{
    const int w = _g->player.readyweapon;

    return w == wp_supershotgun ? 1 : w >= wp_pistol && w <= wp_bfg ? w - 1 : -1;
}

static void ST_doRefresh(void)
{
    const int ammo = *_g->w_ready.num, health = _g->player.health, armour = _g->player.armorpoints, stage = ST_BloodStage();

    v_touch(SCREENHEIGHT);
    if (stage != st_blood)
        ST_Empty(st_blood = stage);
    else
        for (int y = 0; y < ST_ROWS; y++)
            memcpy(ST_At(0, y), st_metal[y], SCREENWIDTH);

    if (ammo != 1994)                                   // the fist needs none
        ST_drawValue(0, 43, ammo, false, "SCHUSS", ammo <= 5);
    else
        ST_Label(0, 43, "FAUST", 0);
    ST_drawValue(44, 51, health, true, "LEBEN", health <= 25);
    ST_drawValue(126, 51, armour, true, "R\xc3\x9cSTUNG", armour > 0 && _g->player.armortype ? 1 + (_g->player.armortype > 1 ? 2 : 1) : 0);
    V_DrawPatchNoScale(93, ST_TOP_ROW, _g->faces[_g->st_faceindex]);

    st_battery = plat_battery();
    ST_drawBattery();
    for (int i = 0; i < 3; i++)
        if (_g->keyboxes[i] >= 0)                       // cards are 7x5, skulls 7x7
            V_DrawPatchNoScale(181, ST_TOP_ROW + 3 + i * 10 + (_g->keyboxes[i] < 3), _g->keys[_g->keyboxes[i]]);

    st_weapon = ST_Slot();
    for (int i = 0; i < 6; i++)
    {
        const char digit[2] = { (char)('2' + i), 0 };
        const int x = 190 + i % 3 * 10, y = 12 + i / 3 * 10;

        if (i == st_weapon)
            ST_Fill(x + 1, y + 1, 7, 7, st_gore[2]);
        T_Plain(x + 2, ST_TOP_ROW + y + 1, digit, 1, i == st_weapon ? T_WHITE : T_AMBER);
        if (!_g->player.weaponowned[i + 1])
            for (int k = 0; k < 7; k++)
                for (int j = 0; j < 7; j++)
                    if (*ST_At(x + 1 + j, y + 1 + k) != st_dark)
                        *ST_At(x + 1 + j, y + 1 + k) = st_dim;
    }

    // what is shown now, for ST_NeedUpdate()
    _g->w_ready.oldnum = ammo;
    _g->st_health.n.oldnum = health;
    _g->st_armor.n.oldnum = armour;
    _g->w_faces.oldinum = _g->st_faceindex;
    for (int i = 0; i < 6; i++)
        _g->w_arms[i].oldinum = *_g->w_arms[i].inum;
    for (int i = 0; i < 3; i++)
        _g->w_keyboxes[i].oldinum = _g->keyboxes[i];
}

static boolean ST_NeedUpdate()
{
	// ready weapon ammo
	if(_g->w_ready.oldnum != *_g->w_ready.num)
        return true;
	
    if(_g->st_health.n.oldnum != *_g->st_health.n.num)
        return true;

    if(_g->st_armor.n.oldnum != *_g->st_armor.n.num)
        return true;

    if(_g->w_faces.oldinum != *_g->w_faces.inum)
        return true;
	
    if(st_battery != plat_battery() || st_weapon != ST_Slot())
        return true;

    // weapons owned
    for(int i=0; i<6; i++)
    {
        if(_g->w_arms[i].oldinum != *_g->w_arms[i].inum)
            return true;
    }

    for(int i = 0; i < 3; i++)
    {
        if(_g->w_keyboxes[i].oldinum != *_g->w_keyboxes[i].inum)
            return true;
    }

    return false;
}

void ST_Palette(void)
{
    ST_doPaletteStuff();
}

void ST_Drawer(boolean statusbaron, boolean refresh)
{
    /* cph - let status bar on be controlled
   * completely by the call from D_Display
   * proff - really do it
   */

    ST_doPaletteStuff();  // Do red-/gold-shifts from damage/items

    if (statusbaron)
    {
        boolean needupdate = false;

        if(refresh)
        {
            needupdate = true;
            _g->st_needrefresh = 2;
        }
        else if(ST_NeedUpdate())
        {
            needupdate = true;
            _g->st_needrefresh = 2;
        }
        else if(_g->st_needrefresh)
        {
            needupdate = true;
        }

        if(needupdate)
        {
            ST_doRefresh();

            _g->st_needrefresh--;
        }
    }
}



//
// ST_loadGraphics
//
// CPhipps - Loads graphics needed for status bar if doload is true,
//  unloads them otherwise
//
static void ST_loadGraphics(boolean doload)
{
    int  i, facenum;
    char namebuf[9];

    // Load the numbers, tall and short
    for (i=0;i<10;i++)
    {
        //sprintf(namebuf, "STTNUM%d", i);
		sprintf(namebuf, "STGANUM%d", i); //Special GBA Doom II Red Numbers ~Kippykip
        _g->tallnum[i] = (const patch_t *) W_CacheLumpName(namebuf);

        sprintf(namebuf, "STYSNUM%d", i);
        _g->shortnum[i] = (const patch_t *) W_CacheLumpName(namebuf);
    }

    // Load percent key.
    //Note: why not load STMINUS here, too?
    _g->tallpercent = (const patch_t*) W_CacheLumpName("STTPRCNT");

    // key cards
    for (i=0;i<NUMCARDS;i++)
    {
        sprintf(namebuf, "STKEYS%d", i);
        _g->keys[i] = (const patch_t *) W_CacheLumpName(namebuf);
    }

    // arms ownership widgets
    for (i=0;i<6;i++)
    {
        sprintf(namebuf, "STGNUM%d", i+2);

        // gray #
        _g->arms[i][0] = (const patch_t *) W_CacheLumpName(namebuf);

        // yellow #
        _g->arms[i][1] = (const patch_t *) _g->shortnum[i+2];
    }

    // status bar background bits

    // face states
    facenum = 0;

    for (i=0;i<ST_NUMPAINFACES;i++)
    {
        for (int j=0;j<ST_NUMSTRAIGHTFACES;j++)
        {
            sprintf(namebuf, "STFST%d%d", i, j);
            _g->faces[facenum++] = W_CacheLumpName(namebuf);
        }
        sprintf(namebuf, "STFTR%d0", i);	// turn right
        _g->faces[facenum++] = W_CacheLumpName(namebuf);
        sprintf(namebuf, "STFTL%d0", i);	// turn left
        _g->faces[facenum++] = W_CacheLumpName(namebuf);
        sprintf(namebuf, "STFOUCH%d", i);	// ouch!
        _g->faces[facenum++] = W_CacheLumpName(namebuf);
        sprintf(namebuf, "STFEVL%d", i);	// evil grin ;)
        _g->faces[facenum++] = W_CacheLumpName(namebuf);
        sprintf(namebuf, "STFKILL%d", i);	// pissed off
        _g->faces[facenum++] = W_CacheLumpName(namebuf);
    }
    _g->faces[facenum++] = W_CacheLumpName("STFGOD0");
    _g->faces[facenum++] = W_CacheLumpName("STFDEAD0");
}

static void ST_loadData(void)
{
  ST_loadGraphics(true);
}

static void ST_initData(void)
{
    int i;

    _g->st_statusbaron = true;

    _g->st_faceindex = 0;
    _g->st_palette = -1;

    _g->st_oldhealth = -1;

    for (i=0;i<NUMWEAPONS;i++)
        _g->oldweaponsowned[i] = _g->player.weaponowned[i];

    for (i=0;i<3;i++)
        _g->keyboxes[i] = -1;

    STlib_init();
}

static void ST_createWidgets(void)
{
    int i;

    // ready weapon ammo
    STlib_initNum(&_g->w_ready,
		ST_AMMOX,
		ST_AMMOY,
		_g->tallnum,
        &_g->player.ammo[weaponinfo[_g->player.readyweapon].ammo],
		&_g->st_statusbaron,
		ST_AMMOWIDTH );

    // health percentage
    STlib_initPercent(&_g->st_health,
			ST_HEALTHX,
			ST_HEALTHY,
			_g->tallnum,
            &_g->player.health,
			&_g->st_statusbaron,
			_g->tallpercent);
					  
    // armor percentage - should be colored later
    STlib_initPercent(&_g->st_armor,
			ST_ARMORX,
			ST_ARMORY,
			_g->tallnum,
            &_g->player.armorpoints,
			&_g->st_statusbaron, _g->tallpercent);

    // weapons owned
    for(i=0;i<6;i++)
    {
        STlib_initMultIcon(&_g->w_arms[i],
			ST_ARMSX+(i%3)*ST_ARMSXSPACE,
			ST_ARMSY+(i/3)*ST_ARMSYSPACE,
            _g->arms[i], (int*) &_g->player.weaponowned[i+1],
			&_g->st_statusbaron);
    }
	
    // keyboxes 0-2
    STlib_initMultIcon(&_g->w_keyboxes[0],
            ST_KEY0X,
            ST_KEY0Y,
            _g->keys,
            &_g->keyboxes[0],
            &_g->st_statusbaron);

    STlib_initMultIcon(&_g->w_keyboxes[1],
            ST_KEY1X,
            ST_KEY1Y,
            _g->keys,
            &_g->keyboxes[1],
            &_g->st_statusbaron);

    STlib_initMultIcon(&_g->w_keyboxes[2],
            ST_KEY2X,
            ST_KEY2Y,
            _g->keys,
            &_g->keyboxes[2],
            &_g->st_statusbaron);			
			
	// ammo count (all four kinds)
	STlib_initNum(&_g->w_ammo[0],
			ST_AMMO0X,
			ST_AMMO0Y,
			_g->shortnum,
            &_g->player.ammo[0],
			&_g->st_statusbaron,
			ST_AMMO0WIDTH);

	STlib_initNum(&_g->w_ammo[1],
			ST_AMMO1X,
			ST_AMMO1Y,
			_g->shortnum,
            &_g->player.ammo[1],
			&_g->st_statusbaron,
			ST_AMMO1WIDTH);

	STlib_initNum(&_g->w_ammo[2],
			ST_AMMO2X,
			ST_AMMO2Y,
			_g->shortnum,
            &_g->player.ammo[2],
			&_g->st_statusbaron,
			ST_AMMO2WIDTH);

	STlib_initNum(&_g->w_ammo[3],
			ST_AMMO3X,
			ST_AMMO3Y,
			_g->shortnum,
            &_g->player.ammo[3],
			&_g->st_statusbaron,
			ST_AMMO3WIDTH);

	// max ammo count (all four kinds)
	STlib_initNum(&_g->w_maxammo[0],
			ST_MAXAMMO0X,
			ST_MAXAMMO0Y,
			_g->shortnum,
            &_g->player.maxammo[0],
			&_g->st_statusbaron,
			ST_MAXAMMO0WIDTH);

	STlib_initNum(&_g->w_maxammo[1],
			ST_MAXAMMO1X,
			ST_MAXAMMO1Y,
			_g->shortnum,
            &_g->player.maxammo[1],
			&_g->st_statusbaron,
			ST_MAXAMMO1WIDTH);

	STlib_initNum(&_g->w_maxammo[2],
			ST_MAXAMMO2X,
			ST_MAXAMMO2Y,
			_g->shortnum,
            &_g->player.maxammo[2],
			&_g->st_statusbaron,
			ST_MAXAMMO2WIDTH);

	STlib_initNum(&_g->w_maxammo[3],
			ST_MAXAMMO3X,
			ST_MAXAMMO3Y,
			_g->shortnum,
            &_g->player.maxammo[3],
			&_g->st_statusbaron,
			ST_MAXAMMO3WIDTH);
			
    // faces
    STlib_initMultIcon(&_g->w_faces,
			ST_FACESX,
			ST_FACESY,
			_g->faces,
			&_g->st_faceindex,
			&_g->st_statusbaron);
}

static boolean st_stopped = true;

void ST_Start(void)
{
  if (!st_stopped)
    ST_Stop();
  ST_initData();
  ST_createWidgets();
  st_stopped = false;
}

static void ST_Stop(void)
{
  if (st_stopped)
    return;
  V_SetPalette(0);
  st_stopped = true;
}

void ST_Init(void)
{
  ST_loadData();
}
