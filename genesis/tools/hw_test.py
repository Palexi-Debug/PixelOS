#!/usr/bin/env python3
"""Hardwaretest ueber USB fuer PixelOS: (1) welche Einstellung dimmt die Beleuchtung, (2) welche Werte liefern die Tasten.

Schreibt nur Register im RAM des Chips (nach Aus- und Einschalten ist alles wie vorher), nichts in Flash oder Karte.
Vorher: PixelOS starten, Helligkeit voll, USB-Kabel dran, beim USB-Fenster LINKS druecken.
Aufruf:  sudo <venv>/bin/python hw_test.py [LOGDATEI]
"""
import json
import sys
import time

from apxtool.debug import DebugClient, Operation, Space, USBTransport

log = open(sys.argv[1] if len(sys.argv) > 1 else "hw-test.log", "a", encoding="utf-8")


def say(text):
    print(text, flush=True)
    log.write(text + "\n")
    log.flush()


def ask(text):
    answer = input(text + " (j/n) ").strip().lower()
    log.write(text + " -> " + answer + "\n")
    log.flush()
    return answer.startswith("j")


with USBTransport() as transport:
    client = DebugClient(transport)
    say("verbunden, Build %s" % client.info().get("build_id", "?"))

    def rd(a):
        return int.from_bytes(client.read(a, 4, space=Space.SPR, width=4), "little")

    def wr(a, v):
        client.write(a, (v & 0xffffffff).to_bytes(4, "little"), space=Space.SPR, width=4)

    def bits(a, mask, value):
        wr(a, (rd(a) & ~mask) | value)

    watched = (0x8000, 0x8040, 0x8100, 0x8140, 0x8380, 0x8344, 0x8840, 0x9820, 0x9824, 0x9828, 0x982c, 0x98b0)

    def dump(label):
        say(label + ": " + " ".join("%04x=%08x" % (a, rd(a)) for a in watched))

    def normal():
        """Timer aus, PA6 wieder normales GPIO, Licht an."""
        bits(0x9820, 9, 0)
        bits(0x8344, 0xf00, 0)
        bits(0x8100, 0x40, 0)
        bits(0x8140, 0x40, 0)
        bits(0x8000, 0x40, 0x40)

    def pwm(pin, to_8100, to_8140):
        normal()
        bits(0x8840, 1 << 12, 0)
        wr(0x9820, 0x800)
        wr(0x9828, 35999)
        wr(0x982c, 2880)  # 8 Prozent
        wr(0x9824, 0)
        wr(0x98b0, 0x30)
        wr(0x9820, 0x802)
        bits(0x8344, 0xf00, pin << 8)
        wr(0x9820, 0x80b)
        if to_8100:
            bits(0x8100, 0x40, 0x40)
        if to_8140:
            bits(0x8140, 0x40, 0x40)
        counts = [rd(0x9824) for _ in range(8)]
        high = sum(1 for _ in range(200) if rd(0x8000) & 0x40)
        say("  Timer zaehlt: %s %s | Pin hoch in %d von 200 Proben" % ("ja" if len(set(counts)) > 1 else "NEIN", counts[:4], high))

    try:
        dump("vorher")
        normal()
        say("\n--- Teil 1: Beleuchtung. Schau auf die Kamera. ---")
        bits(0x8000, 0x40, 0)
        ask("Kontrolle: Ist der Bildschirm jetzt SCHWARZ?")
        normal()

        say("\nBlinken vom PC aus (3 Sekunden)...")
        end = time.time() + 3
        while time.time() < end:
            bits(0x8000, 0x40, 0)
            bits(0x8000, 0x40, 0x40)
        normal()
        ask("War er dabei dunkler oder hat geflackert?")

        for name, args in (("A", (2, True, False)), ("B", (2, False, False)), ("C", (2, True, True)), ("D", (2, False, True)),
                           ("E", (1, True, False)), ("F", (3, True, False)), ("G", (4, True, False)),
                           ("H", (5, True, False)), ("I", (6, True, False))):
            say("\nVariante %s (Pinwahl %d, 8100=%d, 8140=%d)" % ((name,) + args))
            pwm(*args)
            dump("  Register")
            if ask("Variante %s: Ist der Bildschirm jetzt DUNKLER (nicht schwarz)?" % name):
                say("*** Treffer: Variante %s" % name)
                break
            normal()
        normal()

        say("\n--- Teil 2: Tasten. ---")
        input("Geh in PixelOS ins Hauptmenue. Enter druecken, dann 30 Sekunden lang RUNTER und HOCH abwechselnd druecken. ")
        presses, current = [], []
        end = time.time() + 30
        while time.time() < end:
            info = json.loads(client.request(Operation.GPIO, address=0))
            if info["adc"] < 950:
                current.append((info["adc"], info["state"]))
            elif current:
                presses.append(current)
                current = []
        for i, p in enumerate(presses, 1):
            values = [v for v, _ in p]
            say("Druck %2d: Werte %d..%d, Proben %d, erkannt %s" % (i, min(values), max(values), len(p),
                                                               sorted({s for _, s in p})))
        say("%d Druecke gemessen (RUNTER soll 277..335, HOCH 455..513 sein; erkannt 2 = RUNTER, 4 = HOCH)" % len(presses))
    finally:
        normal()
        say("Ende, alles wieder normal.")
