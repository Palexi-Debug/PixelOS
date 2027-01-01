/* t_text.h - readable text for the 220x176 panel (JT5295 port): PixelOS's 5x7 font, usually doubled, light on a black outline.
 * DOOM's own red letters were made for 320x200 on a monitor. Strings are UTF-8; lower case is shown as upper case, umlauts work. */
#ifndef T_TEXT_H
#define T_TEXT_H
enum { T_WHITE, T_AMBER, T_RED, T_GREY, T_GREEN, T_BLUE, T_DARK, T_BLACK, T_COLOURS };
int  T_Width(const char* s, int scale);
int  T_Fit(const char* s);                     /* 2 if it fits the screen doubled, else 1 */
void T_Plain(int x, int y, const char* s, int scale, int colour);
void T_Draw(int x, int y, const char* s, int scale, int colour);   /* with outline */
void T_Narrow(int x, int y, const char* s, int colour);              /* as tall as scale 2, 9 pixels per letter, with outline, no umlauts */
void T_Centre(int y, const char* s, int colour);
void T_Metal(int x, int y, const char* s, const byte ramp[7], int shadow);   /* engraved: one palette colour per row, colour shadow below right */
void T_Rect(int x, int y, int w, int h, int colour);
#endif
