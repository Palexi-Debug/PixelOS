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
 *  DOOM selection menu, options, episode etc. (aka Big Font menus)
 *  Sliders and icons. Kinda widget stuff.
 *  Setup Menus.
 *  Extended HELP screens.
 *  Dynamic HELP screen.
 *
 *-----------------------------------------------------------------------------*/

#include <stdio.h>
#include <fcntl.h>

#include "doomdef.h"
#include "doomstat.h"
#include "dstrings.h"
#include "d_main.h"
#include "v_video.h"
#include "w_wad.h"
#include "r_main.h"
#include "hu_stuff.h"
#include "g_game.h"
#include "s_sound.h"
#include "sounds.h"
#include "m_menu.h"
#include "m_misc.h"
#include "lprintf.h"
#include "am_map.h"
#include "i_main.h"
#include "i_system.h"
#include "i_video.h"
#include "i_sound.h"

#include "global_data.h"
#include "t_text.h"

static void (*messageRoutine)(int response);

// we are going to be entering a savegame string

#define SKULLXOFF  -32
#define LINEHEIGHT  22
#define SLOTS_X     32          /* saved games */
#define SLOTS_Y     34

// graphic name of skulls

static const char skullName[2][9] = {"M_SKULL1","M_SKULL2"};


// end of externs added for setup menus

//
// PROTOTYPES
//
void M_NewGame(int choice);
void M_Episode(int choice);
void M_ChooseSkill(int choice);
void M_LoadGame(int choice);
void M_SaveGame(int choice);
void M_Options(int choice);
void M_EndGame(int choice);


void M_ChangeMessages(int choice);
void M_ChangeAlwaysRun(int choice);
void M_ChangeFPS(int choice);
void M_ChangeLimit(int choice);
void M_ChangeGamma(int choice);
void M_SfxVol(int choice);
void M_MusicVol(int choice);
void M_StartGame(int choice);
void M_Sound(int choice);

void M_LoadSelect(int choice);
void M_SaveSelect(int choice);
void M_ReadSaveStrings(void);
void M_QuickSave(void);
void M_QuickLoad(void);

void M_DrawMainMenu(void);
void M_DrawNewGame(void);
void M_DrawEpisode(void);
void M_DrawOptions(void);
void M_DrawSound(void);
void M_DrawLoad(void);
void M_DrawSave(void);

void M_DrawSaveLoadBorder(int x,int y);
void M_SetupNextMenu(const menu_t *menudef);
void M_DrawThermo(int x,int y,int thermWidth,int thermDot);
void M_WriteText(int x, int y, const char *string);
int  M_StringWidth(const char *string);
int  M_StringHeight(const char *string);
void M_StartMessage(const char *string,void *routine,boolean input);
void M_ClearMenus (void);

// phares 3/30/98
// prototypes added to support Setup Menus and Extended HELP screens

void M_Setup(int choice);


// end of prototypes added to support Setup Menus and Extended HELP screens

/////////////////////////////////////////////////////////////////////////////
//
// DOOM MENUS
//

/////////////////////////////
//
// MAIN MENU
//

// main_e provides numerical values for which Big Font screen you're on

enum
{
  newgame = 0,
  options,
  loadgame,
  savegame,
  quitgame,
  main_end
};

//
// MainMenu is the definition of what the main menu Screen should look
// like. Each entry shows that the cursor can land on each item (1), the
// built-in graphic lump (i.e. "M_NGAME") that should be displayed,
// the program which takes over when an item is selected, and the hotkey
// associated with the item.
//

/* Changed for the JT5295 port: Quit goes back to PixelOS. */
extern void plat_quit(void);
static void M_QuitToSystem(int choice)
{
  G_StoreSettings();
  plat_quit();
}

static const menuitem_t MainMenu[]=
{
  {1,"M_NGAME", M_NewGame},
  {1,"M_OPTION",M_Options},
  {1,"M_LOADG", M_LoadGame},
  {1,"M_SAVEG", M_SaveGame},
  {1,"M_QUITG", M_QuitToSystem},
};

static const menu_t MainDef =
{
  main_end,       // number of menu items
  MainMenu,       // table that defines menu items
  M_DrawMainMenu, // drawing routine
  44,51,          // initial cursor position
  NULL,0,
};

//
// M_DrawMainMenu
//

