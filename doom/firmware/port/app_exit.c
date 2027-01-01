/* app_exit.c - "Zu PixelOS": the picture melts away, Claude walks home, and PixelOS replaces DOOM in memory: from its slot in the internal
 * flash (os_flash.c), or from the card on a camera that has none there yet. If both fail the camera restarts. */
#include <appotech/power.h>
#include "doomtype.h"
#include "f_wipe.h"
#include "i_system_e32.h"
#include "plat.h"
#include "plat_video.h"
#include "messen.h"

extern void plat_draw_home(unsigned part);
extern void os_start(const char *card_path);

void plat_quit(void)
{
#if DOOM_MESSEN
    mess_finish();
#endif
    plat_draw_home(0);
    plat_wait_shown();
    wipe_initMelt();
    while (!wipe_ScreenWipe(1)) I_ShowMelt_e32();

    const uint32_t start = plat_ms();
    for (uint32_t t; (t = plat_ms() - start) < 1000u;) {
        plat_draw_home(1u + t / 10u);
        plat_present();
    }
    plat_draw_home(100);
    plat_present();
    plat_wait_shown();
    os_start("0:/APPS/PIXELOS.APX");
    (void)apx_reboot();
}
