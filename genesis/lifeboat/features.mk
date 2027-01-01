FATFS_CODE_PAGE ?= 437
# Kleiner Heap: gebraucht wird immer nur ein Namenspuffer von FatFs (gut 0,5 KB) auf einmal.
HEAP_SIZE ?= 2048
EXAMPLE_DEFS += -DLB_SRC_HASH=0x$(shell cat examples/lifeboat/*.h examples/genesis/gfx.h examples/genesis/power_key.h examples/genesis/screen.h examples/genesis/bands.h examples/genesis/figure.h examples/genesis/session.h examples/genesis/rtc.h examples/genesis/date.h src/app_launch.c | sha256sum | cut -c1-8)
EXAMPLE_DEFS += -Wno-error=maybe-uninitialized
EXAMPLE_DEFS += -I. # from_flash.h bindet src/app_launch.c ein
# So heisst die Kamera am PC (Patch usb-name)
EXAMPLE_DEFS += '-DAPX_USB_MAKER="PixelOS"' '-DAPX_USB_NAME_DEBUG="PIXI Rettungsmenue"'
# make ... RECOVERY=1: die aktualisierbare Recovery (RECOVERY.APX), sonst der Kern zum Flashen
ifdef RECOVERY
EXAMPLE_DEFS += -DLB_SLOT
# Nur die Recovery, nicht der Kern: am PC ist die Karte von selbst da, und Backups bekommen Datum und Uhrzeit.
APX_USB_MSC ?= 1
EXAMPLE_DEFS += '-DAPX_USB_NAME_MSC="PIXI Rettungsmenue"' '-DAPX_USB_DISK_VENDOR="PixelOS "' '-DAPX_USB_DISK_NAME="PIXI Kamera     "'
EXAMPLE_DEFS += -DFF_FS_NORTC=0
# Mit USB-Speicher wird der 128-KB-Bereich zu eng: gleiche Aufteilung wie PixelOS.
override LINKER_SCRIPT := examples/genesis/pixelos.ld
endif
