"""Karte der Kamera finden, Fotos holen, Updates und Backups kopieren.

Regeln: Auf der Karte wird nie etwas geloescht. Geschrieben wird erst in eine Hilfsdatei, dann verglichen, dann umbenannt."""
import hashlib
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

from .dateien import FLASH, Fehler, apx_pruefen, backup_art, version_zahl

FOTO = re.compile(r'[A-Za-z0-9_~-]{1,40}\.(jpg|jpeg)', re.I)
VIDEO = re.compile(r'[A-Za-z0-9_~-]{1,40}\.avi', re.I)
SICHERUNG = re.compile(r'PIXI\d{4}\.BIN', re.I)


# ---------- Laufwerke ----------

def _linux():
    for zeile in Path('/proc/mounts').read_text().splitlines():
        ort, art = zeile.split()[1:3]
        ort = re.sub(r'\\(\d{3})', lambda m: chr(int(m[1], 8)), ort).encode('latin-1', 'replace').decode('utf-8', 'replace')
        if ort.startswith(('/run/media/', '/media/', '/mnt/')):
            yield Path(ort), art in ('vfat', 'exfat', 'msdos')


def _mac():
    for ort in Path('/Volumes').iterdir():
        if ort.is_dir() and not ort.is_symlink():
            yield ort, True


def _windows():
    import ctypes
    k = ctypes.windll.kernel32
    da = k.GetLogicalDrives()
    for i in range(26):
        ort = '%c:\\' % (65 + i)
        if da >> i & 1 and k.GetDriveTypeW(ort) == 2:  # 2 = Wechseldatentraeger
            yield Path(ort), True


def laufwerke():
    try:
        return list({'linux': _linux, 'darwin': _mac, 'win32': _windows}[sys.platform]())
    except (KeyError, OSError):
        return []


def kennung(ort):
    return hashlib.sha256(str(ort).encode()).hexdigest()[:12]


def karten():
    """Alle Karten, die zur Kamera passen; leere FAT-Karten als 'neu'."""
    aus = []
    for ort, fat in laufwerke():
        try:
            namen = {n.upper() for n in os.listdir(ort)}
        except OSError:
            continue
        if (ort / 'APPS' / 'PIXELOS.APX').is_file() or {'PHOTO', 'VIDEO'} <= namen:
            aus.append((ort, 'kamera'))
        elif fat and not [n for n in namen if not n.startswith('.') and n != 'SYSTEM VOLUME INFORMATION']:
            aus.append((ort, 'neu'))
    return aus


def finden(k):
    for ort, _ in karten():
        if kennung(ort) == k:
            return ort
    raise Fehler('Die Karte ist nicht mehr da.')


# ---------- Ordner am PC ----------

def _ordner(xdg, windows, ersatz):
    heim = Path.home()
    if sys.platform == 'win32':
        import winreg
        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r'Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders') as s:
                return Path(os.path.expandvars(winreg.QueryValueEx(s, windows)[0]))
        except OSError:
            return heim / ersatz
    if sys.platform.startswith('linux'):
        try:
            text = (Path(os.environ.get('XDG_CONFIG_HOME') or heim / '.config') / 'user-dirs.dirs').read_text()
            m = re.search(r'^XDG_%s_DIR="(.+)"$' % xdg, text, re.M)
            if m:
                return Path(m[1].replace('$HOME', str(heim)))
        except OSError:
            pass
    return heim / ersatz


def bilder_ordner():
    return _ordner('PICTURES', 'My Pictures', 'Pictures') / 'PixelOS'


def backup_ordner():
    return _ordner('DOCUMENTS', 'Personal', 'Documents') / 'PixelOS-Backups'


# ---------- Kopieren ----------

def _summe(ort):
    h = hashlib.sha256()
    with open(ort, 'rb') as f:
        try:  # wirklich vom Datentraeger lesen, nicht aus dem Zwischenspeicher
            os.posix_fadvise(f.fileno(), 0, 0, os.POSIX_FADV_DONTNEED)
        except (AttributeError, OSError):
            pass
        while teil := f.read(1 << 20):
            h.update(teil)
    return h.hexdigest()


def _schreiben(ziel, daten):
    """Hilfsdatei schreiben, zuruecklesen, vergleichen, dann erst an den richtigen Platz."""
    hilfe = ziel.with_name(ziel.stem + '.TMP')
    try:
        with open(hilfe, 'wb') as f:
            f.write(daten)
            f.flush()
            os.fsync(f.fileno())
        if _summe(hilfe) != hashlib.sha256(daten).hexdigest():
            raise Fehler('Die Kopie stimmt nicht. Die alte Datei ist noch da.')
        os.replace(hilfe, ziel)
    except OSError as e:
        raise Fehler('Schreiben ging nicht: %s' % (e.strerror or e)) from e
    finally:
        try:
            hilfe.unlink(missing_ok=True)
        except OSError:
            pass


