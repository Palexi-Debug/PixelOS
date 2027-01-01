/* Messwerte als Textzeilen ins SDK-Log; am PC mit tools/px_debug.py lesen. */
#ifndef PX_DBG_H
#define PX_DBG_H
#include <stdio.h>
#include "app.h"

static void px_dbg_text(const char *s) { fputs(s, stdout); }
static void px_dbg_num(const char *name, uint32_t v) {
    char t[12]; px_num(t, v, 1); px_dbg_text(name); px_dbg_text(t);
}
/* Ticks (32768 Hz) als Millisekunden mit einer Nachkommastelle. */
static void px_dbg_ms(const char *name, uint32_t ticks) {
    uint32_t tenth = (uint32_t)((uint64_t)ticks * 10000u / 32768u);
    px_dbg_num(name, tenth / 10); px_dbg_num(".", tenth % 10); px_dbg_text("ms");
}
#endif
