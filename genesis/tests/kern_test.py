#!/usr/bin/env python3
"""Spielt mit kern_sim ganze Ablaeufe durch: Start, Update, Stromausfaelle, kaputte Dateien, Abstuerze, Backup, Umstieg vom alten Kern, DOOM.
Aufruf: kern_test.py ARBEITSORDNER [Namensteil]   (Pfade zu den Programmen stehen in ARBEITSORDNER/pfade.json)
pfade.json: kern_sim, die .apx-Dateien pixelos, recovery, doom, pixelos_alt (0.9.1) und alt_recovery (Update 5), die Abbilder flash (Kern 1.0) und
alt_flash (Kern Beta), die .elf dazu als kern_elf, recovery_elf, pixelos_elf, doom_elf, alt_kern_elf, alt_recovery_elf, die Spieldaten wad und die
Tastenfolgen weg_zu_doom und weg_zurueck (Listen mit Befehlen fuer kern_sim).
Braucht mkfs.fat und mtools. Alles nur Dateien am PC, keine Kamera."""
import concurrent.futures, json, os, random, struct, subprocess, sys, zlib
from pathlib import Path

W = Path(sys.argv[1]).resolve(); only = sys.argv[2] if len(sys.argv) > 2 else ''
C = json.loads((W / 'pfade.json').read_text())
read = lambda k: Path(C[k]).read_bytes()
PIX, REC, DOOM = read('pixelos'), read('recovery'), read('doom')
VER = PIX[PIX.index(b'@PixelOS-Version:') + 17:].split(b'\0')[0]; NEXT = VER[:-1] + (b'8' if VER[-1:] == b'9' else bytes([VER[-1] + 1]))
OS, OSEND, SLOT = 0x0ac000, 0x0ff000, 0x1a0000
random.seed(5)

def head(magic, apx, version=b''): return struct.pack('<4sII12s', magic, len(apx), zlib.crc32(apx), version)
def put(image, at, magic, apx, version=b''):
    b = bytearray(image); b[at:at + 24] = head(magic, apx, version); b[at + 4096:at + 4096 + len(apx)] = apx; return bytes(b)
def fix(apx):  # Pruefsummen einer veraenderten .apx neu rechnen
    b = bytearray(apx); nw, ns = struct.unpack_from('<2I', b, 16)
    for i in range(ns):
        e = 96 + 8 * nw + 20 * i; a, n, m, crc, off = struct.unpack_from('<5I', b, e); struct.pack_into('<I', b, e + 12, zlib.crc32(b[off:off + n]))
    hb = struct.unpack_from('<I', b, 8)[0]; struct.pack_into('<I', b, 84, 0); struct.pack_into('<I', b, 84, zlib.crc32(b[:hb])); return bytes(b)
SET = b'PXS1\0\0\0\x5a'  # gemerkte Einstellungen, alles Werkswert: ohne sie kaeme bei jedem Start die Anleitung
def used(image): b = bytearray(image); b[0xff000:0xff008] = SET; return bytes(b)
FULL = read('flash'); FULL = put(FULL[:SLOT] + b'\xff' * 0x50000 + FULL[0x1f0000:], SLOT, b'PXR1', REC)
FULL = put(FULL, OS, b'PXO1', PIX, VER)  # das Abbild mit dem PixelOS und der Recovery, die getestet werden
assert FULL[0xff000:0xff004] == SET[:4]; FRISCH = FULL[:0xff000] + b'\xff' * 0x1000 + FULL[0x100000:]  # nichts gemerkt = frisch geflasht
NEW = fix(PIX.replace(VER, NEXT)); (W / 'neu.elf').write_bytes(Path(C['pixelos_elf']).read_bytes().replace(VER, NEXT))
(W / 'neu.apx').write_bytes(NEW); (W / 'pix.apx').write_bytes(PIX); (W / 'rec.apx').write_bytes(REC)
EMPTY = FULL[:OS] + b'\xff' * (OSEND - OS) + FULL[OSEND:]
user = bytearray(FULL); user[0xff000:0xff004] = b'PXS1'; user[0x100000:0x1a0000] = random.randbytes(0xa0000); USER = bytes(user)
broken = bytearray(FULL); broken[OS + 4096 + 100000] ^= 4; BROKEN = bytes(broken)
flip = bytearray(PIX); flip[150000] ^= 1

PROGS = ['Kern=' + C['kern_elf'], 'Recovery=' + C['recovery_elf'], 'PixelOS=' + C['pixelos_elf'], 'Neu=%s' % (W / 'neu.elf'), 'DOOM=' + C['doom_elf'],
         'AlterKern=' + C['alt_kern_elf'], 'Update5=' + C['alt_recovery_elf']]
MENU = ['an', 'log SIM: Kern startet', 'warte 700', 'taste HOCH', 'log SIM: Recovery startet', 'warte 900']
def install(first='Recovery'):  # im Menue auf "PixelOS-Update" stehen
    return ['taste OK', 'warte 4000', 'bild frage', 'taste RUNTER', 'taste OK', 'log LB update start']
DOWN2 = ['taste RUNTER', 'taste RUNTER']
FINISH = ['log LB update FERTIG', 'warte 500', 'bild fertig', 'taste OK', 'warte 200', 'taste OK']

T = {}
def test(name, flash, files, script): T[name] = (flash, files, script)
CARD = {'APPS/PIXELOS.APX': PIX, 'APPS/RECOVERY.APX': REC}

test('start-ohne-karte-und-kabel', FULL, {}, ['karte 0', 'kabel 0', 'an', 'log SIM: PixelOS startet', 'warte 12000', 'bild a', 'nicht SIM: ', 'aus', 'an', 'log SIM: PixelOS startet', 'warte 1000'])
test('installieren-leerer-platz', EMPTY, CARD, ['an', 'log SIM: Recovery startet', 'warte 1200', 'bild menue'] + install() + FINISH + ['log SIM: PixelOS startet', 'gleich 0xad000 %s' % (W / 'pix.apx'), 'warte 9000', 'bild pixelos', 'nicht SIM: '])
test('update-auf-die-naechste-version', USER, {'APPS/PIXELOS.APX': NEW}, MENU + DOWN2 + install() + FINISH + ['log SIM: Neu startet', 'log @PixelOS-Version:' + NEXT.decode(), 'gleich 0xad000 %s' % (W / 'neu.apx'), 'aus', 'an', 'log SIM: Neu startet'])
for n in (1, 2, 3, 18, 19, 100, 517, 900, 1064, 1080, 1081):
    test('stromausfall-voll-%d' % n, EMPTY, CARD, ['an', 'log SIM: Recovery startet', 'warte 900', 'schnitt %d' % n] + install()[:-1] + ['log SIM: Strom weg', 'warte 300', 'an', 'log SIM: Recovery startet', 'warte 1200', 'bild danach'] + install() + FINISH + ['log SIM: PixelOS startet', 'gleich 0xad000 %s' % (W / 'pix.apx')])
