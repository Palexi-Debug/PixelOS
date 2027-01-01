#!/usr/bin/env python3
"""Empfaengt die PixelOS-Debugzeilen ueber USB, zeigt sie an und schreibt sie in eine Datei.

Liest nur das SDK-Log; schreibt nichts auf die Kamera. Ende mit Strg+C.
Aufruf:  sudo <venv>/bin/python px_debug.py [LOGDATEI]
"""
import sys
import time

from apxtool.debug import DebugClient, USBTransport
from apxtool.errors import ApxError


def main():
    log = open(sys.argv[1] if len(sys.argv) > 1 else "px-debug.log", "a", encoding="utf-8")

    def show(line):
        text = time.strftime("%H:%M:%S ") + line
        print(text, flush=True)
        log.write(text + "\n")
        log.flush()

    waiting = False
    while True:
        try:
            with USBTransport() as transport:
                client = DebugClient(transport)
                info = client.info()
                show("verbunden, Build %s" % info.get("build_id", "?"))
                waiting = False
                rest = ""
                while True:
                    rest += client.logs().decode("utf-8", errors="replace")
                    *lines, rest = rest.split("\n")
                    for line in lines:
                        show(line)
                    time.sleep(0.2)
        except (ApxError, OSError) as error:
            if not waiting:
                show("warte auf Kamera (%s)" % error)
                waiting = True
            time.sleep(1)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
