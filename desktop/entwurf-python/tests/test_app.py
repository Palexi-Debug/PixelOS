"""Test ohne Kamera: python3 -m unittest discover -s tests (im Ordner desktop)."""
import http.client
import json
import os
import struct
import sys
import tempfile
import threading
import unittest
import zlib
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from pixelos_desktop import karte  # noqa: E402
from pixelos_desktop.dateien import FLASH, Fehler, apx_pruefen, backup_art, version_zahl, video_bild  # noqa: E402
from pixelos_desktop.server import Dienst  # noqa: E402


def apx(text, build=b'0123456789abcdef', board=b'action-vision'):
    teile = [b'\x11' * 5000, b'\0' + text + b'\0' + b'\x22' * 100]
    kopf = 96 + 8 + 20 * len(teile)
    tabelle, ab, daten = struct.pack('<2I', 0x02180000, 4096), kopf, b''
    for t in teile:
        tabelle += struct.pack('<5I', 0x02180000, len(t), len(t), zlib.crc32(t), ab)
        t += bytes(-len(t) % 4)
        daten += t
        ab += len(t)
    felder = (0x41585041, 1, kopf, 0x02180000, 1, len(teile), board, build, 1)
    f = struct.Struct('<6I32s24s4I')
    return f.pack(*felder, zlib.crc32(f.pack(*felder, 0, 0, 0) + tabelle), 0, 0) + tabelle + daten


ALT, NEU = apx(b'@PixelOS-Version:0.9.8', b'a' * 16), apx(b'@PixelOS-Version:0.10.0', b'b' * 16)
REC = apx(b'PIXI BIOS  LIFEBOAT\0@PixelOS-Version:\0Update 6')
DOOM = apx(b'DOOM: engine state cleared')
JPG = b'\xff\xd8' + b'bild' * 50 + b'\xff\xd9'


class Basis(unittest.TestCase):
    def setUp(self):
        t = tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.sd, self.pc = Path(t.name) / 'KARTE', Path(t.name) / 'pc'
        for o in ('APPS', 'PHOTO', 'VIDEO', 'BACKUP'):
            (self.sd / o).mkdir(parents=True)
        (self.sd / 'APPS/PIXELOS.APX').write_bytes(ALT)
        for i in range(3):
            (self.sd / ('PHOTO/PX00000%d.JPG' % i)).write_bytes(JPG + bytes([i]))
        (self.sd / 'PHOTO/._PX000000.JPG').write_bytes(b'x')
        (self.sd / 'VIDEO/PV000001.AVI').write_bytes(b'RIFF' + b'\0' * 60 + b'00dc' + struct.pack('<I', len(JPG)) + JPG)
        self.laufwerke = [(self.sd, True)]
        for name, wert in (('laufwerke', lambda: self.laufwerke), ('bilder_ordner', lambda: self.pc / 'bilder'), ('backup_ordner', lambda: self.pc / 'backups')):
            p = mock.patch.object(karte, name, wert)
            p.start()
            self.addCleanup(p.stop)

    def stand(self, ort):
        return {str(p.relative_to(ort)): p.read_bytes() for p in ort.rglob('*') if p.is_file()}


class Dateien(unittest.TestCase):
    def test_arten(self):
        self.assertEqual([apx_pruefen(d)['ziel'] for d in (ALT, REC, DOOM)], ['PIXELOS.APX', 'RECOVERY.APX', 'DOOM.APX'])
        self.assertEqual((apx_pruefen(NEU)['version'], apx_pruefen(REC)['version']), ('0.10.0', 'Update 6'))
        self.assertGreater(version_zahl('0.10.0'), version_zahl('0.9.8'))

    def test_jedes_kaputte_byte_faellt_auf(self):
        ende = 96 + 8 + 40 + 5000 + 1
        for i in list(range(0, 144)) + list(range(144, ende, 97)):
            d = bytearray(ALT)
            d[i] ^= 4
            with self.assertRaises(Fehler, msg=str(i)):
                apx_pruefen(bytes(d))
        for n in list(range(0, 200)) + list(range(200, len(ALT) - 3, 131)):
            with self.assertRaises(Fehler, msg=str(n)):
                apx_pruefen(ALT[:n])
        with self.assertRaises(Fehler):
            apx_pruefen(apx(b'@PixelOS-Version:0.9.8', board=b'andere'))
        with self.assertRaises(Fehler):
            apx_pruefen(apx(b'irgendwas'))

    def test_backup(self):
        d = bytearray(FLASH)
        with self.assertRaises(Fehler):
            backup_art(bytes(d))
        d[5000:5008] = b'iLi9225G'
        self.assertEqual(backup_art(bytes(d)), 'Original')
        d[0xac000:0xac004] = b'PXO1'
        self.assertEqual(backup_art(bytes(d)), 'PixelOS')
        with self.assertRaises(Fehler):
            backup_art(bytes(d[:-1]))

    def test_video(self):
        self.assertIsNone(video_bild(b'00dc'))
        self.assertIsNone(video_bild(b'00dc\xff\xff\xff\xff\xff\xd8'))
        self.assertEqual(video_bild(b'xx00dc' + b'\0' * 6 + b'00dc' + struct.pack('<I', len(JPG)) + JPG), JPG)


