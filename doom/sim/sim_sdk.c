/* Ersatz fuer das Kamera-SDK im Nachbau: jeder Aufruf geht als "l.nop 0x1nn" an orsim. */
#include <appotech/power.h>
#include <appotech/audio.h>
#include <appotech/usb.h>
#include <appotech/debug.h>
#include <appotech/soc.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <appotech/buttons.h>
#include <appotech/display.h>
#include <appotech/storage.h>
#include <appotech/spi.h>
#include <appotech/uart.h>
static uint32_t call(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e);
#define SYS(name, n) __asm__(".section .text." #name ",\"ax\"\n.global " #name "\n.type " #name ",@function\n" #name ": l.nop " #n "\n l.jr r9\n l.nop\n.size " #name ",.-" #name "\n.text\n")
SYS(apx_ticks, 0x100); SYS(sim_putc, 0x101); SYS(sim_keys, 0x102); SYS(sim_frame, 0x103); SYS(sim_read, 0x105); SYS(sim_close, 0x106); SYS(sim_seek, 0x107); SYS(sim_exit, 0x108); SYS(sim_busy, 0x109); SYS(sim_write, 0x10a); SYS(sim_unlink, 0x10b); SYS(sim_rename, 0x10c); SYS(sim_mkdir, 0x10d); SYS(sim_create, 0x10e);
/* Groesse kommt in r12 zurueck */
__asm__(".section .text.sim_open,\"ax\"\n.global sim_open\n.type sim_open,@function\nsim_open: l.nop 0x104\n l.sw 0(r4),r12\n l.jr r9\n l.nop\n.size sim_open,.-sim_open\n"
        ".section .text.entry,\"ax\"\n.global _start\n.type _start,@function\n_start: l.movhi r1,hi(__stack_top)\n l.ori r1,r1,lo(__stack_top)\n l.movhi r0,0\n l.jal main\n l.nop\n l.or r3,r11,r11\n l.nop 0x108\n.size _start,.-_start\n.text\n");
extern void sim_putc(int c), sim_exit(int), sim_close(uint32_t), sim_seek(uint32_t, uint32_t);
extern uint32_t sim_keys(void), sim_open(const char *, uint32_t *), sim_read(uint32_t, void *, uint32_t), sim_busy(void);
extern int sim_write(uint32_t, const void *, uint32_t), sim_unlink(const char *), sim_rename(const char *, const char *), sim_mkdir(const char *), sim_create(const char *);
extern int sim_frame(unsigned w, unsigned h, const uint8_t *y, const uint8_t *c, unsigned pitch);
/* Die Abfrage kostet auf der Kamera rund 5000 Takte (gemessen) */
static void burn(unsigned n) { while (n--) __asm__ volatile("l.nop"); }
/* -set sim_traege 1: Tasten wie sdk/src/buttons.c. Eine Abfrage waehlt den Eingang, eine startet die Messung, eine holt sie ab (dazwischen je 2 Ticks), dann muss der Wert 20 ms halten.
 * Wird zu selten abgefragt, gehen kurze Druecker verloren (so geschehen im Spiel-Menue mit 9 Bildern je Sekunde). AN/AUS haengt nicht an der Messung. */
int sim_traege __attribute__((section(".data"))) = 0;
static uint32_t key_state, key_raw, key_cand, key_since, key_next; static int key_active; static uint32_t key_settled;
void apx_buttons_init(void) {}
void apx_buttons_poll(void) {
    burn(950);
    if (!sim_traege) return;
    const uint32_t now = apx_ticks(), all = sim_keys(); uint32_t raw = key_raw & ~APX_BUTTON_POWER;
    if (key_active) { if ((int32_t)(now - key_settled) >= 0) { if (key_active == 1) { key_active = 2; key_settled = now + 2u; } else { raw = all & ~APX_BUTTON_POWER; key_active = 0; key_next = now + 164u; } } }
    else if ((int32_t)(now - key_next) >= 0) { key_active = 1; key_settled = now + 2u; }
    key_raw = raw |= all & APX_BUTTON_POWER;
    if (raw != key_cand) { key_cand = raw; key_since = now; }
    if (key_cand != key_state && now - key_since >= 656u) key_state = key_cand;
}
void apx_buttons_get_info(struct apx_buttons_info *i) { memset(i, 0, sizeof *i); i->state = sim_traege ? key_state : sim_keys(); }
/* Wie sdk/src/display.c: Ein Bild wird nur eingereiht. Jede Abfrage schickt einen von acht Befehlen, erst die neunte startet die Uebertragung. */
static struct { unsigned w, h, pitch, step; const uint8_t *y, *c; int queued; } lcd; static uint32_t lcd_transfers;
void apx_display_init(void) {} void apx_display_shutdown(void) {}
uint32_t apx_display_dma_transfers(void) { return lcd_transfers; }
void apx_display_poll(void) {
    if (!lcd.queued) return;
    if (lcd.step < 8u) { burn(lcd.step == 7u ? 600 : 800); lcd.step++; return; }
    (void)sim_frame(lcd.w, lcd.h, lcd.y, lcd.c, lcd.pitch); lcd.queued = 0; lcd_transfers++;
}
enum apx_display_state apx_display_status(void) { return lcd.queued || sim_busy() ? APX_DISPLAY_BUSY : APX_DISPLAY_READY; }
int apx_display_blit_nv21(unsigned x, unsigned y, unsigned w, unsigned h, const uint8_t *l, const uint8_t *c, unsigned p) {
    (void)x; (void)y; if (apx_display_status() != APX_DISPLAY_READY) return -1;
    lcd.w = w; lcd.h = h; lcd.y = l; lcd.c = c; lcd.pitch = p; lcd.step = 0; lcd.queued = 1; return 0; }