void M_DrawMainMenu(void)
{
  // CPhipps - patch drawing updated
  /* JT5295 port: scaled down, five lines have to fit above the status bar */
  V_DrawNamePatch(94, 2, 0, "M_DOOM", CR_DEFAULT, VPT_STRETCH);
}

/////////////////////////////
//
// EPISODE SELECT
//

//
// episodes_e provides numbers for the episode menu items. The default is
// 4, to accomodate Ultimate Doom. If the user is running anything else,
// this is accounted for in the code.
//

enum
{
  ep1,
  ep2,
  ep3,
  ep4,
  ep_end
};


// The definitions of the Registered/Shareware Episodes menu

static const menuitem_t EpisodeMenu3[]=
{
  {1,"M_EPI1", M_Episode},
  {1,"M_EPI2", M_Episode},
  {1,"M_EPI3", M_Episode}
};

static const menu_t EpiDef3 =
{
  ep_end-1,        // # of menu items
  EpisodeMenu3,   // menuitem_t ->
  M_DrawEpisode, // drawing routine ->
  48,63,         // x,y
  &MainDef,0,
};

// The definitions of the Episodes menu

static const menuitem_t EpisodeMenu[]=
{
  {1,"M_EPI1", M_Episode},
  {1,"M_EPI2", M_Episode},
  {1,"M_EPI3", M_Episode},
  {1,"M_EPI4", M_Episode}
};

static const menu_t EpiDef =
{
  ep_end,        // # of menu items
  EpisodeMenu,   // menuitem_t ->
  M_DrawEpisode, // drawing routine ->
  48,63,         // x,y
  &MainDef,0,
};

// numerical values for the New Game menu items

enum
{
  killthings,
  toorough,
  hurtme,
  violence,
  nightmare,
  newg_end
};

// The definitions of the New Game menu

static const menuitem_t NewGameMenu[]=
{
  {1,"M_JKILL", M_ChooseSkill},
  {1,"M_ROUGH", M_ChooseSkill},
  {1,"M_HURT",  M_ChooseSkill},
  {1,"M_ULTRA", M_ChooseSkill},
  {1,"M_NMARE", M_ChooseSkill}
};

static const menu_t NewDef =
{
  newg_end,       // # of menu items
  NewGameMenu,    // menuitem_t ->
  M_DrawNewGame,  // drawing routine ->
  34,34,          // x,y
  &MainDef,0,
};

//
//    M_Episode
//

void M_DrawEpisode(void)
{
  // CPhipps - patch drawing updated
  V_DrawNamePatch(54, 38, 0, "M_EPISOD", CR_DEFAULT, VPT_STRETCH);
}

void M_Episode(int choice)
{
  if ( (_g->gamemode == shareware) && choice)
  {
    M_StartMessage(SWSTRING,NULL,false); // Ty 03/27/98 - externalized
    _g->itemOn = 0;
    return;
  }

  // Yet another hack...
  if ( (_g->gamemode == registered) && (choice > 2))
    {
    lprintf( LO_WARN,
     "M_Episode: 4th episode requires UltimateDOOM\n");
    choice = 0;
    }

  _g->epi = choice;
  M_SetupNextMenu(&NewDef);
  _g->itemOn = 2; //Set hurt me plenty as default difficulty
}

//
// M_NewGame
//

extern int plat_has_level(int map);     // port/w_sd_wad.c
static int startlevel = 1;

void M_DrawNewGame(void)
{
  // CPhipps - patch drawing updated
  /* JT5295 port: LEFT and RIGHT choose the level to start with */
  static char title[] = "< LEVEL 1 >";

  if (!plat_has_level(2))
  {
    T_Centre(8, "WIE SCHWER?", T_RED);
    return;
  }
  title[8] = '0' + startlevel;
  T_Centre(8, title, T_RED);
}

void M_NewGame(int choice)
{
    if ( _g->gamemode == commercial )
    {
		M_SetupNextMenu(&NewDef);
		_g->itemOn = 2; //Set hurt me plenty as default difficulty
	}else if (_g->gamemode == shareware) // only one episode: nothing to choose
	{
		_g->epi = 0;
		M_SetupNextMenu(&NewDef);
		_g->itemOn = 2;
	}else if (_g->gamemode == registered)
        M_SetupNextMenu(&EpiDef3);
    else
        M_SetupNextMenu(&EpiDef);
}

