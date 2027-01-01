#ifndef P_SAVEG_H
#define P_SAVEG_H
#include "doomtype.h"

#define SAVE_VERSION 1
#define SAVE_STATES 1076
#define SAVE_TYPES 138

/* The first part of every saved game, for the list and for games of another version. New fields only at the end. */
typedef struct
{
    int map, skill, leveltime, totaltime, health, armor, armortype;
    unsigned int weapon, owned;
    int backpack, ammo[4], unused[2];
} save_info_t;

unsigned int P_SaveLevel(const void** data);
void* P_LoadBuffer(unsigned int* capacity);
boolean P_LoadLevel(unsigned int size);
void P_LoadCarried(const save_info_t* s);
#endif
