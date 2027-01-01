#!/bin/bash
# baut aus den fertigen Kamera-Objekten (firmware/build/doom/*.o) eine Fassung fuer orsim: sim.sh [FIRMWARE-ORDNER] [ZIEL.elf] [BAU-ORDNER]
set -e
H=$(cd "$(dirname "$0")" && pwd); F=${1:-$H/../firmware}; O=${2:-$H/build/doom-sim.elf}; B=${3:-build}; T=$H/../toolchain/install/bin/or1k-appotech-elf-
mkdir -p "$H/build"; [ "$H/orsim" -nt "$H/orsim.c" ] || gcc -O2 -Wall -Wno-misleading-indentation -o "$H/orsim" "$H/orsim.c"
I="-I$F/sdk/include -I$F/sdk/boards/action-vision -I$F/sdk/third_party/fatfs"
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
${T}gcc -g -Os -std=gnu11 -mappotech -fno-delayed-branch -ffunction-sections -fdata-sections -fno-common $I -c "$H/sim_sdk.c" -o "$D/sim_sdk.o"
${T}gcc -c "$F/sdk/src/hwmuldiv.S" -mappotech -o "$D/hw.o"
${T}gcc -g -mappotech -nostartfiles -T"$F/$B/doom.ld" -Wl,-e,_start,--gc-sections,--build-id=none,--no-warn-rwx-segments,--defsym=APX_HEAP_SIZE=12288 -o "$O" "$D/sim_sdk.o" "$D/hw.o" $(ls "$F"/$B/doom/*.o | grep -v 'os_flash\|messen_chip') # os_flash.c startet PixelOS: hier endet der Lauf (sim_sdk.c)