// CPhipps - static
static void M_VerifyNightmare(int ch)
{
    if (ch != key_enter)
        return;

    G_DeferedInitNew(nightmare,_g->epi+1,startlevel);
}

void M_ChooseSkill(int choice)
{
    if (choice == nightmare)
    {   // Ty 03/27/98 - externalized
        M_StartMessage(NIGHTMARE,M_VerifyNightmare,true);
		_g->itemOn = 0;
    }
    else
    {
        G_DeferedInitNew(choice,_g->epi+1,startlevel);
		M_ClearMenus ();
    }    
}

/////////////////////////////
//
// LOAD GAME MENU
//

/* Changed for the JT5295 port: five slots, drawn as text. */
static void M_DrawSlots(const char* title)
{
  T_Centre(8, title, T_RED);
  for (int i = 0; i < SAVE_SLOTS; i++)
    T_Narrow(SLOTS_X, SLOTS_Y + i * LINEHEIGHT, _g->savegamestrings[i], i == _g->itemOn ? T_AMBER : T_WHITE);
}

static const menuitem_t LoadMenue[SAVE_SLOTS]=
{
    {1,"", M_LoadSelect}, {1,"", M_LoadSelect}, {1,"", M_LoadSelect}, {1,"", M_LoadSelect}, {1,"", M_LoadSelect},
};

static const menu_t LoadDef = { SAVE_SLOTS, LoadMenue, M_DrawLoad, SLOTS_X,SLOTS_Y, &MainDef,2 };

void M_DrawLoad(void) { M_DrawSlots("LADEN"); }

void M_LoadSelect(int choice)
{
  if (!G_SlotUsed(choice))
    return;
  G_LoadGame(choice, false);
  M_ClearMenus ();
}

void M_LoadGame (int choice)
{
  M_SetupNextMenu(&LoadDef);
  G_UpdateSaveGameStrings();
}

const static menuitem_t SaveMenu[SAVE_SLOTS]=
{
  {1,"", M_SaveSelect}, {1,"", M_SaveSelect}, {1,"", M_SaveSelect}, {1,"", M_SaveSelect}, {1,"", M_SaveSelect},
};

const static menu_t SaveDef = { SAVE_SLOTS, SaveMenu, M_DrawSave, SLOTS_X,SLOTS_Y, &MainDef,3 };

void M_DrawSave(void) { M_DrawSlots("SPEICHERN"); }

static void M_VerifySave(int ch)
{
  if (ch != key_enter)
    return;
  G_SaveGame(_g->saveSlot, NULL);
  M_ClearMenus ();
}

void M_SaveSelect(int choice)
{
  _g->saveSlot = choice;
  if (G_SlotUsed(choice))
    M_StartMessage("Überschreiben?\n\nAuslöser: Ja\nPower: Nein", M_VerifySave, true);
  else
    M_VerifySave(key_enter);
}

void M_SaveGame (int choice)
{
  if (!_g->usergame || _g->gamestate != GS_LEVEL || _g->player.playerstate != PST_LIVE)
  {
    M_StartMessage(SAVEDEAD,NULL,false); // Ty 03/27/98 - externalized
    return;
  }
  M_SetupNextMenu(&SaveDef);
  G_UpdateSaveGameStrings();
}

/////////////////////////////
//
// OPTIONS MENU
//

// numerical values for the Options menu items

enum
{                                                   // phares 3/21/98
  endgame,
  messages,
  alwaysrun,
  showfps,
  fpslimit,
  gamma,
  opt_end
};

// The definitions of the Options menu

static const menuitem_t OptionsMenu[]=
{
  // killough 4/6/98: move setup to be a sub-menu of OPTIONs
  {1,"M_ENDGAM", M_EndGame},
  {1,"M_MESSG",  M_ChangeMessages},
  {1,"M_ARUN",   M_ChangeAlwaysRun},
  {1,"M_FPS",    M_ChangeFPS},
  {2,"M_LIMIT",  M_ChangeLimit},
  {2,"M_GAMMA",   M_ChangeGamma}
};

const static menu_t OptionsDef =
{
  opt_end,
  OptionsMenu,
  M_DrawOptions,
  32,27,
  &MainDef,1,
};

//
// M_Options
//
void M_DrawOptions(void)
{
  T_Centre(8, "OPTIONEN", T_RED);
}

