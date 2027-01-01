#!/bin/bash
# Neue Fassung gegen eine alte: gleiche Tasten, gleiche Bilder? vergleich.sh ALT.elf KARTE ARBEITSORDNER [BILDER]
cd "$(dirname "$0")"; A=$1; K=$2; W=$3; N=${4:-1000}; mkdir -p "$W/da" "$W/dn"; rm -f "$W"/da/* "$W"/dn/*
for k in tour e1m1; do
 (timeout 80 ./orsim -lock -frames $N -stat 200 -keys keys-$k.txt -hash "$W/h-$k-a" -set view_smooth 0 "$A" "$K" | tail -1 | sed "s/^/alt $k: /") &
 (timeout 80 ./orsim -lock -frames $N -stat 200 -keys keys-$k.txt -hash "$W/h-$k-n" -set view_smooth 0 build/doom-sim.elf "$K" | tail -1 | sed "s/^/neu $k: /") &
done; wait
for k in tour e1m1; do echo "$k: ungleich ab Bild 200: $(diff "$W/h-$k-a" "$W/h-$k-n" | awk '$1=="<" && $2>=200 {n++; if (!e) e=$2} END {print n+0, "erstes", e}')"; done
