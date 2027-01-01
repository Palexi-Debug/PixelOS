#!/usr/bin/env python3
"""Welche Display-Einstellung (ILI9225G) macht das Bild dunkler? Schreibt die Register live ueber USB.

Nach jedem Schritt und am Ende gelten wieder die Werkswerte; nach Aus- und Einschalten sowieso.
Vorher: PixelOS im Hauptmenue, dort nichts druecken (sonst zeichnet die Kamera gleichzeitig).
Aufruf:  sudo <venv>/bin/python lcd_test.py [LOGDATEI]
"""
import sys
import time

from apxtool.debug import DebugClient, Space, USBTransport

log = open(sys.argv[1] if len(sys.argv) > 1 else "lcd-test.log", "a", encoding="utf-8")

STOCK = {0x11: 0x1038, 0x12: 0x1121, 0x13: 0x0066, 0x14: 0x5f45, 0x56: 0x0004, 0x57: 0x0501, 0x58: 0x0e00, 0x59: 0x000e}
TRIES = [
    {0x58: 0x1f00, 0x59: 0x001f}, {0x58: 0x0000, 0x59: 0x0000},
    {0x13: 0x007f}, {0x13: 0x0050},
    {0x14: 0x3045}, {0x14: 0x7f45}, {0x14: 0x5f20}, {0x14: 0x5f70},
    {0x56: 0x1f1f, 0x57: 0x1f1f}, {0x12: 0x1127}, {0x11: 0x1030},
]


def say(text):
    print(text, flush=True)
    log.write(text + "\n")
    log.flush()


with USBTransport() as transport:
    client = DebugClient(transport)
    say("verbunden, Build %s" % client.info().get("build_id", "?"))

    def rd(a):
        return int.from_bytes(client.read(a, 4, space=Space.SPR, width=4), "little")

    def wr(a, v):
        client.write(a, (v & 0xffffffff).to_bytes(4, "little"), space=Space.SPR, width=4)

    def byte(v):
        wr(0xa858, v & 255)
        for _ in range(50):
            if rd(0xa804) & 0x80000000:
                return
        raise RuntimeError("Display antwortet nicht")

    def word(v, data):
        wr(0x8010, (rd(0x8010) & ~4) | (4 if data else 0))  # RS
        byte(v >> 8)
        byte(v)

    def register(index, value):
        word(index, 0)
        word(value, 1)

    try:
        for number, change in enumerate(TRIES, 1):
            for index, value in change.items():
                register(index, value)
            label = "Schritt %2d/%d (%s)" % (number, len(TRIES), " ".join("R%02x=%04x" % kv for kv in change.items()))
            answer = input(label + ": d=dunkler, h=heller, n=kein Unterschied, k=kaputt/komisch ").strip().lower()
            log.write(label + " -> " + answer + "\n")
            log.flush()
            for index in change:
                register(index, STOCK[index])
            time.sleep(0.3)
    finally:
        for index, value in STOCK.items():
            register(index, value)
        word(0x22, 0)
        say("Ende, Werkswerte wieder gesetzt.")
