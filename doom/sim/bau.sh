#!/bin/bash
# Kamera-Fassung und Pruefstand-Fassung bauen, nur Fehler und die Groesse zeigen
cd "$(dirname "$0")/../firmware" && PATH=$PWD/../../v/bin:$PATH make -j16 2>&1 | grep -E " error:|undefined|Error [0-9]|exceed|^ *[0-9]+\s+[0-9]+\s+[0-9]+"
cd ../sim && ./sim.sh 2>&1 | grep -v -i warn
