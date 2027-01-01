/* Messversion (make BUILD=build/messen EXTRA_CFLAGS=-DDOOM_MESSEN=1): wohin die Zeit geht. Ohne den Schalter bleibt davon nichts uebrig. */
#ifndef MESSEN_H
#define MESSEN_H
#if DOOM_MESSEN
enum { M_SPIEL, M_WAENDE, M_FLAECHEN, M_FIGUREN, M_REST, M_LEISTE, M_WARTEN, M_ABFRAGE, M_ANZAHL };
void mess_mark(unsigned phase);          /* ab hier laeuft diese Phase */
void mess_chip(void);                    /* vor dem Laden der WAD: deren Speicher ist noch frei */
void mess_scenes(void (*display)(void)); /* einmal, sobald ein Level laeuft */
void mess_frame(void);                   /* ein Bild ist abgeschickt */
void mess_save(void);                    /* DOOMMESS.TXT auf die Karte */
void mess_poll_begin(void), mess_poll_end(void);
void mess_finish(void);
extern int mess_view, mess_x, mess_y, mess_no_present;
extern unsigned mess_angle;
#else
#define mess_mark(p) ((void)0)
#endif
#endif