class Echt(unittest.TestCase):
    def test_dieses_system(self):  # laeuft auf GitHub unter Windows, macOS und Linux
        self.assertIn(sys.platform, ('linux', 'darwin', 'win32'))
        self.assertIsInstance(karte.karten(), list)
        for o in (karte.bilder_ordner(), karte.backup_ordner()):
            self.assertTrue(o.is_absolute(), o)


class Karte(Basis):
    def test_erkennen(self):
        self.assertEqual(karte.karten(), [(self.sd, 'kamera')])
        leer, fremd = self.sd.parent / 'LEER', self.sd.parent / 'FREMD'
        leer.mkdir(), fremd.mkdir()
        (fremd / 'steuer.pdf').write_bytes(b'x')
        self.laufwerke = [(leer, True), (leer, False), (fremd, True), (self.sd.parent / 'weg', True)]
        self.assertEqual(karte.karten(), [(leer, 'neu')])

    def test_holen(self):
        vorher = self.stand(self.sd)
        self.assertEqual([a['da'] for a in karte.aufnahmen(self.sd)], [False] * 4)
        self.assertEqual([karte.holen(self.sd, a['name']) for a in karte.aufnahmen(self.sd)], ['neu'] * 4)
        self.assertEqual([karte.holen(self.sd, a['name']) for a in karte.aufnahmen(self.sd)], ['da'] * 4)
        self.assertTrue(all(a['da'] for a in karte.aufnahmen(self.sd)))
        self.assertEqual(self.stand(self.sd), vorher)
        (self.sd / 'PHOTO/PX000002.JPG').write_bytes(JPG + b'?')  # gleich gross, anderes Bild
        os.utime(self.sd / 'PHOTO/PX000002.JPG', (1e9, 1e9))
        self.assertEqual([a['name'] for a in karte.aufnahmen(self.sd) if not a['da']], ['PX000002.JPG'])
        (self.sd / 'PHOTO/PX000002.JPG').write_bytes(JPG + b'\x02')
        (self.sd / 'PHOTO/PX000001.JPG').write_bytes(JPG + b'anderes Foto')  # Nummer wiederverwendet: nichts ueberschreiben
        self.assertEqual(karte.holen(self.sd, 'PX000001.JPG'), 'neu')
        self.assertEqual(karte.holen(self.sd, 'PX000001.JPG'), 'da')
        pc = self.stand(self.pc / 'bilder')
        self.assertEqual(pc['PX000001.JPG'], JPG + b'\x01')
        self.assertEqual(pc['PX000001-2.JPG'], JPG + b'anderes Foto')
        self.assertEqual(len(pc), 5)
        for boese in ('../APPS/PIXELOS.APX', '/etc/passwd', 'a/b.JPG', '..', '', 'x.JPG\0', '._PX000000.JPG'):
            with self.assertRaises(Fehler, msg=boese):
                karte.holen(self.sd, boese)

    def test_installieren(self):
        vorher = self.stand(self.sd)
        r = karte.installieren(self.sd, NEU)
        self.assertEqual((r['reserve'], r['gleich']), ('PIXELOS-0.9.8.APX', False))
        self.assertEqual(self.stand(self.sd), {**vorher, os.path.join('APPS', 'PIXELOS.APX'): NEU, os.path.join('APPS', 'PIXELOS-0.9.8.APX'): ALT})
        self.assertTrue(karte.installieren(self.sd, NEU)['gleich'])
        self.assertEqual(karte.vergleich(self.sd, apx_pruefen(ALT)), 'aelter')
        self.assertEqual(karte.vergleich(self.sd, apx_pruefen(NEU)), 'gleich')
        self.assertEqual(karte.installieren(self.sd, REC)['reserve'], '')
        (self.sd / 'APPS/PIXELOS.APX').write_bytes(b'kaputt')  # auch Unlesbares wird aufgehoben, nicht verworfen
        r = karte.installieren(self.sd, ALT)
        self.assertEqual((self.sd / 'APPS' / r['reserve']).read_bytes(), b'kaputt')
        with self.assertRaises(Fehler):
            karte.installieren(self.sd, b'quatsch' * 100)

    def test_abbruch_laesst_die_alte_datei(self):
        for name in ('fsync', 'replace'):
            with mock.patch.object(os, name, side_effect=OSError(5, 'Karte weg')), self.assertRaises(Fehler):
                karte.installieren(self.sd, NEU)
            self.assertEqual((self.sd / 'APPS/PIXELOS.APX').read_bytes(), ALT)
            self.assertFalse(list((self.sd / 'APPS').glob('*.TMP')))
        echt = karte._summe
        with mock.patch.object(karte, '_summe', lambda p: 'falsch' if p.suffix == '.TMP' else echt(p)), self.assertRaises(Fehler):
            karte.installieren(self.sd, NEU)
        self.assertEqual((self.sd / 'APPS/PIXELOS.APX').read_bytes(), ALT)

    def test_kein_platz(self):
        with mock.patch.object(karte.shutil, 'disk_usage', return_value=mock.Mock(free=1000)), self.assertRaises(Fehler):
            karte.installieren(self.sd, NEU)
        self.assertEqual(len(list((self.sd / 'APPS').iterdir())), 1)

    def test_backups(self):
        d = bytearray(FLASH)
        d[5000:5008] = b'iLi9225G'
        (self.sd / 'BACKUP/PIXI0001.BIN').write_bytes(d)
        (self.sd / 'BACKUP/PIXI0002.BIN').write_bytes(b'halb')
        self.assertEqual([b['da'] for b in karte.backups(self.sd)['karte']], [False, False])
        r = karte.backup_holen(self.sd, 'PIXI0001.BIN')
        self.assertEqual((self.pc / 'backups' / r['name']).read_bytes(), bytes(d))
        self.assertIn('Original', r['name'])
        b = karte.backups(self.sd)
        self.assertEqual(([x['da'] for x in b['karte']], len(b['pc'])), ([True, False], 1))
        with self.assertRaises(Fehler):
            karte.backup_holen(self.sd, 'PIXI0002.BIN')
        self.assertEqual(karte.backups(None)['karte'], [])