void M_Options(int choice)
{
  M_SetupNextMenu(&OptionsDef);
}

/////////////////////////////
//
// SOUND VOLUME MENU
//

// numerical values for the Sound Volume menu items
// The 'empty' slots are where the sliding scales appear.

enum
{
  sfx_vol,
  sfx_empty1,
  music_vol,
  sfx_empty2,
  sound_end
};

// The definitions of the Sound Volume menu

static const menuitem_t SoundMenu[]=
{
  {2,"M_SFXVOL",M_SfxVol},
  {-1,"",0},
  {2,"M_MUSVOL",M_MusicVol},
  {-1,"",0}
};

static const menu_t SoundDef =
{
  sound_end,
  SoundMenu,
  M_DrawSound,
  80,64,
  &OptionsDef,4,
};

//
// Change Sfx & Music volumes
//

void M_DrawSound(void)
{
  // CPhipps - patch drawing updated
  V_DrawNamePatch(60, 38, 0, "M_SVOL", CR_DEFAULT, VPT_STRETCH);

  M_DrawThermo(SoundDef.x,SoundDef.y+LINEHEIGHT*(sfx_vol+1),16,_g->snd_SfxVolume);

  M_DrawThermo(SoundDef.x,SoundDef.y+LINEHEIGHT*(music_vol+1),16,_g->snd_MusicVolume);
}

void M_Sound(int choice)
{
  M_SetupNextMenu(&SoundDef);
}

void M_SfxVol(int choice)
{
  switch(choice)
    {
    case 0:
      if (_g->snd_SfxVolume)
        _g->snd_SfxVolume--;
      break;
    case 1:
      if (_g->snd_SfxVolume < 15)
        _g->snd_SfxVolume++;
      break;
    }

  G_SaveSettings();

  S_SetSfxVolume(_g->snd_SfxVolume /* *8 */);
}

void M_MusicVol(int choice)
{
  switch(choice)
    {
    case 0:
      if (_g->snd_MusicVolume)
        _g->snd_MusicVolume--;
      break;
    case 1:
      if (_g->snd_MusicVolume < 15)
        _g->snd_MusicVolume++;
      break;
    }

  G_SaveSettings();

  S_SetMusicVolume(_g->snd_MusicVolume /* *8 */);
}

/////////////////////////////
//
// M_EndGame
//

static void M_EndGameResponse(int ch)
{
  if (ch != key_enter)
    return;

  // killough 5/26/98: make endgame quit if recording or playing back demo
  if (_g->singledemo)
    G_CheckDemoStatus();

  M_ClearMenus ();
  D_StartTitle ();
}

void M_EndGame(int choice)
{
  M_StartMessage(ENDGAME,M_EndGameResponse,true); // Ty 03/27/98 - externalized
}

/////////////////////////////
//
//    Toggle messages on/off
//

void M_ChangeMessages(int choice)
{
  // warning: unused parameter `int choice'
  choice = 0;
  _g->showMessages = 1 - _g->showMessages;

  if (!_g->showMessages)
    _g->player.message = MSGOFF; // Ty 03/27/98 - externalized
  else
    _g->player.message = MSGON ; // Ty 03/27/98 - externalized

  _g->message_dontfuckwithme = true;

  G_SaveSettings();
}


void M_ChangeAlwaysRun(int choice)
{
    // warning: unused parameter `int choice'
    choice = 0;
    _g->alwaysRun = 1 - _g->alwaysRun;

    if (!_g->alwaysRun)
      _g->player.message = RUNOFF; // Ty 03/27/98 - externalized
    else
      _g->player.message = RUNON ; // Ty 03/27/98 - externalized

    G_SaveSettings();
}

/* JT5295 port: pictures per second, bottom right (d_main.c) */
void M_ChangeFPS(int choice)
{
    _g->fps_show = !_g->fps_show;
    G_SaveSettings();
}

/* JT5295 port: at most this many pictures per second, 0 = as many as it can (port/i_system_jt5295.c). Left: fewer, right: more, shutter: round. */
extern unsigned plat_fps_limit;