# ---------- Uebersicht ----------

def _liste(ort, ordner, muster):
    try:
        with os.scandir(ort / ordner) as es:
            return sorted((e for e in es if muster.fullmatch(e.name) and e.is_file()), key=lambda e: e.name)
    except OSError:
        return []


def _apx(ort):
    try:
        return apx_pruefen(ort.read_bytes())
    except OSError:
        return None
    except Fehler as e:
        return {'fehler': str(e)}


def uebersicht(ort, art):
    platz = shutil.disk_usage(ort)
    return {'id': kennung(ort), 'name': ort.name or str(ort), 'art': art, 'frei': platz.free, 'gesamt': platz.total,
            'fotos': len(_liste(ort, 'PHOTO', FOTO)), 'videos': len(_liste(ort, 'VIDEO', VIDEO)),
            'backups': len(_liste(ort, 'BACKUP', SICHERUNG)),
            'programme': {n: _apx(ort / 'APPS' / (n + '.APX')) for n in ('PIXELOS', 'RECOVERY', 'DOOM')}}


# ---------- Fotos und Videos ----------

def _am_pc(ziel, name):
    """Namen, unter denen diese Datei schon geholt sein kann: PX000001.JPG, PX000001-2.JPG, ..."""
    s, e = os.path.splitext(name)
    yield ziel / name
    for i in range(2, 1000):
        yield ziel / ('%s-%d%s' % (s, i, e))


def aufnahmen(ort):
    ziel, aus = bilder_ordner(), []
    for ordner, muster, art in (('PHOTO', FOTO, 'foto'), ('VIDEO', VIDEO, 'video')):
        for e in _liste(ort, ordner, muster):
            s = e.stat()
            da = False
            for p in _am_pc(ziel, e.name):
                if not p.exists():
                    break
                k = p.stat()  # gleiche Groesse reicht nicht: im Zweifel den Inhalt vergleichen
                if k.st_size == s.st_size and (abs(k.st_mtime - s.st_mtime) <= 2 or _summe(p) == _summe(e.path)):
                    da = True
                    break
            aus.append({'name': e.name, 'art': art, 'bytes': s.st_size, 'zeit': int(s.st_mtime), 'da': da})
    return aus


def aufnahme(ort, name):
    if FOTO.fullmatch(name):
        return ort / 'PHOTO' / name
    if VIDEO.fullmatch(name):
        return ort / 'VIDEO' / name
    raise Fehler('Unbekannter Name.')


def holen(ort, name):
    """Kopiert eine Aufnahme an den PC. Ergebnis: 'neu' oder 'da'. Gleicher Name mit anderem Inhalt bekommt eine Nummer."""
    quelle, ziel = aufnahme(ort, name), bilder_ordner()
    try:
        ziel.mkdir(parents=True, exist_ok=True)
        summe = _summe(quelle)
        for p in _am_pc(ziel, name):
            if not p.exists():
                break
            if _summe(p) == summe:
                return 'da'
        hilfe = p.with_name(p.name + '.teil')
        try:
            shutil.copy2(quelle, hilfe)
            if _summe(hilfe) != summe:
                raise Fehler('%s kam nicht richtig an. Bitte nochmal.' % name)
            os.replace(hilfe, p)
        finally:
            hilfe.unlink(missing_ok=True)
    except OSError as e:
        raise Fehler('%s: %s' % (name, e.strerror or e)) from e
    return 'neu'


# ---------- Update ----------

def installieren(ort, daten):
    """Legt eine gepruefte .APX nach APPS. Die bisherige bleibt mit Version im Namen als Reserve."""
    neu = apx_pruefen(daten)
    apps = ort / 'APPS'
    ziel = apps / neu['ziel']
    reserve = ''
    try:
        apps.mkdir(exist_ok=True)
        alt = ziel.read_bytes() if ziel.is_file() else None
        if alt == daten:
            return {**neu, 'gleich': True, 'reserve': ''}
        if shutil.disk_usage(ort).free < len(daten) + len(alt or b'') + (1 << 20):
            raise Fehler('Auf der Karte ist zu wenig Platz.')
        if alt is not None:
            try:
                v = apx_pruefen(alt)
                kurz = v['version'].replace('Update ', '') or v['build'][:8]
            except Fehler:
                kurz = hashlib.sha256(alt).hexdigest()[:8]
            r = apps / ('%s-%s.APX' % (ziel.stem, re.sub(r'[^0-9A-Za-z.]', '', kurz)))
            if r.is_file() and r.read_bytes() != alt:  # gleiche Version, anderer Inhalt
                r = apps / ('%s-%s.APX' % (ziel.stem, hashlib.sha256(alt).hexdigest()[:8]))
            if not r.is_file():
                _schreiben(r, alt)
            reserve = r.name
    except OSError as e:
        raise Fehler('Die Karte lässt sich nicht beschreiben. Steht die Kamera auf „Nur lesen“? (%s)' % (e.strerror or e)) from e
    _schreiben(ziel, daten)
    return {**neu, 'gleich': False, 'reserve': reserve}


