#!/bin/bash
# Messversion bauen und im Nachbau laufen lassen: messen.sh KARTENORDNER AUSGABE.txt [orsim-Optionen]
set -e
H=$(cd "$(dirname "$0")" && pwd); export PATH=$H/../../v/bin:$PATH; K=$1; O=$2; shift 2; cd "$H/../firmware"; L=$(mktemp)
make -s -j16 BUILD=build/messen EXTRA_CFLAGS=-DDOOM_MESSEN=1 > "$L" 2>&1 || { grep -E " error:|undefined ref|overflow|exceed" "$L" | cut -c1-220 | head; exit 1; }
"$H/sim.sh" "$PWD" "$H/build/messen-sim.elf" build/messen 2>&1 | grep -v -i warn || true
timeout 110 "$H/orsim" -frames ${BILDER:-560} -keys "$H/keys-messen.txt" "$@" "$H/build/messen-sim.elf" "$K" > "$O" 2>&1
