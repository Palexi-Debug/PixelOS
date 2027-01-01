/* p_saveg.c - saved games of the JT5295 port. GBADoom only kept the level and the weapons; this keeps the whole level: things, doors, lifts,
 * lights, switches, the player. Loading sets the level up from the card as usual, then replaces what can have changed.
 *
 * The structures are stored as they are, with indices in the place of pointers. SAVE_VERSION must change whenever one of them does (the asserts
 * below remind of it), or the tables in info.c. A save of another version still works: it starts its level from the beginning, with the weapons and
 * the health it had (portable part, save_info_t: only ever add to its end). */
#include <stddef.h>
#include "doomstat.h"
#include "d_player.h"
#include "p_spec.h"
#include "p_tick.h"
#include "p_map.h"
#include "p_maputl.h"
#include "p_mobj.h"
#include "p_setup.h"
#include "p_saveg.h"
#include "r_smooth.h"
#include "global_data.h"

extern const int maxammo[NUMAMMO];        // p_inter.c

#define SAVE_BYTES (160 * 1024)
static unsigned int store[SAVE_BYTES / 4] __attribute__((section(".doom_buffer"), aligned(32)));

_Static_assert(sizeof(player_t) == 272 && sizeof(mobj_t) == 140 && sizeof(ceiling_t) == 68 && sizeof(vldoor_t) == 48 && sizeof(floormove_t) == 48 &&
               sizeof(plat_t) == 60 && sizeof(elevator_t) == 36 && sizeof(strobe_t) == 36 && sizeof(lightflash_t) == 36 && sizeof(fireflicker_t) == 28 &&
               sizeof(glow_t) == 28 && sizeof(scroll_t) == 16 && NUMSTATES == SAVE_STATES && NUMMOBJTYPES == SAVE_TYPES,
               "a saved structure changed: raise SAVE_VERSION in p_saveg.h, then correct the numbers here");

enum { K_END, K_MOBJ, K_CEILING, K_DOOR, K_FLOOR, K_PLAT, K_FLASH, K_STROBE, K_FLICKER, K_GLOW, K_ELEVATOR, K_SCROLL, K_COUNT };

static const struct { think_t think; unsigned short size, sector; } kinds[K_COUNT] = {
    [K_CEILING]  = { T_MoveCeiling,  sizeof(ceiling_t),     offsetof(ceiling_t, sector) },
    [K_DOOR]     = { T_VerticalDoor, sizeof(vldoor_t),      offsetof(vldoor_t, sector) },
    [K_FLOOR]    = { T_MoveFloor,    sizeof(floormove_t),   offsetof(floormove_t, sector) },
    [K_PLAT]     = { T_PlatRaise,    sizeof(plat_t),        offsetof(plat_t, sector) },
    [K_FLASH]    = { T_LightFlash,   sizeof(lightflash_t),  offsetof(lightflash_t, sector) },
    [K_STROBE]   = { T_StrobeFlash,  sizeof(strobe_t),      offsetof(strobe_t, sector) },
    [K_FLICKER]  = { T_FireFlicker,  sizeof(fireflicker_t), offsetof(fireflicker_t, sector) },
    [K_GLOW]     = { T_Glow,         sizeof(glow_t),        offsetof(glow_t, sector) },
    [K_ELEVATOR] = { T_MoveElevator, sizeof(elevator_t),    offsetof(elevator_t, sector) },
    [K_SCROLL]   = { T_Scroll,       sizeof(scroll_t),      0 },
};

typedef struct { int floor, ceiling, target; short floorpic, ceilingpic, light, special, oldspecial, tag, sound, unused; } sector_save_t;
typedef struct { int numsectors, numsides, numlines, leveltime, totalkills, totallive, totalitems, totalsecret, rnd, prnd, attacker, mo; } level_save_t;

/* ------------------------------------------------------------------ the store */
static byte* at;
static boolean full;

static void* room(unsigned int size)
{
    void* p = at;
    size = (size + 3) & ~3u;
    if (size > (unsigned int)((byte*)store + SAVE_BYTES - at)) { full = true; return NULL; }
    at += size;
    return p;
}

static void put(const void* data, unsigned int size)
{
    void* p = room(size);
    if (p) memcpy(p, data, size);
}

/* ------------------------------------------------------------------ things by number, from 1 */
static mobj_t** list;           /* behind the data, while saving or loading */
static int listed;

static int number(const mobj_t* m)      /* 0 also for one that is gone: such pointers are left standing by the game */
{
    for (int i = 0; m && i < listed; i++)
        if (list[i] == m)
            return i + 1;
    return 0;
}

static mobj_t* by_number(int i) { return i > 0 && i <= listed ? list[i - 1] : NULL; }