def pages(b): return sum(b[i:i + 256].strip(b'\xff') != b'' for i in range(0, len(b), 256))  # leere Seiten schreibt die Recovery nicht
LAST = 2 + sum(1 + pages(NEW[i:i + 4096]) for i in range(0, len(PIX), 4096) if PIX[i:i + 4096] != NEW[i:i + 4096])  # Kopf + je Sektor 1 + Seiten + Kopf
for n in range(1, LAST + 2):  # beim letzten Vorgang fehlt nur die Version im Kopf, danach ist alles schon fertig
    after = ['log SIM: Recovery startet', 'warte 1200'] + install() + FINISH if n < LAST else []
    cut = ['log SIM: Strom weg', 'warte 300'] if n <= LAST else ['log LB update FERTIG', 'aus']
    test('stromausfall-update-%02d' % n, FULL, {'APPS/PIXELOS.APX': NEW}, MENU + DOWN2 + ['schnitt %d' % n] + install()[:-1] + cut + ['schnitt 0', 'an'] + after + ['log SIM: Neu startet', 'gleich 0xad000 %s' % (W / 'neu.apx')])
for name, data in {'recovery-datei': REC, 'doom': DOOM, 'altes-0.9.1': read('pixelos_alt'), 'halb': PIX[:130000], 'ein-bit': bytes(flip), 'leer': b'', 'muell': random.randbytes(90000), 'fehlt': None}.items():
    test('falsche-datei-' + name, FULL, {'APPS/PIXELOS.APX': data} if data is not None else {}, MENU + DOWN2 + ['taste OK', 'warte 5000', 'bild meldung', 'nicht LB update start', 'taste OK', 'warte 200', 'taste HOCH', 'taste HOCH', 'taste OK', 'log SIM: PixelOS startet', 'gleich 0xac000 %s' % (W / 'platz.bin')])
test('falsche-recovery', FULL, {'APPS/RECOVERY.APX': PIX}, MENU + ['taste RUNTER'] * 5 + ['taste OK', 'warte 5000', 'bild meldung', 'nicht LB update start'])
test('pixelos-im-flash-beschaedigt', BROKEN, CARD, ['an', 'log SIM: Kern startet', 'log app: launch failed (-4)', 'warte 600', 'bild meldung', 'taste OK', 'warte 300', 'bild menue'] + install() + FINISH + ['log SIM: PixelOS startet'])
test('zweimal-abgestuerzt', FULL, CARD, ['an', 'log SIM: PixelOS startet', 'warte 6000', 'absturz', 'log SIM: Kern startet', 'warte 700', 'bild einmal', 'log SIM: PixelOS startet', 'warte 6000', 'absturz', 'log SIM: Kern startet', 'warte 6000', 'bild zweimal', 'nicht SIM: ', 'taste OK', 'warte 300', 'bild menue', 'taste OK', 'log SIM: PixelOS startet', 'warte 9000', 'bild sicher'])
test('notfall-kern', FULL, {'APPS/PIXELOS.APX': NEW}, ['an', 'log SIM: Kern startet', 'warte 700', 'taste RUNTER', 'warte 500', 'bild notfall', 'nicht SIM: '] + DOWN2 + install() + FINISH + ['log SIM: Neu startet'])
R5 = ['taste RUNTER'] * 5
# Ohne Kabel: ab drei von fuenf Balken gehen die Updates (480 = 3 Balken, 470 = 2), Backup zurueck nur am Kabel
test('update-ohne-kabel', USER, {'APPS/PIXELOS.APX': NEW}, ['kabel 0', 'akku 480'] + MENU + DOWN2 + install() + FINISH + ['log SIM: Neu startet', 'gleich 0xad000 %s' % (W / 'neu.apx')])
test('recovery-ohne-kabel', FULL, CARD, ['kabel 0', 'akku 480'] + MENU + R5 + install()[:-1] + ['log FERTIG'])
for name, steps in {'update': DOWN2, 'recovery': R5, 'zurueck': ['taste RUNTER'] * 4}.items():
    test('akku-zu-leer-' + name, FULL, CARD, ['kabel 0', 'akku %d' % (500 if name == 'zurueck' else 470)] + MENU + steps + ['taste OK', 'warte 4000', 'bild meldung', 'nicht LB update start', 'nicht LB restore'])
for n in (1, 40, 400, 600):
    test('stromausfall-recovery-%d' % n, put(FULL[:SLOT] + b'\xff' * 0x50000 + FULL[0x1f0000:], SLOT, b'PXR1', REC), {'APPS/RECOVERY.APX': fix(REC.replace(b'Update 11', b'Update 00')), 'APPS/PIXELOS.APX': PIX}, MENU + R5 + ['schnitt %d' % n] + install()[:-1] + (['log SIM: Strom weg', 'warte 300'] if n < 30 else ['warte 3000', 'aus', 'schnitt 0']) + ['an', 'log SIM: Kern startet', 'warte 700', 'bild start', 'log SIM: PixelOS startet'])
if 'recovery_vorher' in C:  # von der Recovery, die gerade auf den Kameras ist, auf die neue
    PROGS.append('Vorige=' + C['recovery_vorher_elf'])
    test('recovery-von-der-vorigen', put(FULL[:SLOT] + b'\xff' * 0x50000 + FULL[0x1f0000:], SLOT, b'PXR1', read('recovery_vorher')), CARD, [z.replace('Recovery startet', 'Vorige startet') for z in MENU] + R5 + install()[:-1] + ['log LB update FERTIG', 'warte 500', 'bild fertig', 'aus'] + MENU + ['bild neu', 'aus', 'an', 'log SIM: PixelOS startet'])
keep = USER[:SLOT] + FULL[SLOT:]
test('backup-und-zurueck', keep, CARD, MENU + ['taste RUNTER'] * 3 + ['taste OK', 'log LB backup FERTIG', 'warte 500', 'bild fertig', 'taste OK', 'warte 200', 'taste RUNTER', 'taste OK', 'warte 2500', 'bild frage', 'taste RUNTER', 'taste OK', 'log LB restore FERTIG', 'warte 400', 'gleich 0 %s' % (W / 'keep.bin')])
test('zurueckspielen-nach-dem-flashen', FULL, {'BACKUP/PIXI0001.BIN': keep, **CARD}, MENU + ['taste RUNTER'] * 4 + ['taste OK', 'warte 2500', 'taste RUNTER', 'taste OK', 'log LB restore FERTIG', 'warte 400', 'gleich 0xff000 %s' % (W / 'eigenes.bin'), 'gleich 0xac000 %s' % (W / 'platz.bin')])
(W / 'keep.bin').write_bytes(keep); (W / 'eigenes.bin').write_bytes(keep[0xff000:0x1a0000]); (W / 'platz.bin').write_bytes(FULL[OS:OSEND])
for i in range(6):  # Muell im Kopf darf nie starten oder haengen
    b = bytearray(FULL); b[OS:OS + 28] = (b'PXO1' if i < 4 else b'') + random.randbytes(24 if i < 4 else 28)
    if i < 2: b[OS + 4:OS + 8] = struct.pack('<I', [0, 0x52001][i])
    test('muell-im-kopf-%d' % i, bytes(b), CARD, ['an', 'log SIM: Kern startet', 'warte 5500', 'bild a', 'nicht SIM: PixelOS'])