void M_ChangeLimit(int choice)
{
    static const byte limits[] = { 30, 35, 40, 50, 60, 0 };
    const int last = sizeof limits - 1;
    int i = last;

    while (i && limits[i] != plat_fps_limit)
        i--;
    if (choice == 0)
        i = i ? i - 1 : 0;
    else if (choice == 1)
        i = i < last ? i + 1 : last;
    else                                // off, 60, 50, .. 30, off
        i = i ? i - 1 : last;
    plat_fps_limit = limits[i];
    G_SaveSettings();
}

void M_ChangeGamma(int choice)
{
	switch(choice)
    {
		case 0:
		  if (_g->gamma)
			_g->gamma--;
		  break;
		case 1:
		  if (_g->gamma < 4)
			_g->gamma++;
		  break;
		case 2:       // the shutter: round and round
		  _g->gamma = (_g->gamma + 1) % 5;
		  break;
    }
	V_SetPalLump(_g->gamma);
	V_SetPalette(0);
	_g->st_palette = 0;

    G_SaveSettings();
}

//
// End of Original Menus
//
/////////////////////////////////////////////////////////////////////////////

/////////////////////////////
//
// General routines used by the Setup screens.
//

//
// M_InitDefaults()
//
// killough 11/98:
//
// This function converts all setup menu entries consisting of cfg
// variable names, into pointers to the corresponding default[]
// array entry. var.name becomes converted to var.def.
//

static void M_InitDefaults(void)
{

}

//
// End of Setup Screens.
//
/////////////////////////////////////////////////////////////////////////////


/////////////////////////////////////////////////////////////////////////////
//
// M_Responder
//
// Examines incoming keystrokes and button pushes and determines some
// action based on the state of the system.
//

boolean M_Responder (event_t* ev)
{
    int    ch;

    ch = -1; // will be changed to a legit char if we're going to use it here


    // Mouse input processing removed

    // Process keyboard input

    if (ev->type == ev_keydown)
    {
        ch = ev->data1;               // phares 4/11/98:
    }                             // down so you can get at the !,#,


    if (ch == -1)
        return false; // we can't use the event here

    // Take care of any messages that need input

    if (_g->messageToPrint)
    {
        if (_g->messageNeedsInput == true &&
                !(ch == ' ' || ch == 'n' || ch == 'y' || ch == key_escape || ch == key_fire || ch == key_enter)) // phares
            return false;

        _g->menuactive = _g->messageLastMenuActive;
        _g->messageToPrint = 0;
        if (messageRoutine)
            messageRoutine(ch);

        _g->menuactive = false;
        S_StartSound(NULL,sfx_swtchx);
        return true;
    }

    // Pop-up Main menu?

    if (!_g->menuactive)
    {
        if (ch == key_escape)                                     // phares
        {
            M_StartControlPanel ();
            S_StartSound(NULL,sfx_swtchn);
            return true;
        }
        return false;
    }

    // From here on, these navigation keys are used on the BIG FONT menus
    // like the Main Menu.

    if (ch == key_menu_down)                             // phares 3/7/98
    {
        do
        {
            if (_g->itemOn+1 > _g->currentMenu->numitems-1)
                _g->itemOn = 0;
            else
                _g->itemOn++;
            S_StartSound(NULL,sfx_pstop);
        }
        while(_g->currentMenu->menuitems[_g->itemOn].status==-1);
        return true;
    }

    if (ch == key_menu_up)                               // phares 3/7/98
    {
        do
        {
            if (!_g->itemOn)
                _g->itemOn = _g->currentMenu->numitems-1;
            else
                _g->itemOn--;
            S_StartSound(NULL,sfx_pstop);
        }
        while(_g->currentMenu->menuitems[_g->itemOn].status==-1);
        return true;
    }

    if (_g->currentMenu == &NewDef && (ch == key_menu_left || ch == key_menu_right) && plat_has_level(2))
    {
        startlevel += ch == key_menu_left ? -1 : 1;
        startlevel = startlevel < 1 ? 9 : startlevel > 9 ? 1 : startlevel;
        return true;
    }

    if (ch == key_menu_left)                             // phares 3/7/98
    {
        if (_g->currentMenu->menuitems[_g->itemOn].routine &&
                _g->currentMenu->menuitems[_g->itemOn].status == 2)
        {
            S_StartSound(NULL,sfx_stnmov);
            _g->currentMenu->menuitems[_g->itemOn].routine(0);
        }
        return true;
    }

    if (ch == key_menu_right)                            // phares 3/7/98
    {
        if (_g->currentMenu->menuitems[_g->itemOn].routine &&
                _g->currentMenu->menuitems[_g->itemOn].status == 2)
        {
            S_StartSound(NULL,sfx_stnmov);
            _g->currentMenu->menuitems[_g->itemOn].routine(1);
        }
        return true;
    }

    if (ch == key_menu_enter)                            // phares 3/7/98
    {
        if (_g->currentMenu->menuitems[_g->itemOn].routine &&
                _g->currentMenu->menuitems[_g->itemOn].status)
        {
            if (_g->currentMenu->menuitems[_g->itemOn].status == 2)
            {
                _g->currentMenu->menuitems[_g->itemOn].routine(2);   // JT5295 port: one further, from the last to the first
                S_StartSound(NULL,sfx_stnmov);
            }
            else
            {
                _g->currentMenu->menuitems[_g->itemOn].routine(_g->itemOn);
                S_StartSound(NULL,sfx_pistol);
            }
        }
        //jff 3/24/98 remember last skill selected
        // killough 10/98 moved to skill-specific functions
        return true;
    }

    if (ch == key_menu_escape)                           // phares 3/7/98
    {
        M_ClearMenus ();
        S_StartSound(NULL,sfx_swtchx);
        return true;
    }

	//Allow being able to go back in menus ~Kippykip
	if (ch == key_fire)                           // phares 3/7/98
    {
		//If the prevMenu == NULL (Such as main menu screen), then just get out of the menu altogether
		if(_g->currentMenu->prevMenu == NULL)
		{
			M_ClearMenus();
		}else //Otherwise, change to the parent menu and match the row used to get there.
		{
			short previtemOn = _g->currentMenu->previtemOn; //Temporarily store this so after menu change, we store the last row it was on.
			M_SetupNextMenu(_g->currentMenu->prevMenu);					
			_g->itemOn = previtemOn;
		}
        S_StartSound(NULL,sfx_swtchx);
        return true;		
    }
	
    return false;
}

