/* r_smooth.h - pictures in between the game's 35 steps per second (JT5295 port), see r_smooth.c */
#ifndef R_SMOOTH_H
#define R_SMOOTH_H
#include "d_player.h"
#include "r_defs.h"

extern int view_smooth;                 /* 1: as many pictures as the display takes, 0: one per step */
extern fixed_t smooth_part;             /* where between the previous (0) and the current step (FRACUNIT) this picture is */

/* The game: */
void P_SmoothTic(void);                 /* a step begins */
void P_Remember(mobj_t* thing);         /* call before a thing moves */
void P_Forget(mobj_t* thing);           /* it jumped, do not slide it there */
void P_RememberSector(sector_t* sector);
int  P_SectorsMoving(void);

/* The renderer: */
int  R_SmoothWanted(void);              /* is there something to show in between? */
void R_SmoothBegin(void);
void R_SmoothView(fixed_t* x, fixed_t* y, fixed_t* z, angle_t* angle);
void R_SmoothWeapon(int i, fixed_t* sx, fixed_t* sy);
void R_SmoothEnd(void);

static inline fixed_t R_Between(fixed_t before, fixed_t now)
{
    return smooth_part == FRACUNIT ? now : before + FixedMul(now - before, smooth_part);
}
#endif