BETA = used(read('alt_flash')); r5 = read('alt_recovery')
NOW = put(BETA[:SLOT] + b'\xff' * 4096 + BETA[SLOT + 4096:], SLOT, b'PXR1', r5)  # so liegt es nach "Recovery-Update" mit Update 5
old_menu = ['an', 'log SIM: AlterKern startet', 'warte 700', 'taste HOCH']
swap = ['taste RUNTER'] * 4 + ['taste OK', 'warte 4000', 'taste RUNTER', 'taste OK', 'log LB update FERTIG', 'warte 500', 'taste OK', 'warte 200', 'aus'] + \
       old_menu + ['log SIM: Recovery startet', 'warte 1200', 'bild update6'] + install() + FINISH + ['log SIM: PixelOS startet', 'gleich 0xad000 %s' % (W / 'pix.apx'), 'warte 6000', 'bild pixelos', 'aus',
        'an', 'log SIM: AlterKern startet', 'log SIM: PixelOS startet', 'warte 500']
test('umstieg-mit-altem-kern', NOW, CARD, old_menu + ['log SIM: Update5 startet', 'warte 900'] + swap)
test('umstieg-verdrehter-kopf', BETA, CARD, old_menu + ['warte 900', 'bild notfall'] + swap)
wad = read('wad')
D = {'APPS/DOOM.APX': DOOM, 'DOOM.WAD': wad, **({'DOOM.PAK': read('pak')} if 'pak' in C else {})}   # pak: alle Level, geht auch ohne
go = ['log SIM: PixelOS startet', 'warte 9000', 'bild start'] + C['weg_zu_doom'] + ['log SIM: DOOM startet', 'warte 9000', 'bild doom'] + C['weg_zurueck']
test('doom-und-zurueck-aus-dem-flash', FULL, D, ['kabel 0', 'an'] + go + ['log app: flash', 'log SIM: PixelOS startet', 'warte 7000', 'bild zurueck', 'nicht SIM: '])
test('doom-und-zurueck-von-der-karte', NOW, {**D, 'APPS/PIXELOS.APX': PIX}, ['kabel 0', 'an', 'log SIM: AlterKern startet'] + go + ['log app: 0:/APPS/PIXELOS.APX', 'log SIM: PixelOS startet', 'warte 1000'])
test('doom-ohne-pixelos-startet-neu', BROKEN, D, ['kabel 0', 'an', 'log launch failed', 'warte 500', 'bild meldung'])

# Memory mit selbst gemalten Testfotos: zwei fast gleiche und eine kaputte Datei darf es nicht nehmen; ohne Karte gemalte Bilder. Danach Galerie und DOOM.
from io import BytesIO
from PIL import Image, ImageDraw
def photo(i, dark=0):
    im = Image.new('RGB', (640, 480), [(200, 60, 50), (60, 170, 80), (50, 90, 200), (220, 190, 60), (150, 70, 180), (60, 180, 190), (230, 230, 230), (90, 60, 40)][i % 8]); d = ImageDraw.Draw(im)
    d.ellipse((60 + 50 * i, 60, 300 + 40 * i, 420), fill=(255 - 30 * i, 30 * i, 128 - dark)); d.rectangle((500 - 40 * i, 200, 620 - 40 * i, 460), fill=(20 * i, 255 - 20 * i, 60)); f = BytesIO(); im.save(f, 'JPEG', quality=85, subsampling=2); return f.getvalue()
PH = {'PHOTO/PICT%04d.JPG' % i: photo(i) for i in range(8)}
PH.update({'PHOTO/PICT0100.JPG': photo(3, 4), 'PHOTO/PICT0101.JPG': photo(3), 'PHOTO/PICT0102.JPG': photo(2)[:9000]})
to_memo = ['kabel 0', 'an', 'log SIM: PixelOS startet', 'warte 9000', 'taste LINKS', 'warte 1500', 'taste RUNTER', 'warte 500', 'taste OK', 'warte 800', 'taste RUNTER', 'warte 400', 'bild spiele', 'taste OK']
play = ['taste OK', 'warte 700', 'taste RECHTS', 'warte 300', 'taste OK', 'warte 700', 'bild zwei', 'warte 1500', 'taste RUNTER', 'warte 300', 'taste OK', 'warte 700', 'taste RECHTS', 'warte 300', 'taste OK', 'warte 700', 'bild vier', 'nicht SIM: ']
test('memory-mit-fotos', FULL, {**D, **PH}, to_memo + ['warte 600', 'bild mischen', 'warte 9000', 'bild karten'] + play + ['power 300', 'warte 1500', 'taste HOCH', 'warte 400', 'taste RECHTS', 'warte 400', 'taste OK', 'warte 5000', 'bild galerie', 'power 300', 'warte 1500',
     'taste LINKS', 'warte 300', 'taste RUNTER', 'warte 400', 'taste OK', 'warte 800', 'taste RUNTER', 'warte 400', 'taste OK', 'log SIM: DOOM startet', 'warte 3000'])
test('chip-uhr', FULL, {}, ['kabel 0', 'an', 'log SIM: PixelOS startet', 'warte 9000', 'taste LINKS', 'warte 1500', 'taste RUNTER', 'warte 300', 'taste RECHTS', 'warte 300', 'taste OK', 'warte 500'] + ['taste HOCH', 'warte 300'] * 4 + ['taste OK', 'warte 1500'] +
     ['taste RUNTER', 'warte 300'] * 11 + ['warte 1500', 'bild uhr', 'warte 2000', 'bild uhr2', 'nicht SIM: '])
options = ['kabel 0', 'an', 'log SIM: PixelOS startet', 'warte 9000', 'bild menue', 'taste LINKS', 'warte 1500', 'taste RUNTER', 'warte 300', 'taste RECHTS', 'warte 300', 'taste OK', 'warte 500']
test('uhr-stellen', FULL, {}, options + ['taste RUNTER', 'warte 300', 'taste OK', 'warte 1500', 'bild leer', 'taste HOCH', 'warte 300', 'taste RECHTS', 'warte 300', 'taste RECHTS', 'warte 300', 'taste RECHTS', 'warte 300', 'taste RUNTER', 'warte 300', 'bild gestellt',
     'taste OK', 'log PX uhr gestellt=1 wert=852202800', 'power 300', 'warte 1200', 'bild menue-uhr', 'warte 60000', 'bild minute-weiter', 'aus', 'warte 3000', 'an', 'log SIM: PixelOS startet', 'warte 9000', 'taste LINKS', 'warte 1500', 'bild nach-neustart', 'nicht SIM: '])