def vergleich(ort, neu):
    """'neuer', 'aelter', 'gleich' oder '' (nicht vergleichbar) gegenueber der Datei auf der Karte."""
    alt = _apx(ort / 'APPS' / neu['ziel'])
    if not alt or 'fehler' in alt:
        return ''
    if alt['build'] == neu['build']:
        return 'gleich'
    a, n = version_zahl(alt['version']), version_zahl(neu['version'])
    return '' if not a or not n or a == n else 'neuer' if n > a else 'aelter'


# ---------- Backups ----------

def _backup_info(ort):
    s = ort.stat()
    aus = {'name': ort.name, 'bytes': s.st_size, 'zeit': int(s.st_mtime), 'inhalt': '', 'summe': ''}
    if s.st_size == FLASH:
        daten = ort.read_bytes()
        aus['summe'] = hashlib.sha256(daten).hexdigest()
        try:
            aus['inhalt'] = backup_art(daten)
        except Fehler:
            pass
    return aus


def backups(ort):
    am_pc = []
    if backup_ordner().is_dir():
        am_pc = [_backup_info(p) for p in sorted(backup_ordner().glob('*.BIN'))]
    summen = {b['summe'] for b in am_pc if b['inhalt']}
    auf_karte = [_backup_info(ort / 'BACKUP' / e.name) for e in _liste(ort, 'BACKUP', SICHERUNG)] if ort else []
    for b in auf_karte:
        b['da'] = bool(b['summe']) and b['summe'] in summen
    return {'karte': auf_karte, 'pc': am_pc}


def backup_holen(ort, name):
    if not SICHERUNG.fullmatch(name):
        raise Fehler('Unbekannter Name.')
    try:
        daten = (ort / 'BACKUP' / name).read_bytes()
        inhalt = backup_art(daten)
        summe = hashlib.sha256(daten).hexdigest()
        ordner = backup_ordner()
        ordner.mkdir(parents=True, exist_ok=True)
        ziel = ordner / ('%s-%s-%s.BIN' % (Path(name).stem.upper(), inhalt, summe[:8]))
        if ziel.exists() and _summe(ziel) == summe:
            return {'name': ziel.name, 'inhalt': inhalt}
    except OSError as e:
        raise Fehler('Lesen ging nicht: %s' % (e.strerror or e)) from e
    _schreiben(ziel, daten)
    return {'name': ziel.name, 'inhalt': inhalt}


# ---------- Betriebssystem ----------

def auswerfen(ort):
    """Ergebnis: Text. Nur wenn das System meldet, dass es fertig ist, heisst es 'ausgeworfen'."""
    if sys.platform == 'linux':
        quelle = next((z.split()[0] for z in Path('/proc/mounts').read_text().splitlines()
                       if z.split()[1].replace('\\040', ' ') == str(ort)), None)
        befehl = ['udisksctl', 'unmount', '--no-user-interaction', '-b', quelle] if quelle else None
    elif sys.platform == 'darwin':
        befehl = ['diskutil', 'eject', str(ort)]
    else:
        befehl = None
    if not befehl:
        raise Fehler('Bitte über das Symbol in der Taskleiste auswerfen.')
    for _ in range(3):
        try:
            r = subprocess.run(befehl, capture_output=True, text=True, timeout=60, stdin=subprocess.DEVNULL)
        except (OSError, subprocess.TimeoutExpired) as e:
            raise Fehler('Auswerfen ging nicht. Bitte im Dateimanager auswerfen.') from e
        if r.returncode == 0:
            return 'ausgeworfen'
        time.sleep(1)
    raise Fehler('Die Karte ist noch in Benutzung. Andere Fenster schließen und nochmal versuchen.')


def ordner_zeigen(ort):
    ort.mkdir(parents=True, exist_ok=True)
    if sys.platform == 'win32':
        os.startfile(ort)  # noqa: nur unter Windows vorhanden
    else:
        subprocess.Popen(['open' if sys.platform == 'darwin' else 'xdg-open', str(ort)], stdin=subprocess.DEVNULL,
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