void apx_debug_poll(void) {} void apx_maintenance(void) {} void apx_usb_init(void) {}
uint32_t apx_power_off(void) { sim_exit(0); return 0; } uint32_t apx_reboot(void) { sim_exit(0); return 0; } void os_start(const char *p) { (void)p; sim_exit(0); }
int apx_spi_init(void) { return APX_SPI_OK; } void apx_spi_shutdown(void) {} int apx_spi_overlay_load(void) { return 0; } uint32_t apx_spi_image_end(void) { return 0; }
int apx_spi_read(uint32_t a, void *b, size_t n) { (void)a; memset(b, 255, n); return 0; }
FRESULT apx_storage_mount(void) { return FR_OK; } FRESULT apx_storage_sync(void) { return FR_OK; } FRESULT apx_storage_unmount(void) { return FR_OK; }
FATFS *apx_storage_volume(void) { return 0; }
int apx_uart_init(unsigned b, unsigned t, int r) { (void)b; (void)t; (void)r; return 0; } int apx_uart_console_enable(int e) { (void)e; return 0; } void apx_uart_poll(void) {}
void apx_uart_get_info(struct apx_uart_info *i) { memset(i, 0, sizeof *i); }
static void snd_run(void); int apx_audio_init(void) { return 0; } void apx_audio_stop(void) {} static int snd_active(void);
int apx_audio_stream_active(void) { return snd_active(); }
FRESULT f_open(FIL *f, const TCHAR *p, BYTE m) { memset(f, 0, sizeof *f); if (m & FA_WRITE) { if (strstr(p, "DOOMMESS")) return FR_OK; const int w = sim_create(p); if (!w) return FR_DISK_ERR; f->obj.id = (WORD)w; return FR_OK; } uint32_t size = 0, id = sim_open(p, &size); if (!id) return FR_NO_FILE; f->obj.objsize = size; f->obj.id = (WORD)id; return FR_OK; }
FRESULT f_read(FIL *f, void *b, UINT n, UINT *got) { *got = sim_read(f->obj.id, b, n); return FR_OK; }
FRESULT f_lseek(FIL *f, FSIZE_t o) { sim_seek(f->obj.id, (uint32_t)o); return FR_OK; }
FRESULT f_close(FIL *f) { if (f->obj.id) sim_close(f->obj.id); return FR_OK; }
static int out(char c, FILE *f) { (void)f; sim_putc(c); return c; }
static FILE file = FDEV_SETUP_STREAM(out, 0, 0, _FDEV_SETUP_WRITE);
FILE *const stdout = &file; FILE *const stderr = &file; FILE *const stdin = &file;
void _exit(int c) { sim_exit(c); for (;;) {} }
extern char __heap_start[], __heap_end[]; static char *brk;
void *sbrk(ptrdiff_t n) { if (!brk) brk = __heap_start; char *p = brk; if (brk + n > __heap_end) return (void *)-1; brk += n; return p; }
/* Ton: nur fuer die alte Fassung. Ein Block ist nach 64 ms verbraucht, damit der Mischer so oft laeuft wie auf der Kamera. */
static uint32_t snd_until; static int snd_on, snd_queued;
static void snd_run(void) { while (snd_on && (int32_t)(apx_ticks() - snd_until) >= 0) { if (snd_queued) { snd_queued = 0; snd_until += 2097; } else snd_on = 0; } }
int apx_audio_volume(unsigned p) { (void)p; return 0; }
int apx_audio_stream_start(const int16_t *p, size_t n, unsigned r) { (void)p; (void)n; (void)r; snd_on = 1; snd_queued = 0; snd_until = apx_ticks() + 2097; return 0; }
int apx_audio_stream_queue(const int16_t *p, size_t n) { (void)p; (void)n; snd_run(); if (snd_queued) return -1; snd_queued = 1; return 0; }
int apx_audio_stream_ready(void) { snd_run(); return snd_on && !snd_queued; }
uint32_t apx_audio_stream_underruns(void) { return 0; }
static int snd_active(void) { snd_run(); return snd_on; }
#include <appotech/battery.h>
/* Akku: im Pruefstand Stufe 3, am Kabel ab Sekunde 12 */
int apx_battery_init(void) { return 0; } void apx_battery_poll(void) {} void apx_battery_defer_conversion(void) {}
void apx_battery_get_info(struct apx_battery_info *i) { memset(i, 0, sizeof *i); i->initialized = i->valid = 1; i->level = 3; i->external_power = apx_ticks() > 12 * 32768u; }
/* Messversion: die Datei wird ausgegeben */
void mess_icache_drop(void) {} uint32_t mess_spr(unsigned n) { (void)n; return 0; } void apx_cache_flush_range(const void *a, const void *b) { (void)a; (void)b; }
FRESULT f_unlink(const TCHAR *p) { return sim_unlink(p) ? FR_NO_FILE : FR_OK; } FRESULT f_rename(const TCHAR *a, const TCHAR *b) { return sim_rename(a, b) ? FR_DISK_ERR : FR_OK; }
FRESULT f_mkdir(const TCHAR *p) { return sim_mkdir(p) ? FR_EXIST : FR_OK; } FRESULT f_opendir(DIR *d, const TCHAR *p) { (void)d; (void)p; return FR_OK; }
FRESULT f_write(FIL *f, const void *b, UINT n, UINT *got) { if (f->obj.id) { *got = (UINT)sim_write(f->obj.id, b, n); return FR_OK; } for (UINT i = 0; i < n; ++i) sim_putc(((const char *)b)[i]); *got = n; return FR_OK; }