//
// End of M_Responder
//
/////////////////////////////////////////////////////////////////////////////

/////////////////////////////////////////////////////////////////////////////
//
// General Routines
//
// This displays the Main menu and gets the menu screens rolling.
// Plus a variety of routines that control the Big Font menu display.
// Plus some initialization for game-dependant situations.

void M_StartControlPanel (void)
{
  // intro might call this repeatedly

  if (_g->menuactive)
    return;

  //jff 3/24/98 make default skill menu choice follow -skill or defaultskill
  //from command line or config file
  //
  // killough 10/98:
  // Fix to make "always floating" with menu selections, and to always follow
  // defaultskill, instead of -skill.

  _g->menuactive = 1;
  _g->currentMenu = &MainDef;         // JDC
}

/* Changed for the JT5295 port: the menu graphics (made for 320 columns) are replaced by short texts in large letters. */
static const char* M_ItemText(const char* lump)
{
    static const char *const text[][2] = {
        {"M_NGAME", "NEUES SPIEL"}, {"M_OPTION", "OPTIONEN"}, {"M_LOADG", "LADEN"}, {"M_SAVEG", "SPEICHERN"}, {"M_QUITG", "ZU PIXELOS"}, {"M_ENDGAM", "SPIEL BEENDEN"},
        {"M_JKILL", "I'M TOO YOUNG TO DIE"}, {"M_ROUGH", "HEY, NOT TOO ROUGH"}, {"M_HURT", "HURT ME PLENTY"},      // as in 1993
        {"M_ULTRA", "ULTRA-VIOLENCE"}, {"M_NMARE", "NIGHTMARE!"},
        {"M_EPI1", "TEIL 1"}, {"M_EPI2", "TEIL 2"}, {"M_EPI3", "TEIL 3"}, {"M_EPI4", "TEIL 4"},
    };
    static char bright[24];

    if (!strcmp(lump, "M_MESSG")) return _g->showMessages ? "MELDUNGEN: AN" : "MELDUNGEN: AUS";
    if (!strcmp(lump, "M_ARUN"))  return _g->alwaysRun ? "RENNEN: AN" : "RENNEN: AUS";
    if (!strcmp(lump, "M_FPS"))   return _g->fps_show ? "FPS: AN" : "FPS: AUS";
    if (!strcmp(lump, "M_LIMIT"))
    {
        if (!plat_fps_limit)
            return "FPS-LIMIT: AUS";
        sprintf(bright, "FPS-LIMIT: %u", plat_fps_limit);
        return bright;
    }
    if (!strcmp(lump, "M_GAMMA")) { sprintf(bright, "HELLIGKEIT: %d", _g->gamma + 1); return bright; }
    for (unsigned i = 0; i < sizeof text / sizeof text[0]; i++)
        if (!strcmp(lump, text[i][0])) return text[i][1];
    return lump;
}