static int kind_of(const thinker_t* th)
{
    if (th->function == P_RemoveThingDelayed || th->function == P_RemoveThinkerDelayed)
        return K_END;                   // as good as gone
    for (int k = K_CEILING; k < K_COUNT; k++)
        if (th->function == kinds[k].think)
            return k;
    if (!th->function)                  // a thing that never does anything, or a stopped lift or crusher
    {
        for (const platlist_t* p = _g->activeplats; p; p = p->next)
            if (&p->plat->thinker == th) return K_PLAT;
        for (const ceilinglist_t* c = _g->activeceilings; c; c = c->next)
            if (&c->ceiling->thinker == th) return K_CEILING;
    }
    return K_MOBJ;
}

static void fill_info(save_info_t* s)
{
    const player_t* p = &_g->player;

    memset(s, 0, sizeof *s);
    s->map = _g->gamemap;
    s->skill = _g->gameskill;
    s->leveltime = _g->leveltime;
    s->totaltime = _g->totalleveltimes;
    s->health = p->health;
    s->armor = p->armorpoints;
    s->armortype = p->armortype;
    s->weapon = p->readyweapon;
    s->backpack = p->backpack;
    for (int i = 0; i < NUMWEAPONS; i++) s->owned |= !!p->weaponowned[i] << i;
    for (int i = 0; i < 4; i++) s->ammo[i] = p->ammo[i];
}

/* The game as a block of memory; its length, or 0 if there is no room (never seen). */
unsigned int P_SaveLevel(const void** data)
{
    int things = 0;
    thinker_t* th;

    at = (byte*)store;
    full = false;
    listed = 0;

    for (th = thinkercap.next; th != &thinkercap; th = th->next)
        things += kind_of(th) == K_MOBJ;
    list = (mobj_t**)((byte*)store + SAVE_BYTES) - things;
    for (th = thinkercap.next; th != &thinkercap; th = th->next)
        if (kind_of(th) == K_MOBJ)
            list[listed++] = (mobj_t*)th;

    fill_info(room(sizeof(save_info_t)));

    const player_t* p = &_g->player;
    const level_save_t l = { _g->numsectors, _g->numsides, _g->numlines, _g->leveltime, _g->totalkills, _g->totallive, _g->totalitems, _g->totalsecret,
                             _g->rndindex, _g->prndindex, number(p->attacker), number(p->mo) };
    put(&l, sizeof l);

    player_t* q = room(sizeof *q);
    *q = *p;
    q->mo = q->attacker = NULL;
    q->message = NULL;
    memset(&q->cmd, 0, sizeof q->cmd);
    for (int i = 0; i < NUMPSPRITES; i++)
        q->psprites[i].state = (const state_t*)(p->psprites[i].state ? p->psprites[i].state - states + 1 : 0);

    for (int i = 0; i < _g->numsectors; i++)
    {
        const sector_t* s = &_g->sectors[i];
        const sector_save_t o = { s->floorheight, s->ceilingheight, number(s->soundtarget), s->floorpic, s->ceilingpic, s->lightlevel, s->special,
                                  s->oldspecial, s->tag, s->soundtraversed, 0 };
        put(&o, sizeof o);
    }
    for (int i = 0; i < _g->numsides; i++)
        put((const byte*)&_g->sides[i] + offsetof(side_t, textureoffset), sizeof(side_t) - offsetof(side_t, textureoffset));
    for (int i = 0; i < _g->numlines; i++)
    {
        const short o[2] = { _g->linedata[i].special, _g->linedata[i].r_flags & ML_MAPPED };
        put(o, sizeof o);
    }
    for (int i = 0; i < MAXBUTTONS; i++)
    {
        const button_t* b = &_g->buttonlist[i];
        const int o[4] = { b->btimer ? b->line->lineno : 0, b->where, b->btexture, b->btimer };
        put(o, sizeof o);
    }

    for (th = thinkercap.next; th != &thinkercap && !full; th = th->next)
    {
        const int kind = kind_of(th);
        const int head[2] = { kind, th->function == P_MobjBrainlessThinker ? 1 : th->function ? 2 : 0 };

        if (kind == K_END)
            continue;
        put(head, sizeof head);
        if (kind == K_MOBJ)
        {
            const mobj_t* m = (const mobj_t*)th;
            mobj_t* o = room(sizeof *o);
            if (!o) break;
            *o = *m;
            memset(&o->thinker, 0, sizeof o->thinker);
            o->snext = o->bnext = NULL;
            o->sprev = o->bprev = NULL;
            o->subsector = NULL;
            o->touching_sectorlist = NULL;
            o->was_x = o->was_y = o->was_z = o->seen = 0;
            o->flags &= ~MF_POOLED;
            o->state = (const state_t*)(m->state - states);
            o->target = (mobj_t*)number(m->target);
            o->tracer = (mobj_t*)number(m->tracer);
            o->lastenemy = (mobj_t*)number(m->lastenemy);
        }
        else
        {
            byte* o = room(kinds[kind].size);
            if (!o) break;
            memcpy(o, th, kinds[kind].size);
            memset(o, 0, sizeof(thinker_t));
            if (kinds[kind].sector)
                *(int*)(o + kinds[kind].sector) = *(sector_t* const*)((const byte*)th + kinds[kind].sector) - _g->sectors;
            if (kind == K_DOOR)
                ((vldoor_t*)o)->line = (const line_t*)(((const vldoor_t*)th)->line ? ((const vldoor_t*)th)->line->lineno + 1 : 0);
            if (kind == K_PLAT) ((plat_t*)o)->list = NULL;
            if (kind == K_CEILING) ((ceiling_t*)o)->list = NULL;
        }
    }
    static const int end[2] = { K_END, 0 };
    put(end, sizeof end);

    *data = store;
    return full || at > (byte*)list ? 0 : at - (byte*)store;
}

