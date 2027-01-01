#!/usr/bin/env python3
"""Alle neun Level der Gratisversion in eine Datei fuer die Karte packen (DOOM.PAK).

    level_pack.py --orig doom1.wad --seed seed_doom1_e1m1_sfx.wad --engine firmware/GBADoom --out DOOM.PAK [--wads ORDNER]

--orig: die originale DOOM1.WAD 1.9 (Karten), --seed: dieselben Grafiken in der Fassung von GBADoom.

Im Speicher der Kamera liegt immer eine vollstaendige IWAD: [gemeinsamer Teil][Teil des Levels]. Der gemeinsame Teil (Kopf, Farben,
Schrift, Leiste, Spieler, alle Waffen, ...) bleibt beim Levelwechsel stehen, Zeiger darauf bleiben gueltig. Der Teil des Levels beginnt mit
dem Verzeichnis; es hat fuer jedes Level dieselben Eintraege in derselben Reihenfolge, nur Ort und Groesse aendern sich, und die Karte heisst
E1Mn. Teil 0 ist fuer Titelbild, Auswertung nach einem Level und Schluss.

Datei: 64 Woerter Kopf (little endian): "PXDP", 1, Zahl der Teile (10), Groesse des gemeinsamen Teils, seine Pruefsumme (CRC-32), 0, 0, 0,
dann je Teil: Ort, Groesse, Pruefsumme. Danach der gemeinsame Teil ab 512, alles auf 512 Byte ausgerichtet."""
import argparse, re, struct, subprocess, sys, tempfile, zlib
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import map_convert as mc

LIMIT = 1536 * 1024 - 16
END_PARTS = ('FLOOR4_8', 'CREDIT', 'TITLEPIC')            # Teil 0, dazu die Bilder der Auswertung (WI*)
MENU = {'M_DOOM', 'M_SKULL1', 'M_SKULL2'}               # alles andere im Menue ist Text
WEAPONS = {'PUNG', 'PISG', 'PISF', 'SHTG', 'SHTF', 'CHGG', 'CHGF', 'SAWG', 'MISG', 'MISF', 'MISL'}   # in der Gratisversion, dazu das Geschoss

ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
for k in ('orig', 'seed', 'engine', 'out'): ap.add_argument('--' + k, required=True)
ap.add_argument('--wads', help='zusaetzlich jedes Level als eigene IWAD ablegen (Pruefung)')
a = ap.parse_args()

orig, seed = mc.read_wad(a.orig), mc.read_wad(a.seed)
tex = mc.texture_names(seed)
assert tex == mc.texture_names(orig), 'andere Texturen'
names = [n for n, _ in seed]
at = names.index('E1M1')
assert mc.to_fast(mc.level(orig, 'E1M1'), tex) == mc.level(seed, 'E1M1'), 'Level 1 wird anders umgerechnet als im Vorbild'

trimmed = []
with tempfile.TemporaryDirectory() as t:
    for m in range(1, 10):
        src, dst = Path(t, 'in.wad'), Path(t, 'out.wad')
        lv = mc.to_fast(mc.level(orig, 'E1M%d' % m), tex)
        lumps = [(n, d) for n, d in seed]
        lumps[at] = ('E1M%d' % m, b'')
        for k, n in enumerate(mc.LUMPS): lumps[at + 1 + k] = (n, lv[n])
        mc.write_wad(src, lumps)
        r = subprocess.run([sys.executable, str(Path(__file__).with_name('wad_trim.py')), '--in', src, '--engine', a.engine, '--out', dst,
                            '--map', 'E1M%d' % m, '--no-sounds', '--all-weapons', '--gamma-levels', '1'], check=True, capture_output=True, text=True)
        note = [l for l in r.stdout.splitlines() if 'note' in l]
        if note: print('Level %d:' % m, *note)
        never = lambda nm: (nm.startswith('M_') and nm not in MENU) or re.match(r'D_|DP[A-Z]', nm) or nm == 'TITLEPIC'
        trimmed.append([(nm, b'' if never(nm) else d) for nm, d in mc.read_wad(dst)])

n = len(seed)
s0, s1 = names.index('S_START'), names.index('S_END')
def common(i):
    d = trimmed[0][i][1]
    if at <= i <= at + 10 or not d: return False
    if s0 < i < s1 and names[i][:4] in WEAPONS: return all(t[i][1] == d for t in trimmed)
    return all(t[i][1] == d for t in trimmed)
shared = [common(i) for i in range(n)]

head = bytearray(struct.pack('<4sii', b'IWAD', n, 0))
place = {}
for i in range(n):
    if shared[i]:
        head += b'\0' * (-len(head) % 4)
        place[i] = len(head); head += trimmed[0][i][1]
head += b'\0' * (-len(head) % 512)
struct.pack_into('<i', head, 8, len(head))

def part(lumps):
    body, table, pos = bytearray(), bytearray(), len(head) + 16 * n
    for i, (nm, d) in enumerate(lumps):
        if shared[i]: p, s = place[i], len(trimmed[0][i][1])
        elif d:
            body += b'\0' * (-len(body) % 4)
            p, s = pos + len(body), len(d); body += d
        else: p = s = 0
        table += struct.pack('<ii8s', p, s, nm.encode())
    return bytes(table + body)

end = [(nm, d if re.match(r'WI(?!LV[1-9])', nm) or nm in END_PARTS else b'') for nm, d in seed]
parts = [part(end)] + [part(t) for t in trimmed]
print('gemeinsam %d Byte' % len(head))
out = bytearray(512) + head
table = []
for m, p in enumerate(parts):
    total = len(head) + len(p)
    print('Teil %d: %7d Byte, im Speicher %7d von %d%s' % (m, len(p), total, LIMIT, '' if total <= LIMIT else '  ZU GROSS'))
    table += [len(out), len(p), zlib.crc32(p)]
    out += p + b'\0' * (-len(p) % 512)
    if a.wads:
        Path(a.wads).mkdir(exist_ok=True); Path(a.wads, 'E1M%d.WAD' % m).write_bytes(bytes(head) + p)
struct.pack_into('<4s7I%dI' % len(table), out, 0, b'PXDP', 1, len(parts), len(head), zlib.crc32(head), 0, 0, 0, *table)
assert all(len(head) + len(p) <= LIMIT for p in parts), 'ein Level passt nicht in den Speicher'
Path(a.out).write_bytes(out)
print(a.out, len(out), 'Byte')