# Rettungsmenue aus den Optionen: ersetzt PixelOS im Speicher, der Flash bleibt, wie er ist
same = ['gleich 0xad000 %s' % (W / 'pix.apx'), 'gleich 0x1a1000 %s' % (W / 'rec.apx')]
rescue = options + ['taste RUNTER', 'warte 200'] * 6 + ['taste OK', 'warte 1500', 'bild seite', 'taste OK']
test('rettung-aus-optionen', FULL, {}, rescue + ['log SIM: Recovery startet', 'warte 1500', 'bild menue-rettung'] + same + ['taste OK', 'log SIM: PixelOS startet', 'warte 9000', 'bild zurueck', 'nicht SIM: '])
test('rettung-ohne-karte', FULL, {}, ['karte 0'] + rescue + ['log SIM: Recovery startet', 'warte 1500', 'bild menue-rettung', 'aus', 'an', 'log SIM: PixelOS startet', 'warte 9000', 'nicht SIM: '])
test('rettung-update', USER, {'APPS/PIXELOS.APX': NEW}, rescue + ['log SIM: Recovery startet', 'kabel 1', 'warte 1500'] + DOWN2 + install() + FINISH + ['log SIM: Neu startet', 'gleich 0xad000 %s' % (W / 'neu.apx')])
test('rettung-merkt-vorher', FULL, {}, options + ['taste OK', 'warte 300', 'taste OK', 'warte 100', 'taste LINKS', 'warte 100'] + ['taste RUNTER', 'warte 100'] * 6 + ['taste OK', 'warte 100', 'taste OK', 'log PX einstellungen gemerkt', 'log SIM: Recovery startet', 'warte 1000'] + same)
norec = FULL[:SLOT] + b'\xff' * 4096 + FULL[SLOT + 4096:]; badrec = bytearray(FULL); badrec[SLOT + 4096 + 90000] ^= 4
for name, image in (('fehlt', norec), ('kaputt', bytes(badrec))):
    test('rettung-' + name, image, {}, rescue + ['log PX rettung fehler=', 'warte 1000', 'bild meldung', 'nicht SIM: ', 'taste OK', 'log SIM: Kern startet', 'warte 700', 'taste RUNTER', 'warte 500', 'bild notfall', 'nicht SIM: '])
# Auftraege der App: Der PC legt eine Datei auf die Karte und wirft sie aus, die Kamera antwortet und gibt die Karte zurueck
def order(word, number='ABCD1234'): return ["pc printf 'PIXELOS-AUFTRAG 1 %s %s\\r\\n' | mcopy -o -i $K - ::PIXELOS/AUFTRAG.TXT" % (number, word)]
def says(text): return ["pc mtype -i $K ::PIXELOS/ANTWORT.TXT | tr -d '\\r' | grep -qx '%s %s'" % (text, VER.decode())]
card_ok = ['pc mtype -i $K ::PIXELOS/KAMERA.TXT | grep -q "^PIXELOS %s AUFTRAG 1"' % VER.decode(), 'pc fsck.fat -n $K > /dev/null']
gone = ['pc ! mtype -i $K ::PIXELOS/AUFTRAG.TXT 2> /dev/null']
writing = ['an', 'log SIM: PixelOS startet', 'warte 12000', 'taste RUNTER', 'warte 300', 'taste OK', 'warte 2000', 'bild an-pc']
test('auftrag-hallo', FULL, {}, writing + card_ok + order('HALLO') + ['auswerfen', 'log PX auftrag art=1', 'log antwort OK geschrieben=1', 'warte 2500', 'bild wieder-an-pc'] + gone + card_ok + says('ABCD1234 OK') +
     order('HALLO', '00000002') + ['auswerfen', 'log antwort OK geschrieben=1', 'warte 2500'] + gone + card_ok + says('00000002 OK') + ['nicht SIM: '])
test('auftrag-unbekannt', FULL, {}, writing + order('TANZEN') + ['auswerfen', 'log PX auftrag art=3', 'warte 2500', 'bild wieder-an-pc'] + gone + card_ok + says('ABCD1234 UNBEKANNT') + ['nicht SIM: '])
test('auftrag-rettung', FULL, {}, writing + order('RETTUNG') + ['auswerfen', 'log PX auftrag art=2', 'log SIM: Recovery startet', 'warte 1500', 'bild menue-rettung'] + gone + card_ok + says('ABCD1234 OK') + same + ['taste OK', 'log SIM: PixelOS startet', 'warte 9000', 'nicht SIM: '])
test('auftrag-rettung-kaputt', bytes(badrec), {}, writing + order('RETTUNG') + ['auswerfen', 'log PX rettung fehler=', 'log antwort FEHLER geschrieben=1', 'warte 2500', 'bild wieder-an-pc'] + gone + card_ok + says('ABCD1234 FEHLER') + ['nicht SIM: '])
test('auftrag-keiner', FULL, {}, writing + ['auswerfen', 'log PX auftrag art=0', 'warte 3000', 'bild menue', 'nicht PX auftrag', 'nicht SIM: '] + card_ok + ['pc ! mtype -i $K ::PIXELOS/ANTWORT.TXT 2> /dev/null'])
test('auftrag-muell', FULL, {}, writing + ["pc head -c 3000 /dev/urandom | mcopy -o -i $K - ::PIXELOS/AUFTRAG.TXT", 'auswerfen', 'log PX auftrag art=0', 'warte 3000', 'bild menue', 'nicht SIM: '] + gone + card_ok)
test('auftrag-alter-bleibt-liegen', FULL, {}, writing + order('RETTUNG') + ['kabel 0', 'warte 3000', 'nicht PX auftrag', 'kabel 1', 'warte 3000', 'taste RUNTER', 'warte 300', 'taste OK', 'warte 2000', 'bild an-pc2'] + gone + ['auswerfen', 'log PX auftrag art=0', 'warte 3000', 'nicht SIM: '] + card_ok)
# Recovery am PC: Im Menue gehoert die Karte von selbst dem PC, jede Arbeit holt sie zurueck
pc_has = ['log LB usb karte am pc', 'warte 400']
test('recovery-usb-update', USER, {}, MENU + pc_has + ['bild usb', 'pc mcopy -i $K %s ::APPS/PIXELOS.APX' % (W / 'neu.apx'), 'geschrieben 600', 'auswerfen', 'log LB usb karte zurueck', 'warte 3000', 'bild ausgeworfen', 'nicht LB usb karte am pc'] + DOWN2 + install() + FINISH + ['log SIM: Neu startet', 'gleich 0xad000 %s' % (W / 'neu.apx')])
test('recovery-usb-ohne-auswerfen', USER, {'APPS/PIXELOS.APX': NEW}, MENU + pc_has + ['geschrieben 1'] + DOWN2 + ['taste OK', 'log LB usb karte zurueck', 'warte 4000', 'bild frage', 'taste OK'] + pc_has + install() + FINISH + ['log SIM: Neu startet'])
test('recovery-usb-nachfrage', USER, {'APPS/PIXELOS.APX': NEW}, MENU + pc_has + ['geschrieben 90'] + DOWN2 + ['taste OK', 'warte 600', 'bild nachfrage', 'taste OK', 'warte 1500', 'bild menue', 'nicht LB usb karte zurueck', 'taste OK', 'warte 600', 'taste RUNTER', 'taste OK', 'log LB usb karte zurueck', 'warte 4000', 'bild frage', 'taste RUNTER', 'taste OK'] + FINISH + ['log SIM: Neu startet'])
test('recovery-usb-nachfrage-diagnose', FULL, {}, MENU + pc_has + ['geschrieben 90'] + ['taste RUNTER'] * 6 + ['taste OK', 'warte 600', 'taste RUNTER', 'taste OK', 'log LB usb karte zurueck', 'warte 3000', 'bild diagnose'])
test('recovery-usb-tasten-dazwischen', FULL, {}, MENU + ['warte 200', 'taste RUNTER', 'warte 800'] + ['taste HOCH', 'warte 900', 'taste RUNTER', 'warte 900'] * 4 + ['nicht LB usb', 'taste HOCH', 'taste OK', 'log SIM: PixelOS startet', 'warte 6000', 'nicht SIM: '])
test('recovery-usb-kabel-ab', FULL, {}, MENU + pc_has + ['kabel 0', 'log LB usb karte zurueck', 'warte 2000', 'nicht LB usb karte am pc', 'kabel 1'] + pc_has + ['taste OK', 'log SIM: PixelOS startet', 'warte 9000', 'nicht SIM: '])
test('recovery-usb-ohne-karte', FULL, {}, ['karte 0'] + MENU + ['log LB usb keine karte', 'warte 4000', 'nicht LB usb', 'bild menue', 'taste OK', 'log SIM: PixelOS startet', 'warte 9000', 'nicht SIM: '])
test('kern-gibt-die-karte-nie-her', norec, {}, ['an', 'log SIM: Kern startet', 'warte 700', 'taste RUNTER', 'warte 6000', 'nicht LB usb'])
# Am Kabel wie ohne: Boot und Foto bewegen sich fluessig (Update 9 und 10 zeichneten am PC nur dreimal je Sekunde)
film = ['taste RUNTER'] * 4 + ['warte 600'] + [x for i in range(300) for x in ('warte 10', 'bild t%03d' % i)]
test('recovery-bewegt-am-pc', FULL, {}, MENU + pc_has + film)
test('recovery-bewegt-ohne-kabel', FULL, {}, ['kabel 0'] + MENU + film)
# Datum der Backups: 01.01.2027 15:30 gestellt, sonst wie in PixelOS 01.01.2026
for name, clock, day in (('gestellt', ['uhr 852132600'], '2027-01-01  15:3'), ('nie-gestellt', [], '2026-01-01')):
    test('recovery-backup-datum-' + name, FULL, {}, clock + MENU + ['taste RUNTER'] * 3 + ['taste OK', 'log LB backup FERTIG', 'warte 800', 'pc mdir -i $K ::BACKUP | grep -q "PIXI0001 BIN.*%s"' % day])
