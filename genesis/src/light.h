/* Echtes Dimmen der Hintergrundbeleuchtung (Software-PWM). Der PWM-Ausgang des Chips erreicht den Licht-Pin nicht, deshalb
 * schaltet ein Timer-Interrupt den Pin PA6 selbst: 3200 Mal pro Sekunde, 16 Schritte = 200 Hz, das sieht das Auge nicht mehr.
 *
 * Belege aus der Originalfirmware (flash 0x2200 -> 0x02000000): Timer 2 hat Interrupt 2 (Einrichtung 0x0202497c ruft
 * 0x020229d8(Timer, 1) auf), Freigabe je Nummer in SPR 0x4800, normale Stufe wenn das Bit in 0x4804 fehlt; quittiert wird
 * mit 0x20 in SPR 0x98b0 (0x020248b0); global frei mit SPR 0x18 Bit 1. Normale Stufe springt nach SRAM 0x50, hohe nach
 * 0x80 (16 Byte je Eintrag, Ruecksprung l.rfe, SPR 0x20/0x40 bleiben unberuehrt).
 *
 * Notbremsen: Kommen keine Interrupts an, meldet px_light_set 0 und lcd.h dimmt ueber das Display. Stuerzt die Kamera mit
 * gedimmtem Licht ab, steht noch die Marke im SRAM: der naechste Start bleibt hell und laesst den Timer aus. */
#ifndef PX_LIGHT_H
#define PX_LIGHT_H
#include <appotech/soc.h>

#define PX_LIGHT_STEPS 16u
#define PX_LIGHT_HZ 3200u
#define PX_LIGHT_MARK ((volatile uint32_t *)0x34e0u) /* frei hinter dem Absturzbericht des SDK (bis 0x34c3) */
#define PX_LIGHT_MAGIC 0x4c494348u

/* Vom Interrupt benutzt, Reihenfolge fest: Schritt, Schritte mit Licht, Licht gesperrt, gezaehlte Interrupts */
__attribute__((used, externally_visible)) volatile uint32_t px_light_state[4] = {0, PX_LIGHT_STEPS, 0, 0};
extern void px_light_isr(void);

/* Kein Verzoegerungsschlitz auf dieser CPU. Unter dem Stapelzeiger duerfen bis 128 Byte benutzt sein, daher 256 Abstand. */
__asm__(".nodelay\n.text\n.align 4\n.global px_light_isr\n.type px_light_isr,@function\npx_light_isr:\n"
    "l.addi r1,r1,-256\n" "l.sw 0(r1),r3\n" "l.sw 4(r1),r4\n" "l.sw 8(r1),r5\n"
    "l.ori r3,r0,0x30\n" "l.mtspr r0,r3,0x98b0\n"                      /* quittieren */
    "l.movhi r5,hi(px_light_state)\n" "l.ori r5,r5,lo(px_light_state)\n"
    "l.lwz r3,12(r5)\n" "l.addi r3,r3,1\n" "l.sw 12(r5),r3\n"
    "l.lwz r3,0(r5)\n" "l.addi r3,r3,1\n" "l.andi r3,r3,15\n" "l.sw 0(r5),r3\n"
    "l.lwz r4,4(r5)\n" "l.sfltu r3,r4\n" "l.bf 1f\n" "l.nop\n"
    "l.ori r4,r0,0x8000\n" "l.mfspr r3,r4,0\n" "l.addi r5,r0,-65\n" "l.and r3,r3,r5\n" /* PA6 aus */
    "l.j 2f\n" "l.nop\n"
    "1: l.lwz r4,8(r5)\n" "l.sfnei r4,0\n" "l.bf 3f\n" "l.nop\n"       /* gesperrt: nicht wieder einschalten */
    "l.ori r4,r0,0x8000\n" "l.mfspr r3,r4,0\n" "l.ori r3,r3,64\n"      /* PA6 an */
    "2: l.mtspr r4,r3,0\n"
    "3: l.lwz r3,0(r1)\n" "l.lwz r4,4(r1)\n" "l.lwz r5,8(r1)\n" "l.addi r1,r1,256\n"
    "l.rfe\n" "l.nop\n"
    ".size px_light_isr,.-px_light_isr\n");

