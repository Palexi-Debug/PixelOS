/*
 * s_sound.c - silent. The camera's speaker is disconnected, so the JT5295 port has no sound at all: the engine still says what should be
 * heard, and nothing happens. This replaces GBADoom's channel handling, the port's mixer and 210 KB of samples.
 */
#include "doomdef.h"
#include "s_sound.h"

void S_Init(int sfxVolume, int musicVolume) { }
void S_Stop(void) { }
void S_Start(void) { }
void S_StartSound(mobj_t *origin, int sound_id) { }
void S_StartSound2(degenmobj_t *origin, int sound_id) { }
void S_StartSoundAtVolume(mobj_t *origin, int sound_id, int volume) { }
void S_StopSound(void *origin) { }
void S_StartMusic(int music_id) { }
void S_ChangeMusic(int music_id, int looping) { }
void S_StopMusic(void) { }
void S_PauseSound(void) { }
void S_ResumeSound(void) { }
void S_UpdateSounds(void *listener) { }
void S_SetMusicVolume(int volume) { }
void S_SetSfxVolume(int volume) { }