# Backup fuer die App: ganzer Flash als neue Datei. Ein halbes heisst nie PIXInnnn.BIN, vorhandene bleiben unberuehrt
saved = lambda n, t='a': ['sichern %s' % (W / ('sicher-%s.bin' % t)), 'pc mtype -i $K ::BACKUP/PIXI%04d.BIN | cmp - %s' % (n, W / ('sicher-%s.bin' % t)), 'pc ! mdir -b -i $K ::BACKUP/NEU.TMP 2> /dev/null']
none = lambda n: ['pc ! mdir -b -i $K ::BACKUP/PIXI%04d.BIN 2> /dev/null' % n]
# Update per Knopf: PixelOS startet die Recovery mit dem Auftrag, sie schreibt, antwortet und startet PixelOS, das gleich wieder an den PC geht
NEWCARD = {'APPS/PIXELOS.APX': NEW, 'APPS/RECOVERY.APX': REC}
(W / 'neu.apx').write_bytes(NEW); NEWREC = fix(REC.replace(b'Update 11', b'Update 00')); (W / 'neurec.apx').write_bytes(NEWREC)
result = lambda t: ["pc mtype -i $K ::PIXELOS/ANTWORT.TXT | tr -d '\\r' | grep -q '^%s'" % t]
hand = lambda word, art: writing + order(word) + ['auswerfen', 'log PX auftrag art=%d' % art, 'log antwort LAEUFT geschrieben=1', 'log SIM: Recovery startet', 'log LB auftrag %d' % (art - 4)]
again = ['warte 14000', 'bild wieder-an-pc', 'nicht SIM: '] + gone + ['pc fsck.fat -n $K > /dev/null']
test('auftrag-update', FULL, NEWCARD, hand('UPDATE', 5) + ['warte 1500', 'bild schreibt', 'log LB auftrag FERTIG antwort=1', 'log SIM: Neu startet'] + again + result('ABCD1234 OK %s$' % NEXT.decode()) + ['gleich 0xad000 %s' % (W / 'neu.apx'), 'pc mtype -i $K ::PIXELOS/KAMERA.TXT | grep -q "^PIXELOS %s AUFTRAG 1"' % NEXT.decode()] +
     order('HALLO', '00000002') + ['auswerfen', 'log antwort OK geschrieben=1', 'warte 2500', 'nicht SIM: '])
if 'recovery_ohne_auftrag' in C:  # bis Update 9 kennt sie keinen Auftrag: Sie zeigt ihr Menue, und dort geht das Update von Hand
    PROGS.append('Ohne=' + C['recovery_ohne_auftrag_elf'])
    test('auftrag-update-alte-recovery', put(FULL[:SLOT] + b'\xff' * 0x50000 + FULL[0x1f0000:], SLOT, b'PXR1', read('recovery_ohne_auftrag')), NEWCARD, [z.replace('Recovery startet', 'Ohne startet') for z in hand('UPDATE', 5)[:-1]] +
         ['warte 4000', 'bild menue', 'nicht LB update start'] + result('ABCD1234 LAEUFT') + ['gleich 0xac000 %s' % (W / 'platz.bin')] + DOWN2 + install() + FINISH + ['log SIM: Neu startet', 'gleich 0xad000 %s' % (W / 'neu.apx')])
test('auftrag-update-recovery', FULL, {'APPS/RECOVERY.APX': NEWREC}, hand('RECOVERY', 6) + ['log LB auftrag FERTIG antwort=1', 'log SIM: PixelOS startet'] + again + result('ABCD1234 OK ') + ['gleich 0x1a1000 %s' % (W / 'neurec.apx')])
for name, files in {'fehlt': {}, 'kaputt': {'APPS/PIXELOS.APX': bytes(flip)}, 'falsch': {'APPS/PIXELOS.APX': REC}}.items():
    test('auftrag-update-datei-' + name, FULL, files, hand('UPDATE', 5) + ['nicht LB update start', 'log LB auftrag FEHLER antwort=1', 'log SIM: PixelOS startet'] + again + result('ABCD1234 FEHLER ') + same)
