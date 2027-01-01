#!/usr/bin/env python3
"""Spielstaende pruefen: spielstand.py ELF KARTE ARBEITSORDNER LEVEL [SAAT [BILD | suche]]
Lauf 1 spielt mit Zufallstasten und speichert dann ohne Tasten in jedem Schritt. Lauf 2 laedt den ersten Stand in einem frischen Start und speichert ebenso.
Bei gleicher Levelzeit muessen beide Staende Byte fuer Byte gleich sein.
Mit 'suche' wird vorher ein Bild gesucht, in dem moeglichst viel in Bewegung ist (Tueren, Lifte, Boeden)."""
import shutil, struct, subprocess, sys
from pathlib import Path
H = Path(__file__).resolve().parent
elf, card, work, level = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3]), int(sys.argv[4]); seed = sys.argv[5] if len(sys.argv) > 5 else '1'
GAMEACTION, LOAD, SAVE, F, N = '240', '3', '4', int(sys.argv[6]) if len(sys.argv) > 6 and sys.argv[6] != 'suche' else 900, 60
def run(name, keys, pokes, frames, save=None):
    d = work / ('%d-%s-%s' % (level, seed, name)); shutil.rmtree(d, ignore_errors=True); (d / 'karte/DOOMSAVE').mkdir(parents=True); (d / 'kopien').mkdir()
    for f in ('DOOM.WAD', 'DOOM.PAK'): (d / 'karte' / f).symlink_to((card / f).resolve())
    if save: (d / 'karte/DOOMSAVE/SPIEL1.SAV').write_bytes(save)
    (d / 'tasten').write_text(keys)
    cmd = [H / 'orsim', '-lock', '-frames', str(frames), '-keys', d / 'tasten', '-kopien', d / 'kopien'] + sum((['-poke', str(f), '_g', o, v] for f, o, v in pokes), []) + [elf, d / 'karte']
    with open(d / 'log', 'w') as log: rc = subprocess.run(list(map(str, cmd)), stdout=log, stderr=subprocess.STDOUT, timeout=170).returncode
    if rc: sys.exit('Level %d: Lauf %s endet mit %d' % (level, name, rc))
    out = {}
    for f in sorted((d / 'kopien').iterdir()):
        b = f.read_bytes(); out.setdefault(struct.unpack_from('<i', b, 16 + 8)[0], b[16:16 + 96] + bytes(4) + b[16 + 100:])   # ohne rndindex: nur Gesicht und Bildschirmeffekte
    return out, sorted((d / 'kopien').iterdir())[0].read_bytes()
SIZES = {1: 140, 2: 68, 3: 48, 4: 48, 5: 60, 6: 36, 7: 36, 8: 28, 9: 28, 10: 36, 11: 16}; NAMES = {2: 'Decke', 3: 'Tuer', 4: 'Boden', 5: 'Lift', 6: 'Blitz', 7: 'Blinken', 8: 'Flackern', 9: 'Gluehen', 11: 'Laufwand'}
def kinds(b):
    ns, nd, nl = struct.unpack_from('<3i', b, 64); p = 64 + 48 + 272 + ns * 28 + nd * 8 + nl * 4 + 64; out = {}
    while True:
        k = struct.unpack_from('<i', b, p)[0]; p += 8
        if not k: return out
        out[k] = out.get(k, 0) + 1; p += SIZES[k]
keys = subprocess.run([sys.executable, H / 'keys-zufall.py', str(level), seed, str(F - 60)], capture_output=True, text=True, check=True).stdout
arm = [(300, '448', '2')] + [(300, o, v) for o, v in (('380', '1'), ('384', '1'), ('388', '1'), ('400', '1'), ('408', '200'), ('412', '50'), ('420', '50'))]
if len(sys.argv) > 6 and sys.argv[6] == 'suche':
    keys = subprocess.run([sys.executable, H / 'keys-zufall.py', str(level), seed, '2200'], capture_output=True, text=True, check=True).stdout
    times = list(range(320, 2200, 8)); c, _ = run('suche', keys, arm + [(f, GAMEACTION, SAVE) for f in times], 2210)
    best = max(c, key=lambda t: (len({2, 3, 4, 5} & set(kinds(c[t]))), sum(kinds(c[t]).get(k, 0) for k in (2, 3, 4, 5)))); F = times[0] + best - min(c)
    keys = ''.join(l + '\n' for l in keys.splitlines() if not l[:1].isdigit() or int(l.split()[0]) < F - 1) + '%d -\n' % (F - 1)
a, first = run('spielen', keys, arm + [(F + i, GAMEACTION, SAVE) for i in range(N)], F + N + 5)
b, _ = run('laden', '', [(100, GAMEACTION, LOAD)] + [(130 + i, GAMEACTION, SAVE) for i in range(N)], 130 + N + 5, first)
both = sorted(set(a) & set(b)); bad = [t for t in both if a[t] != b[t]]
print('Level %d (%s): %d Byte, %d gemeinsame Zeitpunkte (bis %.1f s nach dem Speichern), ungleich %d%s' % (level, ' '.join('%s %d' % (NAMES[k], v) for k, v in sorted(kinds(first[16:]).items()) if k in NAMES), len(first), len(both), (both[-1] - min(a)) / 35 if both else 0, len(bad), '' if not bad else
      ', erster nach %d Schritten, %d Byte, ab Byte %d' % (bad[0] - min(a), sum(x != y for x, y in zip(a[bad[0]], b[bad[0]])), next((i for i, (x, y) in enumerate(zip(a[bad[0]], b[bad[0]])) if x != y), -1))))
sys.exit(bool(bad) or not both)
