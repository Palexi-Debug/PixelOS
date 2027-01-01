"""Dateien der Kamera erkennen und pruefen: .APX (wie genesis/lifeboat/apxfile.h), Backups, erstes Bild eines Videos."""
import re
import struct
import zlib

BOARD = b'action-vision'
FLASH = 0x200000
OS_PLATZ, REC_PLATZ = 0x0ac000, 0x1a0000  # genesis/lifeboat/slot.h


class Fehler(Exception):
    """Text fuer den Menschen vor dem Bildschirm."""


def apx_pruefen(daten):
    """Prueft Kopf, Kamera und alle Pruefsummen. Ergebnis: art, ziel, version, build, bytes."""
    if len(daten) < 96:
        raise Fehler('Das ist keine PixelOS-Datei.')
    magic, eins, kopf, _, fenster, teile = struct.unpack_from('<6I', daten)
    if magic != 0x41585041 or eins != 1 or not 1 <= fenster <= 8 or not 1 <= teile <= 16 or kopf != 96 + 8 * fenster + 20 * teile:
        raise Fehler('Das ist keine PixelOS-Datei.')
    tabelle = bytearray(daten[:kopf])
    summe = struct.unpack_from('<I', tabelle, 84)[0]
    struct.pack_into('<I', tabelle, 84, 0)
    if len(tabelle) != kopf or zlib.crc32(tabelle) != summe:
        raise Fehler('Die Datei ist beschädigt.')
    if daten[24:56].split(b'\0')[0] != BOARD:
        raise Fehler('Die Datei ist für eine andere Kamera.')
    inhalt = []
    for i in range(teile):
        _, laenge, _, crc, ab = struct.unpack_from('<5I', daten, 96 + 8 * fenster + 20 * i)
        teil = daten[ab:ab + laenge]
        if len(teil) != laenge or zlib.crc32(teil) != crc:
            raise Fehler('Die Datei ist beschädigt oder nicht vollständig.')
        inhalt.append(teil)
    build = daten[56:80].split(b'\0')[0].decode('ascii', 'replace')
    version = ''
    for teil in inhalt:  # Reihenfolge zaehlt: Die Recovery enthaelt auch den Text, an dem sie PixelOS erkennt
        if b'PIXI BIOS  LIFEBOAT' in teil:
            m = re.search(rb'Update (\d{1,3})\b', teil)
            art, ziel, version = 'Recovery', 'RECOVERY.APX', 'Update ' + m[1].decode() if m else ''
            break
        m = re.search(rb'@PixelOS-Version:([!-~]{1,11})\0', teil)
        if m:
            art, ziel, version = 'PixelOS', 'PIXELOS.APX', m[1].decode()
            break
        if b'DOOM: engine state cleared' in teil:
            art, ziel = 'DOOM', 'DOOM.APX'
            break
    else:
        raise Fehler('Die Datei ist in Ordnung, aber weder PixelOS noch Recovery noch DOOM.')
    return {'art': art, 'ziel': ziel, 'version': version, 'build': build, 'bytes': len(daten)}


def version_zahl(text):
    """'0.10.2' -> (0, 10, 2); ohne Zahlen: ()"""
    return tuple(int(t) for t in re.findall(r'\d+', text))


def backup_art(daten):
    """Was steckt in einem Abbild des ganzen Flash-Speichers?"""
    if len(daten) != FLASH:
        raise Fehler('Das Backup ist nicht vollständig.')
    if daten == daten[:1] * FLASH:
        raise Fehler('Das Backup ist leer.')
    if daten[OS_PLATZ:OS_PLATZ + 4] == b'PXO1' or daten[REC_PLATZ:REC_PLATZ + 4] == b'PXR1':
        return 'PixelOS'
    return 'Original' if b'iLi9225G' in daten else 'Unbekannt'


def video_bild(anfang):
    """Erstes JPEG aus einem MJPEG-AVI (die Kamera schreibt genau solche). anfang: die ersten paar hundert KB."""
    i = anfang.find(b'00dc')
    while 0 <= i <= len(anfang) - 10:
        laenge = struct.unpack_from('<I', anfang, i + 4)[0]
        if anfang[i + 8:i + 10] == b'\xff\xd8' and i + 8 + laenge <= len(anfang):
            return anfang[i + 8:i + 8 + laenge]
        i = anfang.find(b'00dc', i + 4)
    return None