class Server(Basis):
    def setUp(self):
        super().setUp()
        self.d = Dienst()
        threading.Thread(target=self.d.serve_forever, daemon=True).start()
        self.addCleanup(self.d.server_close)
        self.addCleanup(self.d.shutdown)
        self.id = karte.kennung(self.sd)

    def ruf(self, art, weg, inhalt=None, **kopf):
        c = http.client.HTTPConnection('127.0.0.1', self.d.server_port, timeout=20)
        c.request(art, weg, inhalt, {'X-PixelOS': self.d.schluessel, **{k.replace('_', '-'): v for k, v in kopf.items()}})
        r = c.getresponse()
        daten = r.read()
        c.close()
        return r.status, daten

    def test_schutz(self):
        self.assertEqual(self.ruf('GET', '/api/stand')[0], 200)
        self.assertEqual(self.ruf('GET', '/api/stand', X_PixelOS='falsch')[0], 403)
        self.assertEqual(self.ruf('GET', '/api/stand', Host='boese.example')[0], 403)
        self.assertEqual(self.ruf('POST', '/api/installieren?id=' + self.id, NEU, X_PixelOS='')[0], 403)
        self.assertEqual(self.ruf('GET', '/bild?id=%s&name=PX000001.JPG' % self.id)[0], 403)
        self.assertEqual((self.sd / 'APPS/PIXELOS.APX').read_bytes(), ALT)
        for weg in ('/../server.py', '/..%2fserver.py', '/server.py', '/web/app.js', '/gibtsnicht.js'):
            self.assertEqual(self.ruf('GET', weg)[0], 404, weg)
        for weg in ('/', '/app.js', '/schrift.js', '/style.css', '/claude.png'):
            self.assertEqual(self.ruf('GET', weg)[0], 200, weg)

    def test_ablauf(self):
        k = json.loads(self.ruf('GET', '/api/stand')[1])['karten'][0]
        self.assertEqual((k['fotos'], k['videos'], k['programme']['PIXELOS']['version'], k['programme']['DOOM']), (3, 1, '0.9.8', None))
        for name, bild in (('PX000001.JPG', JPG + b'\x01'), ('PV000001.AVI', JPG)):
            self.assertEqual(self.ruf('GET', '/bild?id=%s&name=%s&k=%s' % (self.id, name, self.d.schluessel)), (200, bild))
        self.assertEqual(json.loads(self.ruf('POST', '/api/pruefen?id=' + self.id, NEU)[1])['vergleich'], 'neuer')
        self.assertEqual(self.ruf('POST', '/api/installieren?id=' + self.id, NEU)[0], 200)
        self.assertEqual(self.ruf('POST', '/api/holen?id=%s&name=PX000001.JPG' % self.id, '')[0], 200)
        code, text = self.ruf('POST', '/api/holen?id=weg&name=PX000001.JPG', '')
        self.assertEqual((code, json.loads(text)['fehler']), (400, 'Die Karte ist nicht mehr da.'))


if __name__ == '__main__':
    unittest.main()
