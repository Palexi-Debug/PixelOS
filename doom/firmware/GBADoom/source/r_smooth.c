/* r_smooth.c - the game moves 35 times per second, the display takes about 78 pictures. Everything that moves (the player's view, things,
 * the weapon, doors and lifts) is drawn between where it was one step ago and where it is now. The game itself is not changed: positions
 * are only read, and sector heights are put back after drawing. */
#include "doomstat.h"
#include "d_player.h"
#include "am_map.h"
#include "r_main.h"
#include "r_smooth.h"
#include "global_data.h"

#define MOVING 32

int view_smooth __attribute__((section(".data"))) = 1;
fixed_t smooth_part = FRACUNIT;

extern int I_GetTimeFrac_e32(void);     /* 0..FRACUNIT since the last step */

static struct { int tic; fixed_t x, y, z; angle_t angle; fixed_t sx[NUMPSPRITES], sy[NUMPSPRITES]; } before;
static struct { sector_t* sector; fixed_t floor, ceiling; } moving[MOVING], real[MOVING];
static int moving_count, moving_tic, changed;

/* Everything is stamped with the level time after the step, so old notes are simply out of date. */

void P_SmoothTic(void)
{
    const player_t* player = &_g->player;

    moving_count = 0;
    moving_tic = _g->leveltime + 1;
    before.tic = 0;
    if (!player->mo || _g->gamestate != GS_LEVEL)
        return;

    before.tic = _g->leveltime + 1;
    before.x = player->mo->x;
    before.y = player->mo->y;
    before.z = player->viewz;
    before.angle = player->mo->angle;
    for (int i = 0; i < NUMPSPRITES; i++)
    {
        before.sx[i] = player->psprites[i].sx;
        before.sy[i] = player->psprites[i].sy;
    }
}

void P_Remember(mobj_t* thing)
{
    if (thing->seen == _g->leveltime + 1)
        return;
    thing->seen = _g->leveltime + 1;
    thing->was_x = thing->x;
    thing->was_y = thing->y;
    thing->was_z = thing->z;
}

void P_Forget(mobj_t* thing)
{
    thing->seen = 0;
    if (thing == _g->player.mo)
        before.tic = 0;
}

void P_RememberSector(sector_t* sector)
{
    for (int i = 0; i < moving_count; i++)
        if (moving[i].sector == sector)
            return;
    if (moving_count == MOVING)
        return;
    moving[moving_count].sector = sector;
    moving[moving_count].floor = sector->floorheight;
    moving[moving_count++].ceiling = sector->ceilingheight;
}

int P_SectorsMoving(void)
{
    return smooth_part != FRACUNIT && moving_count && moving_tic == _g->leveltime;
}

int R_SmoothWanted(void)
{
    return view_smooth && _g->gamestate == GS_LEVEL && _g->wipegamestate == GS_LEVEL && !_g->menuactive && !_g->messageToPrint &&
           (!(_g->automapmode & am_active) || (_g->automapmode & am_overlay)) && before.tic && before.tic == _g->leveltime;
}

void R_SmoothBegin(void)
{
    changed = 0;
    smooth_part = R_SmoothWanted() ? I_GetTimeFrac_e32() : FRACUNIT;
    if (!P_SectorsMoving())
        return;

    for (int i = 0; i < moving_count; i++)
    {
        sector_t* s = moving[i].sector;
        real[i].floor = s->floorheight;
        real[i].ceiling = s->ceilingheight;
        s->floorheight = R_Between(moving[i].floor, s->floorheight);
        s->ceilingheight = R_Between(moving[i].ceiling, s->ceilingheight);
    }
    changed = moving_count;
}

void R_SmoothEnd(void)
{
    for (int i = 0; i < changed; i++)
    {
        moving[i].sector->floorheight = real[i].floor;
        moving[i].sector->ceilingheight = real[i].ceiling;
    }
    changed = 0;
}

void R_SmoothView(fixed_t* x, fixed_t* y, fixed_t* z, angle_t* angle)
{
    if (smooth_part == FRACUNIT)
        return;
    *x = R_Between(before.x, *x);
    *y = R_Between(before.y, *y);
    *z = R_Between(before.z, *z);
    *angle = before.angle + FixedMul((int)(*angle - before.angle), smooth_part);
}

void R_SmoothWeapon(int i, fixed_t* sx, fixed_t* sy)
{
    if (smooth_part == FRACUNIT)
        return;
    *sx = R_Between(before.sx[i], *sx);
    *sy = R_Between(before.sy[i], *sy);
}
