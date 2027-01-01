/*
 * Everything specific to the Action kids camera (board XYX-001-5295C_V03, AppoTech JT5295).
 *
 * The SDK in sdk/ already knows the pins (sdk/boards/action-vision/board.h: LCD reset/backlight/RS, button ladder, LED). What is here is
 * what the DOOM port needs on top (named doom_board.h so it never shadows the SDK's own board.h): the panel geometry, how the frame is laid out for the display DMA, the button
 * timing, and where the WAD comes from.
 */
#ifndef BOARD_ACTION_CAMERA_H
#define BOARD_ACTION_CAMERA_H

/* Panel (ILI9225G, 176x220 native, mounted landscape): logical 220x176. */
#define BOARD_LCD_WIDTH   220u
#define BOARD_LCD_HEIGHT  176u

/* The display DMA wants NV21 planes with a 32-byte aligned pitch. */
#define BOARD_NV21_PITCH  224u

/* No thermal printer on this camera: port/doom_print.c is a stub. */
#define BOARD_HAS_PRINTER 0

/* SPI cold boot: the engine is an overlay in free flash (copied to the codec bank at start-up, see linker/doom.ld), and a WAD stored
 * deflated in flash must end before the overlay table at 0x1fc000. */
/* Changed for PixelOS: DOOM is never written to flash, it is started from the card (or over USB) with every segment loaded. */
#define BOARD_SPI_OVERLAY     0
#define BOARD_WAD_IN_FLASH    0
#define BOARD_WAD_FLASH_LIMIT 0x1fc000u

/* Name used in the boot banner and on the text screens. */
#define BOARD_NAME        "Action Vision camera"

/* Boot / error text screen (port/plat.c): top-left of line 0, line pitch, and the progress bar box. */
#define BOARD_TEXT_X      6u
#define BOARD_TEXT_Y      40u
#define BOARD_TEXT_STEP   24u
#define BOARD_BAR_X       10u
#define BOARD_BAR_Y       130u
#define BOARD_BAR_W       200u
#define BOARD_BAR_H       10u

/* Key handling: input_action.c (POWER is a separate input here and works as a modifier). */
#define BOARD_INPUT_ACTION 1

/* Game data: a processed GBADoom WAD (see wad/README.md) in the root directory of a FAT/exFAT SD card. */
#ifndef BOARD_WAD_PATH
#define BOARD_WAD_PATH    "0:/DOOM.WAD"
#endif

/* POWER button gestures (milliseconds). */
#define BOARD_POWER_TAP_MS      350u   /* released sooner than this = "use" */
#define BOARD_POWER_MENU_MS     650u   /* held this long, alone = menu key */
#define BOARD_POWER_OFF_MS     3000u   /* held this long, alone = power the camera off */

#endif