test('auftrag-update-strom-weg', FULL, NEWCARD, hand('UPDATE', 5) + ['log LB update start', 'log LB Schreibe', 'warte 300', 'aus'] + ['an', 'log SIM: Kern startet', 'log SIM: Recovery startet', 'warte 3000', 'nicht LB auftrag', 'bild menue'] + result('ABCD1234 LAEUFT'))
test('auftrag-update-karte-gezogen', FULL, NEWCARD, hand('UPDATE', 5) + ['log LB update start', 'log LB Schreibe', 'warte 300', 'karte 0', 'log LB auftrag FEHLER antwort=0', 'warte 3000', 'bild menue', 'karte 1', 'log LB usb karte am pc', 'nicht SIM: '])
backup = writing + order('SICHERN') + ['auswerfen', 'log PX auftrag art=4', 'log PX backup start']
answer = lambda t: ["pc mtype -i $K ::PIXELOS/ANTWORT.TXT | tr -d '\\r' | grep -qx '%s'" % t]
test('auftrag-sichern', FULL, {}, backup + ['warte 1500', 'bild balken', 'taste LINKS', 'taste OK', 'log PX backup FERTIG PIXI0001.BIN', 'log antwort OK geschrieben=1', 'warte 2500', 'bild wieder-an-pc'] + gone + card_ok + answer('ABCD1234 OK PIXI0001.BIN') + saved(1, '1') +
     order('SICHERN', 'ZZZZ0000') + ['auswerfen', 'log PX backup FERTIG PIXI0002.BIN', 'warte 2500'] + card_ok + answer('ZZZZ0000 OK PIXI0002.BIN') + saved(1, '1') + saved(2, '1') + ['nicht SIM: '])
test('auftrag-sichern-karte-voll', FULL, {'BACKUP/PIXI0001.BIN': FULL}, writing + ['pc F=$(mdir -i $K :: | grep free | tr -cd 0-9); head -c $((F - 1000000)) /dev/zero | mcopy -i $K - ::VOLL.BIN'] + order('SICHERN') + ['auswerfen', 'log PX backup FEHLER', 'log antwort FEHLER geschrieben=1', 'warte 2500', 'bild wieder-an-pc'] + gone + card_ok + says('ABCD1234 FEHLER') + none(2) + ['pc ! mdir -b -i $K ::BACKUP/NEU.TMP 2> /dev/null', 'nicht SIM: '])
test('auftrag-sichern-kabel-ab', FULL, {}, backup + ['warte 1000', 'kabel 0', 'log PX backup FERTIG PIXI0001.BIN', 'warte 2500', 'bild menue'] + gone + card_ok + saved(1, '3') + ['nicht SIM: '])
test('auftrag-sichern-kabel-wackelt', FULL, {}, backup + ['warte 800', 'kabel 0', 'warte 600', 'kabel 1', 'log PX backup FERTIG PIXI0001.BIN', 'warte 2500', 'bild wieder-an-pc'] + card_ok + answer('ABCD1234 OK PIXI0001.BIN') + saved(1, '4') + ['nicht SIM: '])
test('auftrag-sichern-karte-gezogen', FULL, {}, backup + ['warte 800', 'karte 0', 'log PX backup FEHLER', 'log antwort FEHLER geschrieben=0', 'warte 2500', 'bild meldung', 'nicht SIM: '] + none(1))
test('auftrag-sichern-strom-weg', FULL, {'BACKUP/PIXI0001.BIN': FULL}, backup + ['warte 1000', 'aus'] + none(2) + writing[:-1] + order('SICHERN') + ['auswerfen', 'log PX backup FERTIG PIXI0002.BIN', 'warte 2500'] + card_ok + answer('ABCD1234 OK PIXI0002.BIN') + saved(2, '6'))
test('auftrag-nur-lesen', FULL, {}, ['an', 'log SIM: PixelOS startet', 'warte 12000', 'taste OK', 'warte 2000', 'bild an-pc', 'auswerfen', 'log PX usb ausgeworfen', 'warte 3000', 'bild menue', 'nicht PX auftrag', 'nicht SIM: '])
test('display-dimmt', FULL, {}, ['kabel 0', 'an', 'log SIM: PixelOS startet', 'warte 11000', 'nicht PX licht stufe', 'log PX licht stufe=2', 'taste RUNTER', 'log PX licht stufe=0', 'warte 12000', 'taste HOCH', 'warte 12000', 'nicht PX licht stufe', 'nicht SIM: '])
# Leerlauf: Das Licht geht herunter, Claude bewegt sich in den Optionen weiter in Schritten von 50 ms (bis 1.0.9 waren es dann 100)
test('leerlauf-fluessig', FULL, {}, options + ['log PX licht stufe=2', 'warte 8500']  # dann tippt er gerade, ohne stillzuhalten
     + [x for i in range(450) for x in ('warte 10', 'bild t%03d' % i)] + ['taste RUNTER', 'log PX licht stufe=0', 'warte 1000', 'bild wach', 'nicht SIM: '])
test('leerlauf-kamera', FULL, {}, ['kabel 0', 'an', 'log SIM: PixelOS startet', 'log PX licht stufe=2', 'taste OK', 'log PX licht stufe=0', 'log PX cam start', 'warte 17000', 'bild kamera', 'nicht SIM: '])
test('ueber-pixelos', FULL, {}, options + ['taste HOCH', 'warte 300', 'bild optionen', 'taste OK', 'warte 1500', 'bild anfang', 'warte 4000', 'bild spaeter', 'taste LINKS', 'warte 500', 'bild zurueck', 'nicht SIM: '])
# Akku-Messung: options, dann bis "Batterie" (dritte Zeile). Die Datei prueft messung().
akku = options + ['taste RUNTER', 'warte 200'] * 3 + ['taste OK', 'warte 500', 'akku 480', 'warte 4000', 'taste OK', 'warte 500', 'bild frage', 'taste OK']
test('akku-messung', FULL, {}, akku + ['log PX messung start', 'log datei=1', 'warte 1500', 'bild laeuft', 'log datei=1', 'log datei=1', 'nicht PX licht stufe', 'taste OK', 'warte 500', 'bild beenden', 'warte 11000', 'bild weiter', 'log datei=1', 'taste LINKS', 'warte 300', 'taste OK', 'warte 1500', 'bild beendet', 'nicht SIM: '])
# Restzeit: frisch eingeschaltet, dann faellt die Spannung, dann kommt das Kabel dazu
test('akku-restzeit', FULL, {}, options + ['akku 480', 'taste RUNTER', 'warte 200'] + ['taste RUNTER', 'warte 200'] * 2 + ['taste OK', 'log PX akku mv=', 'warte 3000', 'bild voll',
     'akku 425', 'log balken=0', 'warte 500', 'bild leer', 'kabel 1', 'log rest=0', 'warte 500', 'bild kabel', 'nicht SIM: '])
