# Quellen-Hash, damit sich die Build-ID auch bei Aenderungen an den Headern aendert.
EXAMPLE_DEFS += -DPX_SRC_HASH=0x$(shell cat examples/genesis/*.h examples/lifeboat/slot.h examples/lifeboat/from_flash.h examples/lifeboat/apxfile.h src/app_launch.c examples/genesis/pixelos.ld | sha256sum | cut -c1-8)
# Nur eine Codepage fuer Dateinamen, spart knapp 500 KB Tabellen.
FATFS_CODE_PAGE ?= 437
# Fehlalarm in FatFs f_getfree beim Linken mit LTO (Fremdcode): bleibt Warnung, bricht den Build nicht ab.
EXAMPLE_DEFS += -Wno-error=maybe-uninitialized
EXAMPLE_DEFS += -I. # lifeboat/from_flash.h bindet src/app_launch.c ein
# Der Runtime-Bereich (128 KB) ist fast voll. 4 KB Heap reichen: nur FatFs holt sich kurz ~1 KB fuer Dateinamen.
HEAP_SIZE ?= 4096
# USB-Speichermodus (Karte am PC).
APX_USB_MSC ?= 1
# So heisst die Kamera am PC (Patch usb-name). Die Desktop-App erkennt sie an den letzten beiden: 8 und 16 Zeichen.
EXAMPLE_DEFS += '-DAPX_USB_MAKER="PixelOS"' '-DAPX_USB_NAME_DEBUG="PIXI Kamera"' '-DAPX_USB_NAME_MSC="PIXI Speicher"'
EXAMPLE_DEFS += '-DAPX_USB_DISK_VENDOR="PixelOS "' '-DAPX_USB_DISK_NAME="PIXI Kamera     "'
# Eigenes Speicherlayout (override: das Makefile setzt LINKER_SCRIPT sonst danach neu).
override LINKER_SCRIPT := examples/genesis/pixelos.ld
# Dateien bekommen Datum und Uhrzeit (get_fattime in rtc.h, Patch fatfs-uhr).
EXAMPLE_DEFS += -DFF_FS_NORTC=0
