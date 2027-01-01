#!/bin/bash
# DOOM-Test: laedt DOOM per USB nur in den Arbeitsspeicher der Kamera. Am Flash wird nichts geaendert.
# Aufruf: sudo bash doom/start.sh   (Kamera an, normales PixelOS-Menue, USB-Kabel dran)
R=$(cd "$(dirname "$0")/.." && pwd)
export PATH="$R/v/bin:$PATH" PYTHONDONTWRITEBYTECODE=1
[ "$(id -u)" = 0 ] || { echo "Bitte mit sudo starten."; exit 1; }
modprobe sg || exit 1
for i in $(seq 60); do
  for d in /sys/bus/usb/devices/*; do
    [ "$(cat "$d/idVendor" 2>/dev/null)" = 1908 ] || continue
    [ "$(cat "$d/idProduct")" = 3319 ] && { echo "Kamera gefunden, DOOM wird geladen (dauert etwas)..."; exec bash "$R/doom/tools/launch.sh"; }
    [ $((i % 10)) = 1 ] && echo "Kamera ist noch im USB-Modus: an der Kamera LINKS druecken."
  done
  sleep 1
done
echo "Keine Kamera gefunden. Kabel dran und Kamera an?"; exit 1
