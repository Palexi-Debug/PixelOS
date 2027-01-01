"""Start: python3 -m pixelos_desktop [--kein-fenster] [--port N]"""
import argparse
import shutil
import subprocess
import sys
import threading
import time
import webbrowser
from pathlib import Path

from .server import Dienst

RUHE_S = 300  # so lange ohne Lebenszeichen des Fensters, dann beendet sich die App (Hintergrund-Tabs melden sich nur jede Minute)


def app_fenster(adresse):
    """Eigenes Fenster ohne Adresszeile, wenn ein passender Browser da ist. Sonst der normale Browser."""
    kandidaten = ['chromium', 'chromium-browser', 'google-chrome', 'google-chrome-stable', 'brave', 'microsoft-edge']
    if sys.platform == 'win32':
        import os
        kandidaten = [os.path.expandvars(p) for p in (r'%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe',
                                                      r'%ProgramFiles%\Microsoft\Edge\Application\msedge.exe',
                                                      r'%ProgramFiles%\Google\Chrome\Application\chrome.exe')]
    elif sys.platform == 'darwin':
        kandidaten = ['/Applications/%s.app/Contents/MacOS/%s' % (n, n) for n in ('Google Chrome', 'Microsoft Edge', 'Brave Browser', 'Chromium')]
    for k in kandidaten:
        p = shutil.which(k) or (k if Path(k).is_file() else None)
        if p:
            try:
                subprocess.Popen([p, '--app=' + adresse, '--window-size=1080,760', '--no-first-run',
                                  '--user-data-dir=' + str(Path.home() / '.pixelos-desktop')],
                                 stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                return
            except OSError:
                continue
    webbrowser.open(adresse)


def main():
    p = argparse.ArgumentParser(prog='pixelos_desktop', description='PixelOS Desktop')
    p.add_argument('--kein-fenster', action='store_true', help='nur die Adresse ausgeben')
    p.add_argument('--port', type=int, default=0)
    a = p.parse_args()
    dienst = Dienst(a.port)
    if a.kein_fenster:
        if sys.stdout:  # fehlt im fertigen Windows-Programm
            print(dienst.adresse, flush=True)
    else:
        app_fenster(dienst.adresse)

    def waechter():
        while time.monotonic() - dienst.zuletzt < RUHE_S:
            time.sleep(5)
        dienst.shutdown()
    threading.Thread(target=waechter, daemon=True).start()
    try:
        dienst.serve_forever()
    except KeyboardInterrupt:
        pass
    with dienst.schreiben:  # einen laufenden Schreibvorgang noch zu Ende bringen
        dienst.server_close()


if __name__ == '__main__':
    main()