test('akku-messung-leer', FULL, {}, akku + ['log PX messung start', 'log datei=1', 'akku 415', 'log datei=1', 'log datei=1', 'log datei=1', 'log PX messung akku leer', 'warte 500'])
test('akku-messung-ohne-karte', FULL, {}, akku[:-1] + ['karte 0', 'taste OK', 'log PX messung ohne karte', 'warte 500', 'bild keine-karte', 'nicht SIM: '])
test('akku-messung-kabel', FULL, {}, akku + ['log PX messung start', 'log datei=1', 'kabel 1', 'warte 1500', 'bild kabel-dran', 'nicht datei=', 'nicht SIM: '])

# Abspann: alle 10 ms nachsehen. Jede Zeile muss gleich lange stehen, sonst ruckelt es sichtbar (Auswertung in takt()).
test('abspann-gleichmaessig', FULL, {}, options + ['taste HOCH', 'warte 300', 'taste OK', 'warte 4000'] + [x for i in range(300) for x in ('warte 10', 'bild t%03d' % i)] + ['nicht SIM: '])
# Nach dem Start geht mit Kabel von selbst die USB-Seite auf. Beendet landet man in den Optionen (Seite 3): So faellt auf, wenn USB gar nicht lief.
usb = ['an', 'log SIM: PixelOS startet', 'warte 12000', 'taste RUNTER', 'warte 600', 'taste OK', 'warte 1500', 'bild usb-an']
USBSEITE = 8  # PX_USB in app.h
# Windows richtet die Kamera ohne Treiber nicht fertig ein, ein Ladegeraet spricht gar nicht mit ihr
test('usb-fragt-unter-windows', FULL, {}, ['gegenstelle windows', 'kabel 0', 'an', 'log SIM: PixelOS startet', 'warte 12000', 'nicht seite=%d ' % USBSEITE, 'kabel 1', 'log PX ui seite=%d ' % USBSEITE, 'warte 600', 'bild frage', 'taste LINKS', 'log PX ui seite=3 ', 'warte 5000', 'nicht seite=%d ' % USBSEITE, 'kabel 0', 'warte 2000', 'kabel 1', 'log PX ui seite=%d ' % USBSEITE])
for pc in ('windows', 'linux'):  # erst am PC, dann an der Steckdose, dann wieder am PC
    for an in ('', '-usb-modus'):
        test('usb-ladegeraet-nach-%s%s' % (pc, an), FULL, {}, ['gegenstelle ' + pc, 'kabel 0', 'an', 'log SIM: PixelOS startet', 'warte 12000', 'kabel 1', 'log PX ui seite=%d ' % USBSEITE] + (['taste OK', 'warte 3000', 'bild usb-an'] if an else ['taste LINKS', 'log PX ui seite=3 ']) +
             ['kabel 0', 'warte 3000'] + (['log PX ui seite=17 '] if an else []) + ['gegenstelle ladegeraet', 'kabel 1', 'warte 6000', 'bild am-ladegeraet', 'nicht seite=%d ' % USBSEITE, 'kabel 0', 'warte 3000', 'gegenstelle ' + pc, 'kabel 1', 'log PX ui seite=%d ' % USBSEITE, 'nicht SIM: '])
test('usb-fragt-nicht-am-ladegeraet', FULL, {}, ['gegenstelle ladegeraet', 'kabel 0', 'an', 'log SIM: PixelOS startet', 'warte 12000', 'kabel 1', 'warte 8000', 'bild am-ladegeraet', 'nicht seite=%d ' % USBSEITE, 'nicht SIM: '])
test('usb-schreiben-fragt', FULL, {}, usb + ['taste LINKS', 'warte 600', 'bild frage', 'taste RUNTER', 'warte 600', 'bild nein', 'power 3500', 'warte 800', 'bild lange-gehalten', 'nicht SIM: ', 'nicht seite=3 ', 'taste OK', 'log PX ui seite=3 ', 'bild beendet', 'nicht SIM: '])
test('usb-schreiben-ausschalten', FULL, {}, usb + ['power 200', 'warte 600', 'bild frage', 'nicht seite=3 ', 'power 3500', 'warte 1500', 'bild aus'])
# Anleitung: frisch geflasht von selbst (mit Kabel fragt USB erst danach), danach nie wieder; vorher ausgeschaltet kommt sie noch einmal.
first = ['an', 'log SIM: PixelOS startet', 'warte 12000', 'bild hallo', 'taste OK', 'warte 600', 'bild pfeile'] + ['taste HOCH', 'warte 200', 'taste RUNTER', 'warte 200', 'taste LINKS', 'warte 200', 'bild drei', 'taste RECHTS', 'warte 400', 'bild super', 'warte 2200']
more = ['bild ausloeser', 'taste OK', 'warte 2500', 'bild power', 'power 200', 'warte 500', 'bild klappt', 'warte 2200', 'bild kamera', 'taste OK', 'warte 2500', 'bild galerie', 'taste OK', 'warte 600', 'bild notfall', 'taste OK', 'warte 600', 'bild fertig', 'nicht PX einstellungen', 'taste OK']
test('anleitung', FRISCH, {}, ['kabel 0'] + first + more + ['log PX einstellungen gemerkt', 'warte 1500', 'bild menue', 'aus', 'warte 1000', 'an', 'log SIM: PixelOS startet', 'warte 12000', 'bild zweiter-start', 'nicht SIM: '])
test('anleitung-am-kabel', FRISCH, {}, first + ['bild ausloeser', 'power 200', 'warte 1500', 'bild usb', 'log PX einstellungen gemerkt', 'nicht SIM: '])
test('anleitung-strom-weg', FRISCH, {}, ['kabel 0'] + first + ['nicht PX einstellungen', 'aus', 'warte 1000', 'an', 'log SIM: PixelOS startet', 'warte 12000', 'bild wieder', 'nicht SIM: '])
test('anleitung-aus-optionen', FULL, {}, options + ['taste HOCH', 'warte 300', 'taste HOCH', 'warte 300', 'bild optionen', 'taste OK', 'warte 1800', 'bild hallo', 'power 200', 'warte 800', 'bild menue', 'nicht SIM: '])
test('memory-ohne-karte', FULL, {}, ['karte 0'] + to_memo + ['warte 6000', 'bild karten'] + play)
test('memory-abbrechen', FULL, PH, to_memo + ['warte 250', 'taste LINKS', 'warte 400', 'taste OK', 'warte 500', 'power 300', 'warte 300', 'taste HOCH', 'taste RECHTS', 'taste OK', 'warte 5000', 'bild galerie', 'taste OK', 'warte 3000', 'bild foto', 'nicht SIM: '])

