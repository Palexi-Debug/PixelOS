/* messen_chip.c - was nur auf dem Chip geht (im Nachbau ersetzt durch sim_sdk.c). Nur lesen und den Befehls-Cache leeren wie der Starter im SDK. */
#if DOOM_MESSEN
#include <appotech/soc.h>
void mess_icache_drop(void)
{
    if (apx_spr_read(0x2000) & 1u) {
        apx_spr_write(0x2000, apx_spr_read(0x2000) & ~1u);
        apx_spr_write(0x2008, 0);
        apx_spr_write(0x2000, apx_spr_read(0x2000) | 1u);
    }
}
uint32_t mess_spr(unsigned n) { return apx_spr_read(n); }
#endif