//
// M_Drawer
// Called after the view has been rendered,
// but before it has been blitted.
//
// killough 9/29/98: Significantly reformatted source
//

void M_Drawer (void)
{
    /* Changed for the JT5295 port: the picture behind a menu is darkened, red letters on a red title are hard to read. The status bar
     * is left alone, it is not drawn again every frame. */
    /* With the brightness selected it stays as it is, to see what the setting does. */
    if (_g->messageToPrint || (_g->menuactive && !(_g->currentMenu == &OptionsDef && _g->itemOn == gamma)))
    {
        const byte* dark = colormaps + 18*256;

        if (v_direct)
        {
            // 7/16 of the brightness, and of the distance from grey, four at a time
            unsigned int* w = (unsigned int*)v_y;
            for (int n = SCREENPITCH * ST_TOP_ROW / 4; n; n--, w++)
                *w = ((*w >> 1) & 0x7f7f7f7f) - ((*w >> 4) & 0x0f0f0f0f);
            w = (unsigned int*)v_vu;
            for (int n = SCREENPITCH * ST_TOP_ROW / 8; n; n--, w++)
                *w = ((*w >> 1) & 0x7f7f7f7f) - ((*w >> 4) & 0x0f0f0f0f) + 0x48484848;
        }
        else {
        byte* p = _g->screens[0].data;

        for (int n = SCREENPITCH * (_g->gamestate == GS_LEVEL ? ST_TOP_ROW : SCREENHEIGHT); n; n--, p++)
            *p = dark[*p];
        }
    }

    // Horiz. & Vertically center string and print it.
    // killough 9/29/98: simplified code, removed 40-character width limit
    if (_g->messageToPrint)
    {
        int lines = 1;
        for (const char* p = _g->messageString; *p; p++)
            lines += *p == '\n';

        int y = (ST_TOP_ROW - lines * 20) / 2 + 3;
        for (const char* p = _g->messageString; ; p++, y += 20)
        {
            char line[40];
            int n = 0;

            for (; *p && *p != '\n'; p++)
                if (n < (int)sizeof line - 1)
                    line[n++] = *p;
            line[n] = 0;
            T_Centre(y, line, T_WHITE);
            if (!*p)
                break;
        }
    }
    else
        if (_g->menuactive)
        {
            int x,y,max,i;

            if (_g->currentMenu->routine)
                _g->currentMenu->routine();     // call Draw routine

            // DRAW MENU

            x = _g->currentMenu->x;
            y = _g->currentMenu->y;
            max = _g->currentMenu->numitems;
            const int step = _g->currentMenu == &MainDef ? 19 : max > 5 ? 20 : LINEHEIGHT;      // all of them end above the status bar

            for (i=0;i<max;i++)
            {
                if (_g->currentMenu->menuitems[i].name[0])
                {
                    const char* text = M_ItemText(_g->currentMenu->menuitems[i].name);
                    const int colour = i == _g->itemOn ? T_AMBER : T_WHITE;

                    if (_g->currentMenu == &NewDef)
                        T_Narrow(x, y, text, colour);
                    else
                        T_Draw(x, y, text, 2, colour);
                }
                y += step;
            }

            // DRAW SKULL
            V_DrawPatchNoScale(x - 26, _g->currentMenu->y - 3 + _g->itemOn*step, W_CacheLumpName(skullName[_g->whichSkull]));
        }
}

//
// M_ClearMenus
//
// Called when leaving the menu screens for the real world

void M_ClearMenus (void)
{
  G_StoreSettings();
  _g->menuactive = 0;
  _g->itemOn = 0;
}

//
// M_SetupNextMenu
//
void M_SetupNextMenu(const menu_t *menudef)
{
  G_StoreSettings();            // on the way out of the options
  _g->currentMenu = menudef;
  _g->itemOn = 0;
}