# Spielstand: ueber einen alten speichern, Strom weg nach N geschriebenen Kartenbloecken. Danach muss der alte oder der neue Stand ganz da sein.
if 'stand' in C:
    S = {**D, 'DOOMSAVE/SPIEL1.SAV': read('stand')}
    menu, down = ['power 1500', 'warte 1000'], ['taste RUNTER', 'warte 300']
    level = ['log SIM: PixelOS startet', 'warte 9000'] + C['weg_zu_doom'] + ['log SIM: DOOM startet', 'warte 9000'] + C['weg_zurueck'][:6]
    save = menu + down * 3 + ['taste OK', 'warte 1500', 'bild plaetze', 'taste OK', 'warte 800', 'bild frage', 'taste OK']
    load = menu + down * 2 + ['taste OK', 'warte 1500', 'bild laden', 'taste OK', 'warte 5000', 'bild geladen', 'nicht SIM: ']
    test('doom-speichern-und-laden', FULL, S, ['kabel 0', 'an'] + level + save + ['log save SPIEL1:', 'warte 1500', 'bild gespeichert'] + load + ['aus', 'an'] + level + load)
    for n in (1, 2, 3, 4, 20, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 66, 68):
        test('doom-speichern-schnitt-%02d' % n, FULL, S, ['kabel 0', 'an'] + level + save[:-1] + ['kartenschnitt %d' % n, save[-1], 'warte 4000'])

def stand(card, d):
    out = []
    for e in ('SAV', 'NEW'):
        f = d / ('stand.' + e); f.unlink(missing_ok=True); subprocess.run(['mcopy', '-i', card, '::DOOMSAVE/SPIEL1.' + e, f], capture_output=True); b = f.read_bytes() if f.exists() else b''
        ok = len(b) > 16 and len(b) == 16 + struct.unpack_from('<I', b, 8)[0] and zlib.crc32(b[16:]) == struct.unpack_from('<I', b, 12)[0]
        out.append('ganz' if ok else 'kaputt' if b else 'fehlt'); 
        if ok: out[-1] += ' (alt)' if b == read('stand') else ' (neu)'
    return out

def messung(card, rows):  # AKKU.TXT: Kopf, dann mindestens so viele vollstaendige Zeilen
    t = subprocess.run(['mtype', '-i', card, '::AKKU.TXT'], capture_output=True).stdout.decode().splitlines()
    data = [l.split(';') for l in t if l and l[0] != '#']
    ok = len(data) >= rows and all(len(l) == 30 and l[1] == 'H' and l[7] == '16368' and int(l[13]) in (480 * 16, 415 * 16) and l[15] == '3936' for l in data)
    return 0 if ok and sum(l.startswith('# PixelOS') for l in t) == 1 else 'AKKU.TXT: %s' % t

def takt(d, teil=lambda b: b[26 * 660:120 * 660], bilder=300):  # wie lange (in 10 ms) steht das Bild zwischen zwei Schritten? Abspann: Zeilen 26 bis 119, ohne die Figuren
    last, since, out = None, None, []
    for i in range(bilder):
        f = d / ('t%03d.ppm' % i); b = f.read_bytes(); f.unlink(); b = teil(b[len(b) - 220 * 176 * 3:])
        if last is not None and b != last and (since is None or i - since > 2):  # kurz danach: dasselbe Bild, erst halb uebertragen
            if since is not None: out.append(i - since)
            since = i
        last = b
    return out

def one(name):
    flash, files, script = T[name]; d = W / 'lauf' / name; d.mkdir(parents=True, exist_ok=True)
    for f in d.iterdir(): f.unlink()
    card = d / 'karte.img'; card.touch(); os.truncate(card, 40 << 20)
    subprocess.run(['mkfs.fat', '-F', '32', '-n', 'PIXI', card], check=True, stdout=subprocess.DEVNULL)
    for folder in ('APPS', 'BACKUP', 'DOOMSAVE', 'PHOTO'): subprocess.run(['mmd', '-i', card, '::' + folder], check=True)
    for path, data in files.items():
        (d / 'datei').write_bytes(data); subprocess.run(['mcopy', '-i', card, d / 'datei', '::' + path], check=True)
    (d / 'flash.bin').write_bytes(flash); (d / 'ablauf.txt').write_text('\n'.join(script) + '\n')
    with (d / 'log.txt').open('wb') as log: rc = subprocess.run([C['kern_sim'], d / 'flash.bin', card, d / 'ablauf.txt', d] + PROGS, stdout=log, stderr=subprocess.STDOUT, timeout=900, env={**os.environ, 'K': str(card)}).returncode
    text = subprocess.run(['mtype', '-i', card, '::FEHLER.TXT'], capture_output=True).stdout.decode('cp437')
    if name == 'zweimal-abgestuerzt' and rc == 0 and text.count('abgestuerzt') < 2: rc = 'FEHLER.TXT: ' + text
    if name in ('akku-messung', 'akku-messung-leer') and rc == 0: rc = messung(card, 4)
    if name == 'leerlauf-fluessig' and rc == 0:
        t = takt(d, lambda b: b, 450); flott = sum(3 < n < 7 for n in t); print('       Leerlauf: %d von %d Schritten nach rund 50 ms' % (flott, len(t)), flush=True)
        if flott < 40:  # an der Stelle gemessen: 71, bis 1.0.9 waren es 0
            rc = 'stockt: %s' % t
    if name == 'abspann-gleichmaessig' and rc == 0:
        t = takt(d); print('       Abspann: Schritte alle %d bis %d ms, %d gesehen' % (min(t) * 10, max(t) * 10, len(t)), flush=True)
        if max(t) - min(t) > 3 or len(t) < 30: rc = 'ungleichmaessig: %s' % t
    if name.startswith('recovery-bewegt') and rc == 0:  # das Bullauge mit Boot und Foto
        t = takt(d, lambda b: b''.join(b[y * 660 + 432:y * 660 + 636] for y in range(25, 140))); print('       %s: Schritte alle %d bis %d ms, %d gesehen' % (name, min(t) * 10, max(t) * 10, len(t)), flush=True)
        if max(t) > 9 or len(t) < 40: rc = 'ruckelt: %s' % t
    if name.startswith('doom-speichern') and rc == 0:
        s = stand(card, d); fsck = subprocess.run(['fsck.fat', '-n', card], capture_output=True, text=True); print('      ', name, 'SAV', s[0], '| NEW', s[1], '| fsck', fsck.returncode, flush=True)
        if 'ganz' not in ' '.join(s) or s[0] == 'kaputt': rc = 'kein ganzer Spielstand'
    for f in ('karte.img', 'flash.bin', 'datei'): (d / f).unlink(missing_ok=True)
    return rc, (d / 'log.txt').read_text(errors='replace').strip().splitlines()[-3:]

names = [n for n in T if only in n]; bad = 0
def sicher(name):  # ein Abbruch darf die anderen Ergebnisse nicht mitreissen
    try: return one(name)
    except Exception as e: return 'Abbruch: %s' % str(e)[-200:], []
with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
    for name, (rc, tail) in zip(names, pool.map(sicher, names)):
        ok = rc == 0; bad += not ok; print('ok    ' if ok else 'FEHLER', name, '' if ok else '%s | %s' % (rc, ' | '.join(tail)), flush=True)
print('%d Ablaeufe, %d Fehler' % (len(names), bad)); sys.exit(bad > 0)