static int px_light_on, px_light_broken;
static uint32_t px_light_old[3]; /* vorher: Vektor 0x50, Vektor 0x80, Freigaben */

static uint32_t px_light_peek(uintptr_t a) { __asm__("" : "+r"(a)); return *(volatile uint32_t *)a; }
static void px_light_poke(uintptr_t a, uint32_t v) { __asm__("" : "+r"(a)); *(volatile uint32_t *)a = v; }

/* Beim Start: 1 = die letzte Sitzung ist mit gedimmtem Licht abgestuerzt. */
static int px_light_boot(void) {
    int crashed = px_light_peek((uintptr_t)PX_LIGHT_MARK) == PX_LIGHT_MAGIC;
    px_light_poke((uintptr_t)PX_LIGHT_MARK, 0);
    if (crashed) px_light_broken = 1;
    return crashed;
}

/* Alles wie vorher, Licht an. Auch vom SDK beim Ausschalten, Neustarten und Programmwechsel aufgerufen (main.c). */
static void px_light_stop(void) {
    if (!px_light_on) return;
    apx_spr_write(0x18, apx_spr_read(0x18) & ~2u);
    apx_spr_write(0x9820, 0);
    apx_spr_write(0x98b0, 0x30);
    apx_spr_write(0x4800, px_light_old[2]);
    px_light_poke(0x50, px_light_old[0]);
    px_light_poke(0x80, px_light_old[1]);
    if (!px_light_state[2]) apx_spr_write(0x8000, apx_spr_read(0x8000) | 0x40u);
    px_light_poke((uintptr_t)PX_LIGHT_MARK, 0);
    px_light_on = 0;
}

static void px_light_start(void) {
    px_light_old[0] = px_light_peek(0x50);
    px_light_old[1] = px_light_peek(0x80);
    px_light_old[2] = apx_spr_read(0x4800);
    px_light_poke((uintptr_t)PX_LIGHT_MARK, PX_LIGHT_MAGIC);
    px_light_on = 1;
    apx_spr_write(0x18, apx_spr_read(0x18) & ~6u);
    /* l.j px_light_isr: Entfernung in Worten, 26 Bit */
    px_light_poke(0x50, (((uint32_t)(uintptr_t)px_light_isr - 0x50u) >> 2) & 0x03ffffffu);
    px_light_poke(0x80, (((uint32_t)(uintptr_t)px_light_isr - 0x80u) >> 2) & 0x03ffffffu);
    apx_spr_write(0x4804, apx_spr_read(0x4804) & ~4u);   /* normale Stufe */
    apx_spr_write(0x8840, apx_spr_read(0x8840) & ~(1u << 12)); /* Takt fuer Timer 2 */
    apx_spr_write(0x9820, 0x800);
    apx_spr_write(0x9828, 144000000u / 2u / PX_LIGHT_HZ - 1u);
    apx_spr_write(0x9824, 0);
    apx_spr_write(0x98b0, 0x30);
    apx_spr_write(0x4800, 4);                            /* nur dieser Timer, alles andere fragt das SDK selbst ab */
    apx_spr_write(0x9820, 0x809);                        /* zaehlen + Interrupt */
    apx_spr_write(0x18, apx_spr_read(0x18) | 2u);
}

/* level 0 = voll, 1..3 = dunkler. 1 = eingestellt, 0 = geht hier nicht. */
static int px_light_set(int level) {
    static const uint8_t lit[4] = {PX_LIGHT_STEPS, 8, 3, 1};
    if (px_light_broken) return 0;
    if (!level) { px_light_stop(); return 1; }
    px_light_state[1] = lit[level & 3];
    if (px_light_on) return 1;
    uint32_t before = px_light_state[3];
    px_light_start();
    apx_delay_ms(20); /* 64 Interrupts muessten kommen */
    uint32_t came = px_light_state[3] - before;
    if (came >= 32 && came <= 130) return 1;
    px_light_stop();
    px_light_broken = 1;
    return 0;
}

/* Solange Power zum Ausschalten gehalten wird, muss das Licht aus bleiben. */
static void px_light_block(int off) { px_light_state[2] = (uint32_t)(off != 0); }
#endif