/* ------------------------------------------------------------------ loading */
void* P_LoadBuffer(unsigned int* capacity) { *capacity = SAVE_BYTES; return store; }

/* Only what every version knows: the level has just been set up, the player gets back what he carried. */
void P_LoadCarried(const save_info_t* s)
{
    player_t* p = &_g->player;

    _g->totalleveltimes = s->totaltime;
    p->health = p->mo->health = s->health > 0 ? s->health : 100;
    p->armorpoints = s->armor;
    p->armortype = s->armortype;
    p->backpack = s->backpack != 0;
    for (int i = 0; i < NUMWEAPONS; i++) p->weaponowned[i] = s->owned >> i & 1;
    for (int i = 0; i < 4; i++)
    {
        p->maxammo[i] = maxammo[i] * (p->backpack ? 2 : 1);
        p->ammo[i] = s->ammo[i];
    }
    if (s->weapon < NUMWEAPONS && p->weaponowned[s->weapon])
        p->pendingweapon = s->weapon;
}

/* Is all of it there, and does it belong to this level? Nothing has been changed if not. */
static boolean fits(const byte* p, const byte* end)
{
    const level_save_t* l = (const level_save_t*)(p + sizeof(save_info_t));

    if (end - p < (int)(sizeof(save_info_t) + sizeof *l) || l->numsectors != _g->numsectors || l->numsides != _g->numsides || l->numlines != _g->numlines)
        return false;
    p = (const byte*)(l + 1) + sizeof(player_t) + l->numsectors * sizeof(sector_save_t) + l->numsides * 8 + l->numlines * 4 + MAXBUTTONS * 16;
    listed = 0;
    while (end - p >= 8)
    {
        const int kind = *(const int*)p;

        p += 8;
        if (kind == K_END)
            return p == end && l->mo > 0 && l->mo <= listed;
        if (kind == K_MOBJ)
        {
            const mobj_t* m = (const mobj_t*)p;
            if (end - p < (int)sizeof *m || m->type >= NUMMOBJTYPES || (unsigned int)m->state >= NUMSTATES)
                return false;
            listed++;
            p += sizeof *m;
        }
        else if (kind > K_MOBJ && kind < K_COUNT)
        {
            if (end - p < kinds[kind].size || (kinds[kind].sector && *(const unsigned int*)(p + kinds[kind].sector) >= (unsigned int)_g->numsectors))
                return false;
            p += kinds[kind].size;
        }
        else
            return false;
    }
    return false;
}

static void clear_level(void)
{
    thinker_t* next;

    for (thinker_t* th = thinkercap.next; th != &thinkercap; th = next)
    {
        const int kind = kind_of(th);

        next = th->next;
        if (kind == K_MOBJ)
            P_RemoveMobj((mobj_t*)th);
        if (kind == K_MOBJ || th->function == P_RemoveThingDelayed)
            P_RemoveThingDelayed(th);
        else
            P_RemoveThinkerDelayed(th);
    }
    P_RemoveAllActivePlats();
    P_RemoveAllActiveCeilings();
}