/////////////////////////////
//
// M_Ticker
//
void M_Ticker (void)
{
  if (--_g->skullAnimCounter <= 0)
    {
      _g->whichSkull ^= 1;
      _g->skullAnimCounter = 8;
    }
}

/////////////////////////////
//
// Message Routines
//

void M_StartMessage (const char* string,void* routine,boolean input)
{
  _g->messageLastMenuActive = _g->menuactive;
  _g->messageToPrint = 1;
  _g->messageString = string;
  messageRoutine = routine;
  _g->messageNeedsInput = input;
  _g->menuactive = true;
  return;
}


/////////////////////////////
//
// Thermometer Routines
//

//
// M_DrawThermo draws the thermometer graphic for Mouse Sensitivity,
// Sound Volume, etc.
//
// proff/nicolas 09/20/98 -- changed for hi-res
// CPhipps - patch drawing updated
//
void M_DrawThermo(int x,int y,int thermWidth,int thermDot )
{
    int          xx;
    int           i;
    /*
   * Modification By Barry Mead to allow the Thermometer to have vastly
   * larger ranges. (the thermWidth parameter can now have a value as
   * large as 200.      Modified 1-9-2000  Originally I used it to make
   * the sensitivity range for the mouse better. It could however also
   * be used to improve the dynamic range of music and sound affect
   * volume controls for example.
   */
    int horizScaler; //Used to allow more thermo range for mouse sensitivity.
    thermWidth = (thermWidth > 200) ? 200 : thermWidth; //Clamp to 200 max
    horizScaler = (thermWidth > 23) ? (200 / thermWidth) : 8; //Dynamic range
    xx = x;

    int thermm_lump = W_GetNumForName("M_THERMM");

    V_DrawNamePatch(xx, y, 0, "M_THERML", CR_DEFAULT, VPT_STRETCH);

    xx += 8;
    for (i=0;i<thermWidth;i++)
    {
        V_DrawNumPatch(xx, y, 0, thermm_lump, CR_DEFAULT, VPT_STRETCH);
        xx += horizScaler;
    }

    xx += (8 - horizScaler);  /* make the right end look even */

    V_DrawNamePatch(xx, y, 0, "M_THERMR", CR_DEFAULT, VPT_STRETCH);
    V_DrawNamePatch((x+8)+thermDot*horizScaler,y,0,"M_THERMO",CR_DEFAULT,VPT_STRETCH);
}

/////////////////////////////
//
// String-drawing Routines
//

//
// Find string width from hu_font chars
//

int M_StringWidth(const char* string)
{
  int i, c, w = 0;
  for (i = 0;(size_t)i < strlen(string);i++)
    w += (c = toupper(string[i]) - HU_FONTSTART) < 0 || c >= HU_FONTSIZE ?
      4 : _g->hu_font[c]->width;
  return w;
}

//
//    Find string height from hu_font chars
//

int M_StringHeight(const char* string)
{
  int i, h, height = h = _g->hu_font[0]->height;
  for (i = 0;string[i];i++)            // killough 1/31/98
    if (string[i] == '\n')
      h += height;
  return h;
}

//
//    Write a string using the hu_font
//
void M_WriteText (int x,int y,const char* string)
{
    int   w;
    const char* ch;
    int   c;
    int   cx;
    int   cy;

    ch = string;
    cx = x;
    cy = y;

    while(1) {
        c = *ch++;
        if (!c)
            break;
        if (c == '\n') {
            cx = x;
            cy += 12;
            continue;
        }

        c = toupper(c) - HU_FONTSTART;
        if (c < 0 || c>= HU_FONTSIZE)
        {
            cx += 4;
            continue;
        }

        w = _g->hu_font[c]->width;
        V_DrawPatchNoScale(cx, cy, _g->hu_font[c]);
        cx+=w;
    }
}

/////////////////////////////
//
// Initialization Routines to take care of one-time setup
//

//
// M_Init
//
void M_Init(void)
{
  M_InitDefaults();                // killough 11/98
  _g->currentMenu = &MainDef;
  _g->menuactive = 0;
  _g->whichSkull = 0;
  _g->skullAnimCounter = 10;
  _g->messageToPrint = 0;
  _g->messageString = NULL;
  _g->messageLastMenuActive = _g->menuactive;

}

//
// End of General Routines
//
/////////////////////////////////////////////////////////////////////////////
