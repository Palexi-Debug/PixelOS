"""Kleiner Webserver nur fuer diesen PC (127.0.0.1). Jede Anfrage braucht den Schluessel, den nur das eigene Fenster kennt."""
import hmac
import json
import secrets
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlsplit

from . import VERSION, karte
from .dateien import Fehler, apx_pruefen, video_bild

WEB = Path(__file__).with_name('web')
ARTEN = {'.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.css': 'text/css; charset=utf-8', '.png': 'image/png'}
HOECHSTENS = 8 << 20  # groesste Datei, die das Fenster schicken darf


class Dienst(ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self, port=0):
        super().__init__(('127.0.0.1', port), Anfrage)
        self.schluessel = secrets.token_urlsafe(24)
        self.zuletzt = time.monotonic()
        self.schreiben = threading.Lock()  # nie zwei Schreibvorgaenge gleichzeitig

    @property
    def adresse(self):
        return 'http://127.0.0.1:%d/?k=%s' % (self.server_port, self.schluessel)


class Anfrage(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    server_version = 'PixelOS'
    sys_version = ''

    def log_message(self, *_):
        pass

    def antwort(self, code, daten, art='application/json; charset=utf-8'):
        if not isinstance(daten, bytes):
            daten = json.dumps(daten, ensure_ascii=False).encode()
        self.send_response(code)
        self.send_header('Content-Type', art)
        self.send_header('Content-Length', str(len(daten)))
        self.send_header('Cache-Control', 'no-store')
        self.send_header('X-Content-Type-Options', 'nosniff')
        self.send_header('Referrer-Policy', 'no-referrer')
        self.send_header('Content-Security-Policy', "default-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'none'")
        self.end_headers()
        self.wfile.write(daten)

    def erlaubt(self, schluessel):
        """Fremde Webseiten und umgebogene Namen kommen nicht durch."""
        return (self.headers.get('Host') == '127.0.0.1:%d' % self.server.server_port
                and hmac.compare_digest((schluessel or '').encode(), self.server.schluessel.encode()))

    def bearbeiten(self, tun):
        self.server.zuletzt = time.monotonic()
        try:
            self.antwort(200, tun())
        except Fehler as e:
            self.antwort(400, {'fehler': str(e)})
        except OSError as e:
            self.antwort(400, {'fehler': 'Das ging nicht: %s' % (e.strerror or e)})

    def do_GET(self):
        u = urlsplit(self.path)
        q = {n: w[0] for n, w in parse_qs(u.query).items()}
        if u.path.startswith(('/api/', '/bild')):
            if not self.erlaubt(self.headers.get('X-PixelOS') if u.path != '/bild' else q.get('k')):
                return self.antwort(403, {'fehler': 'Kein Zugriff.'})
            if u.path == '/api/stand':
                return self.bearbeiten(lambda: {'version': VERSION, 'bilder': str(karte.bilder_ordner()), 'sicherungen': str(karte.backup_ordner()),
                                                'karten': [karte.uebersicht(o, a) for o, a in karte.karten()]})
            if u.path == '/api/aufnahmen':
                return self.bearbeiten(lambda: karte.aufnahmen(karte.finden(q.get('id'))))
            if u.path == '/api/backups':
                return self.bearbeiten(lambda: karte.backups(karte.finden(q['id']) if q.get('id') else None))
            if u.path == '/bild':
                return self.bild(q)
            return self.antwort(404, {'fehler': 'Gibt es nicht.'})
        name = u.path.lstrip('/') or 'index.html'
        datei = WEB / name
        if '/' in name or '\\' in name or datei.suffix not in ARTEN or not datei.is_file():
            return self.antwort(404, b'', 'text/plain')
        self.antwort(200, datei.read_bytes(), ARTEN[datei.suffix])

    def bild(self, q):
        try:
            ort = karte.aufnahme(karte.finden(q.get('id')), q.get('name', ''))
            if ort.suffix.lower() == '.avi':
                with open(ort, 'rb') as f:
                    daten = video_bild(f.read(1 << 19))
            else:
                daten = ort.read_bytes()
        except (Fehler, OSError):
            daten = None
        if daten is None:
            return self.antwort(404, b'', 'text/plain')
        self.antwort(200, daten, 'image/jpeg')

    def do_POST(self):
        u = urlsplit(self.path)
        q = {n: w[0] for n, w in parse_qs(u.query).items()}
        try:
            laenge = int(self.headers.get('Content-Length', 0))
        except ValueError:
            laenge = -1
        if not 0 <= laenge <= HOECHSTENS or not self.erlaubt(self.headers.get('X-PixelOS')):
            self.close_connection = True
            return self.antwort(403, {'fehler': 'Die Datei ist zu groß.' if laenge > HOECHSTENS else 'Kein Zugriff.'})
        daten = self.rfile.read(laenge)

        def installieren():
            with self.server.schreiben:
                return karte.installieren(karte.finden(q.get('id')), daten)

        def pruefen():
            neu = apx_pruefen(daten)
            return {**neu, 'vergleich': karte.vergleich(karte.finden(q['id']), neu) if q.get('id') else ''}

        def holen():
            with self.server.schreiben:
                return {'ergebnis': karte.holen(karte.finden(q.get('id')), q.get('name', ''))}

        def backup():
            with self.server.schreiben:
                return karte.backup_holen(karte.finden(q.get('id')), q.get('name', ''))

        def auswerfen():
            with self.server.schreiben:
                return {'ergebnis': karte.auswerfen(karte.finden(q.get('id')))}

        def ordner():
            karte.ordner_zeigen(karte.backup_ordner() if q.get('art') == 'backups' else karte.bilder_ordner())
            return {}

        def ende():
            threading.Thread(target=self.server.shutdown, daemon=True).start()
            return {}

        tun = {'/api/pruefen': pruefen, '/api/installieren': installieren, '/api/holen': holen, '/api/backup': backup,
               '/api/auswerfen': auswerfen, '/api/ordner': ordner, '/api/ende': ende}.get(u.path)
        if not tun:
            return self.antwort(404, {'fehler': 'Gibt es nicht.'})
        self.bearbeiten(tun)