boolean P_LoadLevel(unsigned int size)
{
    const byte* p = (const byte*)store;
    const level_save_t* l = (const level_save_t*)(p + sizeof(save_info_t));

    if (!fits(p, p + size))
        return false;
    list = (mobj_t**)((byte*)store + SAVE_BYTES) - listed;
    if ((const byte*)list < p + size)
        return false;

    clear_level();
    p = (const byte*)(l + 1);

    player_t* player = &_g->player;
    memcpy(player, p, sizeof *player);
    p += sizeof *player;
    for (int i = 0; i < NUMPSPRITES; i++)
    {
        const unsigned int state = (unsigned int)player->psprites[i].state;
        player->psprites[i].state = state && state <= NUMSTATES ? &states[state - 1] : NULL;
    }

    const sector_save_t* sectors = (const sector_save_t*)p;
    for (int i = 0; i < l->numsectors; i++)
    {
        const sector_save_t* o = &sectors[i];
        sector_t* s = &_g->sectors[i];

        s->floorheight = o->floor;
        s->ceilingheight = o->ceiling;
        s->floorpic = o->floorpic;
        s->ceilingpic = o->ceilingpic;
        s->lightlevel = o->light;
        s->special = o->special;
        s->oldspecial = o->oldspecial;
        s->tag = o->tag;
        s->soundtraversed = o->sound;
        s->floordata = s->ceilingdata = NULL;
    }
    p += l->numsectors * sizeof *sectors;
    for (int i = 0; i < l->numsides; i++, p += 8)
        memcpy((byte*)&_g->sides[i] + offsetof(side_t, textureoffset), p, 8);
    for (int i = 0; i < l->numlines; i++, p += 4)
    {
        _g->linedata[i].special = ((const short*)p)[0];
        _g->linedata[i].r_flags = ((const short*)p)[1];
    }
    for (int i = 0; i < MAXBUTTONS; i++, p += 16)
    {
        const int* o = (const int*)p;
        button_t* b = &_g->buttonlist[i];

        memset(b, 0, sizeof *b);
        if (!o[3] || (unsigned int)o[0] >= (unsigned int)_g->numlines)
            continue;
        b->line = &_g->lines[o[0]];
        b->where = o[1];
        b->btexture = o[2];
        b->btimer = o[3];
        b->soundorg = &LN_FRONTSECTOR(b->line)->soundorg;
    }

    for (int n = 0;;)
    {
        const int kind = ((const int*)p)[0], thinks = ((const int*)p)[1];

        p += 8;
        if (kind == K_END)
            break;
        if (kind == K_MOBJ)
        {
            mobj_t* m = P_NewMobj();
            const unsigned int pooled = m->flags & MF_POOLED;

            memcpy(m, p, sizeof *m);
            p += sizeof *m;
            m->flags |= pooled;
            m->state = &states[(unsigned int)m->state];
            P_SetThingPosition(m);
            m->thinker.function = thinks == 2 ? (think_t)P_MobjThinker : thinks == 1 ? (think_t)P_MobjBrainlessThinker : NULL;
            P_AddThinker(&m->thinker);
            list[n++] = m;
            continue;
        }

        thinker_t* th = Z_Malloc(kinds[kind].size, PU_LEVSPEC, 0);
        memcpy(th, p, kinds[kind].size);
        p += kinds[kind].size;
        sector_t* s = NULL;
        if (kinds[kind].sector)
        {
            s = &_g->sectors[*(int*)((byte*)th + kinds[kind].sector)];
            *(sector_t**)((byte*)th + kinds[kind].sector) = s;
        }
        th->function = thinks ? kinds[kind].think : NULL;
        P_AddThinker(th);
        switch (kind)
        {
            case K_CEILING: s->ceilingdata = th; P_AddActiveCeiling((ceiling_t*)th); break;
            case K_PLAT:    s->floordata = th; P_AddActivePlat((plat_t*)th); break;
            case K_FLOOR:   s->floordata = th; break;
            case K_ELEVATOR: s->floordata = s->ceilingdata = th; break;
            case K_DOOR:
            {
                const unsigned int line = (unsigned int)((vldoor_t*)th)->line;
                ((vldoor_t*)th)->line = line && line <= (unsigned int)_g->numlines ? &_g->lines[line - 1] : NULL;
                s->ceilingdata = th;
                break;
            }
            default: break;
        }
    }

    for (int i = 0; i < listed; i++)
    {
        list[i]->target = by_number((int)list[i]->target);
        list[i]->tracer = by_number((int)list[i]->tracer);
        list[i]->lastenemy = by_number((int)list[i]->lastenemy);
    }
    for (int i = 0; i < l->numsectors; i++)
        _g->sectors[i].soundtarget = by_number(sectors[i].target);
    player->mo = by_number(l->mo);
    player->attacker = by_number(l->attacker);
    player->message = NULL;

    _g->leveltime = l->leveltime;
    _g->totalkills = l->totalkills;
    _g->totallive = l->totallive;
    _g->totalitems = l->totalitems;
    _g->totalsecret = l->totalsecret;
    _g->rndindex = l->rnd;
    _g->prndindex = l->prnd;
    _g->totalleveltimes = ((const save_info_t*)store)->totaltime;

    P_SmoothTic();                      // forget where things moved before
    P_Forget(player->mo);
    return true;
}
